#pragma once
// ==== Skate 2 Party Play ==== (user 2026-12-04: "can you add all the skate 2 challenges basically if you can play it online as a
// challenge let you play it on PP") Skate 2's own online games in San Vanelona (skate2_online_places.hpp: the challenges of Skate 2's
// bank the online list offers) as Party Play games. Rows "skate2_<challenge>" in the setup's lists: Own the Spot (net type 0) with the
// Spot Battles, S.K.A.T.E. (5) with S.K.A.T.E., Hall of Meat (7) with Hall of Meat. Death Race (6) has no Party Play list, free skate
// (8) is not a challenge; Skate 2's 1-Ups (4) are not played online here, so they are not listed either.
// HOST: as Skate 1's Spot Battles (skate1_party_play.hpp), a game runs on Party Play's own TU3 graph of its kind (the first placed
// retail game of the type: party_play::Host::custom_template) with Skate 2's record over it (SpotData): the place's volumes, spawn /
// waiting locators, indicators, intro scene, turn time, rounds and sequences, from Skate 2's own records
// (missions::build_skate2_own_challenge); the volumes and locators from Skate 2's missions.big / globallocators.big / BAM_Sim.loc
// (spatial(), the online round host's too). Skate 2's records name the same fields as TU3's (RECOVERED with challenge_lab
// --skate2-own: TurnBasedAttemptSpawnPoint, TurnBasedWaitingLocation, SpotVolumes, ScoringBoundary, ChallengeBoundary,
// TurnBasedStartVolume, VisualIndicators, NISFlythroughDefinition, IntroPresentationEvents, TimeLimit, NumRounds,
// NumSequencesToEndTurn): what each TU3 spot's own record sets over its template. Skate 2's own online script (its voting, every
// player on his own skater) is the online round host's; Party Play is one skater passed round, so TU3's turn graphs fit it.
// Needs the user's Skate 2 data (assets::find_skate2_data) and the San Vanelona world; without them nothing is listed.
#include "skate2_online_places.hpp"
#include "skate3/assets/party_play_setup.hpp"
#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/missions/challenge_data.hpp"
#include "skate3/missions/skate2_challenge.hpp"

#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace party_play::skate2 {

inline constexpr std::string_view prefix = "skate2_";

// The setup's list of a Skate 2 net type: 0 Own the Spot -> Spot Battle (0), 5 S.K.A.T.E. -> S.K.A.T.E. (1), 7 Hall of Meat ->
// Hall of Meat (2); -1 for the rest.
inline int list_of(int net_type) { return net_type == 0 ? 0 : net_type == 5 ? 1 : net_type == 7 ? 2 : -1; }
// The TU3 game type a Skate 2 game type runs on: Own the Spot 9 -> Spot Battle 53, S.K.A.T.E. 4 -> 4, Hall of Meat 31 -> 33.
inline int skate3_type_of(int skate2_type) { return skate2_type == 9 ? 53 : skate2_type == 4 ? 4 : skate2_type == 31 ? 33 : -1; }

// A place's readable name when its Title has no text here: its BAM_Sim.loc location's words ("PlazaStairs" -> "Plaza Stairs").
inline std::string words_of(std::string_view location) {
    std::string out;
    for (std::size_t i = 0; i < location.size(); ++i) {
        const char c = location[i] == '_' ? ' ' : location[i];
        if (i && c >= 'A' && c <= 'Z' && location[i - 1] >= 'a' && location[i - 1] <= 'z') out += ' ';
        out += c;
    }
    return out;
}

// Skate 2's challenge database, read once (the setup's list, the game's records).
inline std::shared_ptr<const skate3::missions::Skate2Database> database() {
    static std::mutex mutex;
    static std::shared_ptr<const skate3::missions::Skate2Database> db;
    static bool tried = false;
    std::lock_guard lock(mutex);
    if (!db && !tried) {
        tried = true;
        if (const auto data = skate3::assets::find_skate2_data()) {
            try { db = std::make_shared<const skate3::missions::Skate2Database>(*data / "db" / "db.big"); }
            catch (const std::exception& e) { std::printf("PARTY_PLAY Skate 2 db.big unreadable: %s\n", e.what()); }
        }
    }
    return db;
}

// Every Skate 2 online game of the three types as a row of its list. `title_of`: a Skate 2 Title id's text ("" when unknown).
// The start is the place's first spawn (the online arrival's), the heading its forward axis; world_title names its area.
inline std::size_t append_locations(std::array<std::vector<skate3::assets::PartyPlaySetupScreen::Location>, 4>& lists,
                                    const std::function<std::string(const std::string&)>& title_of) {
    if (!skate3::assets::skate2_world_available()) return 0;
    const auto& catalog = skate2_places::catalog(database());
    std::size_t added = 0;
    for (const auto& p : catalog.places) {
        const int list = list_of(p.net_type);
        if (list < 0) continue;
        const auto spawn = catalog.spawn(p, 0);
        char at[96];
        std::snprintf(at, sizeof at, "%.3f,%.3f,%.3f", spawn.transform[12], spawn.transform[13], spawn.transform[14]);
        std::string text = title_of && !p.title_id.empty() ? title_of(p.title_id) : std::string();
        if (text.empty() || text == p.title_id) text = words_of(p.location);
        skate3::assets::PartyPlaySetupScreen::Location row;
        row.challenge = std::string(prefix) + p.name;
        row.title = "#" + text;
        row.world = p.world; // ==== skate 2 dlc ==== San Vanelona, or a DLC world's stream (its map)
        row.start = at;
        row.arrival_heading = std::atan2(spawn.transform[8], spawn.transform[10]); // the spawn's forward (+Z row)
        row.world_title = p.world != skate3::assets::kSkate2WorldStem ? p.area + " (Skate 2 DLC)" : p.area.empty() ? "New San Van" : "New San Van: " + p.area;
        lists[static_cast<std::size_t>(list)].push_back(std::move(row));
        ++added;
    }
    std::printf("PARTY_PLAY %zu Skate 2 games at San Vanelona's spots (%s)\n", added, catalog.note.c_str());
    return added;
}

// What a Skate 2 game reads of San Vanelona (the online round host's load_skate2_own too): the volumes and hull groups of Skate 2's
// missions.big, the locators of data/big/globallocators.big and of the world's <district>_Sim.loc (global locators first).
struct Spatial {
    skate3::assets::MissionSpatialIndex index;
    std::size_t global_locators = 0, world_locators = 0, world_volumes = 0;
    std::vector<std::string> notes;
};
inline Spatial spatial(const std::filesystem::path& skate2_data) {
    namespace sa = skate3::assets;
    Spatial out;
    // ==== skate 2 dlc ==== the DLC packs' mission folders (data/content/missions/<challenge>: their volumes and locators), global
    // locators and worlds' <stream>_Sim.loc join the base game's (a DLC game's places are in its pack)
    const auto packs = sa::skate2_dlc_packs(skate2_data);
    out.index = sa::load_mission_spatial_index(skate2_data / "content", packs);
    std::vector<std::filesystem::path> locator_archives{skate2_data / "big" / "globallocators.big"};
    locator_archives.insert(locator_archives.end(), packs.begin(), packs.end());
    for (const auto& archive : locator_archives) {
        try {
            const sa::BigArchive globals(archive);
            for (const auto& e : globals.entries()) {
                std::string l = e.path;
                for (auto& c : l) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!l.starts_with("data/content/global_locators/") || !l.ends_with(".rx2")) continue;
                try { for (auto& loc : sa::parse_arena_locations(globals.read(e))) out.global_locators += out.index.locations.try_emplace(loc.name, std::move(loc)).second; }
                catch (const std::exception& x) { out.notes.push_back("Skate 2 locator " + e.path + ": " + x.what()); }
            }
        } catch (const std::exception& x) { out.notes.push_back("Skate 2 global locators (" + archive.filename().string() + "): " + x.what()); }
    }
    std::vector<sa::WorldStreamLocation> worlds{sa::skate2_world_location(skate2_data)};
    for (const auto& w : sa::skate2_dlc_worlds()) worlds.push_back({w.pack, w.stream});
    for (std::size_t i = 0; i < worlds.size(); ++i) {
        const auto& location = worlds[i];
        try {
            sa::WorldArchive world(location);
            const auto xml = world.read_stream_file(world.district() + "_Sim.loc");
            for (auto& loc : sa::parse_location_table_xml(std::string_view(reinterpret_cast<const char*>(xml.data()), xml.size())))
                out.world_locators += out.index.locations.try_emplace(loc.name, std::move(loc)).second;
            // ==== skate 2 dlc ==== School's and The Parkade's Spot Battles keep their volumes (boundary, scoring boundary, spot) in the
            // world's own Sim stream (vault "DLC_School|f_1x_21_ots_sch_front_DLC_scoringboundary"), not in a mission folder as
            // Community Center's (user 2026-12-13: "its the school ones that dont" have scoring boundaries). DLC worlds only: small.
            if (i > 0)
                world.for_each_asset("Sim", 0, [&](const sa::StreamAsset& asset) {
                    try { for (auto& v : sa::parse_arena_trigger_volumes(asset.data)) out.world_volumes += out.index.volumes.try_emplace(v.instance_id, std::move(v)).second; }
                    catch (const std::exception&) {} // (not an arena)
                }, false);
        } catch (const std::exception& x) { out.notes.push_back("Skate 2 world locations (" + location.directory + "): " + x.what()); }
    }
    return out;
}

// One Skate 2 game as Party Play reads it before it starts (party_play::Host::prepare, on the loading worker).
struct Game {
    std::string name;                     // Skate 2's challenge (f_1a_01_ots_pj01_books ...)
    std::filesystem::path data;           // the Skate 2 data folder: big/ (scenes), content/missions.big (arena splines)
    std::shared_ptr<const skate3::missions::Skate2OnlineChallenge> built; // its own records (`data`), Skate 2 type, hulls
    std::string title_id, location, area; // the online place's (skate2_places::catalog)
    std::string world{skate3::assets::kSkate2WorldStem}; // ==== skate 2 dlc ==== the place's world (a DLC world's stream)
    Spatial spatial;
    std::string error;                    // why it cannot run (built empty)
};
inline std::shared_ptr<Game> prepare(std::string_view name) {
    auto game = std::make_shared<Game>();
    game->name = std::string(name);
    const auto data = skate3::assets::find_skate2_data();
    if (!data) { game->error = "no Skate 2 data (config.ini skate2_data)"; return game; }
    game->data = *data;
    const auto db = database();
    if (!db) { game->error = "Skate 2's db.big does not read"; return game; }
    try {
        std::string why;
        auto built = skate3::missions::build_skate2_own_challenge(db, name, &why);
        if (!built) { game->error = why; return game; }
        game->built = std::make_shared<const skate3::missions::Skate2OnlineChallenge>(std::move(*built));
        if (const auto* p = skate2_places::catalog(db).find(name)) { game->title_id = p->title_id; game->location = p->location; game->area = p->area; game->world = p->world; }
        else game->title_id = game->built->skate3.title_id;
        game->spatial = spatial(*data);
    } catch (const std::exception& e) { game->built.reset(); game->error = e.what(); }
    return game;
}

// The Skate 2 game's record over the TU3 game it runs on: the fields a TU3 spot's own record sets, Skate 2's values where its record
// (through its template chain) has them; a place field Skate 2's record lacks is blanked where the TU3 record names a Skate 3 place.
// The indicators are Skate 2's own items, as online draws them (each its own look: Fun Track's big arrow over the spot and the small
// chevrons on the ground); the TU3 game's first location item's look only for an item without its bytes. A world-space spline item
// (type 1) keeps Skate 2's own bytes too (its arena spline is read from Skate 2's missions.big).
class SpotData final : public skate3::missions::ChallengeDataProvider {
public:
    using V = skate3::missions::ChallengeValue;
    static constexpr std::string_view kNoVolume = "0000000000000000";
    SpotData(std::shared_ptr<const skate3::missions::ChallengeDataProvider> base, std::shared_ptr<const skate3::missions::ChallengeDataProvider> skate2,
             const std::string& name, const std::string& title)
        : base_(std::move(base)) {
        const auto from = [&](const char* f) { return skate2 ? skate2->field(f) : std::nullopt; };
        // a record's struct value: a table, or a typed struct (Opaque with its fields: tNISPlaybackDefinition ...)
        const auto structured = [](const std::optional<V>& v) { return v && (v->kind == V::Kind::Table || v->kind == V::Kind::Opaque); };
        const auto locator = [](const std::string& n) { return V::table().set("Locator", V::string(n)); };
        const auto blank_where_base_has = [&](const char* f, V blank) { if (base_->field(f)) fields_[f] = std::move(blank); };
        fields_["Name"] = V::string(name);
        fields_["Title"] = V::string(title);
        for (const char* f : {"ScoringBoundary", "ChallengeBoundary", "TurnBasedStartVolume"}) {
            const auto v = from(f);
            if (v && v->kind == V::Kind::String) fields_[f] = *v;
            else blank_where_base_has(f, V::string(std::string(kNoVolume)));
        }
        for (const char* f : {"SpotVolumes", "LocalSpotVolumes"}) {
            const auto v = from(f);
            if (structured(v)) { fields_[f] = *v; continue; }
            auto none = V::table();
            none.items.push_back(V::string(std::string(kNoVolume)));
            none.set("Count", V::number(1));
            blank_where_base_has(f, std::move(none));
        }
        for (const char* f : {"StartLocation", "MapStartLocation", "Location", "TurnBasedAttemptSpawnPoint", "TurnBasedWaitingLocation"}) {
            const auto v = from(f);
            const V* l = v ? (v->kind == V::Kind::String ? &*v : v->get("Locator")) : nullptr;
            if (l && l->kind == V::Kind::String && !l->s.empty()) fields_[f] = locator(l->s);
            else blank_where_base_has(f, locator(""));
        }
        // the scenes: Skate 2's fly-through (played from Skate 2's scene.big, party_play::Host::scene_dir); TU3's IntroNIS (the teams'
        // dom_intro) is not Skate 2's
        if (const auto v = from("NISFlythroughDefinition"); structured(v)) fields_["NISFlythroughDefinition"] = *v;
        else blank_where_base_has("NISFlythroughDefinition", V::table().set("SceneName", V::string("")));
        if (const auto v = from("IntroNIS"); structured(v)) fields_["IntroNIS"] = *v;
        else blank_where_base_has("IntroNIS", V::table().set("SceneName", V::string("")));
        if (const auto v = from("IntroPresentationEvents"); structured(v)) fields_["IntroPresentationEvents"] = *v;
        else blank_where_base_has("IntroPresentationEvents", V::table().set("Count", V::number(0)));
        // the rules: Skate 2's turn time, rounds and sequences a turn (Own the Spot: 20 s, 3 rounds, 2 sequences)
        for (const char* f : {"TimeLimit", "NumRounds", "NumSequencesToEndTurn"})
            if (const auto v = from(f); v && v->kind == V::Kind::Number) fields_[f] = *v;
        // the scoring: a Skate 2 Session Spot stays one (user 2026-12-05: "maps like fun track in party play are not set as session spots
        // they are in online tho"). Skate 2's records say it in ContestCumulativeScoring (17 of the 33 Own the Spots: Fun Track,
        // Alphabet ...), what the online graft hands its game as CumulativeScoring (skate2_challenge.cpp grafts); TU3's Spot Battle
        // graph reads CumulativeScoring (UseCumulativePoints). Before: false for every Skate 2 spot (a plain spot, as Library Exit).
        bool session = false;
        for (const char* f : {"ContestCumulativeScoring", "CumulativeScoring"}) if (const auto v = from(f)) session = session || v->truthy();
        fields_["CumulativeScoring"] = V::boolean(session);
        if (const auto v = from("VisualIndicators"); structured(v)) {
            const auto type_of = [](const V& i) {
                return i.raw.size() >= 0x48 ? (std::uint32_t{i.raw[0]} << 24 | std::uint32_t{i.raw[1]} << 16 | std::uint32_t{i.raw[2]} << 8 | i.raw[3]) : ~0u;
            };
            std::vector<std::uint8_t> look; // the TU3 game's first location item: its marker's look
            if (const auto b = base_->field("VisualIndicators"))
                for (const auto& i : b->items) if (type_of(i) != ~0u && type_of(i) != 1) { look = i.raw; break; }
            auto out = V::table();
            for (const auto& i : v->items) {
                if (type_of(i) == 1) { out.items.push_back(i); continue; } // a spline item: Skate 2's own
                const V* l = i.get("Locator");
                if (!l || l->kind != V::Kind::String || l->s.empty()) continue;
                // Skate 2's own typed item (a struct value keeps its bytes through the script; a plain table does not), its own look:
                // +0x28 its ribbon_indicator (party_play_host.hpp indicator). Before 2026-12-08 every item took the TU3 game's first
                // marker (Rosalita Park's big arrow, b094183c726deb4e), so Fun Track's eight markers were all big arrows where online
                // draws its small chevrons (d6c61bc5bc0f285a; user: "its the small arrow, somehow in party play its not using it").
                // The TU3 look only fills an item without its 80 bytes; the locator stays its field.
                auto marker = i;
                if (marker.raw.size() < 0x48 && !look.empty()) marker.raw = look;
                if (marker.raw.size() >= 0x48) out.items.push_back(std::move(marker));
            }
            out.set("Count", V::number(static_cast<double>(out.items.size())));
            fields_["VisualIndicators"] = std::move(out);
        } else blank_where_base_has("VisualIndicators", V::table().set("Count", V::number(0)));
    }
    std::optional<V> field(std::string_view name) const override {
        if (const auto it = fields_.find(name); it != fields_.end()) return it->second;
        return base_->field(name);
    }
    // Skate 2's rules set over the TU3 game's, as a log line's words ("Skate 2's TimeLimit 20, NumRounds 3 ...").
    std::string rules_text() const {
        std::string out;
        for (const char* f : {"TimeLimit", "NumRounds", "NumSequencesToEndTurn"})
            if (const auto it = fields_.find(std::string_view(f)); it != fields_.end() && it->second.kind == V::Kind::Number) {
                char n[48];
                std::snprintf(n, sizeof n, "%s%s %g", out.empty() ? "Skate 2's " : ", ", f, it->second.n);
                out += n;
            }
        return out.empty() ? "the TU3 game's rules" : out;
    }
private:
    std::shared_ptr<const skate3::missions::ChallengeDataProvider> base_;
    std::map<std::string, V, std::less<>> fields_;
};

} // namespace party_play::skate2
