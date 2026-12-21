// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== The local skater's facts of an online challenge tick (skate3/online/facts.hpp MissionFrame), filled as
// the Skate 2 Rust port fills them in its Skate 3 physics mode (its physics/player/output/physical_player_phys_out_mission.rs
// try_mission_frame over physical_player_phys_out_skate3.rs and the TU3 ScoreModule port in conditioning/scoring). The port's
// skater always has Skate 3 physics, so it always reports what that mode reports. Field by field evidence:
// side-session notes online-s2-facts-s3mode.md; what is still not exact: online-s2-facts-work.md.
//
// Trick numbering: the Rust port's Skate 3 mode names a trick by Skate 2's scorable id / scoring_trick index when Skate 2
// has the trick, else by an offset past Skate 2's tables plus the TU3 id (skate3_catalog.rs host_id, database.rs lookup).
// Skate 2's tables are read at run time from the user's Skate 2 db.big (BIG4: data/db/skater.vlt + .bin), never embedded:
// the scoring_trick collections give each Skate 2 trick's key, scorable id and type, the leaf collections in key order
// give the trick indices, the largest scorable id + 1 gives the size of Skate 2's scorable table. Without Skate 2 data the
// TU3 ids stand in (the numbering before this file).
#pragma once
#include "skate3/io/long_path.hpp"
#if defined(SKATE3_HAS_MISSIONS)
#include "party_play_host.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/online/facts.hpp"
#include "skate3/scoring.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace online_facts {
namespace sc = skate3::scoring;
namespace net = skate3::online;

inline std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// Skate 2's trick tables (TrickDatabase + gScorableInfo as the Rust port's Skate 3 mode consults them).
class Skate2Tricks {
public:
    struct Lookup {
        bool valid = false;
        std::uint32_t index = 0;   // trick_index
        std::int32_t type = 0;     // TrickType
        std::uint64_t key = 0;     // trick_attrib_key
        std::int32_t scorable = -1; // the host scorable id
    };

    // The Skate 2 db.big: from SKATE2_DATA (a folder holding data/db/db.big, or the file), else a "skate 2 data" folder
    // beside the working folder or one of its parents.
    static std::optional<std::filesystem::path> find_db_big() {
        namespace fs = std::filesystem;
        std::error_code ec;
        const auto usable = [&](const fs::path& p) { return skate3::io::is_regular_file(p, ec); };
        // the Skate 2 data as the game finds it (a folder, or the Skate 2 disc image mounted in place): an .iso in SKATE2_DATA is
        // no db.big itself
        if (const auto data = skate3::assets::find_skate2_data(); data && usable(*data / "db" / "db.big")) return *data / "db" / "db.big";
#pragma warning(suppress : 4996)
        if (const char* env = std::getenv("SKATE2_DATA"); env && *env) {
            const fs::path p(env);
            for (const auto& c : {p, p / "db.big", p / "db" / "db.big", p / "data" / "db" / "db.big"})
                if (usable(c)) return c;
        }
        fs::path dir = fs::current_path(ec);
        for (int up = 0; up < 6 && !dir.empty(); ++up) {
            const fs::path c = dir / "skate 2 data" / "data" / "db" / "db.big";
            if (usable(c)) return c;
            if (dir == dir.parent_path()) break;
            dir = dir.parent_path();
        }
        return std::nullopt;
    }

    // Reads Skate 2's scoring_trick collections. False (and `why`) when the data is missing or unreadable.
    bool load(const std::filesystem::path& db_big, std::string& why) {
        loaded_ = false;
        try {
            skate3::io::ifstream in(db_big, std::ios::binary);
            if (!in) {
                why = "cannot open " + db_big.string();
                return false;
            }
            const std::vector<std::uint8_t> big((std::istreambuf_iterator<char>(in)), {});
            const auto be = [&](std::size_t o) -> std::uint32_t {
                if (o + 4 > big.size()) throw std::runtime_error("truncated BIG4 archive");
                return (std::uint32_t{big[o]} << 24) | (std::uint32_t{big[o + 1]} << 16) | (std::uint32_t{big[o + 2]} << 8) | big[o + 3];
            };
            if (big.size() < 16 || big[0] != 'B' || big[1] != 'I' || big[2] != 'G' || big[3] != '4') {
                why = db_big.string() + " is not a BIG4 archive";
                return false;
            }
            std::map<std::string, std::span<const std::uint8_t>> files;
            std::size_t at = 16;
            for (std::uint32_t i = 0, n = be(8); i < n && at < big.size(); ++i) {
                const std::uint32_t offset = be(at), size = be(at + 4);
                at += 8;
                std::string name;
                while (at < big.size() && big[at]) name.push_back(static_cast<char>(big[at++]));
                ++at;
                if (std::size_t(offset) + size <= big.size()) files[lower(name)] = std::span<const std::uint8_t>(big.data() + offset, size);
            }
            const std::string sep(1, '\\');
            const auto vlt = files.find("data" + sep + "db" + sep + "skater.vlt"), bin = files.find("data" + sep + "db" + sep + "skater.bin");
            if (vlt == files.end() || bin == files.end()) {
                why = "no data/db/skater.vlt + .bin in " + db_big.string();
                return false;
            }
            const auto db = skate3::assets::AttribDatabase::load(vlt->second, bin->second, vlt->second, bin->second);
            const std::uint64_t trick_class = skate3::assets::attrib_hash64("scoring_trick");
            const std::uint64_t id_field = skate3::assets::attrib_hash64("ScorableID"), type_field = skate3::assets::attrib_hash64("TrickType");
            std::set<std::uint64_t> parents;
            std::vector<std::uint64_t> keys;
            tricks_.clear();
            types_by_id_.clear();
            std::int32_t max_id = -1;
            for (const auto& c : db.collections()) {
                if (c.class_key != trick_class) continue;
                Trick t;
                if (const auto r = db.resolve_field(c, id_field); r && r->value) t.scorable = r->value->as_int32();
                if (const auto r = db.resolve_field(c, type_field); r && r->value) t.type = r->value->as_int32();
                tricks_[c.key] = t;
                keys.push_back(c.key);
                if (c.parent) parents.insert(c.parent);
                max_id = std::max(max_id, t.scorable);
                if (t.scorable >= 0 && !types_by_id_.contains(t.scorable)) types_by_id_[t.scorable] = t.type;
            }
            std::sort(keys.begin(), keys.end());
            leaves_.clear();
            leaf_index_.clear();
            for (const std::uint64_t k : keys)
                if (!parents.contains(k)) {
                    leaf_index_[k] = static_cast<std::uint32_t>(leaves_.size());
                    leaves_.push_back(k);
                }
            if (leaves_.empty() || max_id < 0) {
                why = "no scoring_trick collections in " + db_big.string();
                return false;
            }
            scorable_count_ = max_id + 1;
            loaded_ = true;
            return true;
        } catch (const std::exception& e) {
            why = e.what();
            return false;
        }
    }
    bool loaded() const { return loaded_; }
    std::size_t trick_count() const { return leaves_.size(); }
    std::int32_t scorable_count() const { return scorable_count_; }

    // skate3_catalog.rs host_id: a TU3 scorable's id in the Rust port's catalog.
    std::int32_t host_id(const sc::ScorableCatalog& tu3, int tu3_id) const {
        const auto* info = tu3.info(tu3_id);
        if (!info) return -1;
        if (!loaded_) return tu3_id;
        const auto it = tricks_.find(skate3::assets::attrib_hash64(lower(info->name)));
        return it != tricks_.end() && it->second.scorable >= 0 ? it->second.scorable : scorable_count_ + tu3_id;
    }
    // The catalog's trick type of a host scorable id.
    std::int32_t host_type(const sc::ScorableCatalog& tu3, std::int32_t host) const {
        if (!loaded_) {
            const auto* info = tu3.info(host);
            return info ? static_cast<std::int32_t>(info->type) : 0;
        }
        if (host < 0) return 0;
        if (host < scorable_count_) {
            const auto it = types_by_id_.find(host);
            return it == types_by_id_.end() ? 0 : it->second;
        }
        const auto* info = tu3.info(host - scorable_count_);
        return info ? static_cast<std::int32_t>(info->type) : 0;
    }
    // TrickDatabase::lookup(name) in Skate 3 physics mode (database.rs): Skate 2's leaf collection of that name, else a
    // Skate 3-only scorable of that name (index past Skate 2's tricks), else invalid.
    Lookup lookup(const sc::ScorableCatalog& tu3, std::string_view name) const {
        Lookup out;
        const std::string low = lower(name);
        if (!loaded_) { // the numbering before Skate 2 data: the TU3 scorable id
            const auto id = tu3.find(low);
            const auto* info = tu3.info(id);
            out.valid = true;
            out.index = info ? static_cast<std::uint32_t>(info->id) : 0u;
            out.type = info ? static_cast<std::int32_t>(info->type) : 0;
            out.key = skate3::assets::attrib_hash64(low);
            out.scorable = info ? info->id : -1;
            return out;
        }
        const std::uint64_t key = skate3::assets::attrib_hash64(low);
        if (const auto it = leaf_index_.find(key); it != leaf_index_.end()) {
            const Trick& t = tricks_.at(key);
            out.valid = true;
            out.index = it->second;
            out.type = t.type;
            out.key = key;
            out.scorable = t.scorable;
            return out;
        }
        for (int id = 0; id < sc::kScorableCount; ++id) {
            const auto* info = tu3.info(id);
            if (!info || lower(info->name) != low) continue;
            if (host_id(tu3, id) < scorable_count_) break; // a Skate 2 scorable without a Skate 2 record: invalid
            out.valid = true;
            out.index = static_cast<std::uint32_t>(leaves_.size()) + static_cast<std::uint32_t>(id);
            out.type = static_cast<std::int32_t>(info->type);
            out.key = skate3::assets::attrib_hash64(info->name);
            out.scorable = scorable_count_ + id;
            break;
        }
        return out;
    }
    // lookup_id: by the host catalog's name of a TU3 scorable.
    Lookup lookup_id(const sc::ScorableCatalog& tu3, int tu3_id) const {
        const auto* info = tu3.info(tu3_id);
        return info ? lookup(tu3, info->name) : Lookup{};
    }
    // lookup_index(index).trick_type, 0 when the index names no trick.
    std::int32_t index_type(const sc::ScorableCatalog& tu3, std::int32_t index) const {
        if (index < 0) return 0;
        if (!loaded_) {
            const auto* info = tu3.info(index);
            return info ? static_cast<std::int32_t>(info->type) : 0;
        }
        if (static_cast<std::size_t>(index) < leaves_.size()) return tricks_.at(leaves_[static_cast<std::size_t>(index)]).type;
        const int id = index - static_cast<int>(leaves_.size());
        const auto* info = tu3.info(id);
        return info && host_id(tu3, id) >= scorable_count_ ? static_cast<std::int32_t>(info->type) : 0;
    }
    // What a trick index names (lookup_index): a Skate 2 leaf collection's Vault key, else (past Skate 2's tricks, or with no
    // Skate 2 data) the TU3 scorable id of index_scorable.
    std::optional<std::uint64_t> index_key(std::int32_t index) const {
        if (!loaded_ || index < 0 || static_cast<std::size_t>(index) >= leaves_.size()) return std::nullopt;
        return leaves_[static_cast<std::size_t>(index)];
    }
    std::int32_t index_scorable(std::int32_t index) const { return loaded_ ? index - static_cast<std::int32_t>(leaves_.size()) : index; }
    // The ScoreModule's pattern numbering (Sequence::AddScorable: lookup_id(id).trick_index, info(id).trick_type). The
    // tables are shared with the module, so they outlive the round that loaded them.
    static sc::TrickIndexer indexer(std::shared_ptr<const Skate2Tricks> tables, const sc::ScorableCatalog* tu3) {
        sc::TrickIndexer ix;
        if (!tables || !tu3) return ix;
        ix.index = [tables, tu3](sc::ScorableId id) {
            const auto l = tables->lookup_id(*tu3, id);
            return l.valid ? static_cast<std::int32_t>(l.index) : -1;
        };
        ix.kind = [tables, tu3](sc::ScorableId id) { return tables->host_type(*tu3, tables->host_id(*tu3, id)); };
        ix.index_kind = [tables, tu3](std::int32_t index) { return tables->index_type(*tu3, index); };
        return ix;
    }

private:
    struct Trick {
        std::int32_t scorable = -1, type = 0;
    };
    bool loaded_ = false;
    std::map<std::uint64_t, Trick> tricks_;
    std::map<std::int32_t, std::int32_t> types_by_id_;
    std::vector<std::uint64_t> leaves_;
    std::map<std::uint64_t, std::uint32_t> leaf_index_;
    std::int32_t scorable_count_ = 0;
};

// Builds the local skater's MissionFrame tick by tick (the state a frame keeps between ticks lives here).
class FrameBuilder {
public:
    std::shared_ptr<Skate2Tricks> skate2 = std::make_shared<Skate2Tricks>();
    const sc::ScorableCatalog* catalog = nullptr; // the TU3 scorable table (score feed)

    // A script teleport of the local skater was requested (the move went to the physics): is_teleport_finished waits
    // for the Teleport state it causes to end (S3P completed_teleport), or 30 ticks when none shows.
    void teleport_requested() {
        awaiting_teleport_ = true;
        awaiting_ticks_ = 0;
        teleport_seen_ = false;
    }

    net::MissionFrame build(const party_play::Tick& t, int player) {
        using sc::CollectorState;
        using sc::FilteredState;
        net::MissionFrame f;
        f.player = player;
        f.local = true;
        f.current_air_initial_scorable = -1;
        f.current_gesture = net::GESTURE_NONE;
        f.filtered_grind_pathed_guid = f.filtered_grind_local_guid = ~0ull;
        const sc::ScoreState* s = t.physics ? t.score : nullptr;
        const bool stepped = t.events != nullptr;
        const FilteredState filtered = s ? s->online.filtered : FilteredState::other;
        const std::uint32_t category = t.physical_state / 100u;

        // The tester's points: the skeleton root, between the toes while wiping out (category 300); Neck1; the COM.
        if (t.physics && t.points_valid) {
            if (category == 3u)
                for (std::size_t k = 0; k < 3; ++k) f.tester_base[k] = std::fma(t.right_toe[k] - t.left_toe[k], 0.5f, t.left_toe[k]);
            else f.tester_base = t.root;
            f.tester_top = t.neck;
            f.tester_centre_of_mass = t.centre_of_mass;
        } else {
            f.tester_base = t.position;
            f.tester_top = {t.position[0], t.position[1] + 1.7f, t.position[2]};
            f.tester_centre_of_mass = {t.position[0], t.position[1] + 0.9f, t.position[2]};
        }
        f.position = f.tester_base;
        f.teleporting = s && filtered == FilteredState::teleport;
        f.tester_valid = s ? !f.teleporting : t.valid;
        // A script teleport: finished on the first tick after the Teleport state it caused (one tick); an automatic one
        // (a bail's recovery) likewise when its Teleport state ends.
        bool finished = false;
        if (std::exchange(teleport_request_, false)) teleport_requested();
        if (awaiting_teleport_) {
            ++awaiting_ticks_;
            if (f.teleporting) teleport_seen_ = true;
            else if (teleport_seen_ || !s || awaiting_ticks_ > 30) {
                finished = true;
                awaiting_teleport_ = false;
            }
        } else if (was_teleporting_ && !f.teleporting) finished = true;
        was_teleporting_ = f.teleporting;
        f.is_teleport_finished = finished;

        f.is_regular_stance = t.physics ? t.regular_stance : true;
        f.is_riding_fakie = t.riding_fakie;
        f.is_riding_switch = t.riding_switch;
        f.anim_trick_bits = t.anim_trick_bits;
        // Speeds (BoardMotionOutput): |deck velocity|, and without its part along the ground normal.
        {
            const auto& v = t.deck_velocity;
            const auto& n = t.ground_normal;
            f.deck_speed = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            const float along = v[0] * n[0] + v[1] * n[1] + v[2] * n[2];
            const float gx = v[0] - n[0] * along, gy = v[1] - n[1] * along, gz = v[2] - n[2] * along;
            f.surface_speed = std::sqrt(gx * gx + gy * gy + gz * gz);
        }
        f.skateboard_airborne = t.physics ? category == 2u && t.wheels_in_contact == 0 : t.in_air;
        f.is_grabbing_object = t.grabbing_object;

        // The wipeout (WipeoutState and the TU3 WipeoutScorer's bail-in-progress rule).
        f.physics_requested_teleport = t.wipeout_state && t.wipeout_request_teleport;
        // HOST: a physics respawn (Tick::physics_respawn: an out-of-bounds floor or a long fall, Teleporting 702 with no wipeout)
        // is a bail for the round: wiping out while it lasts, a wipeout pulse when it starts, wipeoutover when it ends.
        const bool respawn_started = t.physics_respawn && !was_respawn_;
        was_respawn_ = t.physics_respawn;
        f.wiping_out = (s ? filtered == FilteredState::wipeout : t.wiping_out) || t.physics_respawn;
        const bool wiping = (s ? filtered == FilteredState::wipeout && !(t.wipeout_state && t.wipeout_countdown) && !f.physics_requested_teleport : t.wiping_out)
                            || t.physics_respawn;
        f.hom_bail_in_progress = wiping;
        f.hom_bail_completed = was_wiping_ && !wiping;
        was_wiping_ = wiping;
        f.is_wipeout_teleport_pending = t.wipeout_state && t.wipeout_teleport_pending;
        if (t.wipeout_state) time_until_teleport_ = t.wipeout_time_until_teleport;
        f.time_until_wipeout_teleport = time_until_teleport_;
        if (wiping && t.hom_bone_score) hom_ = held_hom_ = *t.hom_bone_score;
        f.hom_score = wiping || f.hom_bail_completed ? hom_ : 0u; // the bail's Hall of Meat score: bone + bonus (main.cpp, hom_bail.hpp)
        if (!wiping && !f.hom_bail_completed) hom_ = 0;
        for (int k = 0; k < t.bones_broken && k < 25; ++k) f.hom_bail.bone_damage_levels[static_cast<std::size_t>(k)] = 2; // BreakPart

        if (!s) { // no ScoreModule: the old event reading
            legacy(t, f);
            if (respawn_started) f.just_wiped_out = true;
            return f;
        }
        const auto& o = s->online;
        f.is_in_state_air = s->collector == CollectorState::air;
        f.is_in_state_grinding = s->collector == CollectorState::grind;
        f.is_in_state_ground = s->collector == CollectorState::ground;
        f.filtered_grinding = filtered == FilteredState::grind;
        if (f.filtered_grinding) {
            f.filtered_grind_pathed_guid = t.grind_pathed_guid;
            f.filtered_grind_local_guid = t.grind_local_guid;
            if (t.grind_pathed_guid != ~0ull || t.grind_local_guid != ~0ull) grind_guids_ = {t.grind_pathed_guid, t.grind_local_guid};
        }
        f.in_sequence = s->in_sequence;
        f.current_pattern_matches = o.current_pattern_matches;
        f.is_onboard_or_hippy_jumping = o.is_onboard_or_hippy_jumping;
        f.was_onboard_or_hippy_jumping = o.was_onboard_or_hippy_jumping;
        f.is_offboard_and_not_hippy_jumping = o.is_offboard_and_not_hippy_jumping;
        f.was_offboard_and_not_hippy_jumping = o.was_offboard_and_not_hippy_jumping;
        f.manual_length = s->manual_length;
        f.manual_time = s->manual_time;
        f.in_a_current_trick = !o.active_tricks.empty();
        for (const sc::ScorableId id : o.active_tricks) {
            f.active_tricks.emplace_back(true, host(id));
            f.active_trick_types.push_back(catalog ? skate2->host_type(*catalog, host(id)) : 0);
        }
        if (f.is_in_state_air && o.current_air_initial != sc::kInvalidId) f.current_air_initial_scorable = host(o.current_air_initial);
        if (!stepped) { // the module did not step: no pulses (Scoring2 is cleared every tick)
            if (!f.is_in_state_air) f.current_air_initial_scorable = -1;
            f.just_wiped_out = respawn_started;
            return f;
        }
        f.just_wiped_out = s->hud.just_entered_wipeout || respawn_started;
        f.sequence_begun = s->hud.sequence_begun;
        f.banked_point_change = o.banked_point_change;
        if (o.sequence_completed) {
            net::FinishedSequence q;
            q.score = o.finished_sequence_score;
            q.start_visual_tick = q.start_sim_tick = o.finished_start_tick; // HOST: the module's tick stands for the visual tick
            q.replay_start_frame = 0;
            q.trick_count = o.finished_trick_count;
            q.stored_trick_count = o.finished_stored_trick_count;
            q.successfully = o.sequence_completed_successfully;
            f.sequence_completed = q;
            f.finished_sequence_score = o.finished_sequence_score;
            f.finished_pattern_matches = o.finished_pattern_matches;
            f.trick_types_in_completed_sequence = o.trick_types_in_completed_sequence;
            f.sequence_completed_successfully = o.sequence_completed_successfully;
        }
        if (o.air_finished) {
            const auto& a = *o.air_finished;
            net::FinishedAir air;
            air.landed_successfully = a.landed_successfully;
            air.landing_was_sketchy = a.landing_was_sketchy;
            air.first_scorable_id = a.first == sc::kInvalidId ? -1 : host(a.first);
            air.player_spin180_count = a.spin180;
            air.started_switched = a.started_switched;
            air.grab_occured = a.grab_occured;
            air.tweak_occured = a.tweak_occured;
            air.in_air_frames = a.in_air_frames;
            air.height_to_peak = a.height_to_peak;
            air.horizontal_distance = a.horizontal_distance;
            air.grab_time = a.grab_time;
            air.player_num_flips = a.num_flips;
            f.finished_air = air;
        }
        for (const auto& e : *t.events) {
            using sc::EventType;
            if (e.type == EventType::trick_ended && f.tricks_ended.size() < 4) {
                net::EndedTrick trick;
                Skate2Tricks::Lookup l;
                if (catalog && skate2->loaded()) l = skate2->lookup(*catalog, e.name);
                else { // no Skate 2 data: the TU3 scorable id
                    const auto* info = catalog ? catalog->info(e.id) : nullptr;
                    l.valid = true;
                    l.index = static_cast<std::uint32_t>(std::max(0, static_cast<int>(e.id)));
                    l.type = info ? static_cast<std::int32_t>(info->type) : 0;
                    l.key = skate3::assets::attrib_hash64(lower(e.name));
                }
                if (!l.valid) continue; // no record of that name: the Rust port's scorable is not valid and never ends
                trick.is_valid = true;
                trick.was_a_tap_trick = e.tap;
                trick.trick_index = l.index;
                trick.trick_type = l.type;
                trick.score = e.value;
                trick.started_switched = e.switched;
                trick.trick_attrib_key = l.key;
                f.tricks_ended.push_back(trick);
                ++tricks_reported;
            }
            if (e.type == EventType::metrics_finished) {
                const auto kind = static_cast<sc::MetricKind>(static_cast<int>(e.value));
                if (kind == sc::MetricKind::grind) {
                    f.finished_grind = net::FinishedGrind{s->finished.grind_length, grind_guids_[0], grind_guids_[1]};
                    f.finished_grind_length = s->finished.grind_length;
                    grind_guids_ = {~0ull, ~0ull};
                }
                if (kind == sc::MetricKind::manual) f.finished_manual = s->finished.manual_length;
                if (kind == sc::MetricKind::powerslide) f.finished_powerslide = s->finished.powerslide_length;
            }
        }
        return f;
    }

    // Trick.* natives on a host scorable id (as the frames carry it): its catalog trick type, and
    // GetTrickIndexFromScorableID (the scorable's name -> trick index, -1 when none). Without Skate 2 data the TU3 tables.
    std::int32_t trick_type(std::int32_t host_id) const {
        if (!catalog) return 0;
        return skate2->host_type(*catalog, host_id);
    }
    std::int32_t trick_index(std::int32_t host_id) const {
        if (!catalog || !skate2->loaded()) return host_id;
        const int tu3 = tu3_of(host_id);
        if (tu3 < 0) return -1;
        const auto l = skate2->lookup_id(*catalog, tu3);
        return l.valid ? static_cast<std::int32_t>(l.index) : -1;
    }
    // The TU3 scorable a host id names, -1 when none.
    int tu3_of(std::int32_t host_id) const {
        if (!catalog) return -1;
        if (!skate2->loaded()) return host_id;
        for (int id = 0; id < sc::kScorableCount; ++id)
            if (catalog->info(id) && skate2->host_id(*catalog, id) == host_id) return id;
        return -1;
    }
    // A script teleport's move went out (Host::teleport_player): taken up by the next build.
    void request_teleport() { teleport_request_ = true; }
    std::uint64_t tricks_reported = 0;
    // The last bail's Hall of Meat score, held after the bail (Trick.GetHOMScore of the local skater).
    std::uint32_t held_hom() const { return held_hom_; }

private:
    std::int32_t host(sc::ScorableId id) const { return catalog ? skate2->host_id(*catalog, id) : id; }
    // Without the ScoreModule's state (no score feed): the facts from the events as before.
    void legacy(const party_play::Tick& t, net::MissionFrame& f) {
        f.is_in_state_air = t.in_air;
        f.is_in_state_ground = !t.in_air && !t.wiping_out;
        if (!t.events) return;
        for (const auto& e : *t.events) {
            using sc::EventType;
            if (e.type == EventType::sequence_began) f.sequence_begun = true;
        }
        if (t.sequence_completed && t.sequence_points) {
            net::FinishedSequence q;
            q.score = static_cast<std::uint32_t>(std::max(0.f, *t.sequence_points));
            q.successfully = true;
            f.sequence_completed = q;
            f.finished_sequence_score = q.score;
            f.sequence_completed_successfully = true;
        }
    }

    bool teleport_request_ = false, awaiting_teleport_ = false, teleport_seen_ = false, was_teleporting_ = false, was_wiping_ = false, was_respawn_ = false;
    int awaiting_ticks_ = 0;
    float time_until_teleport_ = 0.f;
    std::uint32_t hom_ = 0, held_hom_ = 0;
    std::array<std::uint64_t, 2> grind_guids_{~0ull, ~0ull};
};

} // namespace online_facts
#endif
