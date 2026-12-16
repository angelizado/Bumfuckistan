// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== The challenge a Skate 2 port console runs for a Skate 3 online game of type S.K.A.T.E. (4), Spot Battle (53)
// or Hall of Meat (31), built at run time from the user's two installs (Skate 2's data\db\db.big, Skate 3's db.big): SKATE 2's
// state graph of a template challenge out of ChallengeCore.vlt, with the Skate 3 game's data grafted into the template's records
// and the Rust port's script fixes, exactly as the Skate 2 Rust port builds it (skate2-core src/skate3/skate3.rs
// graft_online_challenges / ONLINE_GRAFTS, challenge/attrib_db.rs graft + Attribute lookup, challenge/runtime.rs
// StateGraph::gather, challenge/script_fixes.rs). Every console of an online game runs the whole script in lockstep, so the port
// must run the same graph on the same data as the Rust port.
//
// Graft (attrib_db.rs graft): a new record beside the template, under the template's PARENT and with its LAYOUT, holding the
// template's OWN values minus the dropped fields, plus the Skate 3 values. A dropped field Skate 3 has no value for reads the
// template's parent chain; a field not dropped keeps the template's own value. Skate 3 values come from the game's own records
// (local data: never from the shared records of challenge_local_data_framework.vlt; global data: through its parents).
//
// `self` (Skate 2's MultiDataProviderMetaTable): providers challenges, then global data, then local data; a name is answered by
// the first provider whose CLASS DEFINES the field (whether or not it has a value), through that record's parents, then the
// class layout of the record when it has one; nothing -> nil.
#pragma once
#include "skate3/missions/challenge_data.hpp"
#include "skate3/missions/challenge_runtime.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace skate3::missions {

// Skate 2's db.big (a BIG4 archive) with its three vaults (skater.vlt: every class and 4,596 collections; ChallengeCore.vlt;
// progressioncore.vlt), read as Skate 2's Attrib::Database reads them. Throws std::runtime_error when unreadable.
class Skate2Database {
public:
    explicit Skate2Database(const std::filesystem::path& db_big);
    ~Skate2Database();
    Skate2Database(const Skate2Database&) = delete;
    Skate2Database& operator=(const Skate2Database&) = delete;
    struct Impl;
    const Impl& impl() const { return *impl_; }
    int dlc_vaults() const { return dlc_vaults_; } // ==== skate 2 dlc ==== the DLC packs' vaults read (beside the base game's)
private:
    std::unique_ptr<Impl> impl_;
    int dlc_vaults_ = 0;
};

// The original offline Party Play Spot Battle roster, with all locations unlocked.
std::vector<std::string> skate2_party_spot_battles(const Skate2Database&);

// The Skate 3 game types the Rust port grafts onto a Skate 2 template (this file: the three that run a Skate 2 graph).
struct Skate2OnlineTemplate {
    int game_type;          // Skate 3 eChallengeTypes: 4, 53, 31
    int net_type;           // the wire challenge_type: 5, 0, 7
    const char* template_name;
};
const Skate2OnlineTemplate* skate2_online_template(int skate3_game_type); // nullptr: not one of the three

// One field of a built record, for listings.
struct Skate2FieldReport {
    std::string provider;   // challenges / global / local
    std::uint64_t key{};
    std::string name;       // a known field name or Hash_<KEY>
    std::string type;       // the Skate 2 class definition's type name ("[]" for arrays)
    std::string source;     // "S3 local <field>", "S3 global <field>", "template", "parent <record>", "layout"
    ChallengeValue value;
};

struct Skate2OnlineChallenge {
    ChallengeDatabase::Challenge skate3;  // the Skate 3 game (name, key = hash64(name) = the wire key, type, Location ...)
    int net_type = -1;
    std::string template_name;
    std::uint64_t global_key{}, local_key{}; // the records `self` reads (local: the S3 local key, or the template's for S.K.A.T.E.)
    std::vector<std::string> hulls;       // RequiredChallengeHull names (Skate 3's global data), for the host's hull loading
    // The template's state graph as Skate 2 gathers it (States through the parent chain, a repeated state's handlers replaced),
    // each handler's chunk as shipped except the Rust port's bytecode correction (prepare_follower). Lua wrappers: see port_graph.
    ChallengeGraphCode graph;
    std::shared_ptr<const ChallengeDataProvider> data; // `self`
    std::vector<Skate2FieldReport> fields;              // every field with a value of the three records (diagnostics)
    std::vector<std::string> warnings;                  // a Skate 3 value of another type than Skate 2's definition ...
    std::vector<std::string> records;  // Death Race: the heat / leg / gate records joined from Skate 3 (class:key on template)
    // The Rust port's wrapper source this game runs (script_fixes.rs SKATE3_SOURCE / FIXES_SOURCE) and the handler keys
    // that run through it (h_skate3_<KEY> / h_fix_<KEY> in place of h_<KEY>); empty when none.
    struct Wrapper { std::string source, chunk_name, prefix; std::vector<std::uint64_t> handlers; };
    std::vector<Wrapper> wrappers;
};

// Builds the challenge the Rust port runs for the Skate 3 game `skate3_challenge_name`. `skate3_db_big` is the db.big the
// ChallengeDatabase was opened from (its challenge_local_data_framework.vlt names the shared local records). `has_english_title`
// decides the Title graft (Skate 3's Title id when it has non-empty English text, else the global TemplateTitle id); without it
// the game's own Title is taken. nullopt and `error` when the game is not one of the three types or a record is missing
// (the Rust port then leaves the game out of the menus).
std::optional<Skate2OnlineChallenge> build_skate2_online_challenge(std::shared_ptr<const Skate2Database> skate2, const ChallengeDatabase& skate3,
                                                                   const std::filesystem::path& skate3_db_big, std::string_view skate3_challenge_name,
                                                                   std::string* error = nullptr,
                                                                   const std::function<bool(std::string_view title_id)>& has_english_title = {});

// A Skate 3 game the Rust port offers online over a Skate 2 script (skate3.rs online_spots and the local-data retain), for the
// grafted types: S.K.A.T.E. 4, Spot Battle 53, Hall of Meat 31 (the hom_challenge games: hom_*_sp, hom_indu_03 ...; Skate 3's
// type 33 hall_of_meat games are not offered) and Death Race 19 (listed; not built here).
struct Skate2OnlineGame {
    std::string name;          // the Skate 3 challenge (challenges.Name)
    std::uint64_t key{};       // the wire key: Attrib::StringHash64(name), the challenges collection key
    int game_type = -1;        // Skate 3 eChallengeTypes 4 / 53 / 31 / 19
    int net_type = -1;         // wire challenge_type 5 / 0 / 7 / 6
    std::string location;      // global data Location (a global locator of the district)
    std::string district;      // the district stream whose global_locators hold it: DIST_University / DIST_DownTown / DIST_Industrial
    std::string title_id;      // global data Title
    bool buildable = false;    // build_skate2_online_challenge supports the type (4, 53, 31)
};
// Filters, in the Rust port's order: a LEAF challenges collection; its GlobalData resolves; global Online is true; ChallengeType
// in ONLINE_GAME_TYPES (only the four above here); global Location is a locator of one of the three districts' own
// global_locators (<data>/content/global_locators/<group>/<stream>/*.rx2; parks, skate school, DLC excluded); Title not "###...";
// data/db/challenge_local_data/<Name>.vlt is in db.big. One per key, sorted by name (the Rust port sorts by English title).
std::vector<Skate2OnlineGame> skate2_online_games(const ChallengeDatabase& skate3, const std::filesystem::path& skate3_db_big,
                                                  const std::filesystem::path& skate3_data_dir, std::vector<std::string>* warnings = nullptr);

// ==== skate 2 world ==== One of Skate 2's OWN online challenges at a San Vanelona spot (no Skate 3 game behind it):
// skate2_own_online_games lists them as the Rust port's online menus do (research/SKATE2_WORLD.md).
struct Skate2OwnGame {
    std::string name;          // challenges.Name
    std::uint64_t key{};       // the wire key: the challenges collection key (Attrib::StringHash64(name))
    int game_type = -1;        // Skate 2 eChallengeTypes (9 OTS, 4 S.K.A.T.E., 31 Hall of Meat, 19 Death Race, 22 free skate ...)
    int net_type = -1;         // wire challenge_type 0..8
    std::string location;      // global data Location: a name in BAM_Sim.loc (or a global locator)
    std::string title_id;      // global data Title
    std::vector<std::string> hulls; // RequiredChallengeHull names (missions.big data/content/missions/<hull>)
    std::string image;         // global data FELargeImage, under fe\source\images\locations\ ("" without one; activities.rs location_image)
};
std::vector<Skate2OwnGame> skate2_own_online_games(const Skate2Database&, std::vector<std::string>* warnings = nullptr);
// The challenge the Rust port runs for one of them: its own records and States (no graft), the check_players script fixes
// (runtime.rs fixed_handler; the Skate 3 spot wrappers do not apply). `skate3` holds its name, key, Skate 2 type and graph name;
// `hulls` the missions.big hulls it names (else its own name). nullopt and `error` when a record is missing.
std::optional<Skate2OnlineChallenge> build_skate2_own_challenge(std::shared_ptr<const Skate2Database> skate2, std::string_view name, std::string* error = nullptr);

// ==== skate 2 world ==== Skate 2's free-roam teleports (research/SKATE2_WORLD.md "Teleports"): the pause Map's Locations groups
// (fe_location_group class 0xD897E7DB651E58DC: Landmarks 0x0229D7022A15E01E, Plazas 0x10B16DC9C4FE004F, Skate Parks 0x17577AB7DEC354E2,
// Spawn Points 0xB632AFAE7D120E40; Rust ui/map_menu.rs MapCategory, selected_map_catalog.rs), each its `Location` RefSpecs into
// fe_locations (class 0xDDCD6BC23255E508), whose layout text words are 0 unlock, 1 start locator, 2 title id, 3 image.
struct Skate2TeleportGroup {
    std::string title_id; // ID_STUFFMENU_CATEGORY_LANDMARKS ...
    struct Place { std::string name, locator, title_id, image; }; // image: layout word 3, under fe\source\images\locations\ (freeskate_option.rs)
    std::vector<Place> places;
};
std::vector<Skate2TeleportGroup> skate2_teleport_groups(const Skate2Database&);
// ==== location photos ==== every fe_locations record's image (layout word 3) by its locator (word 1, lower case), then every
// challenge's FELargeImage by its global data Location, the DLC packs' vaults included: the photo of a DLC place whose online
// challenge names none ("default"; its offline twin at the same spot does)
std::unordered_map<std::string, std::string> skate2_location_images(const Skate2Database&);

// ADAPTER for the unchanged ChallengeRuntime (see the notes file for the runtime change that makes it unnecessary):
//  - the wrappers: one extra state "online_script_fixes" (never entered) at the end whose one handler (message
//    "online_script_fixes", never posted) is a chunk compiled here from the wrapper source verbatim, run with the shipped
//    handlers it calls bound to their originals, that then rebinds each wrapped h_<KEY> to h_skate3_<KEY> / h_fix_<KEY>;
//  - with `skate2_handler_order`: Skate 2 delivers a message to the CURRENT state's handlers, then the global state's
//    (runtime.rs handle_message); ChallengeRuntime::deliver runs global's first. The global state's handlers are therefore moved
//    to the end of every other state's list (the global state keeps none), which gives Skate 2's order in the unchanged runtime.
// Throws when the wrapper source does not compile.
ChallengeGraphCode skate2_port_graph(const Skate2OnlineChallenge&, bool skate2_handler_order = true);

// After the runtime loaded skate2_port_graph(c): whether every wrapped h_<KEY> is now its wrapper (empty = all are; else the
// keys that are not).
// ==== online 0.3.6 ==== Skate 3's own 1-Up graph with the host's Round Lock (the Skate 2 Rust port's h_fix_C00A2C1293F4FB42 over
// its setup_round stateenter, reading the native Online.RoundLock()); nullopt when the graph has no such handler.
// ==== online 1-Up turn ==== (2026-12-07) and that port's end_run correction since 0.3.5 (h_fix_82798540E62D81B7 over the graph's
// end_run timerexpired: a failed run's "out for this round" message and its three seconds are left out), which every game of an
// online 1-Up runs, the lock or not (Online.RoundLock() 0 leaves setup_round as it is). `end_run` / `round_lock`: whether the
// graph has each handler; nullopt when it has neither.
// ==== online 0.3.7 1-Up join ==== and, where the graph has its setup_run / nis_overview / setup_round stateenters (`join`),
// that port's 1-Up join in play (ONE_UP_JOIN_SOURCE and its runtime.rs one_up_join): setup_run holds for a player waiting to
// join and hands the 1-Up's state to the native Online.OneUpCarry (Online.OneUpHold says when), and a 1-Up loaded with a
// carried state (Online.HasCarry / TakeCarry) skips its intro and ends its first setup_round with that state in place. The
// game that runs the graph provides those four natives and Online.RoundLock.
std::optional<ChallengeGraphCode> one_up_online_graph(const ChallengeGraphCode& graph, bool* end_run = nullptr, bool* round_lock = nullptr, bool* join = nullptr);
// ==== online 0.3.6 ==== Skate 3's own Spot Battle graph with Infinite Rounds' end and the join in play (the Skate 2 Rust port's
// END_SOURCE / JOIN_SOURCE over its countdown / setup / reset stateenter, the natives Online.SpotBattleHold / SpotBattleCarry /
// HasCarry / TakeCarry, pc_end_spot_battle_now); nullopt when one of those handlers is missing. Party Play uses the end alone.
std::optional<ChallengeGraphCode> spot_battle_online_graph(const ChallengeGraphCode& graph, bool cut_at_timer = false);
// ==== QOL: the last run's two seconds ==== (user, 2026-12-07: "theres a thing at the end of a online challenge in the comp community
// its gets called challenge and it makes it so the user doesnt the extra 2 seconds you normally get, can you remove that so every round
// gets 2s extra"; research/PARTY_PLAY.md section 29) TU3's Spot Battle graph gives a run 2.0 s after its timer runs out (a line
// landed then still scores) unless it is the challenge's last run, which ends at once. With this on (the default) the last run has
// them too: spot_battle_online_graph wraps the timerexpired / sequencecomplete handlers of challenge_running as well, and
// spot_battle_last_run_graph is that wrapper alone (Party Play's battles); nullopt when the graph has no timerexpired handler or
// it is off. Off: config.ini [dev] last_run_window = off (not in the shipped config: a QOL change, the switch for developers).
// ==== challenge packs end at the timer ==== (user, 2026-12-14: "the custom smokey challenges make em so they, cut off when the timer
// finishes like skate 2 challenges no extra 2 seconds") cut_at_timer: no run gets the window, every run ends when its timer does
// (TU3's own last-run end), whatever the switch; both graphs then carry that wrapper in place of the last run's window.
void set_last_run_window(bool on);
bool last_run_window();
std::optional<ChallengeGraphCode> spot_battle_last_run_graph(const ChallengeGraphCode& graph, bool cut_at_timer = false);
std::vector<std::uint64_t> skate2_unbound_wrappers(const ChallengeRuntime&, const Skate2OnlineChallenge&);

// A host Lua 5.1 chunk (lua_dump of this build) as TU3 / Skate 2 store chunks (little endian, 4-byte int / size_t, float
// numbers), the form ChallengeHandlerCode::bytecode holds. Throws on bad input.
std::vector<std::uint8_t> tu3_lua_chunk_from_host(std::span<const std::uint8_t> chunk);

} // namespace skate3::missions
