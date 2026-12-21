// SPDX-License-Identifier: GPL-3.0-only
// ==== Party Play ==== the deck viewer's side of TU3's Party Play rounds (research/PARTY_PLAY.md).
//
// TU3 runs a Party Play event as an ordinary challenge in game mode GM_PartyPlay: the challenge's own Lua stategraph (skate, 1up,
// spot_battle, hall_of_meat) drives the turns through natives (missions/challenge_natives). This host is the game those natives
// talk to: the players (PlayersBackEnd: "Player N" and the pro each picked), the skater on show (PartyPlayUI follows
// ChallengeManager.SetPlayer), teleports to the challenge's locators (cChallengeTeleportManager), the trigger volumes
// (cTriggerVolumeManager) and the gameplay messages the graphs wait for (aircompleted, sequencecomplete, wipeout ...), built from
// the port's ScoreModule events.
//
// HOST (labelled, not TU3): TU3 keeps one skater per player in the world; the port shows one skater and swaps it to the active
// player's pro in place (DebugViewer::replace_character, as Free Play's picker), remembering where each waiting player stands.
// Trigger volumes are tested at the deck position (TU3 uses the skater's collision). Fades, presentations (fly-throughs) and
// highlight reels are not drawn: they complete after their authored time / at once.
#pragma once
#if defined(SKATE3_HAS_MISSIONS)
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/assets/fe_format.hpp"
#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/party_play_setup.hpp"
#include "skate3/assets/pause_submenus.hpp"
#include "skate3/assets/trick_guide.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "indicator_spline.hpp"
#include "party_play_tweaks.hpp" // ==== Better Party Play ====
#include "skate1_party_play.hpp" // ==== Skate 1 Spot Battles ====
#include "skate2_party_play.hpp" // ==== Skate 2 Party Play ==== Skate 2's own online games at San Vanelona's spots
#include <cstring>
#include "skate3/io/long_path.hpp"
#include "skate3/missions/challenge_data.hpp"
#include "skate3/missions/challenge_natives.hpp"
#include "skate3/missions/skate2_challenge.hpp" // spot_battle_online_graph (Infinite Rounds)
#include "skate3/scoring.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <span>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace party_play {
namespace sm = skate3::missions;
namespace sa = skate3::assets;
using V = sm::ChallengeValue;
using Matrix = std::array<float, 16>; // rows: x axis, y axis, z axis, translation (location_teleport's layout)

// The setup screen's location lists, read from the game data at run time (db.big + DLC challenges, global_locators).
// RECOVERED: ChallengeAIManager's lists (0x82518E50): event 0 Spot Battle = challenge type 53, 1 S.K.A.T.E. = 4, 2 Hall of Meat =
// 33, 3 1-Up = 32 (0x82565B28); 0x82565CF8 skips ots_ind_01_ol (key BCD6C7518FC76F57), C9AC65847AD93360 and 1up_bbpk_01
// (EB6B03C256ACDD4B, the Black Box 1-Up, added only once the Black Box is unlocked). INFERRED: placed challenges (a World whose
// `world` row has a WorldStream; the templates have none) in collection order; the start is the challenge's Location locator in
// content/global_locators/**/<stream>/*.rx2 (0x00EB0009 records, the DLC packs' too), as world_district.cpp resolves a district
// start. A location whose locator is not found is left out (its world ships in no archive; DLC link 2026-12-02).
// ==== Better Party Play ==== each 1-Up's number of rounds (its StartLocationRotation: the spots it rotates through), filled by
// locations() for the setup's Select round page. Main thread.
inline std::map<std::string, int>& one_up_round_counts() { static std::map<std::string, int> counts; return counts; }

// ==== Rock Blocks (Manual) ==== (user 2026-12-15: "add another version of rock blocks that's the opposite of what rock blocks is
// ATM") CE's Rock Blocks is a revert map for every player (its record's SetManualAndWalkAsConnector false; CE does not run TU3's
// ManualWalkConnectInSpotVolumes boxes). "<game>~manual" is that game with manuals keeping the combo going for every player: its
// own row next to it, its own title and PB key (the name), the retail game's record, volumes and spot. The game's own row is
// titled as the revert one (user: "call 1 Rock Blocks (Manual) and 1 Rock Blocks(Revert)").
// Rock Blocks only (user 2026-12-15: "only do rock blocks the planter madness and grinds of destiny dont need adding"; the scan of
// the other revert maps that spawn player 1 in a manual box is research/PARTY_PLAY.md section 34).
inline constexpr std::string_view kManualSuffix = "~manual";
struct ManualVariant { std::string_view game, manual_title, revert_title; };
inline constexpr std::array<ManualVariant, 1> kManualVariants{{
    {"ots_indu_02_ol", "#Rock Blocks (Manual)", "#Rock Blocks (Revert)"}}};
inline std::string_view base_challenge(std::string_view name) { return name.ends_with(kManualSuffix) ? name.substr(0, name.size() - kManualSuffix.size()) : name; }

inline std::array<std::vector<sa::PartyPlaySetupScreen::Location>, 4> locations(const std::filesystem::path& big_dir) {
    std::array<std::vector<sa::PartyPlaySetupScreen::Location>, 4> out;
    try {
        const auto lower = [](std::string s) { for (auto& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); return s; };
        std::vector<std::filesystem::path> packs;
        try { packs = sa::find_dlc_bigs(); } catch (const std::exception&) {}
        const sm::ChallengeDatabase db(big_dir / "db.big", packs);
        // every global locator by "<stream dir>/<name>" (lower case)
        std::map<std::string, std::array<float, 3>> located;
        const auto add = [&](const std::string& stream_dir, std::span<const std::uint8_t> bytes) {
            try {
                for (const auto& l : sa::parse_arena_locations(bytes))
                    located.emplace(lower(stream_dir) + "/" + lower(l.name), std::array<float, 3>{l.rows[3][0], l.rows[3][1], l.rows[3][2]});
            } catch (const std::exception&) {}
        };
        std::error_code ec;
        const auto root = big_dir.parent_path() / "content" / "global_locators";
        for (auto it = skate3::io::recursive_directory_iterator(root, ec); !ec && it != skate3::io::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file() || lower(it->path().extension().string()) != ".rx2") continue;
            skate3::io::ifstream in(it->path(), std::ios::binary);
            const std::vector<std::uint8_t> bytes = skate3::io::read_rest(in);
            add(it->path().parent_path().filename().string(), bytes);
        }
        for (const auto& pack_path : packs) {
            try {
                const sa::BigArchive pack(pack_path);
                for (const auto& e : pack.entries()) {
                    std::string path = lower(e.path);
                    std::replace(path.begin(), path.end(), '\\', '/');
                    const auto slash = path.rfind('/');
                    if (path.find("global_locators/") == std::string::npos || !path.ends_with(".rx2") || slash == std::string::npos) continue;
                    const auto dir = path.rfind('/', slash - 1);
                    add(path.substr(dir + 1, slash - dir - 1), pack.read(e));
                }
            } catch (const std::exception&) {}
        }
        const auto& attrib = db.attrib();
        const std::uint64_t world_class = sa::attrib_hash64("world"), stream_field = sa::attrib_hash64("WorldStream");
        constexpr std::array<int, 4> types{53, 4, 33, 32};
        std::size_t missing = 0;
        // The order (research/PARTY_PLAY.md section 7): the base game's challenges by ascending key, as the retail capture shows
        // (Wrong Hole 026C54A9930EC93B, Park This, Splitter, Kube Bowl, Sherwin Pool, Drainage Ditch, The Carvatron, Grinds of
        // Destiny, Drydocks Duel, The Wall, Twin Pools, The Ninth Dimension, Rock Blocks) with no DLC spot between them; then each
        // DLC pack's, by key. RECOVERED: 0x82565CF8 appends one challenge collection to its event's list and 0x82565E10 erases one
        // (a pack's add / remove). INFERRED: the base walk is in key order and the packs append in load order.
        auto challenges = db.challenges();
        const bool trace = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_PARTY_TRACE") == 0 && e; std::free(e); return on; }();
        std::stable_sort(challenges.begin(), challenges.end(), [](const auto& a, const auto& b) { return a.source != b.source ? a.source < b.source : a.key < b.key; });
        for (const auto& c : challenges) {
            // (1up_bbpk_01, the Black Box 1-Up EB6B03C256ACDD4B, is listed: CE has every story reward, the Black Box unlocked with them
            // (user 2026-12-05: "in PP there is still no black box 1 up"); TU3 adds it once the Black Box is unlocked). 1up_dwmc_01
            // (Hawaii Five-Up, C9AC65847AD93360), which TU3's list leaves out, is listed too: CE has no career to play it in (user 2026-12-17)
            if (c.key == 0xBCD6C7518FC76F57ull) continue;
            const auto event = std::find(types.begin(), types.end(), c.type);
            if (event == types.end()) continue;
            std::string stream;
            if (const auto* w = attrib.find_collection(world_class, c.world_key))
                if (const auto f = attrib.resolve_field(*w, stream_field); f && f->value && f->value->is_text()) stream = f->value->text();
            if (stream.empty()) continue; // a template
            std::string start;
            if (const auto it = located.find(lower(stream) + "/" + lower(c.start_locator)); it != located.end()) {
                char text[96];
                std::snprintf(text, sizeof text, "%.3f,%.3f,%.3f", it->second[0], it->second[1], it->second[2]);
                start = text;
            } else {
                // ==== DLC link ==== no start = a world no archive ships (the 4 Danny Way's Greatest Hits battles of
                // dist_dannywaydlc: hom_dwgh_01_ol, ots_dwgh_01_ol, skate_dwgh_01, 1up_dwgh_01); the row could never travel
                ++missing;
                if (trace) std::printf("PARTY_PLAY location %s left out: no %s locator %s\n", c.name.c_str(), stream.c_str(), c.start_locator.c_str());
                continue;
            }
            out[static_cast<std::size_t>(event - types.begin())].push_back({c.name, c.title_id, stream, start});
            // a Session Spot (the Party Play map's heading, as retail's Versus list splits the Spot Battles): CumulativeScoring
            if (c.type == 53) try { if (const auto self = db.data(c)) if (const auto f = self->field("CumulativeScoring")) out[0].back().session_spot = f->truthy(); } catch (const std::exception&) {}
            for (const auto& v : kManualVariants) // ==== Rock Blocks (Manual) ==== its row beside the game's (now "... (Revert)")
                if (c.type == 53 && c.name == v.game) {
                    out[0].back().title = v.revert_title;
                    auto row = out[0].back(); row.challenge += kManualSuffix; row.title = v.manual_title; out[0].push_back(std::move(row));
                }
            if (c.type == 32) try { one_up_round_counts()[c.name] = tweaks::round_count(*db.data(c)); } catch (const std::exception&) {} // Better Party Play
            if (trace) std::printf("PARTY_PLAY location key %016llX source %d %s %s at %s\n", static_cast<unsigned long long>(c.key), c.source, c.name.c_str(), stream.c_str(), start.c_str());
        }
        std::printf("PARTY_PLAY locations from the game data: %zu Spot Battle, %zu S.K.A.T.E., %zu Hall of Meat, %zu 1-Up (%zu left out without a start, %zu global locators)\n",
                    out[0].size(), out[1].size(), out[2].size(), out[3].size(), missing, located.size());
    } catch (const std::exception& e) {
        std::printf("PARTY_PLAY no locations from the game data: %s\n", e.what());
    }
    skate1::append_locations(out[0]);
    return out;
}

// ==== Skate 2 timer cut ==== (HOST, user 2026-12-13: "some skate 2 map challenges get the extra 2 seconds, just make skate 2 challenges
// cut the points off at the end of the timer") the run timer the HUD shows (HUD2.StartTimer) has run out (or was taken away). TU3's
// Spot Battle graph gives a run 2 s past it (EndRunTimerID) in which a line still scores, Skate 2's own scripts their end_turn wait; in
// a Skate 2 game nothing the skater does scores from here (gameplay below, online_challenge.hpp local_frame). The wait itself is kept,
// so the round's pace (and every other game of an online round) is unchanged. Only that run: party_play_tweaks.hpp RunTimerCut.
using tweaks::RunTimerCut;

// One 60 Hz game tick, as main.cpp's scoring block sees it.
struct Tick {
    std::array<float, 3> position{};                        // the skater on show (deck)
    bool valid = false;
    const std::vector<skate3::scoring::ScoreEvent>* events = nullptr; // this tick's ScoreModule events
    bool in_air = false, wiping_out = false, wipeout_over = false, went_off_board = false;
    // A physics respawn (an out-of-bounds floor, Physics type 6 / Collision +214 -> State69, or over 300 frames in the air) under
    // way: Teleporting 702 without a wipeout. HOST: a round takes it as a bail (user: "hitting something that respawns you should
    // count as a bail and should end your round"); TU3's cMsgWipeout carries IsAPhysicsTeleport, posted false here.
    bool physics_respawn = false;
    bool sequence_completed = false;
    std::optional<float> sequence_points;
    int air_spin_180 = 0;                                   // the finished air's half turns (ScoreState::finished)
    // Hall of Meat: this bail's bone damage (stats_feed.hpp BailDamage = WipeoutScorer UpdateBones 82DAE9A8 / DamageBone 82DAE6F0).
    // Trick.GetHOMScore reads BailScoringOutData word 299 (PhysOut+60 +13532, ChallengeHOMManager::WipeoutOverMsg 825694D8) =
    // GetBoneScore 82DAD448 + the bonus sum 82DADA30 (moving / drop time graphs, rotation, body tweaks, entity hits; OutputBailData
    // 82DADC48). PROVISIONAL: only the bone score is ported, the bonus terms are 0.
    std::optional<std::uint32_t> hom_bone_score;
    int bones_broken = 0;                                   // bones at BreakPart or worse in this bail (a rise = a bone broke)
    // ==== online ==== what an online challenge's facts read beyond the above (online_facts_frame.hpp; the Skate 2 Rust
    // port's MissionFrame in its Skate 3 physics mode). `physics` false: not filled (the facts keep their old sources).
    bool physics = false;
    const skate3::scoring::ScoreState* score = nullptr;     // the ScoreModule's state of the tick `events` belong to
    std::uint32_t physical_state = 100;                     // PhysOut_State +0x10
    bool regular_stance = true, riding_fakie = false, riding_switch = false; // animation stance [3] / [0] / [2]
    std::uint32_t anim_trick_bits = 0;                      // AnimOutTrickData bits (raw score_flags)
    int wheels_in_contact = 4;                              // Collision +0
    std::array<float, 3> deck_velocity{}, ground_normal{0.f, 1.f, 0.f};
    bool points_valid = false;                              // the skeleton points below are this tick's
    std::array<float, 3> root{}, neck{}, left_toe{}, right_toe{}, centre_of_mass{};
    // WipeoutState (wipeout.hpp fill_output): Skeleton +604 / +576, State 68 / 69, valid while the skater is in WipeoutGround.
    bool wipeout_state = false, wipeout_teleport_pending = false, wipeout_countdown = false, wipeout_request_teleport = false;
    float wipeout_time_until_teleport = 0.f;
    bool grabbing_object = false;                           // OffBoard +304
    std::uint64_t grind_pathed_guid = ~0ull, grind_local_guid = ~0ull; // Grinds spline guids (+224 / +232), ~0 when not grinding
};

class Host final : public sm::ChallengeGame {
public:
    // ---- the viewer's side (main.cpp)
    std::function<bool(const Matrix&, bool on_board)> teleport;          // location_teleport: the skater on show
    // ==== barrier break ==== config.ini skate_barrier_break: Skate 2's S.K.A.T.E. rule (no failure for getting off the board)
    bool barrier_break = false;
    std::function<void(int player, const std::string& recipe)> show_player; // swap the skater on show to that player's pro
    std::function<const skate3::scoring::ScorableInfo*(int)> scorable;  // the TU3 scorable table (score feed catalog)
    std::function<std::string(int)> trick_label;                         // a scorable's display name
    std::function<std::string(int)> trick_hal_name;                      // its scoring_trick's HAL name (TrickName_HAL), for ABDHUDData
    std::function<std::string(int)> trick_gesture_name;                  // gFETrickGuideGestures[TrickButtonInputs[0]] of its scoring_trick
    std::function<std::string(std::string_view)> localize;               // ID_ -> UTF-8
    std::vector<std::string> log;                                        // PARTY_PLAY lines for stdout
    bool trace_events = std::getenv("SKATE3_PARTY_TRACE") != nullptr;     // every ScoreModule event in the log

    struct Player { std::string name, recipe; Matrix at{}; bool placed = false; int pos = 0; std::string locator; std::set<std::string> inside; std::uint64_t teleport_entry = ~0ull; std::string teleport_locator; };
    // HOST (Community Edition custom maps, research/CUSTOM_MAPS.md "S.K.A.T.E."): a custom map's Party Play game. A retail game
    // of the same kind (`type`: 4 S.K.A.T.E.; its script and records, read from db.big) runs under the id `id`; every trigger
    // volume its records name is the box `area` (axis rows and centre, with `half` along them), every location they name is
    // `start` (the waiting location: `wait`), each with a spot per player. No retail scene or arena outline is shown.
    // ==== custom maps ==== (2026-11-27, every Party Play / online type: S.K.A.T.E. 4, Spot Battle 53, Hall of Meat 33, 1-Up 32) the
    // challenge boundary (ChallengeBoundary: out of bounds) is the box's boundary part when it has one (a Spot Battle's), else the
    // box; `fields` are values of the box's own over the retail record's fields (every type's TimeLimit, a Session Spot's
    // CumulativeScoring: custom_party_play.hpp custom_games).
    struct Custom {
        std::string id; int type = 4; sa::ParkRows area{}; std::array<float, 3> half{}; sa::ParkRows start{}, wait{};
        std::vector<sa::ParkRows> waits; // the waiting players' own spots by seat (a pack's "waits"); empty: side by side at `wait`
        std::optional<sa::ParkRows> boundary; std::array<float, 3> boundary_half{};
        std::vector<std::pair<std::string, V>> fields;
        std::string title; // the box's s3_title: the game's title in the HUD (the leaderboard's Mission.GetTitle) as "#" text
    };
    std::vector<Custom> customs; // set before start()

    // The retail game a custom box runs on: the first of its type placed in a world (key order, the setup list's first), renamed
    // to the box's id. Nullopt (and `why`) when db.big has none. Used by Party Play and by the online round host.
    static std::optional<sm::ChallengeDatabase::Challenge> custom_template(const sm::ChallengeDatabase& db, const Custom& custom, std::string* why = nullptr,
                                                                         std::string* retail_name = nullptr) {
        const std::uint64_t world_class = sa::attrib_hash64("world"), stream_field = sa::attrib_hash64("WorldStream");
        auto all = db.challenges();
        std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.source != b.source ? a.source < b.source : a.key < b.key; });
        for (auto c : all) {
            if (c.type != custom.type) continue;
            std::string stream;
            if (const auto* w = db.attrib().find_collection(world_class, c.world_key))
                if (const auto f = db.attrib().resolve_field(*w, stream_field); f && f->value && f->value->is_text()) stream = f->value->text();
            if (stream.empty()) continue; // a template record
            if (retail_name) *retail_name = c.name;
            c.name = custom.id;
            if (!custom.title.empty()) c.title_id = "#" + custom.title; // not the retail place's title (it showed "Wrong Hole")
            return c;
        }
        if (why) *why = "no retail game of type " + std::to_string(custom.type) + " in db.big to run " + custom.id + " on";
        return std::nullopt;
    }
    // `self` with the box's own values over the record's fields.
    static std::shared_ptr<const sm::ChallengeDataProvider> custom_data(std::shared_ptr<const sm::ChallengeDataProvider> base, const Custom& custom) {
        if (custom.fields.empty()) return base;
        struct Over final : sm::ChallengeDataProvider {
            std::shared_ptr<const sm::ChallengeDataProvider> base;
            std::vector<std::pair<std::string, V>> fields;
            std::optional<V> field(std::string_view name) const override {
                for (const auto& [k, v] : fields) if (k == name) return v;
                return base ? base->field(name) : std::nullopt;
            }
        };
        auto over = std::make_shared<Over>();
        over->base = std::move(base);
        over->fields = custom.fields;
        return over;
    }
    // The box's own values in a log line's words (" with TimeLimit 65, CumulativeScoring true"), empty when it has none.
    static std::string custom_fields_text(const Custom& custom) {
        std::string out;
        for (const auto& [k, v] : custom.fields) out += (out.empty() ? " with " : ", ") + k + ' ' + custom_value_text(v);
        return out;
    }
    // ==== online ==== The same values as part of the box's online key ("/TimeLimit=65/CumulativeScoring=true"; empty without any,
    // so a box with no settings keeps the key it always had): two players' games meet only when their boxes run the same rules
    // (a copy of the map with another turn time, or a build that does not set it, would play the round out of step).
    static std::string custom_rules_key(const Custom& custom) {
        std::string out;
        for (const auto& [k, v] : custom.fields) out += '/' + k + '=' + custom_value_text(v);
        return out;
    }
    static std::string custom_value_text(const V& v) {
        if (v.kind == V::Kind::Bool) return v.b ? "true" : "false";
        if (v.kind == V::Kind::Number) { char n[32]; std::snprintf(n, sizeof n, "%g", v.n); return n; }
        return v.s;
    }
    // A location of the box's: a spot per player, side by side (0, +1.5, -1.5, +3 m along its x axis); `seats`: the first players' own spots.
    static void custom_location(sa::MissionSpatialIndex& index, const std::string& name, const sa::ParkRows& at,
                                const std::vector<sa::ParkRows>& seats = {}) {
        sa::ParkLocation l;
        l.name = name;
        l.rows = at;
        l.source = "custom map";
        for (std::size_t k = 0; k < 4; ++k) {
            if (k < seats.size()) { l.spawn_slots.push_back(seats[k]); continue; }
            auto slot = at;
            const float side = (k % 2 ? 1.f : -1.f) * 1.5f * static_cast<float>((k + 1) / 2);
            for (std::size_t c = 0; c < 3; ++c) slot[3][c] += at[0][c] * side;
            l.spawn_slots.push_back(slot);
        }
        index.locations[name] = std::move(l);
    }
    // The box and its spots in place of the retail game's volumes and locations in `index`: every volume the record's volume
    // fields name takes the box's shape (ChallengeBoundary: the boundary part's, when there is one), every location its location
    // fields name is the start marker (the waiting fields': the wait marker). Returns the volume ids it placed and a log line.
    static std::pair<std::set<std::string>, std::string> place_custom(const Custom& custom, const sm::ChallengeDataProvider& self,
                                                                      const std::string& start_locator, sa::MissionSpatialIndex& index) {
        std::set<std::string> volumes;
        int bounds = 0;
        std::string fields;
        for (const char* f : {"SpotVolumes", "TurnBasedStartVolume", "ScoringBoundary", "ChallengeBoundary"}) {
            const auto v = self.field(f);
            if (!v) continue;
            // the spot (SpotVolumes, S.K.A.T.E.'s TurnBasedStartVolume) is the box; the boundaries (ScoringBoundary: where a line must land,
            // ChallengeBoundary: out of bounds) are the boundary part when the box has one, as the career's Own the Spot sets them
            const bool boundary = (std::string_view(f) == "ScoringBoundary" || std::string_view(f) == "ChallengeBoundary") && custom.boundary.has_value();
            std::size_t taken = 0;
            const auto take = [&](const std::string& id) {
                if (id.empty() || id == "0000000000000000") return;
                try {
                    sa::ArenaTriggerVolume box;
                    box.instance_id = std::stoull(id, nullptr, 16);
                    box.name = custom.id + (boundary ? "_boundary" : "_area");
                    box.rows = box.item_rows = boundary ? *custom.boundary : custom.area;
                    box.half_extent = boundary ? custom.boundary_half : custom.half;
                    index.volumes[box.instance_id] = box;
                    index.volume_group.erase(box.instance_id); // not a volume of a retail mission group any more
                    volumes.insert(id);
                    bounds += boundary ? 1 : 0;
                    ++taken;
                } catch (const std::exception&) {}
            };
            if (v->kind == V::Kind::String) take(v->s);
            for (const auto& i : v->items) if (i.kind == V::Kind::String) take(i.s);
            if (taken) fields += std::string(fields.empty() ? "" : ", ") + f + " " + std::to_string(taken) + (boundary ? " (boundary)" : " (box)");
        }
        std::set<std::string> placed; // the first field that names a location decides what it is
        const auto names = [&](const char* field, const sa::ParkRows& at, const std::vector<sa::ParkRows>& seats = {}) {
            const auto v = self.field(field);
            if (!v) return;
            const auto use = [&](const V& value) { // a tLocationID value is a table with its Locator's name
                const auto* locator = value.kind == V::Kind::String ? &value : value.get("Locator");
                if (locator && locator->kind == V::Kind::String && !locator->s.empty() && placed.insert(locator->s).second) custom_location(index, locator->s, at, seats);
            };
            use(*v);
            for (const auto& i : v->items) use(i);
        };
        names("TurnBasedWaitingLocation", custom.wait, custom.waits);
        names("WaitLocationRotation", custom.wait, custom.waits);
        for (const char* field : {"TurnBasedAttemptSpawnPoint", "StartLocation", "StartLocationRotation", "Location", "MapStartLocation"}) names(field, custom.start);
        if (!start_locator.empty() && placed.insert(start_locator).second) custom_location(index, start_locator, custom.start);
        std::string line = custom.id + ": " + std::to_string(volumes.size()) + " volumes are the map's box";
        if (bounds) line += " (" + std::to_string(bounds) + " of them its boundary)";
        if (!fields.empty()) line += " [" + fields + "]";
        line += ", " + std::to_string(placed.size()) + " locations the map's start / wait markers";
        return {std::move(volumes), line};
    }

    // The game data a party reads before it starts: the challenge database (db.big + packs) and the mission groups' locations /
    // volumes, about two seconds of loading. HOST: main.cpp reads it on a worker from the scene's load (TU3 loads a party behind
    // PartyPlayLoadingState's loading screen), so the first frames do not stall on it.
    // ==== Skate 2 Party Play ==== a "skate2_<challenge>" party: Skate 2's game (its records, Skate 2's missions.big volumes and
    // San Vanelona's locators, skate2::prepare) is read here as well, and the Skate 3 mission groups are not (none of its places).
    struct Prepared {
        std::unique_ptr<sm::ChallengeDatabase> db;
        sa::MissionSpatialIndex index;
        std::filesystem::path big_dir;
        std::string error;
        std::shared_ptr<skate2::Game> skate2;
    };
    static Prepared prepare(const std::filesystem::path& db_big, const std::vector<std::filesystem::path>& dlc_bigs, const std::filesystem::path& content_dir,
                            const std::string& challenge = {}) {
        Prepared out;
        try {
            out.db = std::make_unique<sm::ChallengeDatabase>(db_big, dlc_bigs);
            out.big_dir = db_big.parent_path();
            if (std::string_view(challenge).starts_with(skate2::prefix)) out.skate2 = skate2::prepare(std::string_view(challenge).substr(skate2::prefix.size()));
            else out.index = sa::load_mission_spatial_index(content_dir, dlc_bigs);
        } catch (const std::exception& e) { out.error = e.what(); out.db.reset(); }
        return out;
    }
    // Loads the challenge from db.big (+ packs) and the mission groups' locations / volumes; false (and `error`) when it cannot run.
    bool start(const std::filesystem::path& db_big, const std::vector<std::filesystem::path>& dlc_bigs, const std::filesystem::path& content_dir,
               const std::string& challenge, const std::vector<std::string>& recipes) {
        return start(prepare(db_big, dlc_bigs, content_dir, challenge), challenge, recipes);
    }
    bool start(Prepared prepared, const std::string& challenge, const std::vector<std::string>& recipes) {
        try {
            if (!prepared.db) { error = prepared.error.empty() ? std::string("no challenge database") : prepared.error; return false; }
            db_ = std::move(prepared.db);
            big_dir_ = prepared.big_dir;
            custom_.reset();
            for (const auto& c : customs) if (c.id == challenge) custom_ = c;
            std::optional<sa::Skate1SpotBattle> imported;
            const auto base = base_challenge(challenge); // ==== Rock Blocks (Manual) ==== "<game>~manual" runs <game>
            auto ch = db_->challenge(base);
            // ==== Skate 1 Spot Battles ==== (Drifty, fix/ce-spot-battle-picker-layer 97f827a4) a "skate1_<id>" party game: Skate 1's
            // own battle (its spot, volumes, rounds and turn time, skate1_party_play.hpp) run on the retail Spot Battle graph
            if (std::string_view(challenge).starts_with(skate1::prefix)) {
                imported = skate1::load(std::string_view(challenge).substr(skate1::prefix.size()));
                ch = db_->challenge("ots_dwtn_10_ol");
                if (!ch || ch->type != 53 || ch->graph != "spot_battle")
                    throw std::runtime_error("Imported Spot Battle needs CE's retail Spot Battle graph");
            }
            if (custom_) { // the retail game it runs on (custom_template)
                std::string why, retail;
                ch = custom_template(*db_, *custom_, &why, &retail);
                if (!ch) { error = why; return false; }
                log.push_back("PARTY_PLAY " + challenge + " runs on the retail game " + retail + custom_fields_text(*custom_));
            }
            // ==== Skate 2 Party Play ==== a "skate2_<challenge>" party game: Skate 2's own online game at its San Vanelona spot on the
            // first placed retail game of its TU3 type (custom_template's pick, the custom maps' too), Skate 2's record over it below
            std::shared_ptr<skate2::Game> skate2_game;
            if (std::string_view(challenge).starts_with(skate2::prefix)) {
                skate2_game = prepared.skate2 ? prepared.skate2 : skate2::prepare(std::string_view(challenge).substr(skate2::prefix.size()));
                if (!skate2_game->built) { error = "Skate 2 game " + challenge + ": " + skate2_game->error; return false; }
                const int type = skate2::skate3_type_of(skate2_game->built->skate3.type);
                if (type < 0) { error = "Skate 2 game " + challenge + " is of type " + std::to_string(skate2_game->built->skate3.type) + ", not a Party Play kind"; return false; }
                Custom as;
                as.id = challenge;
                as.type = type;
                std::string why, retail;
                ch = custom_template(*db_, as, &why, &retail);
                if (!ch) { error = why; return false; }
                log.push_back("PARTY_PLAY " + challenge + " (Skate 2, New San Van) runs on the retail game " + retail + " (graph " + ch->graph + ")");
            }
            if (!ch) { error = "no challenge " + challenge + " in db.big"; return false; }
            challenge_ = *ch;
            const bool manual_variant = base.size() != challenge.size();
            if (manual_variant) challenge_.name = challenge; // ==== Rock Blocks (Manual) ==== its own name (PB key, demo label)
            for (const auto& v : kManualVariants) // and both rows' titles (banner, results)
                if (v.game == base) challenge_.title_id = manual_variant ? v.manual_title : v.revert_title;
            skate1_observer_ = imported ? imported->observer_locator : std::string();
            skate1_scene_big_.clear();
            index_ = std::move(prepared.index);
            players_.clear();
            for (std::size_t i = 0; i < recipes.size() && i < 4; ++i) {
                Player p;
                p.recipe = recipes[i];
                // PlayersBackEnd::UpdatePlayerName 0x824FF158: ID_PARTY_PLAYER_PLAYER with the player's number.
                const auto pattern = localize ? localize("ID_PARTY_PLAYER_PLAYER") : std::string();
                p.name = pattern.empty() || pattern == "ID_PARTY_PLAYER_PLAYER" ? "Player " + std::to_string(i + 1) : sa::fe_format(pattern, {std::to_string(i + 1)});
                // ==== Better Party Play ==== a name set on the mod's Names page: the turn messages (Challenge.GetPlayerName), the
                // leaderboard, the results and the ready screen say it instead of "Player N"
                if (better && !names[i].empty()) { p.name = names[i]; log.push_back("PARTY_PLAY player " + std::to_string(i + 1) + " is \"" + p.name + "\" (Better Party Play)"); }
                players_.push_back(std::move(p));
            }
            if (players_.size() < static_cast<std::size_t>(min_players)) { error = "Party Play needs " + std::to_string(min_players) + "-4 players"; return false; }
            self_ = custom_ ? custom_data(db_->data(challenge_), *custom_) : db_->data(challenge_);
            if (imported) { // ==== Skate 1 Spot Battles ==== the battle's own data over the retail Spot Battle's
                if (const auto data = sa::find_skate1_data()) skate1_scene_big_ = *data / "big" / "scene.big";
                index_ = skate1::spatial(*imported);
                self_ = std::make_shared<skate1::SpotData>(self_, *imported);
                challenge_.name = challenge;
                challenge_.title_id = skate1::title(*imported);
                challenge_.start_locator = imported->attempt_locator;
                challenge_.world = std::string(sa::kSkate1WorldStem);
                log.push_back("PARTY_PLAY Skate 1 " + imported->id + ": " + std::to_string(*imported->rounds) +
                              " rounds, " + std::to_string(*imported->time_limit) + " seconds per turn");
            }
            skate2_ = skate2_game;
            if (skate2_game) { // ==== Skate 2 Party Play ==== Skate 2's record over the TU3 game's (skate2::SpotData), its volumes and locators
                std::string text = localize && !skate2_game->title_id.empty() ? localize(skate2_game->title_id) : std::string();
                if (text.empty() || text == skate2_game->title_id) text = skate2::words_of(skate2_game->location.empty() ? skate2_game->name : skate2_game->location);
                auto data = std::make_shared<skate2::SpotData>(self_, skate2_game->built->data, challenge, "#" + text);
                const auto rules = data->rules_text();
                self_ = std::move(data);
                index_ = std::move(skate2_game->spatial.index);
                for (const auto& note : skate2_game->spatial.notes) log.push_back("PARTY_PLAY " + note);
                challenge_.name = challenge;
                challenge_.title_id = "#" + text;
                challenge_.start_locator = skate2_game->location;
                challenge_.world = skate2_game->world; // ==== skate 2 dlc ==== San Vanelona or the DLC world
                log.push_back("PARTY_PLAY Skate 2 " + skate2_game->name + " \"" + text + "\" (Skate 2 type " + std::to_string(skate2_game->built->skate3.type) + "): " + rules +
                              "; Skate 2 missions.big " + std::to_string(index_.groups) + " groups, " + std::to_string(index_.volumes.size()) + " volumes, " +
                              std::to_string(index_.locations.size()) + " locators (" + std::to_string(skate2_game->spatial.global_locators) + " global, " +
                              std::to_string(skate2_game->spatial.world_locators) + " BAM_Sim.loc; " +
                              std::to_string(skate2_game->spatial.world_volumes) + " volumes from DLC world streams)");
            }
            if (challenge_.type == 53) { // the Spot Battle's scoring (UseCumulativePoints): a Session Spot or a plain one (Library Exit)
                const auto cumulative = self_->field("CumulativeScoring");
                log.push_back(std::string("PARTY_PLAY scoring: ") + (cumulative && cumulative->truthy() ? "Session Spot (CumulativeScoring)" : "plain Spot Battle (not cumulative, as Library Exit)"));
            }
            // ==== Better Party Play ==== 1-Up's chosen round (its spot only), and the rounds to play (solo / a chosen round)
            if (better) {
                self_ = tweaks::with_round(self_, challenge_.type, round_choice);
                if (round_choice > 0 && challenge_.type == 32) log.push_back("PARTY_PLAY 1-Up round " + std::to_string(round_choice) + " only (Better Party Play)");
            }
            // ==== Better Party Play ==== a Spot Battle's Infinite Rounds (round_choice -1): no last round; the pause menu's End
            // Challenge ends it through the battle's own last-round end (tweaks::EndlessRoundsData, sm::spot_battle_online_graph)
            endless_ = better && tweaks::endless(challenge_.type, round_choice);
            if (endless_) log.push_back("PARTY_PLAY Infinite Rounds: the Spot Battle has no last round (Better Party Play); End Challenge ends it");
            volumes_.clear();
            for (const char* f : {"SpotVolumes", "TurnBasedStartVolume", "ScoringBoundary", "ChallengeBoundary"})
                if (const auto v = self_->field(f)) {
                    if (v->kind == V::Kind::String && v->s != "0000000000000000") volumes_.insert(v->s);
                    for (const auto& i : v->items) if (i.kind == V::Kind::String && i.s != "0000000000000000") volumes_.insert(i.s);
                }
            if (skate2_game) { // (as an online round's: a volume no archive gave is a boundary that never triggers)
                std::size_t missing = 0;
                for (const auto& vid : volumes_) try {
                    if (!index_.volumes.contains(std::stoull(vid, nullptr, 16))) { ++missing; log.push_back("PARTY_PLAY volume 0x" + vid + " is not in the mission index"); }
                } catch (const std::exception&) {}
                log.push_back("PARTY_PLAY Skate 2 volumes: " + std::to_string(volumes_.size() - missing) + " of " + std::to_string(volumes_.size()) + " found");
            }
            const auto off = self_->field("SpawnOffboard");
            spawn_on_board_ = !(off && off->truthy());
            // ==== manuals connect ==== the challenge's own rule for manuals (sm::ChallengeDatabase::manuals_are_connectors, TU3
            // 8256C840): a plain Spot Battle (Library Exit ...) banks a landed trick after its landing even into a manual; the
            // Session Spots and the DLC spots (Maloof Edge ...) do not set it, and a manual keeps the combo going
            // (a Skate 2 game: Skate 2's own Own the Spot and Hall of Meat scripts never set it, its S.K.A.T.E. sets it in its states as
            // TU3's does; the retail game it runs on is not its own place, so that record's rule is not taken)
            manuals_rule_ = manual_variant ? std::optional<bool>(true) : imported || skate2_game ? std::nullopt : custom_ ? custom_manuals_rule(*custom_) : db_->manuals_are_connectors(challenge_);
            if (manuals_rule_) log.push_back(std::string("PARTY_PLAY manuals ") + (*manuals_rule_ ? "keep" : "do not keep") + " a combo going (the challenge's rule)");
            // ==== manual boxes ==== (user 2026-12-16: "the map park this that has a manual zone isnt there") TU3's manual boxes
            // (sm::ChallengeDatabase::manual_boxes): manuals keep the combo going inside them. Not Rock Blocks: its two rows are the
            // user's all-revert / all-manual versions (kManualVariants).
            manual_boxes_.clear();
            if (!imported && !skate2_game && !custom_ && std::none_of(kManualVariants.begin(), kManualVariants.end(), [&](const ManualVariant& v) { return v.game == base; }))
                manual_boxes_ = db_->manual_boxes(challenge_);
            if (!manual_boxes_.empty()) log.push_back("PARTY_PLAY manuals keep a combo going inside " + std::to_string(manual_boxes_.size()) + " manual box(es)");
            if (custom_) place_custom();
            restart();
            log.push_back("PARTY_PLAY started " + challenge + " (graph " + challenge_.graph + ", type " + std::to_string(challenge_.type) + ") with " +
                          std::to_string(players_.size()) + " players; " + std::to_string(index_.groups) + " mission groups, " +
                          std::to_string(volumes_.size()) + " challenge volumes");
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    // A new game of the same challenge (Rematch from the end screen when the graph has already finished).
    void restart() {
        context_ = std::make_unique<sm::ChallengeContext>();
        context_->game_mode = 2; // Challenge.GameMode.PartyPlay
        context_->challenge_name = challenge_.name;
        context_->challenge_type = challenge_.type;
        // ChallengeHOMManager's activity start (0x82568EE0, I: the name) calls EnableHOMVisuals(type == 31 || type == 33): Hall of Meat
        // has the bail presentation on without a Lua call (research/PARTY_PLAY.md section 15)
        context_->hom_visuals = challenge_.type == 31 || challenge_.type == 33;
        {
            auto graph = db_->graph(challenge_);
            std::shared_ptr<const sm::ChallengeDataProvider> runtime_self = self_;
            end_pending_ = end_taken_ = false;
            // ==== challenge packs end at the timer ==== (Smokey's sessions); Skate It's score attacks keep Skate 3's 2 s after it (user
            // 2026-12-19: "add the 2 second thing skate 3 has at the end of challenges")
            const bool cut_at_timer = challenge_.name.starts_with("cc_") && !challenge_.name.starts_with("cc_skateit_");
            if (endless_) {
                if (auto endless_graph = sm::spot_battle_online_graph(graph, cut_at_timer)) {
                    graph = std::move(*endless_graph);
                    runtime_self = std::make_shared<tweaks::EndlessRoundsData>(self_);
                } else {
                    log.push_back("PARTY_PLAY Infinite Rounds: no countdown / setup / reset handlers in " + challenge_.graph + ": the battle keeps its rounds");
                    endless_ = false;
                }
            }
            // ==== QOL: the last run's two seconds ==== (sm::set_last_run_window) every Spot Battle (TU3's graph: Skate 3, Skate 2 and
            // Skate 1 spots alike) gives its last run the 2 s after the timer too; Infinite Rounds' graph has it already
            if (!endless_ && challenge_.type == 53)
                if (auto window = sm::spot_battle_last_run_graph(graph, cut_at_timer)) graph = std::move(*window);
            runtime_ = std::make_unique<sm::ChallengeRuntime>(std::move(graph), runtime_self, challenge_.key);
        }
        round_plan_ = tweaks::round_plan(*self_, static_cast<int>(players_.size()), round_choice); // ==== Better Party Play ====
        skip_serial_ = 0; countdown_skips_ = 0; // a new context counts its countdowns from 0
        ready_hold_ = false; ready_entry_ = ~0ull; // ==== Better Party Play ==== the 1-Up ready screen: none up in a new context
        manuals_.fill(manuals_rule_.value_or(true)); // ==== manuals connect ==== the activity starts: every player's row takes the rule
        manual_in_.fill(false); // ==== manual boxes ==== the counts start at 0: a skater already inside enters on the next test
        sm::register_challenge_natives(*runtime_, *this, *context_);
        if (endless_) { // the join sources' natives (spot_battle_online_graph): Party Play has no join in play, no carried state
            runtime_->add_native("Online", "SpotBattleHold", [](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::number(0)}; });
            runtime_->add_native("Online", "SpotBattleCarry", [](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {}; });
            runtime_->add_native("Online", "HasCarry", [](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::boolean(false)}; });
            runtime_->add_native("Online", "TakeCarry", [](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {}; });
        }
        for (auto& l : runtime_->take_log()) log.push_back("PARTY_PLAY " + l);
        delayed_.clear();
        fades_ = {};
        nis_ = {};
        pending_done_ = {};
        presentation_events_.clear();
        pinned_ = false;
        cut_.reset();
        indicator_groups_.clear();
        finished_reported_ = false;
        for (auto& p : players_) p.teleport_entry = ~0ull; // the new runtime counts its state entries from 0
        // INFERRED: player 1's skater is the local one from the start (TU3 spawns every player's skater; the graph's first SetPlayer
        // comes after the intro NIS), so his pro is on show (and read first) before the graph picks anyone.
        if (shown_ < 0) set_active_player(0);
        runtime_->start();
        drain();
    }
    std::string error;
    int min_players = 2; // ==== Better Party Play ==== 1 with the built-in mod (TU3: 2..4)
    // ==== Better Party Play ==== (set before start()): the mod is on; 1-Up's round to play (1-based, 0 = All Rounds); the Party Play
    // cutscenes (the intro fly-through, the presentations' scenes) played or not; countdown: the 3-2-1 kept (the mod page's
    // "3-2-1 Countdown", off by default: the mod removes it).
    bool better = false;
    int round_choice = 0;
    bool cutscenes = true;
    bool countdown = false;
    // ==== Better Party Play ==== (set before start()) "Press A to Start" in 1-Up: the ready screen before each run (tick). RECOVERED
    // (skate3_challenge_lab 1up_univ_01 --party 2 --trace): TU3's 1up graph never calls FrontEnd.OpenPressADialog (spot_battle /
    // hall_of_meat / skate do, between turns), so the switch had nothing to switch there (user 2026-12-08: "the press a to start
    // toggle doesnt work in 1 up"). HOST: the host asks for the same ready screen itself.
    bool ready_1up = false;
    // ==== Better Party Play ==== (set before start()) the mod page's Names: player i's name where it is not "" (else "Player N")
    std::array<std::string, 4> names;
    // GO! for main.cpp's countdown HUD: once per removed 3-2-1 (kept back while the 1-Up ready screen holds the run: it shows after A).
    bool take_countdown_skip() {
        if (ready_hold_) return false;
        const bool any = countdown_skips_ > 0; countdown_skips_ = 0; return any;
    }
    // The host's own 1-Up ready screen is up: the graph is held (no timers, no messages) until A (post "hudcomplete").
    bool ready_held() const { return ready_hold_; }
    // The skater stays put while a turn is set up and counted in (TU3 pins him with AI.PinAI / the countdown; 1-Up pins only at the
    // game's start, so after a round reset the port's skater could roll during setup_run): with the mod on, held through setup_run
    // and countdown in every event, as through the graph's own pin.
    bool held() const {
        if (pinned_) return true;
        if (!better || !runtime_) return false;
        const auto& s = runtime_->state();
        return s == "setup_run" || s == "countdown" || s == "setup_round";
    }
    // ==== Better Party Play ==== LB + D-pad Up: the skater goes back to his turn's start at once (where the graph's setup will place
    // him again: that placement is then dropped as already done), and the graph's setup runs fast (tick above).
    bool fast_resetting() const { return fast_reset_; }
    void begin_fast_reset() {
        fast_reset_ = true;
        fast_reset_left_play_ = false;
        fast_reset_frames_ = 0;
        spawn_hold_pending_ = true; // the next GO! holds kResetSpawnHoldSeconds: the skater spawns in before the timer starts
        if (shown_ >= 0 && shown_ < static_cast<int>(players_.size()) && teleport) {
            const auto& p = players_[static_cast<std::size_t>(shown_)];
            if (p.placed) { pending_place_.reset(); teleport(p.at, spawn_on_board_); last_place_ = p.at; position_ = {p.at[12], p.at[13], p.at[14]}; }
        }
    }
    bool skip_nis() {
        if (nis_.phase != 1 && nis_.phase != 2) return false;
        nis_.t = nis_.length; nis_.overlay = 0; nis_.phase = 3; nis_.frames = 1;
        return true;
    }
    void reset_round_plan() { if (self_) round_plan_ = tweaks::round_plan(*self_, static_cast<int>(players_.size()), round_choice); } // a restart
    bool running() const { return runtime_ != nullptr; }
    // ==== Better Party Play ==== an Infinite Rounds Spot Battle in play, not yet ended: the pause menu offers End Challenge
    bool endless_in_play() const { return runtime_ && endless_ && !end_pending_ && !end_taken_ && !finished(); }
    void end_challenge() { if (endless_in_play()) { end_pending_ = true; log.push_back("PARTY_PLAY Infinite Rounds: End Challenge asked"); } }
    const sm::ChallengeContext& context() const { return *context_; }
    sm::ChallengeContext& context() { return *context_; }
    sm::ChallengeRuntime& runtime() { return *runtime_; }
    const sm::ChallengeDatabase::Challenge& challenge() const { return challenge_; }
    const std::vector<Player>& players() const { return players_; }
    int shown() const { return shown_; }
    // ==== session marker ==== the round's marker requests (teleport_player / session_marker), each taken once (main.cpp marker step)
    bool take_marker_spawn() { return std::exchange(marker_spawn_request_, false); }
    bool take_marker_set() { return std::exchange(marker_set_request_, false); }
    bool take_marker_clear() { return std::exchange(marker_clear_request_, false); }
    bool pinned() const { return pinned_; }
    // The challenge's VisualIndicators nodes now up (every group): a location's world matrix (row-major, row 3 = position),
    // its ribbon_indicator / ribbon_spline_colour keys. Type 1 (a world-space arena spline): arena_spline, drawn by main.cpp.
    // `box`: a race gate (online_challenge.hpp): `at` is its trigger volume's box with these half extents, which the shape fills.
    struct Indicator { int type = 0; std::string locator; std::uint64_t spline = 0, ribbon_indicator = 0, colour = 0; Matrix at{}; bool placed = false; std::optional<std::array<float, 3>> box; };
    // ==== online ==== the same decode for an online round's indicators (online_challenge.hpp)
    static bool decode_indicator(const V& item, Indicator& n) { return indicator_of(item, n); }
    // The world-space arena spline `guid` of a type 1 item (S.K.A.T.E.'s glowing arena outline), read at run time from the challenge's
    // own mission groups in missions.big (the group named after the challenge, then the groups that hold its trigger volumes), every
    // stream of the group (its <group>_<stream>.xst tables; a spline-only arena is valid): the EB0021 record with that id, world-space
    // flag, as Spline::InitFromSplineHeader 0x827B0490 builds it (find_indicator_spline_tu3). nullopt when no arena has it.
    std::optional<skate3::viewer::IndicatorSplineTu3> arena_spline(std::uint64_t guid) const {
        if (skate2_) // ==== Skate 2 Party Play ==== Skate 2's missions.big, under Skate 2's challenge name (its group)
            return arena_spline_in(skate2_->data / "content" / "missions.big", skate2_->name, volumes_, index_, guid);
        return arena_spline_in(big_dir_.parent_path() / "content" / "missions.big", challenge_.name, volumes_, index_, guid);
    }
    // ==== Skate 2 Party Play ==== a Skate 2 game's RequiredChallengeHull groups (lower case, cut to 30 characters as the missions.big
    // group folders are): main.cpp shows their geometry and set objects while the game runs, as an online round's (online_challenge.hpp
    // required_hulls). Empty for every other game.
    std::vector<std::string> skate2_hulls() const {
        std::vector<std::string> out;
        if (skate2_ && skate2_->built)
            for (std::string h : skate2_->built->hulls) {
                h = h.substr(0, 30);
                for (auto& c : h) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!h.empty()) out.push_back(std::move(h));
            }
        return out;
    }
    bool is_skate2() const { return skate2_ != nullptr; }
    // ==== online ==== the same search for an online round (online_challenge.hpp): `missions` the missions.big the round's
    // places come from, `volumes` the challenge's trigger volume ids (hex), `index` its spatial index (volume -> group).
    static std::optional<skate3::viewer::IndicatorSplineTu3> arena_spline_in(const std::filesystem::path& missions, const std::string& challenge,
                                                                             const std::set<std::string>& volumes, const sa::MissionSpatialIndex& index,
                                                                             std::uint64_t guid) {
        const auto lower = [](std::string v) { for (auto& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return v; };
        std::vector<std::string> groups{challenge};
        for (const auto& v : volumes) try {
            if (const auto g = index.volume_group.find(std::stoull(v, nullptr, 16)); g != index.volume_group.end() &&
                std::find(groups.begin(), groups.end(), g->second) == groups.end()) groups.push_back(g->second);
        } catch (const std::exception&) {}
        std::vector<std::string> paths;
        try { const sa::BigArchive big(missions); for (const auto& e : big.entries()) paths.push_back(e.path); } catch (const std::exception&) { return std::nullopt; }
        for (const auto& group : groups) {
            const auto prefix = lower("data/content/missions/" + group + "/");
            std::set<std::string> streams;
            for (const auto& path : paths) {
                const auto l = lower(path);
                if (!l.starts_with(prefix) || !l.ends_with(".xst")) continue;
                const auto stem = path.substr(prefix.size(), path.size() - prefix.size() - 4);   // "<group>_<stream>"
                if (stem.size() > group.size() + 1 && lower(stem.substr(0, group.size())) == lower(group)) streams.insert(stem.substr(group.size() + 1));
            }
            try {
                sa::WorldArchive world(sa::WorldStreamLocation{missions, "data/content/missions/" + group});
                for (const auto& stream : streams) {
                    std::optional<skate3::viewer::IndicatorSplineTu3> found;
                    world.for_each_asset(stream, 0, [&](const sa::StreamAsset& asset) {
                        if (found) return;
                        try { found = skate3::viewer::find_indicator_spline_tu3(asset.data, guid, true); } catch (const std::exception&) {}
                    });
                    if (found) return found;
                }
            } catch (const std::exception&) {}
        }
        return std::nullopt;
    }
    // ==== Better Party Play ==== a Spot Battle's scoring boxes (SpotVolumes: what a line has to touch to count), for "Scoring Boxes"
    // (scoring_boxes.hpp).
    std::vector<sa::ArenaTriggerVolume> spot_boxes() const {
        std::vector<sa::ArenaTriggerVolume> out;
        if (!runtime_ || !self_ || !better || challenge_.type != 53) return out;
        if (const auto v = self_->field("SpotVolumes"))
            for (const auto& i : v->items)
                if (i.kind == V::Kind::String && volumes_.contains(i.s))
                    if (const auto it = index_.volumes.find(std::stoull(i.s, nullptr, 16)); it != index_.volumes.end()) out.push_back(it->second);
        return out;
    }
    std::vector<Indicator> indicators() const {
        std::vector<Indicator> out;
        for (const auto& [group, nodes] : indicator_groups_) for (const auto& [key, n] : nodes) out.push_back(n);
        return out;
    }
    // This frame's fades (sm::ChallengeFades): the challenge effect's black over the world and the FE loading fader's.
    float effect_fade() const { return std::max(fades_.effect_amount(), nis_.black); }
    float oob_amount() const { return fades_.oob_amount(); } // the out-of-bounds static (ChallengeFades::oob_amount) // with the NIS's own black (load / BLACK_FADE)
    // The NIS on show (research/PARTY_PLAY.md 8): its camera while the take runs (and holds through the fade out), the take's overlay id
    // (eSk8HUDNISState: 2 = SpotFound_BottomLeft, the event banner), and whether the banner's outro is due (the NIS ends).
    std::optional<sa::trick_guide::CameraPose> nis_camera() const {
        if (nis_.phase < 1 || nis_.phase > 3 || nis_.tracks.empty()) return std::nullopt;
        const double param = nis_.length > 0 ? std::clamp(nis_.t / nis_.length, 0.0, 1.0) : 0.0;
        return sa::trick_guide::evaluate(nis_.tracks.front(), param, {});
    }
    int nis_overlay() const { return nis_.phase == 2 ? nis_.overlay : 0; } // INFERRED: the banner goes out as the BLACK_FADE starts
    std::optional<double> nis_take_time() const { return nis_.phase == 2 ? std::optional<double>(nis_.t) : std::nullopt; } // test aid: shots by take time
    // The take's grade now (ICE contrast / saturate / tint channels where their interval enables them): what main.cpp gives
    // DebugViewer::set_replay_look. nullopt outside the take or when no channel is on.
    struct NisGrade {
        std::optional<float> contrast_near, contrast_far, saturate;
        float midpoint_near = 0.5f, midpoint_far = 0.5f;
        std::optional<std::array<float, 3>> modulate_near, modulate_far;
    };
    std::optional<NisGrade> nis_grade() const {
        if (nis_.phase < 2 || nis_.phase > 3 || nis_.tracks.empty()) return std::nullopt;
        const auto& track = nis_.tracks.front();
        const double param = nis_.length > 0 ? std::clamp(nis_.t / nis_.length, 0.0, 1.0) : 0.0;
        NisGrade g;
        bool any = false;
        if (track.contrast) if (const auto [f, v] = track.contrast->at(param); !f.empty() && f[0] && v.size() >= 4) {
            g.contrast_far = v[0]; g.midpoint_far = v[1]; g.contrast_near = v[2]; g.midpoint_near = v[3]; any = true; }
        if (track.saturate) if (const auto [f, v] = track.saturate->at(param); !f.empty() && f[0] && v.size() >= 2) { g.saturate = v[1]; any = true; }
        if (track.tint) if (const auto [f, v] = track.tint->at(param); f.size() >= 3 && f[2] && v.size() >= 6) {
            g.modulate_near = sa::trick_guide::ice_tint_rgb(v[0], v[1], v[2]);
            g.modulate_far = sa::trick_guide::ice_tint_rgb(v[3], v[4], v[5]);
            any = true;
        }
        if (!any) return std::nullopt;
        return g;
    }
    // The take's bloom now (ICE channel 13 where its interval's override 114 is on: the threshold dips at the cuts, research/PARTY_PLAY.md
    // section 13). nullopt outside the take or where the channel is off (TU3 then keeps the ICE defaults 1.4 / 0.5).
    struct NisBloom { float threshold = 1.4f, intensity = 0.5f; };
    std::optional<NisBloom> nis_bloom() const {
        if (nis_.phase < 2 || nis_.phase > 3 || nis_.tracks.empty()) return std::nullopt;
        const auto& track = nis_.tracks.front();
        if (!track.bloom) return std::nullopt;
        const double param = nis_.length > 0 ? std::clamp(nis_.t / nis_.length, 0.0, 1.0) : 0.0;
        const auto [f, v] = track.bloom->at(param);
        if (f.empty() || !f[0] || v.size() < 2) return std::nullopt;
        return NisBloom{v[1], v[0]};
    }
    bool nis_playing() const { return nis_.phase != 0; }
    float loading_fade() const { return fades_.loading_alpha(); }
    // The graph finished (CompleteChallenge / LeaveGame): the host shows the end of Party Play.
    bool finished() const { return context_ && context_->challenge_completed; }

    // A message from the HUD (the ready screen's A: hudcomplete; the end screen: hudcontinue / hudretry).
    void post(const std::string& message) {
        if (!runtime_) return;
        if (ready_hold_ && message == "hudcomplete") { // the host's own 1-Up ready screen answered: the graph never asked, so it gets nothing
            ready_hold_ = false;
            log.push_back("PARTY_PLAY 1-Up ready screen answered: the run goes on (Better Party Play)");
            return;
        }
        runtime_->post(message, V::table()); runtime_->pump(); drain();
    }

    void tick(const Tick& t) {
        if (!runtime_) return;
        ++frame_;
        if (!pending_place_) position_ = t.position; // while a placement waits, the player is (logically) at its spot already
        physical_ = t.position; physical_valid_ = t.valid; // where the skater on show really is (the "already there" test)
        apply_placement();
        position_valid_ = t.valid;
        // delayed completions (one sim frame later, as PhysOut / the effect manager report them)
        for (auto it = delayed_.begin(); it != delayed_.end();) {
            if (--it->frames <= 0) { runtime_->post(it->message, it->fields); it = delayed_.erase(it); }
            else ++it;
        }
        fades_.update([this](const std::string& message, V fields) { runtime_->post(message, std::move(fields)); });
        if (fast_reset_) { // ==== Better Party Play ==== the round reset's setup at 8x: fades, the intro skipped, every wait expired
            for (int k = 0; k < 7; ++k) fades_.update([this](const std::string& message, V fields) { runtime_->post(message, std::move(fields)); });
            skip_nis();
            for (auto& d : delayed_) d.frames = std::min(d.frames, 1);
            const bool playing = tweaks::in_play(*runtime_);
            if (!playing) fast_reset_left_play_ = true; // the graph has left the run (its restart / setup_run took effect)
            // the skipped countdown's spawn hold runs its full time, and so does a 3-2-1 the mod keeps ("3-2-1 Countdown" on)
            if (fast_reset_left_play_) tweaks::fast_forward(*runtime_, tweaks::fast_forward_keep(*context_, skip_serial_, countdown));
            if ((fast_reset_left_play_ && playing) || ++fast_reset_frames_ > 900) { fast_reset_ = false; log.push_back("PARTY_PLAY round reset: playing again after " + std::to_string(fast_reset_frames_) + " updates (Better Party Play)"); }
        }
        if (ready_hold_) { drain(); return; } // ==== Better Party Play ==== the 1-Up ready screen is up: the run waits (its timers too)
        update_nis();
        gameplay(t);
        runtime_->tick();
        // ==== Better Party Play ==== no 3-2-1 (unless its "3-2-1 Countdown" switch keeps it): the countdown's timer expires in the
        // same update HUD2.StartCountdown named it, so the HUD never shows a number (main.cpp shows GO! on take_countdown_skip) and the
        // graph starts the run on the next update
        if (better && !countdown && tweaks::skip_countdown(*runtime_, *context_, skip_serial_, tweaks::countdown_hold_seconds(spawn_hold_pending_))) {
            if (spawn_hold_pending_) log.push_back("PARTY_PLAY round reset: GO! held " + std::to_string(tweaks::kResetSpawnHoldSeconds) + " s for the spawn");
            spawn_hold_pending_ = false; ++countdown_skips_; log.push_back("PARTY_PLAY 3-2-1 removed (Better Party Play)"); }
        // ==== Better Party Play ==== Infinite Rounds: End Challenge, taken at the first update the battle is in a turn (or its
        // countdown); before its first turn it waits (pc_end_spot_battle_now: false)
        if (end_pending_ && !end_taken_ && !finished()) {
            const auto taken = runtime_->call_with_tables("pc_end_spot_battle_now", runtime_->state());
            if (!taken || taken->truthy()) {
                end_pending_ = false;
                end_taken_ = true;
                log.push_back("PARTY_PLAY Infinite Rounds: End Challenge taken (state " + runtime_->state() + "): the battle ends after this turn");
            }
        }
        if (better && tweaks::follow_rounds(*runtime_, *context_, round_plan_)) // ==== Better Party Play ==== solo 1-Up / a chosen round
            log.push_back("PARTY_PLAY rounds: " + std::string(tweaks::challenge_over(*runtime_) ? "the game ends after round " : "carried on after round ") +
                          std::to_string(round_plan_.rounds_done) + " (Better Party Play)");
        // ==== Better Party Play ==== "Press A to Start" in 1-Up (ready_1up): the ready screen as the other games' graphs ask for it
        // between turns ("Round N / Player N ready!"), here at each run's countdown (the player on show is the one to run, already at
        // the round's start), every player count, not after a round reset (LB + D-pad Up answers the others' screens too). Asked in
        // the update the countdown starts, after the 3-2-1's removal, so a screen answered at once (TAS) leaves every update as it
        // was; while it is up the graph is not updated (tick's top), so the 3-2-1 or GO!'s hold starts after A.
        if (ready_1up && better && tweaks::is_1up(*context_) && !fast_reset_ && !runtime_->failed() && runtime_->state() == "countdown" &&
            runtime_->state_entries() != ready_entry_) {
            ready_entry_ = runtime_->state_entries();
            ready_hold_ = true;
            context_->results.dialog = "press_a";
            context_->results.press_a_player = std::max(0, shown_) + 1;
            context_->results.press_a_round = round_plan_.rounds_done + 1;
            log.push_back("PARTY_PLAY 1-Up ready screen asked by the host: round " + std::to_string(context_->results.press_a_round) + ", player " +
                          std::to_string(context_->results.press_a_player) + " (Better Party Play: Press A to Start)");
        }
        drain();
        if (finished() && !finished_reported_) { finished_reported_ = true; log.push_back("PARTY_PLAY challenge complete (winner " + std::to_string(context_->winner) + ")"); }
    }

    // ==== manuals connect ==== whether the skater on show keeps a combo going through a manual (the scoring's
    // manuals_are_connectors): the challenge's rule from its start (manuals_rule_), changed by ChallengeManager.SetManualsAreConnectors
    bool manuals_connect() const { return shown_ >= 0 && shown_ < 4 ? manuals_[static_cast<std::size_t>(shown_)] : manuals_[0]; }
    // ==== demo files v2 ==== what kind of spot it is, for a demo's label: the challenge's manuals rule (false = a "revert map", the
    // competition players' word: the turn's trick banks at its landing even into a manual, Library Exit) and a Session Spot's
    // CumulativeScoring (every trick of the turn adds up)
    std::optional<bool> manuals_rule() const { return manuals_rule_; }
    bool cumulative() const {
        try { if (self_) if (const auto f = self_->field("CumulativeScoring")) return f->truthy(); } catch (const std::exception&) {}
        return false;
    }
    // A custom map's box (Custom): a plain Spot Battle box as the base game's plain Spot Battles (manuals do not keep the combo),
    // a Session Spot box (CumulativeScoring) as the retail Session Spots (not set); the other types are not set either.
    static std::optional<bool> custom_manuals_rule(const Custom& c) {
        if (c.type != 53) return std::nullopt;
        for (const auto& [name, v] : c.fields) if (name == "SetManualAndWalkAsConnector") return v.truthy(); // a pack's manual map
        for (const auto& [name, v] : c.fields) if (name == "CumulativeScoring" && v.truthy()) return std::nullopt;
        return false;
    }

    // ---- sm::ChallengeGame
    // ChallengeManager.SetManualsAreConnectors 0x828443F8: the player's row byte +0x74 (RECOVERED: stb of the bool argument)
    void manuals_are_connectors(int player, bool on) override { if (player >= 0 && player < 4) manuals_[static_cast<std::size_t>(player)] = on; }
    int player_count() const override { return static_cast<int>(players_.size()); }
    std::string player_name(int id) const override { return id >= 0 && id < player_count() ? players_[static_cast<std::size_t>(id)].name : std::string(); }
    int input_player() const override { return input_; }
    // ChallengeManager / Online.SwitchCamera 0x82844960: the input player (GameInputManager vt+40), whose skater the pad drives and
    // the camera follows. INFERRED for the one-skater HOST: that player is shown too (1up switches turns with SwitchCamera only;
    // skate / spot_battle also call SetPlayer with the same id).
    void set_input_player(int id) override { input_ = id; set_active_player(id); }
    void set_active_player(int id) override {
        if (id < 0 || id >= player_count() || id == shown_) return;
        auto& p = players_[static_cast<std::size_t>(id)];
        // The Skate 3 graph briefly makes a waiting player local before selecting
        // the rider. Keep that waiting pose for the ghost without moving the camera.
        if (is_skate1_observer(p.locator)) return;
        // The player who was on show stays where he is (TU3: his own skater keeps standing there).
        if (shown_ >= 0 && position_valid_) {
            auto& was = players_[static_cast<std::size_t>(shown_)];
            const auto& at = was.at;
            const float dx = at[12] - position_[0], dy = at[13] - position_[1], dz = at[14] - position_[2];
            if (!is_skate1_observer(was.locator) && (!was.placed || dx * dx + dy * dy + dz * dz > 1.f)) {
                was.at[12] = position_[0]; was.at[13] = position_[1]; was.at[14] = position_[2];
                was.locator.clear(); was.placed = true;
            }
        }
        shown_ = id;
        if (show_player) show_player(id, p.recipe);
        if (p.placed && teleport) place_shown(p.at); // the skater is there now (a later swap in this tick must not keep the old spot)
        log.push_back("PARTY_PLAY active player " + std::to_string(id + 1) + " (" + p.recipe + ")");
    }
    void teleport_player(sm::ChallengeRuntime& rt, int id, const std::string& locator, int pos, bool reposition_marker, double seconds, bool set_local) override {
        if (id < 0 || id >= player_count()) return;
        // ==== session marker ==== AI.RepositionAI's repositionMarker (RECOVERED, TU3 TeleportPlayerNow 0x82D550A8: only the local player,
        // forced): the start becomes the session marker. One controller plays every turn here, so the local player is the one teleported
        // with the flag (the graphs pass it for the player whose turn starts). User 2026-12-01: "challenges dont set marker on spawn".
        if (reposition_marker) {
            marker_spawn_request_ = true;
            log.push_back("PARTY_PLAY the start " + locator + " becomes the session marker (AI.RepositionAI repositionMarker, player " + std::to_string(id + 1) + ")");
        }
        if (custom_ && !index_.locations.contains(locator)) custom_location(locator, custom_->start); // a custom map's game: any other location it names is its start
        const auto it = index_.locations.find(locator);
        if (it == index_.locations.end()) { log.push_back("PARTY_PLAY teleport: no location " + locator + " (player " + std::to_string(id + 1) + ")"); return; }
        // cTeleportManager::TeleportPlayer 0x82864330 -> cLocationManager::GetSpawnLocation(location, posID) 0x82910EB0 (RECOVERED): the
        // locator's spawn slot `pos` (S.K.A.T.E.'s leader / follower spots), or the locator / slot 0 moved -5 m along world Z per posID
        const auto spot = sa::spawn_location(it->second, pos);
        Matrix m{};
        for (int r = 0; r < 4; ++r) { for (int c = 0; c < 3; ++c) m[static_cast<std::size_t>(4 * r + c)] = spot[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; m[static_cast<std::size_t>(4 * r + 3)] = r == 3 ? 1.f : 0.f; }
        if (trace_events) log.push_back("PARTY_PLAY teleport player " + std::to_string(id + 1) + " to " + locator + " pos " + std::to_string(pos) + " (" +
                                        std::to_string(it->second.spawn_slots.size()) + " spawn slots) at " + std::to_string(m[12]) + "," + std::to_string(m[13]) + "," + std::to_string(m[14]));
        const auto entry = rt.state_entries();
        const bool skate1_countdown = !skate1_observer_.empty() && rt.state() == "countdown";
        const auto move = [this, id, locator, m, entry, set_local, pos, skate1_countdown]() {
            auto& p = players_[static_cast<std::size_t>(id)];
            // PhysOutModule_MissionSystem::Update 0x82DF18B0: skaterteleportcomplete the next sim frame for a skater that was
            // teleported. INFERRED (HeadlessPartyGame::teleport_player, research/PARTY_PLAY.md): not for a player teleported again
            // to the same locator in the same graph state entry (spot_battle's countdown repeats its teleports on every one). No
            // position test: TU3 pins the active skater there (AI.PinAI), the port's skater settles / rolls a little, and a
            // distance test re-reported every repeat (the countdown never ended).
            const bool moved = p.teleport_entry != entry || p.teleport_locator != locator;
            // The completion of each rider's first placement can make the graph
            // issue the same attempt placement again during this countdown.
            const bool repeat_attempt = skate1_countdown && locator == challenge_.start_locator && !moved && p.pos == pos;
            p.teleport_entry = entry;
            p.teleport_locator = locator;
            p.at = m;
            p.placed = true;
            p.pos = pos; // TU3 GetSpawnLocation(location, posID): the spot's slot (HOST: the ghosts stand 1.5 m apart by it)
            p.locator = locator;
            p.inside.clear();
            if (id == shown_ && teleport && !is_skate1_observer(locator) && !repeat_attempt) place_shown(m); // the skater is there now (set_active_player keeps the old player's spot)
            // TeleportPlayer's last argument: this player becomes the local one (SetLocalIndex + SetPlayer), swapped in here
            if (set_local) { input_ = id; set_active_player(id); }
            if (moved) { V f = V::table(); f.set("PlayerID", V::number(id)); later("skaterteleportcomplete", f, 1); }
        };
        // TeleportPlayer 0x82D54C90: a transition queues it behind FadeOut(t / 2) .. FadeIn(t / 2) (sm::ChallengeFades)
        fades_.teleport(seconds, move, [&rt](const std::string& message, V fields) { rt.post(message, std::move(fields)); });
    }
    void start_effect(sm::ChallengeRuntime& rt, int effect, double seconds) override {
        fades_.start_effect(effect, seconds, [&rt](const std::string& message, V fields) { rt.post(message, std::move(fields)); });
        log.push_back("PARTY_PLAY effect " + std::to_string(effect) + " (" + std::to_string(seconds) + " s)");
    }
    void reset_effect(sm::ChallengeRuntime&, int effect) override { fades_.reset_effect(effect); }
    void loading_screen(bool open, bool instant) override {
        fades_.loading_screen(open, instant);
        log.push_back(std::string("PARTY_PLAY loading screen ") + (open ? instant ? "opened (instant)" : "opened" : "closed"));
    }
    bool teleport_fade_in_progress() const override { return fades_.transition(); }
    // VisualIndicators: cVisualIndicatorGroup::AddVisualIndicator 0x82D4F720 resolves the locator's matrix and keeps one node per
    // locator (an existing one stays); RemoveVisualIndicator 0x82D4F7E8 erases by locator (type 1: by spline guid).
    void indicator_add(int group, const V& item) override {
        Indicator n;
        if (!indicator_of(item, n)) return;
        if (custom_ && n.type == 1) return; // the retail place's arena outline
        auto& nodes = indicator_groups_[group];
        const auto key = n.type == 1 ? std::to_string(n.spline) : n.locator;
        if (nodes.contains(key)) return;
        if (n.type == 0) {
            if (const auto it = index_.locations.find(n.locator); it != index_.locations.end()) {
                for (int r = 0; r < 4; ++r) { for (int c = 0; c < 3; ++c) n.at[static_cast<std::size_t>(4 * r + c)] = it->second.rows[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; n.at[static_cast<std::size_t>(4 * r + 3)] = r == 3 ? 1.f : 0.f; }
                n.placed = true;
            } else log.push_back("PARTY_PLAY indicator: no location " + n.locator); // TU3: a default matrix
        } else log.push_back("PARTY_PLAY indicator: arena spline " + std::to_string(n.spline));
        nodes.emplace(key, n);
    }
    void indicator_remove(int group, const V& item) override {
        Indicator n;
        const auto it = indicator_groups_.find(group);
        if (it == indicator_groups_.end() || !indicator_of(item, n)) return;
        it->second.erase(n.type == 1 ? std::to_string(n.spline) : n.locator);
    }
    void indicator_group_delete(int group) override { indicator_groups_.erase(group); }
    // AI.PinAI / UnpinAI: message 2034883265 with the pin byte and no player id, so one flag for the skater on show. INFERRED: a
    // pinned skater takes no pad input (main.cpp neutralizes it); the retail capture shows the skater standing through the 3-2-1.
    void pin_player(int id, bool pin) override {
        if (id < 0 || id >= player_count() || pinned_ == pin) return;
        pinned_ = pin;
        cut_.reset(); // ==== Skate 2 timer cut ==== a new stretch of skating
        log.push_back(std::string("PARTY_PLAY ") + (pin ? "pinned" : "unpinned") + " (player " + std::to_string(id + 1) + ")");
    }
    // cChallengePresentationDirector::StartPresentation 0x82DBACA0 / sub_82DBADE8: the group's events in order, each waited for, then
    // presentationeventgroupfinished { ChallengePresentationGroup }. Type 5 (NIS) plays its Param1 scene; the other types are not
    // played here yet (logged, they complete at once).
    void presentation_add_event(int group, const V& event) override { presentation_events_[group].push_back(event); }
    void play_presentation(sm::ChallengeRuntime&, int group) override { run_presentation(group, 0); }
    // NIS.EnterNISUsingDefinition: an empty SceneName completes at once (R 0x828490C8), else the scene plays.
    void enter_nis(sm::ChallengeRuntime&, const V& definition) override {
        const auto* name = definition.get("SceneName");
        start_nis(name ? name->s : std::string(), [this] { later("nischallengenotify", V::table(), 1); });
    }
    void play_highlights(sm::ChallengeRuntime&, int) override { later("highlightreelcomplete", V::table(), 1); }
    int hom_score(int id) const override { const auto it = hom_.find(id); return it == hom_.end() ? 0 : it->second; }
    int completed_air_180s(int id) const override { const auto it = spins_.find(id); return it == spins_.end() ? 0 : it->second; }
    double completed_sequence_score(int id) const override { const auto it = sequence_.find(id); return it == sequence_.end() ? 0 : it->second; }
    bool in_air_with_valid_launch(int) const override { return in_air_ && air_first_ >= 0 && (trick_type(air_first_) == 1 || trick_type(air_first_) == 2); }
    int trick_type(int id) const override { const auto* s = scorable ? scorable(id) : nullptr; return s ? static_cast<int>(s->type) : 0; }
    std::string trick_name(int id) const override { return trick_label ? trick_label(id) : std::to_string(id); }
    std::string trick_hal(int id) const override { return trick_hal_name ? trick_hal_name(id) : "##" + trick_name(id); }
    std::string trick_gesture(int id) const override { const auto g = trick_gesture_name ? trick_gesture_name(id) : std::string(); return g.empty() ? std::string("none") : g; }
    int trick_index(int id) const override { return id; } // INFERRED: TrickScoringSettings::LookupTrick's index = the scorable id here
    std::optional<std::pair<int, bool>> last_trick(int id) const override { const auto it = last_trick_.find(id); if (it == last_trick_.end()) return std::nullopt; return it->second; }
    double random(double lo, double hi) override { std::uniform_real_distribution<double> d(lo, hi); return d(rng_); }
    // ==== session marker ==== SessionMarker.SetSessionMarker (a forced marker at the player as he stands) / ClearSessionMarker
    void session_marker(bool set) override {
        (set ? marker_set_request_ : marker_clear_request_) = true;
        log.push_back(std::string("PARTY_PLAY SessionMarker.") + (set ? "SetSessionMarker" : "ClearSessionMarker"));
    }
    void reset_dmos() override {}

private:
    bool is_skate1_observer(std::string_view locator) const {
        return !skate1_observer_.empty() && locator == skate1_observer_;
    }
    struct Delayed { int frames; std::string message; V fields; };
    // ---- NIS (research/PARTY_PLAY.md 8). RECOVERED: NISManager::RunBasicNIS 0x8285E968 starts a black NIS load screen
    // (TRANSITION_TYPE_NISLOADSCREEN), SceneManagerImpl::UpdateNIS 0x8281FB00 runs the scene's ICE take (scene.big
    // data/scene/ice_000.bin, the camera of channel 0, the overlay ids of channel 7), StopNIS 0x82820978 starts a BLACK_FADE and its
    // callbacks (0x82820828 / 0x828208F0) restore the game and send the completion once faded back in. The scene directory (miscboot.big
    // data/scene/scene_000.bin, 104-byte records: +0 hash, +4 type, +0x20 length, +0x24 entity count, +0x28 name) says whether the
    // scene has characters. INFERRED: the load black and each half of the BLACK_FADE last 0.5 s (not traced; the retail capture
    // shows about 1 s of black before the fly-through and under 1 s from the banner to the game); scenes with characters (1-Up's
    // 02_ProChallenge_Cardiel, the teams' dom_intro) are not played (they complete at once); the take's audio is not played (its grade,
    // bloom and the camera's dutch roll are applied in main.cpp: sections 13 and 20).
    struct Nis {
        int phase = 0; // 0 none, 1 load black, 2 the take, 3 fade out, 4 fade in
        std::vector<sa::trick_guide::CameraTrack> tracks;
        double t = 0.0, length = 0.0;
        int frames = 0, overlay = 0;
        float black = 0.f;
        std::string scene;
        std::function<void()> done;
    };
    static constexpr int kNisFadeFrames = 30;
    struct SceneInfo { bool found = false; int type = 0; float length = 0.f; int entities = 0; };
    // ==== Skate 2 Party Play ==== where a game's scenes are read: Skate 2's data/big for a Skate 2 game (its miscboot.big scene
    // directory and scene.big ICE takes, BIG4: the online round's nis_show reads them the same way), else this game's.
    std::filesystem::path scene_dir() const { return skate2_ ? skate2_->data / "big" : big_dir_; }
    SceneInfo scene_info(const std::string& name) const {
        SceneInfo info;
        try {
            const sa::BigArchive boot(scene_dir() / "miscboot.big");
            const auto* e = boot.find("data/scene/scene_000.bin");
            if (!e) return info;
            const auto d = boot.read(*e);
            const auto be32 = [&](std::size_t o) { return std::uint32_t{d[o]} << 24 | std::uint32_t{d[o + 1]} << 16 | std::uint32_t{d[o + 2]} << 8 | d[o + 3]; };
            if (d.size() < 16 || d[0] != 's' || d[1] != 'c' || d[2] != 'e' || d[3] != 'n') return info;
            const auto hash = sa::trick_guide::scene_hash(name);
            const std::size_t count = be32(12);
            for (std::size_t k = 0; k < count && 16 + (k + 1) * 104 <= d.size(); ++k) {
                const std::size_t r = 16 + k * 104;
                if (be32(r) != hash) continue;
                info.found = true;
                info.type = d[r + 4];
                const auto w = be32(r + 0x20);
                std::memcpy(&info.length, &w, 4);
                info.entities = (d[r + 0x24] << 8) | d[r + 0x25];
                break;
            }
        } catch (const std::exception&) {}
        return info;
    }
    void start_nis(const std::string& scene, std::function<void()> done) {
        const auto complete = [&](const std::string& why) { // done on the next update
            log.push_back("PARTY_PLAY NIS " + (scene.empty() ? std::string("(none)") : scene) + ": " + why);
            nis_ = {};
            pending_done_ = std::move(done);
        };
        if (scene.empty()) return complete("no scene, done at once");
        if (better && !cutscenes) return complete("cutscenes off (Better Party Play), done at once");
        if (custom_) return complete("a custom map's game: the retail place's scene is not played");
        const auto info = skate1_scene_big_.empty() ? scene_info(scene) : SceneInfo{};
        if (info.found && info.entities > 0) return complete("a scene with characters (type " + std::to_string(info.type) + "), not played");
        const auto hash = sa::trick_guide::scene_hash(scene);
        auto tracks = skate1_scene_big_.empty() ? sa::trick_guide::load_camera_tracks(scene_dir() / "scene.big", hash)
                                               : sa::trick_guide::load_skate1_camera_tracks(skate1_scene_big_, hash);
        if (tracks.empty()) return complete("no ICE take in scene.big, not played");
        nis_ = {};
        nis_.scene = scene;
        nis_.tracks = std::move(tracks);
        nis_.length = nis_.tracks.front().length > 0 ? nis_.tracks.front().length : info.length;
        nis_.done = std::move(done);
        nis_.phase = 1;
        nis_.frames = kNisFadeFrames;
        nis_.black = 1.f;
        log.push_back("PARTY_PLAY NIS " + scene + " (type " + std::to_string(info.type) + ", " + std::to_string(nis_.length) + " s, " +
                      std::to_string(nis_.tracks.front().overlays.size()) + " overlay intervals)");
    }
    void update_nis() {
        if (pending_done_ && !nis_.phase) { auto d = std::exchange(pending_done_, {}); d(); return; }
        switch (nis_.phase) {
        case 1: // the NIS load screen
            nis_.black = 1.f;
            if (--nis_.frames <= 0) { nis_.phase = 2; nis_.t = 0.0; }
            break;
        case 2: { // the take: TIME_SCALE runs it; the overlay id of the interval at this parameter
            nis_.black = 0.f;
            const auto& track = nis_.tracks.front();
            const double param = nis_.length > 0 ? nis_.t / nis_.length : 1.0;
            int id = 0;
            for (const auto& [start, overlay] : track.overlays) if (param >= start) id = overlay;
            if (id != nis_.overlay) { nis_.overlay = id; log.push_back("PARTY_PLAY NIS overlay " + std::to_string(id) + " at " + std::to_string(nis_.t) + " s"); }
            nis_.t += sa::trick_guide::time_scale(track, std::clamp(param, 0.0, 1.0)) / 60.0;
            if (nis_.t >= nis_.length) { nis_.t = nis_.length; nis_.phase = 3; nis_.frames = kNisFadeFrames; }
            break;
        }
        case 3: // StopNIS: BLACK_FADE in
            nis_.black = 1.f - static_cast<float>(nis_.frames) / kNisFadeFrames;
            if (--nis_.frames <= 0) { nis_.black = 1.f; nis_.phase = 4; nis_.frames = kNisFadeFrames; }
            break;
        case 4: // the game restored, fading back in; then the completion
            nis_.black = static_cast<float>(nis_.frames) / kNisFadeFrames;
            if (--nis_.frames <= 0) {
                log.push_back("PARTY_PLAY NIS " + nis_.scene + " done");
                auto d = std::move(nis_.done);
                nis_ = {};
                if (d) d();
            }
            break;
        default: break;
        }
    }
    void run_presentation(int group, std::size_t index) {
        auto& events = presentation_events_[group];
        for (; index < events.size(); ++index) {
            const auto* type = events[index].get("Type");
            const auto* scene = events[index].get("Param1");
            if (type && static_cast<int>(type->n) == 5) { // NIS
                start_nis(scene ? scene->s : std::string(), [this, group, index] { run_presentation(group, index + 1); });
                return;
            }
            log.push_back("PARTY_PLAY presentation event type " + std::to_string(type ? static_cast<int>(type->n) : -1) + " not played");
        }
        V f = V::table();
        f.set("ChallengePresentationGroup", V::handle((1ull << 24) | static_cast<std::uint64_t>(group)));
        later("presentationeventgroupfinished", f, 1);
    }
    // A tVisualEditorData item (80 bytes, big endian): +0 type, +0x10 spline guid, the Locator, +0x28 the ribbon_indicator key
    // (RefSpec at +0x20), +0x40 the ribbon_spline_colour key (RefSpec at +0x38).
    static bool indicator_of(const V& item, Indicator& n) {
        const auto& raw = item.raw;
        if (raw.size() < 0x48) return false;
        const auto be = [&](std::size_t at, int bytes) { std::uint64_t v = 0; for (int b = 0; b < bytes; ++b) v = v << 8 | raw[at + static_cast<std::size_t>(b)]; return v; };
        n.type = static_cast<int>(be(0, 4));
        n.spline = be(0x10, 8);
        if (const auto* l = item.get("Locator")) n.locator = l->s;
        n.ribbon_indicator = be(0x28, 8);
        n.colour = be(0x40, 8);
        return n.type == 1 ? n.spline != 0 : !n.locator.empty();
    }
    void later(std::string message, V fields, int frames) { delayed_.push_back({frames, std::move(message), std::move(fields)}); }
    bool moved_away(const Player& p) const {
        if (!position_valid_) return false;
        const float dx = p.at[12] - position_[0], dy = p.at[13] - position_[1], dz = p.at[14] - position_[2];
        return dx * dx + dy * dy + dz * dz > 1.f;
    }
    void drain() { for (auto& l : runtime_->take_log()) log.push_back("PARTY_PLAY " + l); }
    void post_now(const char* message, std::vector<std::pair<std::string, V>> fields) {
        V m = V::table();
        for (auto& [k, v] : fields) m.set(k, v);
        runtime_->post(message, m);
    }
    // ---- a custom map's game (Custom): its box and spots in place of the retail game's volumes and locations (place_custom)
    void custom_location(const std::string& name, const sa::ParkRows& at) { custom_location(index_, name, at); }
    void place_custom() { log.push_back("PARTY_PLAY " + place_custom(*custom_, *self_, challenge_.start_locator, index_).second); }
    std::optional<Custom> custom_;
    bool inside(const sa::ArenaTriggerVolume& v, const std::array<float, 3>& p) const {
        const std::array<float, 3> d{p[0] - v.rows[3][0], p[1] - v.rows[3][1], p[2] - v.rows[3][2]};
        for (int k = 0; k < 3; ++k) {
            const auto& a = v.rows[k];
            const float len = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
            if (len <= 0.f) return false;
            if (std::fabs((d[0] * a[0] + d[1] * a[1] + d[2] * a[2]) / len) > v.half_extent[static_cast<std::size_t>(k)] + v.fatness) return false;
        }
        return true;
    }
    void gameplay(const Tick& t) {
        if (shown_ < 0) return;
        const int id = shown_;
        const V pid = V::number(id);
        auto& p = players_[static_cast<std::size_t>(id)];
        if (p.placed && moved_away(p)) p.locator.clear(); // skated off its locator
        // INFERRED (research/PARTY_PLAY.md "Trigger volumes"): when the graph changes state the skater's volume state is reset, so a
        // skater already inside a spot volume gets triggerentercollision again in the new state. TU3 resets a volume's collision
        // state when a challenge part (re)activates (cTriggerVolumeManager::ResetTriggerVolumeCollisionState 0x82DD7EB8 from
        // cChallengeObjective::ActivateObjective / ResetObjectiveStatus and cSequenceConnectorManager::RunMainActivity); without
        // this, skate's wait_for_copy (spot volumes around the spawn) could never score.
        if (runtime_->state() != volume_state_) { volume_state_ = runtime_->state(); p.inside.clear(); }
        // cTriggerVolumeManager: enter / exit of the challenge's volumes (HOST: the deck position)
        if (t.valid)
            for (const auto& vid : volumes_) {
                const auto it = index_.volumes.find(std::stoull(vid, nullptr, 16));
                if (it == index_.volumes.end()) continue;
                const bool now = inside(it->second, t.position), was = p.inside.contains(vid);
                if (now == was) continue;
                if (now) p.inside.insert(vid); else p.inside.erase(vid);
                post_now(now ? "triggerentercollision" : "triggerexitcollision", {{"VolumeID", V::string(vid)}, {"PlayerID", pid}});
                log.push_back(std::string("PARTY_PLAY player ") + std::to_string(id + 1) + (now ? " entered " : " left ") + it->second.name.substr(0, it->second.name.find("_0x")));
            }
        if (t.valid && !manual_boxes_.empty()) { // ==== manual boxes ==== AdjustManualConnector 8256CB60: in one, manuals connect
            const bool now = std::any_of(manual_boxes_.begin(), manual_boxes_.end(), [&](const std::string& vid) {
                const auto it = index_.volumes.find(std::stoull(vid, nullptr, 16));
                return it != index_.volumes.end() && inside(it->second, t.position); });
            // leaving the last box ends a manual's line in TU3 (+117); here the rule going false stops the manual (scoring.cpp UpdateManual)
            if (std::exchange(manual_in_[static_cast<std::size_t>(id)], now) != now) {
                manuals_[static_cast<std::size_t>(id)] = now;
                log.push_back(std::string("PARTY_PLAY player ") + std::to_string(id + 1) + (now ? " is in a manual box: manuals keep a combo going" : " left the manual boxes: manuals do not keep"));
            }
        }
        // ScoreModule events -> the challenge messages (PhysOutModule_MissionSystem::GenerateScoringMessages; INFERRED mapping)
        in_air_ = t.in_air;
        const bool cut = skate2_ && cut_.update(*context_, *runtime_, pinned_); // ==== Skate 2 timer cut ==== (RunTimerCut)
        if (std::exchange(timer_cut_, cut) != cut && cut) log.push_back("PARTY_PLAY the run's timer ran out: nothing more scores (a Skate 2 game)");
        if (t.events && !cut)
            for (const auto& e : *t.events) {
                using skate3::scoring::EventType;
                if (trace_events)
                    log.push_back("PARTY_PLAY score event " + std::to_string(static_cast<int>(e.type)) + " id " + std::to_string(e.id) + " tap " + std::to_string(e.tap) +
                                  " in_air " + std::to_string(t.in_air) + " value " + std::to_string(e.value) + " " + e.name);
                if (e.type == EventType::sequence_began) post_now("sequencebegin", {{"PlayerID", pid}});
                if (e.type == EventType::trick_begun && air_first_ < 0 && t.in_air && !e.tap) air_first_ = e.id;
                if (e.type == EventType::air_rewarded) { // the finished air (RewaredAirSequence 82DA6468 -> the output's +0x3932)
                    // R (GenerateScoringMessages 82DF0878): cMsgAirCompleted's Wipedout = (output +0x2686 == 0), ScoreHolder +0x1C56: a
                    // wipeout, runout or off-board during the reward delay takes the reward and clears it. Before, every reward went out
                    // as landed, so a trick landed and bailed straight after (the user's clip, 2026-11-16) set S.K.A.T.E.'s trick.
                    const bool landed = e.landed_ok;
                    spins_[id] = std::abs(t.air_spin_180);
                    last_trick_[id] = {air_first_, true};
                    post_now("aircompleted", {{"PlayerID", pid}, {"FirstScorableId", V::number(air_first_)}, {"Wipedout", V::number(landed ? 0 : 1)}});
                    log.push_back("PARTY_PLAY player " + std::to_string(id + 1) + (landed ? " landed " : " bailed out of ") + (air_first_ >= 0 ? trick_name(air_first_) : std::string("an air")));
                    air_first_ = -1;
                }
                if (e.type == EventType::bailed && air_first_ >= 0) {
                    post_now("aircompleted", {{"PlayerID", pid}, {"FirstScorableId", V::number(air_first_)}, {"Wipedout", V::number(1)}});
                    air_first_ = -1;
                }
            }
        if (!t.in_air && !t.wiping_out && air_first_ >= 0 && !t.events) air_first_ = -1;
        if (!cut && t.sequence_completed && t.sequence_points) {
            sequence_[id] = *t.sequence_points;
            log.push_back("PARTY_PLAY player " + std::to_string(id + 1) + " line " + std::to_string(static_cast<int>(*t.sequence_points)));
            sm::challenge_sequence_complete(*runtime_, *context_, id, *t.sequence_points, false);
        }
        if (t.wiping_out && t.hom_bone_score) hom_[id] = static_cast<int>(*t.hom_bone_score); // read at wipeoutover (hall_of_meat)
        if (t.wiping_out && !wiping_) post_now("wipeout", {{"PlayerID", pid}, {"IsAPhysicsTeleport", V::boolean(false)}});
        if (t.wipeout_over && !wipeout_over_) post_now("wipeoutalmostover", {{"PlayerID", pid}, {"TimeToTeleport", V::number(0.5)}});
        if (!t.wiping_out && wiping_) post_now("wipeoutover", {{"PlayerID", pid}});
        if (t.bones_broken > bones_ && bones_ >= 0 && t.wiping_out) post_now("bonesbroken", {{"PlayerID", pid}});
        // ==== barrier break ==== TU3's S.K.A.T.E. graph fails an attempt on skateroffboard ("Went offboard!!!"), a handler
        // Skate 2's graph does not have: with the setting on the message is not posted in a S.K.A.T.E. (Skate 2's rule).
        if (t.went_off_board && !(barrier_break && challenge_.type == 4)) post_now("skateroffboard", {{"PlayerID", pid}});
        wiping_ = t.wiping_out;
        wipeout_over_ = t.wipeout_over;
        bones_ = t.bones_broken;
    }

    std::unique_ptr<sm::ChallengeDatabase> db_;
    sm::ChallengeDatabase::Challenge challenge_;
    std::shared_ptr<const sm::ChallengeDataProvider> self_;
    tweaks::RoundPlan round_plan_; // ==== Better Party Play ==== solo 1-Up / a chosen round (tweaks::follow_rounds)
    bool endless_ = false, end_pending_ = false, end_taken_ = false; // ==== Better Party Play ==== Infinite Rounds (a Spot Battle)
    int skip_serial_ = 0, countdown_skips_ = 0; // the 3-2-1 removed in tick (StartCountdown serial), GO! still to show
    bool ready_hold_ = false; std::uint64_t ready_entry_ = ~0ull; // ==== Better Party Play ==== the 1-Up ready screen up; the countdown entry it was asked for
    // ==== Better Party Play ==== one spawn per turn setup. RECOVERED (the graphs, headless lab): a turn's setup moves the players in
    // steps: every player to the waiting spot, then the active one to the start (AI.RepositionAI), and Spot Battle / Hall of Meat's
    // countdown repeats that reposition on its 0.5 s timer; S.K.A.T.E. / 1-Up's SetPlayer calls go through each player. TU3 moves one
    // skater per player behind its fades. HOST: the port has one simulated skater, so each step was a visible respawn (the user's
    // log: three Teleporting 702 per Spot Battle turn on a custom map, where nothing is black). With the mod on, the skater on
    // show takes only the last of a setup's moves: a placement waits until no other comes for kPlaceSettleFrames, the screen starts
    // to show again (a fade-in begins), or a run starts. The graph's own completions are unchanged (still one update after each
    // request), so the turn's setup runs exactly as before.
    static constexpr std::uint64_t kPlaceSettleFrames = 40; // the graphs' steps are 31-32 updates apart
    std::optional<Matrix> pending_place_;
    std::uint64_t pending_since_ = 0;
    float last_cover_ = 1.f;
    void place_shown(const Matrix& m) {
        position_ = {m[12], m[13], m[14]};
        // ==== session marker ==== HOST (user 2026-12-01): a turn's start becomes the marker, raised where the skater is put there
        if (!better) { teleport(m, spawn_on_board_); marker_spawn_request_ = true; return; } // TU3 order: at once
        if (pending_place_) ++merged_places_;
        pending_place_ = m;
        pending_since_ = frame_;
    }
    void apply_placement() {
        const float cover = std::max(effect_fade(), loading_fade());
        const bool revealing = last_cover_ >= 0.99f && cover < 0.99f;
        last_cover_ = cover;
        if (!pending_place_ || !teleport) return;
        const bool playing = runtime_ && tweaks::in_play(*runtime_);
        if (fast_reset_ && !playing) return; // a fast reset: the setup's moves wait for the run (its last is the spot he is held on)
        if (frame_ < pending_since_ + kPlaceSettleFrames && !revealing && !playing) return;
        // already there: the fast reset put the skater on this spot (he is held still while the turn is set up)
        if (last_place_) {
            const auto& a = *last_place_; const auto& b = *pending_place_;
            const float dx = a[12] - b[12], dy = a[13] - b[13], dz = a[14] - b[14];
            const float mx = a[12] - physical_[0], mz = a[14] - physical_[2];
            if (physical_valid_ && dx * dx + dy * dy + dz * dz < 0.25f && mx * mx + mz * mz < 1.f) { pending_place_.reset(); merged_places_ = 0; marker_spawn_request_ = true; return; }
        }
        last_place_ = *pending_place_;
        teleport(*pending_place_, spawn_on_board_);
        marker_spawn_request_ = true; // ==== session marker ==== the deferred placement put him on the start: it becomes the marker
        pending_place_.reset();
        if (merged_places_) log.push_back("PARTY_PLAY one spawn for " + std::to_string(merged_places_ + 1) + " placements (Better Party Play)");
        merged_places_ = 0;
    }
    int merged_places_ = 0;
    std::optional<Matrix> last_place_; // the last placement applied (a repeat to the same spot is dropped)
    std::array<float, 3> physical_{};
    bool physical_valid_ = false;
    bool fast_reset_ = false, fast_reset_left_play_ = false, spawn_hold_pending_ = false;
    int fast_reset_frames_ = 0;
    sa::MissionSpatialIndex index_;
    std::unique_ptr<sm::ChallengeContext> context_;
    std::unique_ptr<sm::ChallengeRuntime> runtime_;
    std::vector<Player> players_;
    std::set<std::string> volumes_;
    std::string volume_state_;
    std::string skate1_observer_;
    std::vector<Delayed> delayed_;
    sm::ChallengeFades fades_;
    std::filesystem::path big_dir_;
    std::filesystem::path skate1_scene_big_;
    std::shared_ptr<skate2::Game> skate2_; // ==== Skate 2 Party Play ==== the Skate 2 game this party plays (null: any other)
    Nis nis_;
    std::function<void()> pending_done_; // an NIS that completed at once: its completion runs on the next update
    std::map<int, std::vector<V>> presentation_events_; // ChallengePresentation groups' events
    bool pinned_ = false;
    bool timer_cut_ = false; // ==== Skate 2 timer cut ==== (log only)
    RunTimerCut cut_;        // ==== Skate 2 timer cut ====
    bool marker_spawn_request_ = false, marker_set_request_ = false, marker_clear_request_ = false; // ==== session marker ====
    std::map<int, std::map<std::string, Indicator>> indicator_groups_; // VisualIndicators groups by CreateGroup id
    int shown_ = -1, input_ = 0;
    std::array<float, 3> position_{};
    bool position_valid_ = false, spawn_on_board_ = true, finished_reported_ = false;
    std::optional<bool> manuals_rule_;              // ==== manuals connect ==== the challenge's rule (nullopt: it sets none)
    std::array<bool, 4> manuals_{true, true, true, true}; // each player's row byte +0x74 while the challenge runs
    std::vector<std::string> manual_boxes_;         // ==== manual boxes ==== the challenge's (volume ids, hex)
    std::array<bool, 4> manual_in_{};               // each player inside one of them
    bool in_air_ = false, wiping_ = false, wipeout_over_ = false;
    int air_first_ = -1, bones_ = -1;
    std::uint64_t frame_ = 0;
    std::map<int, int> hom_, spins_;
    std::map<int, double> sequence_;
    std::map<int, std::pair<int, bool>> last_trick_;
    std::mt19937 rng_{0x5EED5u}; // HOST: Sk8::IRandom is not ported; a fixed seed keeps scripted runs repeatable
};

} // namespace party_play
#endif
