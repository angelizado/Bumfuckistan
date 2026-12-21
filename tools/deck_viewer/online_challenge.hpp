// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== an online challenge round (research/ONLINE.md "Challenges"), on the Skate 2 Rust port's protocol
// (its docs/online/facts.md and session/online/online_challenge.rs).
//
// TU3's online challenges are lockstep: every console simulates every skater. The Rust port's are a lockstep of FACTS:
// each game simulates only its own skater and sends, tick by tick, what the challenge reads of it (a MissionFrame:
// skate3/online/facts.hpp); every game runs the whole challenge script for every player on those frames, in the same
// tick order, so turns, scores and results come out of the shared run and need no packets of their own. This host is
// that run for the port: TU3's challenge state graph (missions/ ChallengeRuntime, as Party Play runs it) with one seat
// per player, the local seat fed by the port's ScoreModule and the others by the network.
//
// What paces a round (Round::contributors there): before the first turn every player; in a turn-based challenge the
// player whose turn it is (the last one AI.RepositionAI moved with the camera) and any player being teleported. A
// player that paces sends its facts for every tick it produces; a tick of the challenge runs once the facts of every
// pacing player are in. The others stand at their last facts and send none.
//
// A round is shared with the Rust port's games (1-Up: the one type that runs Skate 3's own graph there), so the tick
// follows that port's rules, the Skate 2 engine's, not TU3's as Party Play has them: when the graph starts, the order a
// tick queues its messages in, when effects, HUD groups and presentations report (research/ONLINE.md "Against a
// Rust-port game"). RUN against the real Rust game 2026-11-15: a whole 1-Up game with every state change on the same
// tick. Do not move these toward TU3's timing: the other game has to see the same tick.
//
// HOST (labelled): the local MissionFrame is built from the ScoreModule's events as Party Play's messages are
// (party_play_host.hpp), the trigger tests use the deck position, scenes and highlight reels are not played, votes are
// not played.
#pragma once
#if defined(SKATE3_HAS_MISSIONS)
#include "skate3/assets/skate2_world.hpp" // ==== skate 2 world ==== skate2_world_location
#include "party_play_host.hpp"
#include "online_facts_frame.hpp"
#include "online_one_up_carry.hpp" // ==== online 0.3.7 1-Up join ====
#include "online_trigger_overlap.hpp"
#include "skate3/missions/skate2_challenge.hpp"
#include "skate3/online/facts.hpp"
#include "skate3/online/protocol.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <limits>
#include <set>

namespace online_challenge {
namespace sm = skate3::missions;
namespace sa = skate3::assets;
namespace net = skate3::online;
using V = sm::ChallengeValue;
using Matrix = party_play::Matrix;

// Sk8::Random::RandValue 0x82A6DBC8 as the Rust port has it (math/native_skater_random.rs): six words seeded from the
// round's seed, an add-with-carry chain. Every game draws the same numbers in the same order.
struct RoundRandom {
    std::array<std::uint32_t, 6> values{};
    void seed(std::uint32_t seed) {
        static constexpr std::array<std::uint32_t, 6> initial{0xf22d0e56u, 0x883126e9u, 0xc624dd2fu, 0x0702c49cu, 0x9e353f7du, 0x6fdf3b64u};
        for (std::size_t i = 0; i < 6; ++i) values[i] = seed + initial[i];
    }
    std::uint32_t next() {
        const std::uint32_t last = values[5], fourth = values[4];
        std::uint32_t sum = fourth + last;
        const std::uint32_t carry = sum < last || sum < fourth ? 1u : 0u;
        const std::uint32_t third = values[3];
        values[4] = sum;
        const std::uint32_t second = values[2], first = values[1];
        sum = third + sum + carry;
        const std::uint32_t head = values[0];
        values[3] = sum;
        const std::uint32_t next_second = second + sum + (sum < third ? 1u : 0u); // the native compares the final wrapped sum
        values[2] = next_second;
        const std::uint32_t next_first = first + next_second + (next_second < second ? 1u : 0u);
        values[1] = next_first;
        values[5] = last + 1;
        std::uint32_t result = head + next_first + (next_first < first ? 1u : 0u);
        values[0] = result;
        if (last == 0xffffffffu)
            for (int slot = 4; slot >= 1; --slot) {
                values[static_cast<std::size_t>(slot)] += 1;
                if (values[static_cast<std::size_t>(slot)] != 0) break;
                if (slot == 1) values[0] = ++result;
            }
        return result;
    }
    // Simulation::GetRandom(min, max): fmadds(word x (max - min), 2^-32, min).
    float range(float lo, float hi) {
        const float product = static_cast<float>(next()) * (hi - lo);
        return std::fma(product, std::bit_cast<float>(0x2f800000u), lo);
    }
};

// ==== online 0.3.6 ==== Infinite Rounds: a Spot Battle's NumRounds reads infinity (the Skate 2 Rust port's
// AttribHost::field_override), so no round is the last; the host's end sets it to 0 in the script's own table
// (pc_end_spot_battle_now), and the battle ends through its own last-round end.
class EndlessRounds final : public sm::ChallengeDataProvider {
public:
    explicit EndlessRounds(std::shared_ptr<const sm::ChallengeDataProvider> inner) : inner_(std::move(inner)) {}
    std::optional<sm::ChallengeValue> field(std::string_view name) const override {
        if (name == "NumRounds") return sm::ChallengeValue::number(std::numeric_limits<double>::infinity());
        return inner_->field(name);
    }

private:
    std::shared_ptr<const sm::ChallengeDataProvider> inner_;
};

class Host final : public sm::ChallengeGame {
public:
    // ---- the viewer's side (main.cpp)
    std::function<bool(const Matrix&, bool on_board)> teleport;         // location_teleport: the local skater
    std::function<const skate3::scoring::ScorableInfo*(int)> scorable;  // the TU3 scorable table (score feed catalog)
    std::function<std::string(int)> trick_label;
    std::function<std::string(int)> trick_hal_name;                      // its scoring_trick's HAL name (ABDHUDData), as party_play::Host
    std::function<std::string(int)> trick_art;                           // the gesture_item art of a trick's first input
    // ==== online facts ==== the local ScoreModule's pattern input (ChallengeScoring patterns, S.K.A.T.E.): slot 0..2, the
    // pattern to activate or nullptr to deactivate; taken up at the module's next step. The script side calls it.
    std::function<void(int slot, const skate3::scoring::Pattern* pattern)> pattern_input;
    // ==== online ==== A Skate 2 graph round's scenes (online_scenes.hpp): the length in seconds of a scene the Skate 2 port
    // plays at a Skate 3 spot (one of Skate 3's camera scenes that Skate 2 lacks), nullopt for any other, which goes as "no
    // scene". Unset: no scene plays.
    std::function<std::optional<float>(const std::string& scene)> scene_length;
    // ==== online ==== HOST test aid (--online-turn-trick PUSH:FLICK[:VOLUME], as the Rust game's
    // SKATE2_DIAGNOSTIC_TURN_TRICK): each time the round unpins the local skater, A held for `push` ticks, then a kickflip
    // (right stick down up to 30 ticks, then up-left 4 ticks) at tick `flick` after the unpin, or, with a volume (a
    // trigger's id as the data names it, hex), that many ticks after the skater entered it.
    struct TurnTrick {
        int push = 60, flick = 240;
        std::string volume;
    };
    void turn_trick(const TurnTrick& spec, std::uint16_t& buttons, std::int16_t& right_x, std::int16_t& right_y) const {
        if (pinned_ || unpinned_ticks_ < 0) return;
        if (unpinned_ticks_ < spec.push) buttons |= 0x1000; // A
        int ticks = unpinned_ticks_;
        if (!spec.volume.empty()) {
            const auto entered = entered_at_.find(spec.volume);
            if (entered == entered_at_.end()) return;
            ticks = sim_count_ - entered->second;
        }
        const int windup = std::min(spec.flick, 30);
        if (ticks >= spec.flick - windup && ticks < spec.flick) {
            right_x = 0;
            right_y = -32768;
        } else if (ticks >= spec.flick && ticks < spec.flick + 4) {
            right_x = -32768;
            right_y = 32767;
        }
    }
    // The simulation ticks since the round let the local skater go, -1 while it is pinned (the same test aids: SKATE3_ONLINE_TEST_BAIL).
    int own_turn_ticks() const { return pinned_ ? -1 : unpinned_ticks_; }
    // ==== barrier break ==== config.ini skate_barrier_break: Skate 2's rule for the local skater in a S.K.A.T.E. of TU3's graph
    // (see local_frame). Set before begin().
    bool barrier_break = false;
    // ==== Death Race ==== HOST test aid (--online-race-gates N): in run_heat the local skater is moved into the next volume of the course
    // every N simulation ticks (each leg's gates' GateVolume in order, then its SplitTimeTriggers: the finish), so a hidden game races to
    // the finish over the real trigger test and facts. 0 = off.
    int race_gate_every = 0;
    std::vector<std::string> log; // ONLINE_CHALLENGE lines for stdout
    std::string error;

    // One tick's facts of the local skater, for the server.
    struct OutFacts {
        std::uint32_t tick = 0, stint = 0;
        net::FactsNotes notes;
        net::Bytes data;
    };
    // The local game's result once its script finished (Online.OnlineChallengeComplete).
    struct Result {
        int ranking = 0, score = 0;
        float time = 0.f;
        int finish_reason = 1; // the row has its own (the 1-Up graph gives 0); 1 = a normal completion
        bool players_choice = false; // ==== online ==== a Skate 2 graph's 4th argument (Spot Battle / HoM vote winner)
    };

    // ==== online ==== The round runs a SKATE 2 state graph (missions/skate2_challenge.hpp: S.K.A.T.E., Spot Battle, Hall of
    // Meat of a Skate 3 game, shared with the Skate 2 Rust port's games, which run that graph on Skate 2's natives): the
    // runtime's skate2_rules, the Skate 2 natives (ChallengeGame::skate2_graph), the facts scope of the Skate 2 game type,
    // Rust's trigger tester, votes. Off (default): every other round runs exactly as before. Set before begin().
    void set_skate2_graph(bool on) { skate2_graph_ = on; }
    // ==== online 0.3.6 ==== (user 2026-11-24: "read the code changes plus extended rounds stuff"; the Skate 2 Rust port's
    // 0.3.6 online_challenge.rs / runtime.rs / script_fixes.rs; research/ONLINE.md "Extended rounds"). Before begin(): the host's
    // Challenge Options as the game had them at the load (every member hears them before it, so every console loads alike)
    // and the state a restarted Spot Battle starts from (ChallengeCarry, taken at the load).
    void set_online_options(bool infinite_rounds, std::uint32_t round_lock, std::vector<std::uint8_t> carry) {
        option_infinite_rounds_ = infinite_rounds;
        option_round_lock_ = round_lock;
        carry_bytes_ = std::move(carry);
    }
    // The round's user ids by player index (the carry names players by user id). Before begin().
    void set_users(std::vector<std::uint64_t> users) { users_ = std::move(users); }
    // ChallengeEnded: an Infinite Rounds battle still in play takes the end at the tick the next facts' notes name
    // (Round::host_ended): this game's facts say so until a tick counts it.
    void host_ended() {
        if (infinite_rounds_ && !ended_) end_pending_ = true;
    }
    // ChallengeJoining: a player waits to join this Spot Battle (online_challenge_joining): at the next countdown that would
    // start a turn the battle holds and its state goes to the server, which loads it again with the player in it.
    // ==== online 0.3.7 1-Up join ==== the same for a 1-Up on Skate 3's own graph (the 0.3.7 server tells a 1-Up's players too):
    // at the next setup_run that would set a run up the 1-Up holds and its state goes to the server.
    void joining() {
        join_wanted_ = true;
        if (running() && (spot_battle_join_ || one_up_join_)) carry_wanted_ = true;
    }
    // The held battle's state for the server (ClientMessage::Carry), once.
    std::optional<std::vector<std::uint8_t>> take_carry() { return std::exchange(carry_out_, std::nullopt); }
    // After load(), before begin(): the Skate 2 challenge's graph (skate2_port_graph) and `self` replace the Skate 3 game's,
    // and the round runs as a Skate 2 graph round.
    void use_skate2_challenge(sm::ChallengeGraphCode graph, std::shared_ptr<const sm::ChallengeDataProvider> data) {
        cumulative_ = cumulative_ || cumulative_of(data); // ==== demo files v2 ====
        graph_ = std::move(graph);
        self_ = std::move(data);
        skate2_graph_ = true;
    }
    // A vote (0 BAD, 1 OK, 2 GOOD, 3 SICK) of player `voter` (a remote's ServerMessage::Vote mapped to its index, or this
    // game's own press): carried in the notes of every facts packet this game sends until a tick consumes it (the Rust
    // port's Round::votes, online_challenge.rs 635-645 / 1672-1676).
    void vote(int voter, int score) {
        if (voter >= 0 && voter < static_cast<int>(net::MAX_PLAYERS)) pending_votes_[static_cast<std::uint8_t>(voter)] = score;
    }
    // The voting HUD shows (a vote is running and this game is not the votee).
    bool voting_shows() const {
        return context_ && context_->voting.initialized && context_->voting.in_voting && context_->voting.votee != local_;
    }
    // What a Skate 2 graph asks of the LOCAL skater's physics (the viewer applies them): pattern 0 (Skate.AddTrickTo...: the
    // set trick's index; nullopt = off), whether manuals connect lines, whether the HoM bail effect runs, and the wipeout cap
    // (the Rust port's TURN_BAIL_LIMIT 5.0 s for S.K.A.T.E., SPOT_BATTLE_BAIL_LIMIT 4.0 s for Spot Battle, none for HoM).
    std::optional<int> trick_pattern_index() const { return trick_pattern_; }
    bool manuals_connect() const { return manuals_connect_; }
    // ==== demo files v2 ==== what kind of spot it is, for a demo's label (as party_play::Host's): the challenge's manuals rule (false =
    // a "revert map", Library Exit) and a Session Spot's CumulativeScoring, as the challenge was loaded (a Skate 2 script's data
    // replaces `self` afterwards: its ContestCumulativeScoring counts too)
    std::optional<bool> manuals_rule() const { return manuals_rule_; }
    bool cumulative() const { return cumulative_; }
    bool hom_visuals_enabled() const { return hom_visuals_; }
    // Physics::IsScoringMultiplierActive for the local skater while the round runs: does a sequence score with the multiplier
    // (and count a line)? A Skate 2 graph (the Rust port's challenge/system.rs, Skate 2's 0x827accc8): off for OwnTheSpot (and
    // Photo, BestTrick, MegaRamp, CreateASpot, which are not played online), on for the rest. A TU3 graph (0x82761548 outside a
    // contest) reads the challenge's own setting (key 0xCB837EEF50958FBB): false in the 1-Ups' data (the Rust port's reading
    // of it), and the user's retail capture of a Session Spot Spot Battle shows no multiplier through an 11 trick sequence.
    // HOST: the setting itself is not read; Spot Battle (53) and 1-Up (32) are off, every other type on.
    bool multiplier_active() const { return challenge_.type != 53 && challenge_.type != 9 && challenge_.type != 32; } // ==== skate 2 world ==== 9: Skate 2's own Own the Spot
    std::optional<float> bail_limit_seconds() const {
        if (!skate2_graph_) return std::nullopt;
        if (challenge_.type == 4) return 5.0f;
        if (challenge_.type == 53 || challenge_.type == 9) return 4.0f; // ==== skate 2 world ==== 9: Skate 2's own Own the Spot
        return std::nullopt;
    }

    // The server's loading phase: the challenge's data, graph, locations and volumes (seconds: the game says Busy
    // meanwhile). False (and `error`) when the challenge cannot run here.
    bool load(const std::filesystem::path& db_big, const std::vector<std::filesystem::path>& dlc_bigs, const std::filesystem::path& content_dir, const std::string& challenge) {
        skate1_waiting_.clear();
        skate2_own_ = false; cut_.reset();
        try {
            db_ = std::make_unique<sm::ChallengeDatabase>(db_big, dlc_bigs);
            const auto base = party_play::base_challenge(challenge); // ==== Rock Blocks (Manual) ==== "<game>~manual" runs <game>
            const auto found = db_->challenge(std::string(base));
            if (!found) {
                error = "no challenge " + challenge + " in db.big";
                return false;
            }
            challenge_ = *found;
            index_ = sa::load_mission_spatial_index(content_dir, dlc_bigs);
            missions_big_ = content_dir / "missions.big";
            self_ = db_->data(challenge_);
            cumulative_ = cumulative_of(self_); // ==== demo files v2 ====
            graph_ = db_->graph(challenge_);
            const bool manual_variant = base.size() != challenge.size(); // (as party_play::Host: its own name and both rows' titles)
            for (const auto& v : party_play::kManualVariants)
                if (v.game == base) challenge_.title_id = manual_variant ? v.manual_title : v.revert_title;
            if (manual_variant) challenge_.name = challenge;
            manuals_rule_ = manual_variant ? std::optional<bool>(true) : db_->manuals_are_connectors(challenge_); // ==== manuals connect ==== (Library Exit: false)
            manual_boxes_.clear(); // ==== manual boxes ==== (as party_play::Host: not Rock Blocks' two rows)
            if (std::none_of(party_play::kManualVariants.begin(), party_play::kManualVariants.end(), [&](const party_play::ManualVariant& v) { return v.game == base; }))
                manual_boxes_ = db_->manual_boxes(challenge_);
            loaded_ = true;
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    // ==== custom maps ==== In place of load(), a custom map's box (online_play ChallengeInfo::custom; custom_party_play.hpp): the
    // retail game of its type (party_play::Host::custom_template, renamed to the box's id) with the box, its boundary and its markers
    // in place of the game's volumes and locations (Host::place_custom) and its own numbers over the record's (Host::custom_data), as
    // Party Play runs it. TU3's graph; scene_length stays unset, so the retail place's scene is not played.
    bool load_custom(const std::filesystem::path& db_big, const std::vector<std::filesystem::path>& dlc_bigs, const std::filesystem::path& content_dir,
                     const party_play::Host::Custom& custom) {
        try {
            db_ = std::make_unique<sm::ChallengeDatabase>(db_big, dlc_bigs);
            std::string why, retail;
            const auto found = party_play::Host::custom_template(*db_, custom, &why, &retail);
            if (!found) {
                error = why;
                return false;
            }
            challenge_ = *found;
            index_ = sa::load_mission_spatial_index(content_dir, dlc_bigs);
            self_ = party_play::Host::custom_data(db_->data(challenge_), custom);
            cumulative_ = cumulative_of(self_); // ==== demo files v2 ====
            graph_ = db_->graph(challenge_);
            manuals_rule_ = party_play::Host::custom_manuals_rule(custom); // ==== manuals connect ==== a plain Spot Battle box: false
            manual_boxes_.clear();
            log.push_back("ONLINE_CHALLENGE " + custom.id + (custom.id.starts_with("cc_") ? " (challenge pack)" : " (custom map)") + " runs on the retail game " + retail +
                          party_play::Host::custom_fields_text(custom) + "; " +
                          party_play::Host::place_custom(custom, *self_, challenge_.start_locator, index_).second);
            loaded_ = true;
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    // ==== Skate 1 Spot Battles ==== In place of load(), one of Skate 1's own Spot Battles in San Van (online_play ChallengeInfo::skate1,
    // "skate1_<id>"): as Party Play runs it (party_play_host.hpp), the retail Spot Battle (ots_dwtn_10_ol: TU3's graph) with the
    // battle's own data over it (skate1::SpotData: its rounds, turn time, attempt / waiting locators, score boxes, indicators) and its
    // volumes and locators (skate1::spatial). scene_length stays unset: the flythrough is not waited out.
    bool load_skate1(const std::filesystem::path& db_big, const std::vector<std::filesystem::path>& dlc_bigs, const std::string& challenge) {
        skate1_waiting_.clear();
        skate2_own_ = false; cut_.reset();
        try {
            if (!challenge.starts_with(party_play::skate1::prefix)) {
                error = challenge + " is not a Skate 1 Spot Battle";
                return false;
            }
            const auto battle = party_play::skate1::load(std::string_view(challenge).substr(party_play::skate1::prefix.size()));
            db_ = std::make_unique<sm::ChallengeDatabase>(db_big, dlc_bigs);
            const auto found = db_->challenge("ots_dwtn_10_ol");
            if (!found || found->type != 53 || found->graph != "spot_battle") {
                error = "a Skate 1 Spot Battle runs on the retail Spot Battle graph (ots_dwtn_10_ol), not found in db.big";
                return false;
            }
            challenge_ = *found;
            index_ = party_play::skate1::spatial(battle);
            self_ = std::make_shared<party_play::skate1::SpotData>(db_->data(challenge_), battle);
            cumulative_ = cumulative_of(self_); // ==== demo files v2 ====
            graph_ = db_->graph(challenge_);
            manuals_rule_.reset(); // ==== manuals connect ==== Skate 1's battles: the Session Spot record it runs on sets none
            manual_boxes_.clear();
            challenge_.name = challenge;
            challenge_.title_id = party_play::skate1::title(battle);
            challenge_.start_locator = battle.attempt_locator;
            challenge_.world = std::string(sa::kSkate1WorldStem);
            skate1_waiting_ = battle.observer_locator; // ==== Skate 1 Spot Battles ==== the sync points' place (resume_sync)
            log.push_back("ONLINE_CHALLENGE " + challenge + " (Skate 1, San Van) runs on the retail Spot Battle: " + std::to_string(*battle.rounds) +
                          " rounds, " + std::to_string(*battle.time_limit) + " seconds a turn");
            loaded_ = true;
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    // ==== online ==== After load(), for a game shared with the Skate 2 port (online_play ChallengeInfo::skate2): the challenge
    // that port runs for it, SKATE 2's graph over this Skate 3 game's data, built from the user's Skate 2 db.big
    // (missions/skate2_challenge.hpp). False (and `error`) when it cannot be built: the game then cannot play this round.
    bool load_skate2(std::shared_ptr<const sm::Skate2Database> skate2, const std::filesystem::path& db_big) {
        if (!loaded_ || !db_) {
            error = "the challenge is not loaded";
            return false;
        }
        try {
            std::string why;
            auto built = sm::build_skate2_online_challenge(std::move(skate2), *db_, db_big, challenge_.name, &why);
            if (!built) {
                error = "no Skate 2 script for " + challenge_.name + ": " + why;
                return false;
            }
            skate2_challenge_ = std::make_shared<sm::Skate2OnlineChallenge>(std::move(*built));
            // the runtime's skate2_rules give Skate 2's handler order: the adapter's reordering stays off
            use_skate2_challenge(sm::skate2_port_graph(*skate2_challenge_, false), skate2_challenge_->data);
            for (const auto& w : skate2_challenge_->warnings) log.push_back("ONLINE_CHALLENGE Skate 2 graft: " + w);
            log.push_back("ONLINE_CHALLENGE " + challenge_.name + " runs Skate 2's script (template " + skate2_challenge_->template_name + ", " +
                          std::to_string(skate2_challenge_->wrappers.size()) + " script fix group(s))");
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    // ==== skate 2 world ==== One of Skate 2's OWN online challenges at a San Vanelona spot (online_play ChallengeInfo::skate2_own,
    // research/SKATE2_WORLD.md "Online"), in place of load(): its own graph and records (missions/skate2_challenge.hpp
    // build_skate2_own_challenge, no graft), the trigger volumes and locators of Skate 2's missions.big hulls
    // (assets::load_mission_spatial_index over <Skate 2 data>/content, BIG4 read in place), then the world's locators: the global
    // locators of data/big/globallocators.big and the world stream's BAM_Sim.loc (the Rust port's world_location order: global
    // locators first). False (and `error`) when it cannot run here.
    bool load_skate2_own(std::shared_ptr<const sm::Skate2Database> skate2, const std::filesystem::path& skate2_data, const std::string& challenge) {
        skate1_waiting_.clear();
        skate2_own_ = true; cut_.reset(); // ==== Skate 2 timer cut ==== (local_frame)
        manual_boxes_.clear();
        try {
            std::string why;
            auto built = sm::build_skate2_own_challenge(std::move(skate2), challenge, &why);
            if (!built) {
                error = "no Skate 2 challenge " + challenge + ": " + why;
                return false;
            }
            skate2_challenge_ = std::make_shared<sm::Skate2OnlineChallenge>(std::move(*built));
            challenge_ = skate2_challenge_->skate3;
            auto spatial = party_play::skate2::spatial(skate2_data); // (shared with Party Play's Skate 2 games)
            index_ = std::move(spatial.index);
            missions_big_ = skate2_data / "content" / "missions.big";
            const std::size_t global_locators = spatial.global_locators, world_locators = spatial.world_locators;
            for (const auto& note : spatial.notes) log.push_back("ONLINE_CHALLENGE " + note);
            use_skate2_challenge(sm::skate2_port_graph(*skate2_challenge_, false), skate2_challenge_->data);
            loaded_ = true;
            for (const auto& w : skate2_challenge_->warnings) log.push_back("ONLINE_CHALLENGE Skate 2 challenge: " + w);
            for (const auto& w : index_.warnings) log.push_back("ONLINE_CHALLENGE Skate 2 missions: " + w);
            {
                std::string hulls;
                for (const auto& h : required_hulls()) hulls += " " + h;
                log.push_back("ONLINE_CHALLENGE Skate 2 set (RequiredChallengeHull):" + (hulls.empty() ? std::string(" none") : hulls));
            }
            log.push_back("ONLINE_CHALLENGE " + challenge_.name + " runs Skate 2's own script (graph " + challenge_.graph + ", type " + std::to_string(challenge_.type) +
                          ", parent " + skate2_challenge_->template_name + "); Skate 2 missions.big: " + std::to_string(index_.groups) + " hull groups, " +
                          std::to_string(index_.volumes.size()) + " trigger volumes; locators " + std::to_string(index_.locations.size()) + " (" +
                          std::to_string(global_locators) + " global, " + std::to_string(world_locators) + " BAM_Sim.loc)");
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    bool loaded() const { return loaded_; }
    const std::string& loaded_challenge() const { return challenge_.name; }
    // ==== skate 2 world ==== the round's RequiredChallengeHull groups (a Skate 2 challenge's own set, or the Skate 3 hulls a
    // shared game names), lower case and cut to 30 characters (the missions.big group folders): main.cpp shows the loaded ones while
    // the round runs, as Skate 2's cChallengeAssetManager loads them with the challenge (challenge/assets.rs).
    std::vector<std::string> required_hulls() const {
        std::vector<std::string> out;
        if (skate2_challenge_)
            for (std::string h : skate2_challenge_->hulls) {
                h = h.substr(0, 30);
                for (auto& c : h) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!h.empty()) out.push_back(std::move(h));
            }
        return out;
    }
    // ==== online facts ==== What the round's challenge reads of another player (facts.hpp FactsScope; the Rust port:
    // FactsScope::for_challenge_type(game type), ALL for a game that runs Skate 3's own graph, the 1-Up). Every game of the
    // round must use the same scope or no facts decode. Set before begin(); the default is ALL.
    void set_scope(net::FactsScope scope) {
        scope_ = scope;
        local_coder_ = net::FactsCoder(scope_);
        for (auto& s : seats_) s.coder = net::FactsCoder(scope_);
    }
    net::FactsScope scope() const { return scope_; }
    // The local skater's facts builder: its TU3 scorable table (set before the round) and Skate 2's trick tables
    // (online_facts_frame.hpp: the numbering the Rust port's Skate 3 mode sends tricks in).
    online_facts::FrameBuilder& facts() { return facts_; }

    // The Challenge reset: the round starts. `names` by player index (the reset's table), `local` this game's index in
    // it, `seed` the reset's (the script's random numbers, alike on every game).
    bool begin(const std::vector<std::string>& names, int local, std::uint32_t seed) {
        if (!loaded_) {
            error = "the challenge is not loaded";
            return false;
        }
        try {
            if (names.size() < 1 || names.size() > net::MAX_PLAYERS || local < 0 || local >= static_cast<int>(names.size())) {
                error = "bad player table";
                return false;
            }
            seats_.clear();
            seats_.resize(names.size());
            for (std::size_t i = 0; i < names.size(); ++i) seats_[i].name = names[i];
            if (skate2_graph_) {
                // The Rust port's start_online_round: a Skate 2 graph's facts go in its game type's scope (game_challenge_type
                // of the net type: S.K.A.T.E. 4, Own the Spot 9, Hall of Meat 31), both ways.
                const int s2_type = challenge_.type == 53 ? 9 : challenge_.type;
                scope_ = net::FactsScope::for_challenge_type(s2_type); // (the coders take it below)
                trick_pattern_.reset();
                manuals_connect_ = hom_visuals_ = true;
                pending_votes_.clear();
            } else {
                manuals_connect_ = manuals_rule_.value_or(true); // ==== manuals connect ==== the challenge's rule (TU3 8256C840)
                manual_in_ = false; // ==== manual boxes ==== the count starts at 0 (RunMainActivity)
                // Hall of Meat's bail visuals (its score over a bail) only in a Hall of Meat, as Party Play's context starts them (the
                // round set them on for every TU3 game: a revert map's Spot Battle showed a Hall of Meat score on each bail, 2026-12-06)
                hom_visuals_ = challenge_.type == 31 || challenge_.type == 33;
            }
            for (auto& s : seats_) s.coder = net::FactsCoder(scope_); // ==== online facts ==== the round's scope
            local_coder_ = net::FactsCoder(scope_);
            local_ = local;
            volumes_.clear();
            for (const char* f : {"SpotVolumes", "TurnBasedStartVolume", "ScoringBoundary", "ChallengeBoundary"})
                if (const auto v = self_->field(f)) {
                    if (v->kind == V::Kind::String && v->s != "0000000000000000") volumes_.insert(v->s);
                    for (const auto& i : v->items)
                        if (i.kind == V::Kind::String && i.s != "0000000000000000") volumes_.insert(i.s);
                }
            // ==== Death Race ==== the heats' volumes (a leg's SplitTimeTriggers, its gates' GateVolume, the heat's
            // RaceTerminateVolumes ...): every trigger volume id anywhere in the joined heat records.
            if (const auto heats = self_->field("RaceHeats")) {
                const std::function<void(const V&, int)> gather = [&](const V& v, int depth) {
                    if (v.kind == V::Kind::String) {
                        if (v.s.size() == 16 && v.s != "0000000000000000" && v.s.find_first_not_of("0123456789abcdef") == std::string::npos &&
                            index_.volumes.contains(std::stoull(v.s, nullptr, 16)))
                            volumes_.insert(v.s);
                        return;
                    }
                    if (depth <= 0) return;
                    for (const auto& item : v.items) gather(item, depth - 1);
                    for (const auto& [name, field] : v.fields) gather(field, depth - 1);
                };
                gather(*heats, 8);
            }
            if (skate2_graph_)
                for (const auto& vid : volumes_) { // the volumes the Rust trigger tester runs against, for comparing with that port
                    const auto it = index_.volumes.find(std::stoull(vid, nullptr, 16));
                    if (it == index_.volumes.end()) {
                        log.push_back("ONLINE_CHALLENGE volume 0x" + vid + " is not in the mission index");
                        continue;
                    }
                    const auto& v = it->second;
                    std::string line = "ONLINE_CHALLENGE volume 0x" + vid + " centre " + std::to_string(v.rows[3][0]) + " " + std::to_string(v.rows[3][1]) + " " + std::to_string(v.rows[3][2]) +
                                       " half " + std::to_string(v.half_extent[0]) + " " + std::to_string(v.half_extent[1]) + " " + std::to_string(v.half_extent[2]) + " fatness " + std::to_string(v.fatness) + " axes";
                    for (int k = 0; k < 3; ++k) line += " (" + std::to_string(v.rows[k][0]) + " " + std::to_string(v.rows[k][1]) + " " + std::to_string(v.rows[k][2]) + ")";
                    log.push_back(std::move(line));
                }
            race_course_.clear(); // ==== Death Race ==== the test aid's course (race_gate_every): the first heat's
            if (const auto heats = self_->field("RaceHeats"); heats && !heats->items.empty())
                if (const auto* legs = heats->items.front().get("Legs"))
                    for (const auto& leg : legs->items) {
                        if (const auto* gates = leg.get("Gates"))
                            for (const auto& gate : gates->items)
                                if (const auto* v = gate.get("GateVolume"); v && v->kind == V::Kind::String) race_course_.push_back(v->s);
                        if (const auto* splits = leg.get("SplitTimeTriggers"))
                            for (const auto& v : splits->items) if (v.kind == V::Kind::String) race_course_.push_back(v.s);
                    }
            race_entry_ = ~0ull;
            const auto off = self_->field("SpawnOffboard");
            spawn_on_board_ = !(off && off->truthy());
            // Turn-based: S.K.A.T.E. 4, Spot Battle 53 (and Own the Spot 9), Hall of Meat 31 / 33, 1-Up 32.
            turn_based_ = challenge_.type == 4 || challenge_.type == 9 || challenge_.type == 53 || challenge_.type == 31 || challenge_.type == 33 || challenge_.type == 32;
            one_up_ = challenge_.type == 32; // ==== CE 1-Up time limits ====
            stalled_out_.clear();
            random_.seed(seed);
            context_ = std::make_unique<sm::ChallengeContext>();
            context_->game_mode = 5; // Challenge.GameMode.OnlineChallenge
            context_->challenge_name = challenge_.name;
            context_->challenge_type = challenge_.type;
            // ==== online 0.3.6 ==== (start_online_round): Infinite Rounds is a Spot Battle's (Skate 2's script), Round Lock a
            // 1-Up's that runs Skate 3's own graph; a Spot Battle takes joiners in, and one loaded again for a joiner starts from
            // the carried state.
            spot_battle_join_ = skate2_graph_ && skate2_challenge_ && skate2_challenge_->net_type == net::challenge::OWN_THE_SPOT;
            sm::ChallengeGraphCode runtime_graph = graph_;
            // A Spot Battle on TU3's OWN graph (a Skate 3 spot without the Skate 2 script, a custom map's box, Skate 1's San Van;
            // user 2026-12-04: "custom maps need the infinite rounds thing too", "add infinite rounds to skate 3 maps too"): the
            // same end and join, the Rust port's sources over TU3's handlers of the same keys (sm::spot_battle_online_graph).
            if (!skate2_graph_ && challenge_.type == 53) {
                // ==== challenge packs end at the timer ==== (Smokey's sessions); Skate It's score attacks keep Skate 3's 2 s after it (user
                // 2026-12-19: "add the 2 second thing skate 3 has at the end of challenges")
                const bool cut_at_timer = challenge_.name.starts_with("cc_") && !challenge_.name.starts_with("cc_skateit_");
                if (auto joined = sm::spot_battle_online_graph(graph_, cut_at_timer)) {
                    runtime_graph = std::move(*joined);
                    spot_battle_join_ = true;
                } else {
                    log.push_back("ONLINE_CHALLENGE no countdown / setup / reset handlers in " + challenge_.graph + ": no Infinite Rounds or join in play");
                    // ==== QOL: the last run's two seconds ==== (the online graph has it; without that graph, the window alone)
                    if (auto window = sm::spot_battle_last_run_graph(graph_, cut_at_timer)) runtime_graph = std::move(*window);
                }
                log.push_back(cut_at_timer ? std::string("ONLINE_CHALLENGE a challenge pack's game: every run ends at its timer (no 2 s)")
                                           : std::string("ONLINE_CHALLENGE the last run's 2 s after the timer: ") + (sm::last_run_window() ? "on" : "off ([dev] last_run_window)"));
            }
            infinite_rounds_ = spot_battle_join_ && option_infinite_rounds_;
            ended_ = end_pending_ = end_due_ = end_taken_ = parked_ = false;
            carry_out_.reset();
            restore_.reset();
            round_lock_ = 0;
            one_up_join_ = false;
            if (!skate2_graph_ && challenge_.type == 32) {
                // ==== online 1-Up turn ==== the Rust port's corrections of Skate 3's own 1-Up graph, which every game of the
                // round runs (sm::one_up_online_graph): end_run's shorter wait after a failed run (since its 0.3.5) and the
                // host's Round Lock over setup_round (0 = off: the handler as shipped).
                // ==== online 0.3.7 1-Up join ==== and that port's join in play over setup_run / nis_overview / setup_round
                bool has_end_run = false, has_setup_round = false;
                if (auto fixed = sm::one_up_online_graph(graph_, &has_end_run, &has_setup_round, &one_up_join_)) runtime_graph = std::move(*fixed);
                else one_up_join_ = false;
                if (!has_end_run) log.push_back("ONLINE_CHALLENGE no end_run timerexpired handler in " + challenge_.graph + ": a failed run's wait is the game's own three seconds");
                if (!one_up_join_) log.push_back("ONLINE_CHALLENGE no setup_run / nis_overview / setup_round handlers in " + challenge_.graph + ": no join in play");
                if (option_round_lock_ >= 1 && option_round_lock_ <= net::option::MAX_ROUND_LOCK) {
                    if (has_setup_round) {
                        round_lock_ = option_round_lock_;
                        log.push_back("ONLINE_CHALLENGE the 1-Up's rounds are locked to round " + std::to_string(round_lock_));
                    } else {
                        log.push_back("ONLINE_CHALLENGE no setup_round handler in " + challenge_.graph + ": the round lock is not applied");
                    }
                }
            }
            carry_wanted_ = (spot_battle_join_ || one_up_join_) && join_wanted_;
            if (one_up_join_ && !carry_bytes_.empty()) { // ==== online 0.3.7 1-Up join ==== (start_online_round: a 1-Up's carry)
                if (const auto carry = net::decode_one_up_carry(carry_bytes_, users_)) {
                    restore_ = one_up_carry_to_script(*carry);
                    log.push_back("ONLINE_CHALLENGE the 1-Up goes on from start " + std::to_string(carry->start) + ", " + std::to_string(carry->alive.size()) + " players in it, " +
                                  std::to_string(carry->in_round.size()) + " in the round, " + std::to_string(carry->joined.size()) + " joined");
                } else {
                    log.push_back("ONLINE_CHALLENGE the 1-Up's carried state (" + std::to_string(carry_bytes_.size()) + " bytes) does not read: it starts at its first round");
                }
            }
            if (spot_battle_join_ && !carry_bytes_.empty()) {
                if (const auto carry = net::decode_carry(carry_bytes_, users_)) {
                    restore_ = carry_value(*carry);
                    log.push_back("ONLINE_CHALLENGE the battle goes on from round " + std::to_string(carry->round) + ", " + std::to_string(carry->played) + " of " +
                                  std::to_string(carry->order.size()) + " turns played");
                } else {
                    log.push_back("ONLINE_CHALLENGE the battle's carried state (" + std::to_string(carry_bytes_.size()) + " bytes) does not read: it starts at its first round");
                }
            }
            carry_bytes_.clear();
            if (infinite_rounds_) log.push_back("ONLINE_CHALLENGE Infinite Rounds: the battle has no last round");
            const std::shared_ptr<const sm::ChallengeDataProvider> runtime_self = infinite_rounds_ ? std::make_shared<EndlessRounds>(self_) : self_;
            runtime_ = std::make_unique<sm::ChallengeRuntime>(std::move(runtime_graph), runtime_self, challenge_.key);
            runtime_->skate2_rules = skate2_graph_; // ==== online ==== Skate 2 handler order and timer rules
            sm::register_challenge_natives(*runtime_, *this, *context_);
            // ==== online 0.3.6 ==== what the join and the round lock ask (missions/skate2_challenge.cpp kSpotBattleJoinSource /
            // kRoundLockSource): 1 the battle holds until the server loads it again, 2 a player waits to join (capture the state
            // here), 0 go on; the carried state of a restarted battle; the 1-Up's locked round.
            runtime_->add_native("Online", "SpotBattleHold", [this](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> {
                return {V::number(parked_ ? 1.0 : carry_wanted_ && !end_taken_ ? 2.0 : 0.0)};
            });
            runtime_->add_native("Online", "SpotBattleCarry", [this](sm::ChallengeRuntime&, std::span<const V> args) -> std::vector<V> {
                if (!args.empty()) spot_battle_carry(args[0]);
                return {};
            });
            runtime_->add_native("Online", "HasCarry", [this](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::boolean(restore_.has_value())}; });
            runtime_->add_native("Online", "TakeCarry", [this](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> {
                std::vector<V> out;
                if (restore_) out.push_back(std::move(*restore_));
                restore_.reset();
                return out;
            });
            runtime_->add_native("Online", "RoundLock", [this](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> { return {V::number(round_lock_)}; });
            // ==== online 0.3.7 1-Up join ==== (kOneUpJoinSource's setup_run wrapper) 1 the 1-Up holds until the server loads it
            // again, 2 a player waits to join (hand the state over), 0 go on; the state: true when it was one and is taken.
            runtime_->add_native("Online", "OneUpHold", [this](sm::ChallengeRuntime&, std::span<const V>) -> std::vector<V> {
                return {V::number(parked_ ? 1.0 : carry_wanted_ && one_up_join_ ? 2.0 : 0.0)};
            });
            runtime_->add_native("Online", "OneUpCarry", [this](sm::ChallengeRuntime&, std::span<const V> args) -> std::vector<V> {
                return {V::boolean(!args.empty() && one_up_carry(args[0]))};
            });
            drain();
            // As the Rust port runs a round (its challenge/system.rs flush, activity.rs start_main_challenge): the graph's
            // first state change waits in the queue for the first tick's flush; the game's own listeners hear a message
            // as the queue reaches it; effects and faded teleports follow the Skate 2 engine's tick rules.
            fades_.skate2_rules = true;
            tick_local_ = local_;
            runtime_->set_receiver([this](const std::string& message, const V& fields) { received(message, fields); });
            runtime_->start("initial", false);
            log.push_back("ONLINE_CHALLENGE started " + challenge_.name + " (graph " + challenge_.graph + ", type " + std::to_string(challenge_.type) + ") with " + std::to_string(seats_.size()) +
                          " players, local index " + std::to_string(local_) + ", seed " + std::to_string(seed) + (turn_based_ ? ", turn based" : "") +
                          (skate2_graph_ ? ", Skate 2 graph" : "") + (manuals_connect_ ? ", manuals keep a combo going" : ", manuals do not keep"));
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            runtime_.reset();
            return false;
        }
    }

    bool running() const { return runtime_ != nullptr; }
    // The server's final results are in: the round's ticks stop (the script and HUD stay as they are until the lobby).
    void stop() {
        stopped_ = true;
        if (trick_pattern_) trick_pattern(false, -1); // ==== online ==== the round is over: the local matcher's pattern 0 off
    }
    sm::ChallengeContext& context() { return *context_; }
    sm::ChallengeRuntime& runtime() { return *runtime_; }
    const sm::ChallengeDatabase::Challenge& challenge() const { return challenge_; }
    bool pinned() const { return pinned_; }
    // ==== Skate 2 finished ==== (user 2026-12-12: "make so still be able to control player in skate 2 finished, still dont count points
    // tho") a Skate 2 round's local skater pinned again after its run (the run over, waiting for the others; not in a turn-based game,
    // whose next turn moves it) is the player's to skate: main.cpp does not hold it, and local_frame sends the round its standing facts
    // from the pin, so nothing it does scores. Ends when it is unpinned (a new run) or the round moves it.
    bool finished_free() const { return finished_free_; }
    float effect_fade() const { return fades_.effect_amount(); }
    float oob_amount() const { return fades_.oob_amount(); } // the out-of-bounds static (ChallengeFades::oob_amount)
    float loading_fade() const { return fades_.loading_alpha(); }
    bool finished() const { return context_ && context_->challenge_completed; }
    int local() const { return local_; }
    // ==== session marker ==== the round's marker requests (teleport_player / session_marker), each taken once. HOST (user 2026-12-01:
    // "challenges dont set marker on spawn, including online"): every teleport that puts this game's skater at the round's start asks for
    // the marker there too, not only a Skate 3 RepositionAI with repositionMarker (Skate 2's online graphs, which this port runs, never pass
    // it: their fourth argument is a location).
    bool take_marker_spawn() { return std::exchange(marker_spawn_request_, false); }
    bool take_marker_set() { return std::exchange(marker_set_request_, false); }
    bool take_marker_clear() { return std::exchange(marker_clear_request_, false); }
    std::uint32_t processed() const { return processed_; }
    // The scene this game is counting (start_scene), for the picture (nis_show.hpp): its name, its length and how much of it
    // has run in simulation ticks, and a number that changes with every scene started. Read only: the round does not depend on it.
    struct SceneView {
        std::string name;
        int total = 0, elapsed = 0;
        std::uint32_t serial = 0;
    };
    std::optional<SceneView> scene_view() const {
        if (scene_ticks_ <= 0) return std::nullopt;
        return SceneView{scene_name_, scene_total_, scene_total_ - scene_ticks_, scene_serial_};
    }
    // How many simulation ticks the round has waited at its next tick for another player's facts.
    int waiting_ticks() const { return waiting_; }
    // ==== online 1-Up turn ==== How many ticks this game's own play is ahead of the round's ticks in a turn-based round (the
    // round runs behind this game's facts while it also waits on another pacing player's): the HUD shows a run's timer that much
    // further on, so it reads zero when this skater's own time is up and not when the round gets there, as the Rust port's
    // TimerManager::display_lead (challenge/timers.rs display_time; its 3-2-1 shows the challenge's own time, as here).
    int display_lead() const {
        return runtime_ && !stopped_ && turn_based_ && paces(local_) && produced_ > processed_ ? static_cast<int>(produced_ - processed_) : 0;
    }
    const std::string& player_name_of(int index) const { return seats_[static_cast<std::size_t>(index)].name; }

    std::vector<OutFacts> take_outgoing() { return std::exchange(outgoing_, {}); }
    // Once per sync point the script reached (Online.OnlineChallengeRoundSyncPoint): its round, for the server. The round
    // waits there until the server says every game arrived (sync_released).
    std::optional<std::uint32_t> take_sync_point() {
        if (!sync_round_ || sync_told_) return std::nullopt;
        sync_told_ = true;
        return sync_round_;
    }
    // The server released a sync point: every game counts its ticks from the same new base (the Rust port's
    // base = sync points so far << 20) and the script hears onlinesynccomplete.
    void sync_released(std::uint32_t round) { released_.insert(round); } // taken up by the next simulation tick
    // Once: the local script's result (send Complete, and Results when every player completed).
    std::optional<Result> take_result() { return std::exchange(result_, std::nullopt); }

    // Another player's facts of one tick, in arrival order (the coder's state is the sender's whole round).
    void remote_facts(int index, std::uint32_t tick, std::uint32_t stint, const net::FactsNotes& notes, net::ByteSpan data) {
        if (index < 0 || index >= static_cast<int>(seats_.size()) || index == local_) return;
        Seat& seat = seats_[static_cast<std::size_t>(index)];
        auto frame = seat.coder.decode(data, index);
        if (!frame) {
            if (!seat.decode_failed) log.push_back("ONLINE_CHALLENGE facts of player " + std::to_string(index + 1) + " do not decode (tick " + std::to_string(tick) + "): its coder is out of step");
            seat.decode_failed = true;
            return;
        }
        if (notes.syncing) seat.syncing = std::make_pair(stint, tick);
        seat.frames[{stint, tick}] = Facts{std::move(*frame), notes};
        while (seat.frames.size() > 1800) seat.frames.erase(std::prev(seat.frames.end())); // the furthest ahead goes first
    }

    // A player left the challenge (or the game): it is disconnected at the first tick its facts are missing, or, when
    // it is not pacing, at the tick a pacing player's notes name it.
    void player_left(int index) {
        if (index < 0 || index >= static_cast<int>(seats_.size()) || index == local_) return;
        seats_[static_cast<std::size_t>(index)].left = true;
        pending_left_.push_back(static_cast<std::uint8_t>(index));
    }

    // One simulation tick of the local game: its skater's facts go out while it paces, and the round runs every tick
    // whose facts are in (at most four, catching up).
    void sim_tick(const party_play::Tick& t) {
        if (!runtime_ || stopped_) return;
        ++sim_count_; // the test aid's clock (turn_trick)
        if (pinned_) unpinned_ticks_ = -1;
        else if (++unpinned_ticks_ == 0) entered_at_.clear();
        // ==== online ==== the local scene ran its length: its end is logged, numbered as every game numbers its scene ends
        // (the Rust port's log_presentation: one counter for all NIS events)
        if (scene_ticks_ > 0 && --scene_ticks_ == 0) {
            const std::uint32_t seq = ++nis_seen_;
            if (seq > nis_delivered_) nis_log_.push_back({seq, 1, false});
            log.push_back("ONLINE_CHALLENGE scene ended here (event " + std::to_string(seq) + ")");
        }
        if (race_gate_every > 0 && teleport && !race_course_.empty() && runtime_->state() == "run_heat") { // ==== Death Race ==== HOST test aid
            if (race_entry_ != runtime_->state_entries()) { race_entry_ = runtime_->state_entries(); race_next_ = 0; race_clock_ = 0; }
            if (++race_clock_ % race_gate_every == 0 && race_next_ < race_course_.size()) {
                if (const auto it = index_.volumes.find(std::stoull(race_course_[race_next_], nullptr, 16)); it != index_.volumes.end()) {
                    Matrix m{};
                    m[0] = m[5] = m[10] = m[15] = 1.f;
                    for (int k = 0; k < 3; ++k) m[static_cast<std::size_t>(12 + k)] = it->second.rows[3][k];
                    teleport(m, true);
                    log.push_back("ONLINE_CHALLENGE test aid: local skater into race volume " + std::to_string(race_next_ + 1) + " of " + std::to_string(race_course_.size()) +
                                  " (0x" + race_course_[race_next_] + ")" + where(m));
                }
                ++race_next_;
            }
        }
        net::MissionFrame own = local_frame(t);
        if (sync_round_) { // at a sync point: no facts, no ticks, until the server releases it
            resume_sync();
            if (sync_round_) return;
        }
        if (paces(local_)) {
            const net::MissionFrame shared = scope_.shared(own);
            produce(shared);
            // HOST: a game that fell behind the others (a hitch, a slower clock) would hold every later tick back by that
            // much for the rest of the round, so it catches up: while every other pacing player's facts are well past its
            // own, its skater stands for one more tick (the same facts without their events).
            for (int extra = 0; extra < 3 && behind(); ++extra) produce(net::standing_frame(shared));
        }
        int ran = 0;
        while (ran < 4 && !sync_round_ && next_tick()) ++ran;
        if (!pinned_) run_lead_max_ = std::max(run_lead_max_, display_lead());
        waiting_ = ran ? 0 : waiting_ + 1;
        if (waiting_ == 240) log.push_back("ONLINE_CHALLENGE waiting at tick " + std::to_string(processed_) + " for another player's facts");
        // ==== CE 1-Up time limits ==== a 1-Up stuck on one player's facts goes on without them (kStallLimitTicks): taken as
        // having left, the player is disconnected at this tick (next_tick) and the script hears playerdisconnected.
        if (one_up_ && waiting_ >= kStallLimitTicks)
            if (const auto p = awaited()) {
                Seat& s = seats_[static_cast<std::size_t>(*p)];
                s.left = true; // no note of it in this game's facts: every game of the round decides it for itself, at this tick
                stalled_out_.push_back(s.name);
                log.push_back("ONLINE_CHALLENGE the round waited " + std::to_string(kStallLimitTicks / 60) + " s at tick " + std::to_string(processed_) + " for player " +
                              std::to_string(*p + 1) + "'s facts: it goes on without them");
                waiting_ = 0;
            }
    }
    // ==== CE 1-Up time limits ==== the remote player whose facts the round's next tick waits on (the first, as next_tick
    // looks); none at a sync point (the server's barrier) or once the tick can run.
    std::optional<int> awaited() const {
        if (!runtime_ || stopped_ || sync_round_) return std::nullopt;
        const std::uint32_t tick = processed_;
        for (int i = 0; i < player_count(); ++i) {
            const Seat& s = seats_[static_cast<std::size_t>(i)];
            if (i == local_ || s.disconnected || s.left || !paces(i)) continue;
            if (s.frames.contains({s.stint, tick})) continue;
            if (s.syncing && s.syncing->first == s.stint && s.syncing->second <= tick) continue;
            if (const auto later = s.frames.upper_bound({s.stint, tick}); later != s.frames.end() && later->first.first == s.stint) continue;
            return i;
        }
        return std::nullopt;
    }
    // The players the stall limit took out since the last call (their names), for the game's notice.
    std::vector<std::string> take_stalled_out() { return std::exchange(stalled_out_, {}); }

    // ---- sm::ChallengeGame
    int player_count() const override { return static_cast<int>(seats_.size()); }
    std::string player_name(int id) const override { return id >= 0 && id < player_count() ? seats_[static_cast<std::size_t>(id)].name : std::string(); }
    int input_player() const override { return local_; }
    // Online.SwitchCamera: the skater manager's local index (the view stays on this game's own skater: HOST). As the
    // Rust port has it (challenge/players.rs switch_camera, world.local_player): Online.GetLocalPlayerID answers that
    // index for the rest of the tick, and this game's own again from the next one.
    void set_input_player(int id) override { camera_player_ = tick_local_ = view_player_ = id; }
    // The player the view is on (TU3 SkaterManager::SetLocalIndex, "the camera's and HUD's skater"): the last one
    // Online.SwitchCamera named or a teleport took the camera to (AI.RepositionAI's setCamera, as its fade out ends), as
    // the Rust port follows it (online_challenge.rs online_switch_camera). This game's own skater until then. When it is
    // another player, the game shows that player's own camera (the frames carry it): spectating.
    int view_player() const { return view_player_ < 0 ? local_ : view_player_; }
    // ==== run end at real time ==== whether the turn in play is this game's own (main.cpp's game clock: the end of a run)
    bool local_turn() const { return turn_based_ && turn_ == local_; }
    // ==== online pose rate ==== (Wispp, SKATE3_ONLINE_POSE_RATE_FIX.md) the Rust port's Round::local_plays: this game's skater plays the
    // round now (its facts pace it), and Round::local_followed: Online.SwitchCamera last named this game's own player, so the others watch it.
    bool local_plays() const { return runtime_ && !sync_round_ && paces(local_); }
    bool local_followed() const { return camera_player_ == local_; }
    void set_active_player(int) override {}
    bool online() const override { return true; }
    int local_player() const override { return tick_local_; }
    bool player_disconnected(int id) const override { return id >= 0 && id < player_count() && seats_[static_cast<std::size_t>(id)].disconnected; }
    // Entity.DoesSkaterExist: a player with facts this tick (a disconnected one has none).
    bool skater_exists(int id) const override { return id >= 0 && id < player_count() && !seats_[static_cast<std::size_t>(id)].disconnected; }
    // HUD2.CreateGroup: hudloaded { GroupHash } on the next tick, before its flush (the Rust port's update_frontend); a
    // group that exists already, or one without components, reports nothing.
    void hud_group_created(sm::ChallengeRuntime&, const std::string&, double hash, std::size_t components, bool existed) override {
        if (!existed && components != 0) hud_loaded_.push_back(hash);
    }
    void online_round_sync_point(sm::ChallengeRuntime&, int round, const std::string& location) override {
        if (sync_round_) return;
        sync_round_ = static_cast<std::uint32_t>(std::max(0, round));
        sync_location_ = location;
        sync_told_ = false;
        log.push_back("ONLINE_CHALLENGE sync point " + std::to_string(round) + " at " + (location.empty() ? std::string("(no location)") : location) +
                      ", tick " + std::to_string(processed_));
    }
    int min_players_for_voting() const override { return 99; } // HOST: the voting HUD is not ported, so no round waits for votes
    // Online.OnlineChallengeComplete: (ranking, score, time, ...) or a table of rows { player, rank, score, time, ... } of
    // which this game reports its own.
    void online_challenge_complete(sm::ChallengeRuntime&, std::span<const V> a) override {
        Result r;
        const auto number = [](const V& v) { return v.kind == V::Kind::Number ? v.n : 0.0; };
        if (!a.empty() && a[0].kind == V::Kind::Table) {
            // The first row whose player is this game's own (ChallengeOnlineManager::GetLocalPlayerIndex). TU3 sends every row;
            // each game here reports its own. The Rust port picks world.local_player, which an Online.SwitchCamera earlier in the
            // tick moves to the player the camera follows: a script that switched the camera in the tick it completed would
            // report that player's row as this game's (not seen in a run; the leaderboard's highlight did that, 2026-11-27).
            for (const auto& row : a[0].items)
                if (row.items.size() >= 4 && static_cast<int>(number(row.items[0])) == local_) {
                    r.ranking = static_cast<int>(number(row.items[1]));
                    r.score = static_cast<int>(number(row.items[2]));
                    r.time = static_cast<float>(number(row.items[3]));
                    if (row.items.size() >= 7 && row.items[6].kind == V::Kind::Number) r.finish_reason = std::max(0, static_cast<int>(row.items[6].n));
                    break;
                }
        } else if (skate2_graph_) {
            // The Rust port's players.rs (PL:280-318): ranking / score get_int (rounded), time, playersChoice (a real true
            // only), finishReason (default 1); a negative ranking 0, a negative reason 1.
            if (a.size() > 0) r.ranking = std::max(0, static_cast<int>(std::round(number(a[0]))));
            if (a.size() > 1) r.score = static_cast<int>(std::round(number(a[1])));
            if (a.size() > 2) r.time = static_cast<float>(number(a[2]));
            r.players_choice = a.size() > 3 && a[3].kind == V::Kind::Bool && a[3].b;
            if (a.size() > 4 && a[4].kind == V::Kind::Number) {
                const int reason = static_cast<int>(std::round(a[4].n));
                r.finish_reason = reason < 0 ? 1 : reason;
            }
        } else {
            if (a.size() > 0) r.ranking = static_cast<int>(number(a[0]));
            if (a.size() > 1) r.score = static_cast<int>(number(a[1]));
            if (a.size() > 2) r.time = static_cast<float>(number(a[2]));
        }
        if (!completed_) result_ = r;
        completed_ = true;
        log.push_back("ONLINE_CHALLENGE complete: ranking " + std::to_string(r.ranking) + ", score " + std::to_string(r.score) + " (" +
                      (!a.empty() && a[0].kind == V::Kind::Table ? std::to_string(a[0].items.size()) + " rows" : std::to_string(a.size()) + " arguments") +
                      ", this game's player " + std::to_string(local_ + 1) + ", GetLocalPlayerID " + std::to_string(tick_local_ + 1) + ")");
    }
    // AI.RepositionAI: the player is teleporting from now (it paces until its facts say the teleport finished) and, moved
    // with the camera, is the turn player. Only the local player's skater moves here; every other game moves its own.
    void teleport_player(sm::ChallengeRuntime& rt, int id, const std::string& locator, int pos, bool reposition_marker, double seconds, bool set_local) override {
        // ==== session marker ==== AI.RepositionAI's repositionMarker (RECOVERED, TU3 TeleportPlayerNow 0x82D550A8: after the move, only for
        // this game's own player, cMsgSetSessionMarker with force 1): the start becomes the session marker. main.cpp's marker step takes
        // the request (take_marker_spawn) and marks the player a few steps later, once the teleport has landed, as the career's
        // ChallengeBridge does. User 2026-12-01: "challenges dont set marker on spawn, including online".
        if (reposition_marker && id == local_) {
            marker_spawn_request_ = true;
            log.push_back("ONLINE_CHALLENGE the start " + locator + " becomes the session marker (AI.RepositionAI repositionMarker)");
        }
        if (skate2_graph_) return teleport_player_skate2(rt, id, locator, pos, seconds, set_local);
        if (id < 0 || id >= player_count()) return;
        const auto it = index_.locations.find(locator);
        if (it == index_.locations.end()) {
            log.push_back("ONLINE_CHALLENGE teleport: no location " + locator + " (player " + std::to_string(id + 1) + ")");
            return;
        }
        Matrix m{};
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) m[static_cast<std::size_t>(4 * r + c)] = it->second.rows[r][c];
        // The pacing state changes with the call, as the Rust port's AI.RepositionAI (challenge/natives.rs there) sets
        // online.teleporting and online.turn_player: before any fade the teleport waits behind.
        Seat& called = seats_[static_cast<std::size_t>(id)];
        const auto entry = rt.state_entries();
        // As Party Play (INFERRED there): a player teleported again to the same locator in the same state entry is
        // already there, so nothing new is reported for it.
        // ==== online 1-Up turn ==== the 1-Up's pacing is shared with the Rust port, whose AI.RepositionAI marks the player
        // teleporting at every call (natives.rs ai_reposition) and moves it every time (teleport.rs): no "already there".
        const bool moved = own_turn_rules() || called.teleport_entry != entry || called.teleport_locator != locator;
        called.teleport_entry = entry;
        called.teleport_locator = locator;
        if (set_local) turn_ = id;
        if (moved) called.teleporting = true;
        const auto move = [this, id, locator, m, moved, pos, set_local]() {
            Seat& p = seats_[static_cast<std::size_t>(id)];
            p.inside.clear();
            if (set_local) tick_local_ = view_player_ = id; // SetLocalIndex with the teleport (at once, or as the fade out ends)
            if (!moved || id != local_) return;
            const Matrix spot = online_spawn(locator, pos).value_or(m); // GetSpawnLocation(location, posID): the posID's spawn point
            if (teleport) teleport(spot, spawn_on_board_);
            marker_spawn_request_ = true; // ==== session marker ==== HOST: the round's start becomes the marker (see take_marker_spawn)
            teleport_done_ = true; // this game's next facts say so (PhysOut: skaterteleportcomplete the frame after)
            log.push_back("ONLINE_CHALLENGE local skater to " + locator + " spawn " + std::to_string(pos) + where(online_spawn(locator, pos)));
        };
        fades_.teleport(seconds, move, [&rt](const std::string& message, V fields) { rt.post(message, std::move(fields)); });
    }
    void start_effect(sm::ChallengeRuntime& rt, int effect, double seconds) override {
        fades_.start_effect(effect, seconds, [&rt](const std::string& message, V fields) { rt.post(message, std::move(fields)); });
    }
    void reset_effect(sm::ChallengeRuntime& rt, int effect) override {
        fades_.reset_effect(effect, [&rt](const std::string& message, V fields) { rt.post(message, std::move(fields)); });
    }
    void loading_screen(bool open, bool instant) override { fades_.loading_screen(open, instant); }
    bool teleport_fade_in_progress() const override { return fades_.transition(); }
    // VisualIndicators (Spot Battle's arrows over the spot), kept as Party Play keeps them (party_play_host.hpp: one node a
    // locator, AddVisualIndicator 82D4F720 / RemoveVisualIndicator 82D4F7E8) for the host to draw.
    using Indicator = party_play::Host::Indicator;
    std::vector<Indicator> indicators() const {
        std::vector<Indicator> out;
        for (const auto& [group, nodes] : indicator_groups_)
            for (const auto& [key, n] : nodes) out.push_back(n);
        // ==== Death Race ==== the gates the race graph marks (VisualIndicators.AddTriggerIndicator: a trigger volume and an
        // eChallengeIndicators type): a ribbon that fills the gate volume's box, on its axes, in the style and colour the script
        // gives (VIPresentation::UpdateGateSplines 0x827AF4E0, as the career race draws them). HOST: a Skate 2 graph gives none:
        // Skate 3's own (ribbon_indicator racegate C9393D61F46E77BD, racegate_finish 587E2680894E82F4 for RaceFinish = 4).
        if (context_)
            for (const auto& [group, marked] : context_->trigger_indicators)
                for (const auto& [volume, mark] : marked) {
                    if (volume.size() != 16) continue;
                    const auto it = index_.volumes.find(std::stoull(volume, nullptr, 16));
                    if (it == index_.volumes.end()) continue;
                    Indicator n;
                    n.type = 0;
                    n.locator = volume;
                    n.ribbon_indicator = mark.ribbon ? mark.ribbon : mark.type == 4 ? 0x587E2680894E82F4ull : 0xC9393D61F46E77BDull;
                    n.colour = mark.colour;
                    n.box = it->second.half_extent;
                    for (int r = 0; r < 3; ++r)
                        for (int c = 0; c < 3; ++c) n.at[static_cast<std::size_t>(4 * r + c)] = it->second.rows[r][c];
                    for (int c = 0; c < 3; ++c) n.at[static_cast<std::size_t>(12 + c)] = it->second.rows[3][c];
                    n.at[15] = 1.f;
                    n.placed = true;
                    out.push_back(n);
                }
        return out;
    }
    // ==== Better Party Play ==== "Scoring Boxes" online too (user 2026-12-10: "driftys scoring areas, are meant to show up in online,
    // they dont"): the round's Spot Battle boxes a line has to touch (SpotVolumes; Skate 2's own spots: LocalSpotVolumes too), as
    // party_play::Host::spot_boxes gives Party Play's. Display only.
    std::vector<sa::ArenaTriggerVolume> spot_boxes() const {
        std::vector<sa::ArenaTriggerVolume> out;
        if (!runtime_ || stopped_ || !self_ || (challenge_.type != 53 && challenge_.type != 9)) return out;
        std::set<std::uint64_t> seen;
        for (const char* f : {"SpotVolumes", "LocalSpotVolumes"}) {
            const auto v = self_->field(f);
            if (!v) continue;
            std::vector<V> items = v->items;
            if (v->kind == V::Kind::String) items.push_back(*v);
            for (const auto& i : items) {
                if (i.kind != V::Kind::String || i.s.size() != 16 || i.s == "0000000000000000") continue;
                try {
                    const auto id = std::stoull(i.s, nullptr, 16);
                    if (const auto it = index_.volumes.find(id); it != index_.volumes.end() && seen.insert(id).second) out.push_back(it->second);
                } catch (const std::exception&) {}
            }
        }
        return out;
    }
    // A type 1 item's world-space arena spline (S.K.A.T.E.'s glowing play-area outline, visual_indicator_blue), read from the
    // missions.big the round's places come from as Party Play reads it (party_play::Host::arena_spline_in). nullopt for a custom
    // map's box (Party Play skips the retail place's outline too) or when no arena has it. Before 2026-11-28 online rounds drew
    // no outline (user: "you dont have the box that shows the play are with the blue lines the game use").
    std::optional<skate3::viewer::IndicatorSplineTu3> arena_spline(std::uint64_t guid) {
        if (missions_big_.empty()) return std::nullopt;
        if (const auto it = arena_cache_.find(guid); it != arena_cache_.end()) return it->second;
        auto found = party_play::Host::arena_spline_in(missions_big_, challenge_.name, volumes_, index_, guid);
        log.push_back("ONLINE_CHALLENGE arena spline " + std::to_string(guid) + (found ? " found" : " not found") + " in " + missions_big_.filename().string());
        return arena_cache_.emplace(guid, std::move(found)).first->second;
    }
    void indicator_add(int group, const V& item) override {
        Indicator n;
        if (!party_play::Host::decode_indicator(item, n)) {
            log.push_back("ONLINE_CHALLENGE indicator: not a visual indicator item (" + std::to_string(item.raw.size()) + " bytes)");
            return;
        }
        auto& nodes = indicator_groups_[group];
        const auto key = n.type == 1 ? std::to_string(n.spline) : n.locator;
        if (nodes.contains(key)) return;
        if (n.type == 0) {
            if (const auto it = index_.locations.find(n.locator); it != index_.locations.end()) {
                for (int r = 0; r < 4; ++r)
                    for (int c = 0; c < 4; ++c) n.at[static_cast<std::size_t>(4 * r + c)] = it->second.rows[r][c];
                n.placed = true;
            } else {
                log.push_back("ONLINE_CHALLENGE indicator: no location " + n.locator);
            }
        }
        log.push_back("ONLINE_CHALLENGE indicator added (group " + std::to_string(group) + ", type " + std::to_string(n.type) + ", " + key + (n.placed ? ")" : ", not placed)"));
        nodes.emplace(key, n);
    }
    void indicator_remove(int group, const V& item) override {
        Indicator n;
        const auto it = indicator_groups_.find(group);
        if (it == indicator_groups_.end() || !party_play::Host::decode_indicator(item, n)) return;
        it->second.erase(n.type == 1 ? std::to_string(n.spline) : n.locator);
    }
    void indicator_group_delete(int group) override { indicator_groups_.erase(group); }
    // The scripts pin and unpin vars.LocalPlayerID: each game its own skater.
    void pin_player(int id, bool pin) override {
        if (id != local_ || pinned_ == pin) return;
        pinned_ = pin;
        cut_.reset(); // ==== Skate 2 timer cut ==== a new stretch of skating
        if (!pin) { ran_ = true; finished_free_ = false; } // ==== Skate 2 finished ==== (finished_free)
        else if (skate2_graph_ && !turn_based_ && ran_) {
            finished_free_ = true;
            log.push_back("ONLINE_CHALLENGE local skater's run is over: it skates freely, the round sees it stand (nothing it does scores)");
        }
        log.push_back(std::string("ONLINE_CHALLENGE local skater ") + (pin ? "pinned" : "unpinned") +
                      (pin && run_lead_max_ > 0 ? " (unpinned, its facts ran up to " + std::to_string(run_lead_max_) + " ticks ahead of the round)" : std::string()));
        run_lead_max_ = 0;
    }
    // Presentations (cChallengePresentationDirector, as the Rust port's challenge/presentation.rs runs a group in an
    // online round): the group's events in order, inside the call; an event that waits (a fade, a timer, a faded
    // teleport) goes on when its message is delivered (received()); then presentationeventgroupfinished, in the same
    // flush when nothing waited. Scenes are not played here (HOST), so a scene event is dropped as that port drops a
    // scene it does not have (it does so for the 1-Ups' intro), and the round goes on at the same tick on every game.
    void presentation_add_event(int group, const V& event) override {
        const V* type = event.get("Type");
        if (type && static_cast<int>(type->n) == 5) { // NIS: kept only when the Skate 2 port plays it at this spot (a Skate 2 graph round)
            const V* scene = event.get("Param1");
            if (!(skate2_graph_ && scene && plays_scene(scene->s))) return;
        }
        presentations_[group].push_back(event);
    }
    void play_presentation(sm::ChallengeRuntime&, int group) override {
        if (presenting_ >= 0) {
            if (presentation_queue_.size() < 8) presentation_queue_.push_back(group);
            return;
        }
        presenting_ = group;
        presentation_at_ = 0;
        presentation_next();
    }
    // NIS.EnterNISUsingDefinition: no scene is played, so its end is reported at once (nischallengenotify 1), as the
    // Rust port does for an empty scene or one it does not have.
    void enter_nis(sm::ChallengeRuntime& rt, const V& definition) override {
        // A Skate 2 graph round: a scene the Skate 2 port plays here runs (its end comes from the round's presentation
        // leader: nischallengenotify 1, then niscomplete); natives.rs nis_enter_using_definition.
        if (const V* scene = definition.get("SceneName"); skate2_graph_ && scene && plays_scene(scene->s)) {
            start_scene(scene->s);
            return;
        }
        V f = V::table();
        f.set("NotificationID", V::number(1));
        rt.post("nischallengenotify", f);
    }
    // HighlightReel.PlayHighlightReel: online nothing plays; highlightreelcomplete in the same flush (players.rs there).
    void play_highlights(sm::ChallengeRuntime& rt, int) override { rt.post("highlightreelcomplete", V::table()); }
    int hom_score(int id) const override { return seat(id) ? seat(id)->hom : 0; }
    int completed_air_180s(int id) const override { return seat(id) ? seat(id)->spins : 0; }
    double completed_sequence_score(int id) const override { return seat(id) ? seat(id)->sequence : 0.0; }
    bool in_air_with_valid_launch(int id) const override {
        const Seat* s = seat(id);
        return s && s->in_air && s->air_first >= 0 && (trick_type(s->air_first) == 1 || trick_type(s->air_first) == 2);
    }
    int trick_type(int id) const override { // ==== online facts ==== ids in the frames are host ids (online_facts_frame.hpp)
        if (facts_.catalog) return facts_.trick_type(id);
        const auto* s = scorable ? scorable(id) : nullptr;
        return s ? static_cast<int>(s->type) : 0;
    }
    std::string trick_name(int id) const override { return trick_label ? trick_label(id) : std::to_string(id); }
    std::string trick_hal(int id) const override { return trick_hal_name ? trick_hal_name(id) : "##" + trick_name(id); }
    std::string trick_gesture(int id) const override { const auto g = trick_art ? trick_art(id) : std::string(); return g.empty() ? std::string("none") : g; }
    int trick_index(int id) const override { return facts_.catalog ? facts_.trick_index(id) : id; } // ==== online facts ==== GetTrickIndexFromScorableID
    std::optional<std::pair<int, bool>> last_trick(int id) const override { return seat(id) ? seat(id)->last_trick : std::nullopt; }
    double random(double lo, double hi) override { return random_.range(static_cast<float>(lo), static_cast<float>(hi)); }
    // ==== session marker ==== SessionMarker.SetSessionMarker (0x82D4E3D8: a forced marker at the player as he stands) / ClearSessionMarker
    // (0x82D4E400), taken by main.cpp's marker step (take_marker_set / take_marker_clear)
    void session_marker(bool set) override {
        (set ? marker_set_request_ : marker_clear_request_) = true;
        log.push_back(std::string("ONLINE_CHALLENGE SessionMarker.") + (set ? "SetSessionMarker" : "ClearSessionMarker"));
    }
    void reset_dmos() override {}
    // ==== online ==== the Skate 2 natives (challenge_natives.hpp ChallengeGame): the frames of the tick being run
    bool skate2_graph() const override { return skate2_graph_; }
    bool has_frame(int id) const override { return seat(id) && seat(id)->now.has_value(); }
    // ==== Death Race ==== what the Race natives and the race manager read (challenge_natives.hpp): the tick's frame of the
    // player, the mission index's trigger volumes (a volume's centre is its box's translation) and locations.
    std::optional<std::array<float, 3>> tester_base(int id) const override {
        const Seat* s = seat(id);
        if (!s || !s->now) return std::nullopt;
        return s->now->tester_base;
    }
    std::optional<std::array<float, 3>> trigger_volume_centre(const std::string& volume) const override {
        if (volume.size() != 16) return std::nullopt;
        const auto it = index_.volumes.find(std::stoull(volume, nullptr, 16));
        if (it == index_.volumes.end()) return std::nullopt;
        return std::array<float, 3>{it->second.rows[3][0], it->second.rows[3][1], it->second.rows[3][2]};
    }
    std::optional<std::array<float, 3>> location_position(const std::string& locator) const override {
        const auto it = index_.locations.find(locator);
        if (it == index_.locations.end()) return std::nullopt;
        return std::array<float, 3>{it->second.rows[3][0], it->second.rows[3][1], it->second.rows[3][2]};
    }
    double completed_grind_distance(int id) const override { const Seat* s = seat(id); return s && s->now ? s->now->finished_grind_length : 0.0; }
    bool doing_trick(int id) const override { const Seat* s = seat(id); return s && s->now && s->now->in_a_current_trick; }
    bool skater_in_air(int id) const override { const Seat* s = seat(id); return s && s->now && s->now->skateboard_airborne; }
    double visual_game_tick() const override { return static_cast<double>(processed_); }
    std::optional<std::pair<int, bool>> finished_air(int id) const override {
        const Seat* s = seat(id);
        if (!s || !s->now || !s->now->finished_air) return std::nullopt;
        return std::make_pair(std::abs(s->now->finished_air->player_spin180_count), s->now->finished_air->started_switched);
    }
    bool pattern_matched(int id) const override { // skate.rs has_pattern_matched(frame, 0)
        const Seat* s = seat(id);
        if (!s || !s->now) return false;
        const net::MissionFrame& f = *s->now;
        const bool finished = f.sequence_completed.has_value() && f.finished_pattern_matches[0];
        return f.in_sequence ? (f.current_pattern_matches[0] || finished) : finished;
    }
    void trick_pattern(bool active, int trick_index) override {
        if (active) trick_pattern_ = trick_index;
        else trick_pattern_.reset();
        // The local ScoreModule's matcher (main.cpp's pattern_input): pattern 0 = one EXACT_TRICK item with the index the
        // script got from Trick.GetTrickIndexFromScorableID (Host::trick_index), or off.
        if (pattern_input) {
            if (active) {
                skate3::scoring::Pattern pattern;
                pattern.length = 1;
                pattern.items[0] = {1, trick_index};
                pattern_input(0, &pattern);
            } else {
                pattern_input(0, nullptr);
            }
        }
        log.push_back("ONLINE_CHALLENGE trick pattern " + (active ? std::to_string(trick_index) : std::string("off")));
    }
    void manuals_are_connectors(int player, bool on) override {
        if (player == local_) manuals_connect_ = on;
    }
    void hom_visuals(bool on) override { hom_visuals_ = on; }
    double hom_wipeout_score() const override { return static_cast<double>(facts_.held_hom()); }
    int network_local_player() const override { return local_; }
    // Trigger.ResetTriggerVolumeState: the volume leaves every player's previous list (SC:3313), so a tester inside it
    // enters again in the next tick's trigger pass.
    void reset_trigger_volume(const V& volume) override {
        for (auto& s : seats_)
            std::erase_if(s.inside, [&](const std::string& id) {
                if (volume.kind == V::Kind::String) return id == volume.s;
                if (volume.kind == V::Kind::Number) return static_cast<float>(std::stoull(id, nullptr, 16)) == static_cast<float>(volume.n);
                return false;
            });
    }
    // ==== online 1-Up turn ==== (the Skate 2 Rust port since 0.3.5: challenge/leaderboard_hud.rs leaderboard_set_turn and
    // restart_skate3_turn, session/online/online_challenge.rs Round::set_contributors; research/ONLINE.md "The 1-Up's turn
    // player"). A round of Skate 3's OWN 1-Up graph, the one game both ports run on that graph:
    // - HUD2.LeaderboardSetTurn names the turn player. The 1-Up's AI.RepositionAI never passes setCamera, so until 2026-12-07
    //   this port had no turn player in a 1-Up: every player paced every tick of it, a player whose game lagged held every
    //   other player's run, and a Rust port player's game paced another set of players (the round waited for good).
    // - Where the turn player's turn, countdown or run begins (that call, HUD2.StartCountdown, HUD2.StartTimer) its facts begin
    //   a new run with the next tick, alike on every game: what its game sent ahead while the round waited on the other players
    //   was sent standing pinned, and would run off, four ticks a tick, against the countdown or the run timer starting there.
    // Any other round (a Skate 2 graph's, as that port has it; this port's own other TU3 graphs): unchanged.
    bool own_turn_rules() const {
        // diagnostic A/B (HOST): SKATE3_ONLINE_1UP_OLD_PACING=1 = the 1-Up as before 2026-12-07, every player pacing every tick
        // (every game of the round has to set it: the pacing is the round's)
        static const bool old = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_ONLINE_1UP_OLD_PACING") == 0 && e && *e == '1'; std::free(e); return on; }();
        return !old && !skate2_graph_ && challenge_.type == 32;
    }
    void hud_turn_named(int player) override {
        if (!own_turn_rules()) return;
        turn_ = player;
        turn_restart_ = true;
    }
    void hud_clock_started() override {
        if (own_turn_rules()) turn_restart_ = true;
    }

private:
    // AI.RepositionAI of a Skate 2 graph (the Rust port's natives.rs ai_reposition + teleport.rs): every call marks the player
    // teleporting (it paces until its facts say the teleport finished) and, with setCamera, makes it the turn player, before
    // anything else; the teleport manager then queues it behind the fade (or runs it at once). Only the local skater moves
    // here; it always reports the teleport finished, also for a location this game does not know (Rust: "unknown location").
    void teleport_player_skate2(sm::ChallengeRuntime& rt, int id, const std::string& locator, int pos, double seconds, bool set_local) {
        if (id >= 0 && id < player_count() && id < 8) seats_[static_cast<std::size_t>(id)].teleporting = true;
        if (id == local_) cut_.reset(); // ==== Skate 2 timer cut ==== moved by the round: its run is over, the teleport's facts go out
        if (id == local_ && finished_free_) { // ==== Skate 2 finished ==== the script moves it: held again, its facts its own (the teleport's)
            finished_free_ = ran_ = false;
            log.push_back("ONLINE_CHALLENGE local skater moved by the round: no longer skating freely");
        }
        if (set_local) turn_ = id;
        std::optional<Matrix> m;
        if (const auto it = index_.locations.find(locator); it != index_.locations.end()) {
            m.emplace();
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) (*m)[static_cast<std::size_t>(4 * r + c)] = it->second.rows[r][c];
        } else {
            log.push_back("ONLINE_CHALLENGE teleport: no location " + locator + " (player " + std::to_string(id + 1) + ")");
        }
        const auto move = [this, id, locator, m, pos, set_local]() {
            if (set_local) tick_local_ = view_player_ = id; // SetLocalIndex (at once, or as the fade out ends)
            if (id != local_ || id < 0 || id >= player_count() || seats_[static_cast<std::size_t>(id)].disconnected) return;
            if (m) {
                const Matrix spot = online_spawn(locator, pos).value_or(*m); // GetSpawnLocation(location, posID): the posID's spawn point
                if (teleport) teleport(spot, spawn_on_board_);
                marker_spawn_request_ = true; // ==== session marker ==== HOST: the round's start becomes the marker (see take_marker_spawn)
            }
            teleport_done_ = true; // this game's next facts say so
            log.push_back("ONLINE_CHALLENGE local skater to " + locator + " spawn " + std::to_string(pos) + where(online_spawn(locator, pos)));
        };
        fades_.teleport(seconds, move, [&rt](const std::string& message, V fields) { rt.post(message, std::move(fields)); });
    }

    struct Facts {
        net::MissionFrame frame;
        net::FactsNotes notes;
    };
    struct Seat {
        std::string name;
        bool disconnected = false, left = false, teleporting = false, decode_failed = false;
        std::uint32_t stint = 0;
        net::FactsCoder coder; // this player's facts as they arrive
        std::map<std::pair<std::uint32_t, std::uint32_t>, Facts> frames; // by (stint, tick)
        std::optional<net::MissionFrame> standing;
        std::optional<std::pair<std::uint32_t, std::uint32_t>> syncing;
        std::set<std::string> inside; // the challenge volumes the player is in
        std::uint64_t teleport_entry = ~0ull;
        std::string teleport_locator;
        // What the natives read of the player.
        int hom = 0, spins = 0, air_first = -1, bones = -1;
        double sequence = 0.0, line_start = 0.0; // line_start: Time.GetVisualGameTick as the line began (sequencecomplete's StartTick)
        bool in_air = false, almost_over = false;
        std::optional<std::pair<int, bool>> last_trick;
        std::optional<net::MissionFrame> now; // ==== online ==== its frame of the tick being run (Skate 2 natives)
    };

    const Seat* seat(int id) const { return id >= 0 && id < player_count() ? &seats_[static_cast<std::size_t>(id)] : nullptr; }
    std::vector<std::string> race_course_; // ==== Death Race ==== race_gate_every's volumes, its next one, its clock, the run_heat entry
    std::size_t race_next_ = 0;
    int race_clock_ = 0;
    std::uint64_t race_entry_ = ~0ull;
    // Where player `pos` of an online game stands at `locator` (the Rust port's LocationManager::online_spawn_location over
    // cLocationManager::GetSpawnLocation, sa::spawn_location): the locator's spawn point of that index; out of range the first's
    // (or the locator's) 5 m along -z per index, except that a player past the sixth without a point of its own takes the
    // sixth's (the original's online locations hold six). Nullopt for a locator this game does not know.
    std::optional<Matrix> online_spawn(const std::string& locator, int pos) const {
        const auto it = index_.locations.find(locator);
        if (it == index_.locations.end()) return std::nullopt;
        constexpr int sixth = 5;
        const bool own = pos >= 0 && static_cast<std::size_t>(pos) < it->second.spawn_slots.size();
        const auto rows = sa::spawn_location(it->second, pos > sixth && !own ? sixth : pos);
        Matrix m{};
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) m[static_cast<std::size_t>(4 * r + c)] = rows[r][c];
        return m;
    }
    static std::string where(const std::optional<Matrix>& m) { // for the log: " (x, y, z)" of a spawn point
        if (!m) return " (unknown locator)";
        char b[96];
        std::snprintf(b, sizeof b, " (%.2f, %.2f, %.2f)", (*m)[12], (*m)[13], (*m)[14]);
        return b;
    }
    void resume_sync() {
        if (!sync_round_ || !released_.contains(*sync_round_)) return;
        released_.erase(*sync_round_);
        const std::uint32_t round = *sync_round_;
        sync_round_.reset();
        // StateOnlineGame's sync point completion (the Rust port's online_sync_point_complete / online_sync_teleport): the local
        // skater to its spawn point at the sync point's location, off its board, before onlinesynccomplete. Each game moves only
        // its own skater. Before this the port left the skater wherever it was (the user, 2026-11-27: a Spot Battle "just
        // spawning in the wrong spot").
        // ==== Skate 1 Spot Battles ==== (user 2026-12-12: "are you nuts challenge - player 1 falls through the ground when its
        // transitioning to there round", online) the Spot Battle graph syncs at TurnBasedAttemptSpawnPoint. TU3's own attempt
        // locators have a spawn point per slot; a Skate 1 battle's has one, so slot 1 and up took GetSpawnLocation's fallback,
        // 5 m along -Z a slot: off Are You Nuts' ledge (no ground: the ray missed, the skater fell, at every turn's sync). Its
        // waiting locator has eight (the first four Skate 1's local slots, as its offline setup places the waiting players):
        // the sync places every player there, and the turn's AI.RepositionAI then takes the turn player to the attempt.
        if (!skate1_waiting_.empty() && sync_location_ == challenge_.start_locator) {
            log.push_back("ONLINE_CHALLENGE sync point " + std::to_string(round) + ": a Skate 1 battle's attempt locator has one spawn point: " +
                          skate1_waiting_ + " instead");
            sync_location_ = skate1_waiting_;
        }
        if (local_ >= 0 && local_ < player_count() && !seats_[static_cast<std::size_t>(local_)].disconnected) {
            if (const auto spot = online_spawn(sync_location_, local_)) {
                if (teleport) teleport(*spot, false);
                log.push_back("ONLINE_CHALLENGE sync point " + std::to_string(round) + ": local skater to " + sync_location_ + " spawn " +
                              std::to_string(local_) + where(spot));
            } else if (!sync_location_.empty()) {
                log.push_back("ONLINE_CHALLENGE sync point " + std::to_string(round) + ": no location " + sync_location_ + ", skater stays");
            }
        }
        ++syncs_;
        const std::uint32_t base = syncs_ << 20;
        processed_ = produced_ = base;
        local_frames_.clear();
        local_notes_.clear();
        for (auto& s : seats_) {
            std::erase_if(s.frames, [&](const auto& entry) { return entry.first.second < base; });
            s.syncing.reset();
        }
        runtime_->post("onlinesynccomplete", V::table());
        log.push_back("ONLINE_CHALLENGE sync point " + std::to_string(round) + " released: ticks from " + std::to_string(base));
    }
    bool paces(int index) const { return ((contributors_ >> index) & 1) != 0; }
    sm::ChallengeFades::Post poster() {
        return [this](const std::string& message, V fields) { runtime_->post(message, std::move(fields)); };
    }
    // The presentation director: the group's next events, until one waits or the group is through.
    void presentation_next() {
        while (presenting_ >= 0) {
            const auto& events = presentations_[presenting_];
            if (presentation_at_ >= events.size()) {
                V f = V::table();
                f.set("ChallengePresentationGroup", V::handle((1ull << 24) | static_cast<std::uint64_t>(presenting_)));
                runtime_->post("presentationeventgroupfinished", f);
                presenting_ = -1;
                presentation_wait_ = Wait::none;
                if (presentation_queue_.empty()) return;
                presenting_ = presentation_queue_.front();
                presentation_queue_.pop_front();
                presentation_at_ = 0;
                continue;
            }
            const V& event = events[presentation_at_++];
            const V* type = event.get("Type");
            const V* first = event.get("Param1");
            const double value = first && !first->s.empty() ? std::atof(first->s.c_str()) : 0.0;
            presentation_wait_ = Wait::none;
            switch (type ? static_cast<int>(type->n) : -1) {
            case 0: // FADE_IN
            case 1: // FADE_OUT
                presentation_wait_ = Wait::effect;
                presentation_value_ = static_cast<int>(type->n) == 0 ? 1 : 2;
                fades_.start_effect(presentation_value_, value, poster());
                return;
            case 2: // SPEECH: no speech plays here; its 10 s watchdog ends the wait (unless a game that plays it reports its end)
                presentation_wait_ = Wait::timer;
                presentation_value_ = runtime_->add_timer(10.0);
                return;
            case 4: // WAIT
                presentation_wait_ = Wait::timer;
                presentation_value_ = runtime_->add_timer(value);
                return;
            case 5: // NIS (only a scene the Skate 2 port plays is in the list): waits for nischallengenotify 1
                presentation_wait_ = Wait::scene;
                start_scene(first ? first->s : std::string());
                return;
            case 6: pin_player(local_, true); break;  // PIN_LOCAL_PLAYER
            case 7: pin_player(local_, false); break; // UNPIN_LOCAL_PLAYER
            case 8: // TELEPORT_LOCAL_PLAYER: the local skater to the location, behind a 0.5 s transition
                presentation_wait_ = Wait::teleport;
                teleport_player(*runtime_, local_, first ? first->s : std::string(), 0, false, 0.5, false);
                if (!fades_.transition()) { // no such location: nothing to wait for
                    presentation_wait_ = Wait::none;
                    break;
                }
                return;
            default: break; // HUD / map / marker side effects, a replay (skipped online): the next event at once
            }
        }
    }
    // The game's own listeners, as the queue reaches each message and before the graph's handlers hear it (the Rust
    // port's flush: teleport::receive, presentation::receive, objectives::receive, then the Lua graphs).
    void received(const std::string& message, const V& fields) {
        const auto number = [&fields](const char* name) {
            const V* v = fields.get(name);
            return v && v->kind == V::Kind::Number ? static_cast<int>(v->n) : -1;
        };
        if (message == "effectfinished") {
            const int effect = number("Effect");
            fades_.received(effect, poster()); // the teleport manager: the queued moves, the fade in, teleporttransitionfinished
            if (presentation_wait_ == Wait::effect && effect == presentation_value_) presentation_next();
        } else if (message == "timerexpired") {
            if (presentation_wait_ == Wait::timer && number("TimerID") == presentation_value_) presentation_next();
        } else if (message == "teleporttransitionfinished") {
            if (presentation_wait_ == Wait::teleport) presentation_next();
        } else if (message == "nischallengenotify") {
            if (presentation_wait_ == Wait::scene && number("NotificationID") == 1) presentation_next();
        } else if (message == "speechended") {
            if (presentation_wait_ == Wait::timer && presenting_ >= 0) {
                runtime_->remove_timer(presentation_value_);
                presentation_next();
            }
        } else if (message == "sequencecomplete") {
            // The objectives manager: a line that was landed completes the player's enabled objective groups (1-Up's
            // 1up_sequence_anywhere: predicate `return true`); objectivecomplete goes to the queue's tail.
            const V* wiped = fields.get("Wipedout");
            if (wiped && wiped->truthy()) return;
            const int player = number("PlayerID");
            for (const auto& [id, group] : context_->objective_groups) {
                if (group.player != player || !group.enabled) continue;
                V o = V::table();
                o.set("ObjectiveGroup", V::number(id));
                o.set("ObjectiveIndex", V::number(0));
                o.set("PlayerID", V::number(player));
                runtime_->post("objectivecomplete", o);
            }
        }
    }
    // A scene's or speech line's end as another game announced it (FactsNotes.presented, the Rust port's presentation
    // leader): each once, in its kind's order. This game plays no scenes and announces none.
    void deliver_presented(const net::Presented& event) {
        if (event.speech) {
            std::uint32_t& delivered = speech_delivered_[{event.character, event.id}];
            if (event.seq <= delivered) return;
            delivered = event.seq;
            V f = V::table();
            f.set("id", V::number(event.id));
            runtime_->post("speechended", f);
            return;
        }
        if (event.seq <= nis_delivered_) return;
        nis_delivered_ = event.seq;
        std::erase_if(nis_log_, [this](const NisLog& entry) { return entry.seq <= nis_delivered_; });
        V f = V::table();
        f.set("NotificationID", V::number(event.notification));
        runtime_->post("nischallengenotify", f);
        if (event.notification == 1) runtime_->post("niscomplete", V::table());
    }
    // The local player's facts of its next tick: to the server and into this game's own round.
    void produce(const net::MissionFrame& shared) {
        OutFacts out;
        out.tick = produced_;
        out.stint = seats_[static_cast<std::size_t>(local_)].stint;
        for (const std::uint8_t left : pending_left_)
            if (!paces(left) && !seats_[left].disconnected) out.notes.left.push_back(left);
        // ==== online ==== The scene ends this game saw (online_challenge.rs announce_presentation): the round's presentation
        // leader (the lowest pacing index) announces each one not yet delivered, at most 15 a packet; any other game holds
        // them, and announces them should it become the leader.
        {
            bool leader = paces(local_);
            for (int i = 0; i < local_ && leader; ++i)
                if (paces(i) && !seats_[static_cast<std::size_t>(i)].disconnected) leader = false;
            for (NisLog& entry : nis_log_) {
                if (!leader) {
                    entry.sent = false;
                    continue;
                }
                if (entry.sent || out.notes.presented.size() >= 15) continue;
                net::Presented announced;
                announced.seq = entry.seq;
                announced.notification = entry.notification;
                out.notes.presented.push_back(announced);
                entry.sent = true;
            }
        }
        for (const auto& [voter, score] : pending_votes_) // ==== online ==== every pending vote, ascending voter
            if (out.notes.votes.size() < 8) out.notes.votes.emplace_back(voter, score);
        out.notes.ended = end_pending_; // ==== online 0.3.6 ==== the host's end, until a tick counts it
        out.data = local_coder_.encode(shared);
        local_notes_[produced_] = out.notes;
        outgoing_.push_back(std::move(out));
        local_frames_[produced_] = shared;
        ++produced_;
    }
    // Whether every other pacing player's facts run eight ticks or more past this game's own.
    bool behind() const {
        bool any = false;
        for (int i = 0; i < player_count(); ++i) {
            const Seat& s = seats_[static_cast<std::size_t>(i)];
            if (i == local_ || !paces(i) || s.disconnected || s.left) continue;
            if (s.frames.empty() || s.frames.rbegin()->first.first != s.stint || s.frames.rbegin()->first.second < produced_ + 8) return false;
            any = true;
        }
        return any;
    }
    void drain() { // the script's lines, stamped with the round's tick (to compare two games' runs)
        for (auto& l : runtime_->take_log()) log.push_back("ONLINE_CHALLENGE @" + std::to_string(processed_) + " " + l);
        if (context_) // the natives' own notes (the race manager's start, the teleports ...)
            for (auto& l : std::exchange(context_->trace, {}))
                if (l.starts_with("Race.")) log.push_back("ONLINE_CHALLENGE @" + std::to_string(processed_) + " native " + l);
    }
    void post_now(const char* message, std::vector<std::pair<std::string, V>> fields) {
        V m = V::table();
        for (auto& [k, v] : fields) m.set(k, v);
        runtime_->post(message, m);
    }

    // The local skater's mission frame of this tick (online_facts_frame.hpp: as the Rust port's Skate 3 physics mode fills it).
    net::MissionFrame local_frame(const party_play::Tick& t) {
        if (std::exchange(teleport_done_, false)) facts_.request_teleport();
        net::MissionFrame frame = facts_.build(t, local_);
        // ==== barrier break ==== (the user's setting, Skate 2's S.K.A.T.E. rule): TU3's S.K.A.T.E. graph fails an attempt on
        // skateroffboard, which every game posts from this skater's off-board flags. With the setting on they are not
        // reported in a round of TU3's graph, so no game posts it and the round stays in step. A round of Skate 2's own
        // graph has no such handler and needs nothing.
        if (barrier_break && challenge_.type == 4 && !skate2_graph_) frame.is_offboard_and_not_hippy_jumping = frame.was_offboard_and_not_hippy_jumping = false;
        // ==== Skate 2 finished ==== while it skates freely after its run every game hears it stand as it was pinned (its first
        // frame since, without events): no trick, bail or trigger of the free skating reaches the round
        // ==== Skate 2 timer cut ==== (RunTimerCut: only the run whose timer was seen running) a Skate 2 challenge's run past its timer: no
        // game of the round scores what it does in the wait after the timer. Only the scoring goes (net::scoreless_frame): Skate 2's Own
        // the Spot removes the run timer at a bail and ends the turn at its wipeoutover, so facts held from the bail's first frame never
        // ended the bail and the round stalled on that turn with no timer (user 2026-12-15). Updated every frame so the cut sees the run.
        const bool cut = skate2_own_ && context_ && runtime_ && cut_.update(*context_, *runtime_, pinned_);
        if (std::exchange(timer_cut_, cut) != cut && cut) log.push_back("ONLINE_CHALLENGE the local skater's run timer ran out or was taken away: nothing more it does scores (a Skate 2 challenge)");
        if (finished_free_) {
            if (!held_facts_) held_facts_ = frame;
            return net::standing_frame(*held_facts_);
        }
        held_facts_.reset();
        return cut ? net::scoreless_frame(frame) : frame;
    }

    net::MissionFrame standing_of(int index) const {
        const Seat& s = seats_[static_cast<std::size_t>(index)];
        if (s.standing) return *s.standing;
        net::MissionFrame none;
        none.player = index;
        net::MissionFrame shared = scope_.shared(none);
        shared.local = false;
        return shared;
    }

    // The round's next tick, when the facts of every pacing player are in: false while it waits.
    bool next_tick() {
        const std::uint32_t tick = processed_;
        std::vector<net::MissionFrame> frames;
        std::vector<int> disconnects;
        std::vector<net::FactsNotes> notes;
        for (int i = 0; i < player_count(); ++i) {
            Seat& s = seats_[static_cast<std::size_t>(i)];
            if (s.disconnected) continue;
            if (!paces(i)) {
                frames.push_back(standing_of(i));
                continue;
            }
            if (i == local_) {
                const auto it = local_frames_.find(tick);
                if (it != local_frames_.end()) {
                    frames.push_back(it->second);
                    if (const auto n = local_notes_.find(tick); n != local_notes_.end()) notes.push_back(n->second);
                } else if (!local_frames_.empty() && local_frames_.rbegin()->first > tick) {
                    frames.push_back(standing_of(i));
                } else {
                    return false;
                }
                continue;
            }
            const auto it = s.frames.find({s.stint, tick});
            if (it != s.frames.end()) {
                frames.push_back(it->second.frame);
                notes.push_back(it->second.notes);
            } else if (s.left) {
                disconnects.push_back(i);
            } else if (s.syncing && s.syncing->first == s.stint && s.syncing->second <= tick) {
                frames.push_back(standing_of(i));
            } else if (const auto later_tick = s.frames.upper_bound({s.stint, tick}); later_tick != s.frames.end() && later_tick->first.first == s.stint) {
                frames.push_back(standing_of(i)); // it began this run after the tick: it stands through it
            } else {
                return false;
            }
        }
        // Players who left while not pacing, as the pacing players' notes name them.
        for (const auto& n : notes)
            for (const std::uint8_t left : n.left)
                if (left < seats_.size() && !seats_[left].disconnected && std::find(disconnects.begin(), disconnects.end(), int(left)) == disconnects.end()) disconnects.push_back(left);
        // ==== online 0.3.6 ==== the host's end of an Infinite Rounds battle: every console takes it at the tick of the first facts
        // that name it (Round::next_tick)
        for (const auto& n : notes)
            if (n.ended && infinite_rounds_ && !ended_) {
                ended_ = end_due_ = true;
                log.push_back("ONLINE_CHALLENGE tick " + std::to_string(tick) + ": the host ended the challenge");
            }
        if (ended_) end_pending_ = false;
        for (const int p : disconnects) {
            seats_[static_cast<std::size_t>(p)].disconnected = true;
            pending_left_.erase(std::remove(pending_left_.begin(), pending_left_.end(), static_cast<std::uint8_t>(p)), pending_left_.end());
            post_now("playerdisconnected", {{"PlayerIndex", V::number(p)}, {"PlayerID", V::number(p)}});
            log.push_back("ONLINE_CHALLENGE player " + std::to_string(p + 1) + " disconnected at tick " + std::to_string(tick));
        }
        // ==== online 0.3.6 ==== (OC:2019-2025, after the leaves, before the tick's presentation events and flush) the turn in play
        // ends as a leave ends it and NumRounds reads 0 from here; a battle before its first turn takes it at a later tick, the
        // same one on every console. A failed end is taken too (logged), as there.
        if (end_due_) {
            const auto taken = runtime_->call_with_tables("pc_end_spot_battle_now", runtime_->state());
            if (!taken || taken->truthy()) {
                end_due_ = false;
                end_taken_ = true;
                log.push_back("ONLINE_CHALLENGE tick " + std::to_string(tick) + ": the challenge took the host's end (state " + runtime_->state() + ")");
            }
        }
        // ==== CE 1-Up time limits ==== a hold the server has not answered: the 1-Up sets its run up (kHoldLimitTicks)
        if (parked_ && one_up_join_ && tick >= parked_at_ + kHoldLimitTicks) {
            parked_ = false;
            carry_wanted_ = false;
            const auto unheld = runtime_->call_with_tables("pc_one_up_unhold", runtime_->state());
            log.push_back("ONLINE_CHALLENGE tick " + std::to_string(tick) + ": the server did not load the 1-Up again for the joining player in " +
                          std::to_string(kHoldLimitTicks / 60) + " s: it goes on without them (" +
                          (unheld && unheld->truthy() ? std::string("the run is set up") : "state " + runtime_->state() + ", nothing to set up") + ")");
        }
        std::erase_if(frames, [this](const net::MissionFrame& f) { return seats_[static_cast<std::size_t>(f.player)].disconnected; });
        for (const auto& f : frames) seats_[static_cast<std::size_t>(f.player)].standing = net::standing_frame(f);
        if (skate2_graph_) {
            // The votes of the tick's notes onto its frames (a later note overrides), and off the pending list once a
            // consumed note carries the same pair (the Rust port's next tick assembly, OC:635-645).
            for (const auto& n : notes)
                for (const auto& [voter, score] : n.votes) {
                    for (auto& f : frames)
                        if (f.player == static_cast<std::int32_t>(voter)) f.vote = score;
                    if (const auto p = pending_votes_.find(voter); p != pending_votes_.end() && p->second == score) pending_votes_.erase(p);
                }
        }
        if (skate2_graph_ || challenge_.type == 19) { // ==== Death Race ==== TU3's race manager reads the racers' positions too (tester_base)
            for (auto& s : seats_) s.now.reset();
            for (const auto& f : frames) seats_[static_cast<std::size_t>(f.player)].now = f;
        }
        // The tick, in the order the Rust port queues it (its career_step and system.update): the players who left (above),
        // the scene and speech ends another game announced, each player's mission messages in index order, the timers,
        // the effects, the trigger volumes, the HUD groups loaded since the last tick; then one flush delivers it all.
        tick_local_ = local_;
        for (const auto& n : notes)
            for (const auto& event : n.presented) deliver_presented(event);
        for (const auto& f : frames) messages(f);
        runtime_->advance_timers();
        if (skate2_graph_) // voting::update (system.update: after the timers and objectives, before the effects)
            for (const auto& f : frames)
                if (f.vote) context_->voting.update(f.player, *f.vote, f.player == local_);
        // race::update (after voting::update, before the effects). ==== Death Race ==== TU3's race_shared needs it too (its places and
        // Race.GetRank, which its online result rows report); it does nothing while no race is tracked (every other graph).
        if (runtime_->after_timers) runtime_->after_timers();
        fades_.update(poster());
        if (!skate2_graph_ && runtime_->state() != volume_state_) { // as Party Play: a state change resets the players' volume state
            volume_state_ = runtime_->state();
            for (auto& s : seats_) s.inside.clear();
        }
        for (const auto& f : frames) {
            if (skate2_graph_) triggers_skate2(f);
            else triggers(f);
            if (f.player == local_) manual_box(f);
        }
        for (const double hash : std::exchange(hud_loaded_, {})) {
            V m = V::table();
            m.set("GroupHash", V::number(hash));
            runtime_->post("hudloaded", m);
        }
        runtime_->pump();
        drain();
        if (skate2_graph_ && !(context_->voting.initialized && context_->voting.in_voting)) pending_votes_.clear(); // OC:1672-1676
        ++processed_;
        local_frames_.erase(local_frames_.begin(), local_frames_.upper_bound(tick));
        local_notes_.erase(local_notes_.begin(), local_notes_.upper_bound(tick));
        for (auto& s : seats_) std::erase_if(s.frames, [&](const auto& entry) { return entry.first.first < s.stint || (entry.first.first == s.stint && entry.first.second <= tick); });
        set_contributors();
        if (finished() && !finished_reported_) {
            finished_reported_ = true;
            log.push_back("ONLINE_CHALLENGE script finished at tick " + std::to_string(tick) + " (winner " + std::to_string(context_->winner) + "); " + std::to_string(facts_.tricks_reported) +
                          " tricks of this game reported with their Skate 3 trick keys");
        }
        return true;
    }

    // After a tick: who paces the next one. A player who begins to pace again starts a new stint; the local one produces
    // from the tick the others wait at.
    void set_contributors() {
        const bool turn = turn_based_ && turn_ >= 0 && turn_ < player_count() && !seats_[static_cast<std::size_t>(turn_)].disconnected;
        // ==== online 1-Up turn ==== the turn player whose turn, countdown or run began at this tick (taken every tick)
        const int restart = std::exchange(turn_restart_, false) && turn_based_ && turn_ >= 0 && turn_ < static_cast<int>(net::MAX_PLAYERS) ? turn_ : -1;
        std::uint8_t next = 0;
        for (int i = 0; i < player_count(); ++i) {
            const Seat& s = seats_[static_cast<std::size_t>(i)];
            if (!s.disconnected && (!turn || i == turn_ || s.teleporting)) next |= static_cast<std::uint8_t>(1u << i);
        }
        for (int i = 0; i < player_count(); ++i)
            if (((next >> i) & 1) && (!((contributors_ >> i) & 1) || i == restart)) {
                if (i == restart && ((contributors_ >> i) & 1))
                    log.push_back("ONLINE_CHALLENGE tick " + std::to_string(processed_) + ": player " + std::to_string(i + 1) + "'s facts start afresh" +
                                  (i == local_ ? ", " + std::to_string(produced_ - std::min(produced_, processed_)) + " sent ahead" : std::string()));
                ++seats_[static_cast<std::size_t>(i)].stint;
                if (i == local_) {
                    produced_ = processed_;
                    local_frames_.clear();
                    local_notes_.clear();
                    for (NisLog& entry : nis_log_) entry.sent = false; // what a dropped tick's facts announced goes out again with the new run's
                }
            }
        if (next != contributors_) log.push_back("ONLINE_CHALLENGE pacing players " + std::to_string(int(next)) + " from tick " + std::to_string(processed_) + " (turn player " + std::to_string(turn_ + 1) + ")");
        contributors_ = next;
    }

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
    // cTriggerVolumeManager: the player's enter / exit of the challenge's volumes (the tester's base point).
    void triggers(const net::MissionFrame& f) {
        if (!f.tester_valid) return;
        Seat& s = seats_[static_cast<std::size_t>(f.player)];
        for (const auto& vid : volumes_) {
            const auto it = index_.volumes.find(std::stoull(vid, nullptr, 16));
            if (it == index_.volumes.end()) continue;
            const bool now = inside(it->second, f.tester_base), was = s.inside.contains(vid);
            if (now == was) continue;
            if (now) s.inside.insert(vid);
            else s.inside.erase(vid);
            post_now(now ? "triggerentercollision" : "triggerexitcollision", {{"VolumeID", V::string(vid)}, {"PlayerID", V::number(f.player)}});
        }
    }
    // ==== manual boxes ==== (as party_play::Host, TU3 AdjustManualConnector 8256CB60) the local player's manuals keep the combo
    // going while its tester base is inside one of the challenge's manual boxes; leaving them turns that off (the manual ends)
    void manual_box(const net::MissionFrame& f) {
        if (manual_boxes_.empty() || skate2_graph_ || !f.tester_valid) return;
        const bool now = std::any_of(manual_boxes_.begin(), manual_boxes_.end(), [&](const std::string& vid) {
            const auto it = index_.volumes.find(std::stoull(vid, nullptr, 16));
            return it != index_.volumes.end() && inside(it->second, f.tester_base); });
        if (std::exchange(manual_in_, now) == now) return;
        manuals_connect_ = now;
        log.push_back(std::string("ONLINE_CHALLENGE @") + std::to_string(processed_) + (now ? " in a manual box: manuals keep a combo going" : " left the manual boxes: manuals do not keep"));
    }
    // ==== online ==== cTriggerVolumeMessageGroup::Update as the Rust port runs it for every player from the facts
    // (selected_session_career.rs career_collisions / 2884-2909, challenge/trigger_tester.rs): the tester is a cylinder
    // (GenerateTesterVolume: axis from the centre of mass through the base, radius 0.34, half height |top - base| / 2 + 0.05,
    // centre 0.02 m below base - axis * half), overlapped (margin 0) with each volume; a frame whose tester is not valid
    // keeps its previous list; the entered volumes post first, then the exited ones; the previous lists are not cleared on
    // state changes or teleports (only Trigger.ResetTriggerVolumeState and the round's start).
    // HOST: one message per change (VolumeID as the data names it; Rust posts the pathed guid and the local id, of which
    // the script reacts to the one its data holds); the volumes are the challenge's (the others' messages act on nothing);
    // the overlap is the Rust port's RenderWare Overlap of the tester cylinder and the volume box (online_trigger_overlap.hpp).
    static bool tester_overlaps(const sa::ArenaTriggerVolume& v, const net::MissionFrame& f) {
        return online_trigger::tester_overlaps(f.tester_base, f.tester_top, f.tester_centre_of_mass, v);
    }
    void triggers_skate2(const net::MissionFrame& f) {
        if (!f.tester_valid) return;
        Seat& s = seats_[static_cast<std::size_t>(f.player)];
        std::set<std::string> now;
        for (const auto& vid : volumes_) {
            const auto it = index_.volumes.find(std::stoull(vid, nullptr, 16));
            if (it != index_.volumes.end() && tester_overlaps(it->second, f)) now.insert(vid);
        }
        const auto traced = [&](const char* what, const std::string& vid) { // as the Rust port's "career trigger: enter 0x.. player N" lines
            log.push_back("ONLINE_CHALLENGE @" + std::to_string(processed_) + " trigger " + what + " 0x" + vid + " player " + std::to_string(f.player) + " base " +
                          std::to_string(f.tester_base[0]) + " " + std::to_string(f.tester_base[1]) + " " + std::to_string(f.tester_base[2]) + " com " +
                          std::to_string(f.tester_centre_of_mass[0]) + " " + std::to_string(f.tester_centre_of_mass[1]) + " " + std::to_string(f.tester_centre_of_mass[2]) + " top " +
                          std::to_string(f.tester_top[0]) + " " + std::to_string(f.tester_top[1]) + " " + std::to_string(f.tester_top[2]));
        };
        for (const auto& vid : now)
            if (!s.inside.contains(vid)) {
                if (f.player == local_ && !pinned_) entered_at_[vid] = sim_count_; // turn_trick
                traced("enter", vid);
                post_now("triggerentercollision", {{"VolumeID", V::string(vid)}, {"PlayerID", V::number(f.player)}});
            }
        for (const auto& vid : s.inside)
            if (!now.contains(vid)) {
                traced("exit", vid);
                post_now("triggerexitcollision", {{"VolumeID", V::string(vid)}, {"PlayerID", V::number(f.player)}});
            }
        s.inside = std::move(now);
    }
    // PhysOutModule_MissionSystem::GenerateScoringMessages on the player's frame (Party Play's mapping, per player).
    void messages(const net::MissionFrame& f) {
        const int id = f.player;
        const V pid = V::number(id);
        Seat& s = seats_[static_cast<std::size_t>(id)];
        s.in_air = f.is_in_state_air;
        s.air_first = f.current_air_initial_scorable;
        if (f.is_teleport_finished) s.teleporting = false; // before the tick's update, whatever the message's place below
        if (f.finished_air) {
            s.spins = std::abs(f.finished_air->player_spin180_count);
            if (f.finished_air->landed_successfully) s.last_trick = std::make_pair(f.finished_air->first_scorable_id, true);
            post_now("aircompleted", {{"PlayerID", pid}, {"FirstScorableId", V::number(f.finished_air->first_scorable_id)}, {"Wipedout", V::number(f.finished_air->landed_successfully ? 0 : 1)}});
        }
        if (f.sequence_begun) {
            s.line_start = visual_game_tick();
            post_now("sequencebegin", {{"PlayerID", pid}});
        }
        if (skate2_graph_ && f.sequence_completed && !f.sequence_completed->successfully) // ==== online ==== Rust MF:381: every line
            post_now("sequencecomplete", {{"PlayerID", pid}, {"SequenceScore", V::number(static_cast<double>(f.sequence_completed->score))}, {"Wipedout", V::boolean(true)}});
        if (f.sequence_completed && f.sequence_completed->successfully) {
            // Trick.GetCompletedSequenceScore reads the frame's finished sequence score; the objectives hear the message
            // as the queue delivers it (received()).
            s.sequence = static_cast<double>(f.finished_sequence_score ? f.finished_sequence_score : f.sequence_completed->score);
            log.push_back("ONLINE_CHALLENGE player " + std::to_string(id + 1) + " line " + std::to_string(f.sequence_completed->score));
            post_now("sequencecomplete", {{"PlayerID", pid}, {"SequenceScore", V::number(static_cast<double>(f.sequence_completed->score))}, {"Wipedout", V::boolean(false)}, {"StartTick", V::number(s.line_start)}});
        }
        s.hom = static_cast<int>(f.hom_score);
        if (skate2_graph_) { // ==== online ==== Rust MF:401-415: once per bail, under 0.5 s to go, re-armed by wipeoutover
            if (!s.almost_over && f.is_wipeout_teleport_pending && f.time_until_wipeout_teleport < 0.5f) {
                post_now("wipeoutalmostover", {{"PlayerID", pid}, {"TimeToTeleport", V::number(f.time_until_wipeout_teleport)}});
                s.almost_over = true;
            }
            if (f.hom_bail_completed) s.almost_over = false;
        } else {
            if (f.is_wipeout_teleport_pending && !s.almost_over) post_now("wipeoutalmostover", {{"PlayerID", pid}, {"TimeToTeleport", V::number(f.time_until_wipeout_teleport)}});
            s.almost_over = f.is_wipeout_teleport_pending;
        }
        if (f.hom_bail_completed) post_now("wipeoutover", {{"PlayerID", pid}});
        if (f.just_wiped_out) post_now("wipeout", {{"PlayerID", pid}, {"IsAPhysicsTeleport", V::boolean(f.physics_requested_teleport)}});
        int bones = 0;
        for (const std::int32_t level : f.hom_bail.bone_damage_levels) bones += level >= 2 ? 1 : 0;
        if (!skate2_graph_ && bones > s.bones && s.bones >= 0 && f.wiping_out) post_now("bonesbroken", {{"PlayerID", pid}}); // Rust never posts it
        s.bones = bones;
        if (f.is_offboard_and_not_hippy_jumping && !f.was_offboard_and_not_hippy_jumping) post_now("skateroffboard", {{"PlayerID", pid}});
        if (f.is_teleport_finished) post_now("skaterteleportcomplete", {{"PlayerID", pid}});
    }

    std::unique_ptr<sm::ChallengeDatabase> db_;
    sm::ChallengeDatabase::Challenge challenge_;
    sm::ChallengeGraphCode graph_;
    std::shared_ptr<sm::Skate2OnlineChallenge> skate2_challenge_; // ==== online ==== load_skate2: what graph_ / self_ came from
    bool loaded_ = false;
    std::shared_ptr<const sm::ChallengeDataProvider> self_;
    sa::MissionSpatialIndex index_;
    std::unique_ptr<sm::ChallengeContext> context_;
    std::unique_ptr<sm::ChallengeRuntime> runtime_;
    std::vector<Seat> seats_;
    int local_ = 0, turn_ = -1, camera_player_ = -1, view_player_ = -1; // camera_player_: none until Online.SwitchCamera
    bool turn_restart_ = false; // ==== online 1-Up turn ==== (own_turn_rules) the turn player's facts begin a new run after this tick
    int run_lead_max_ = 0;      // the most display_lead() was while the local skater was unpinned (for the log)
    std::map<int, std::map<std::string, Indicator>> indicator_groups_; // VisualIndicators groups by CreateGroup id
    int tick_local_ = 0;             // Online.GetLocalPlayerID this tick (see set_input_player)
    std::vector<double> hud_loaded_; // the HUD groups created since the last tick's flush: their hudloaded hashes
    // The presentation director.
    // turn_trick (HOST test aid): the simulation ticks, the ticks since the local skater was unpinned (-1 pinned), and when
    // it entered each volume since
    int sim_count_ = 0, unpinned_ticks_ = -1;
    std::map<std::string, int> entered_at_;
    enum class Wait { none, effect, timer, teleport, scene };
    // ==== online ==== scenes of a Skate 2 graph round (scene_length): the one running here, the ends logged and not yet
    // delivered, the count of ends seen
    struct NisLog {
        std::uint32_t seq = 0;
        std::uint8_t notification = 1;
        bool sent = false;
    };
    std::vector<NisLog> nis_log_;
    std::uint32_t nis_seen_ = 0;
    int scene_ticks_ = 0;
    std::string scene_name_;        // scene_view
    int scene_total_ = 0;
    std::uint32_t scene_serial_ = 0;
    bool plays_scene(const std::string& scene) const { return scene_length && !scene.empty() && scene_length(scene).has_value(); }
    // The scene starts here: it runs its length in simulation ticks (the viewer shows it: scene_view). One still running: the new one is
    // dropped on this game, as the Rust port drops it; the leader's announcement moves the script on all the same.
    void start_scene(const std::string& scene) {
        const auto seconds = scene_length ? scene_length(scene) : std::nullopt;
        if (!seconds || scene_ticks_ > 0) return;
        scene_ticks_ = std::max(1, static_cast<int>(*seconds * 60.f + 0.5f));
        scene_name_ = scene;
        scene_total_ = scene_ticks_;
        ++scene_serial_;
        log.push_back("ONLINE_CHALLENGE scene " + scene + " (" + std::to_string(scene_ticks_) + " ticks)");
    }
    std::map<int, std::vector<V>> presentations_; // each group's events (scene events are not kept)
    std::deque<int> presentation_queue_;
    int presenting_ = -1, presentation_value_ = 0;
    std::size_t presentation_at_ = 0;
    Wait presentation_wait_ = Wait::none;
    // The scene and speech ends other games announced, by kind.
    std::uint32_t nis_delivered_ = 0;
    std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> speech_delivered_;
    bool turn_based_ = false, spawn_on_board_ = true, pinned_ = false, teleport_done_ = false, completed_ = false, finished_reported_ = false;
    bool ran_ = false, finished_free_ = false; // ==== Skate 2 finished ==== unpinned once this round / skating freely after the run
    std::optional<net::MissionFrame> held_facts_; // ==== Skate 2 finished ==== the frame the round hears while it skates freely
    bool marker_spawn_request_ = false, marker_set_request_ = false, marker_clear_request_ = false; // ==== session marker ====
    // ==== online ==== a Skate 2 graph round (set_skate2_graph) and what its natives asked of the local skater
    bool skate2_graph_ = false, manuals_connect_ = true, hom_visuals_ = true;
    std::optional<bool> manuals_rule_; // ==== manuals connect ==== the loaded challenge's rule (sm::ChallengeDatabase::manuals_are_connectors)
    std::vector<std::string> manual_boxes_; // ==== manual boxes ==== the loaded challenge's (volume ids, hex)
    bool manual_in_ = false;                // the local player inside one of them
    bool cumulative_ = false;          // ==== demo files v2 ==== a Session Spot (cumulative()), as loaded
    static bool cumulative_of(const std::shared_ptr<const sm::ChallengeDataProvider>& data) {
        try {
            if (data) for (const char* name : {"CumulativeScoring", "ContestCumulativeScoring"}) if (const auto f = data->field(name); f && f->truthy()) return true;
        } catch (const std::exception&) {}
        return false;
    }
    // ==== online 0.3.6 ==== the extended rounds (the Rust port's Round / OnlineChallenge fields of the same names)
    bool option_infinite_rounds_ = false;
    std::uint32_t option_round_lock_ = 0, round_lock_ = 0;
    std::vector<std::uint8_t> carry_bytes_;
    std::vector<std::uint64_t> users_;
    bool spot_battle_join_ = false, infinite_rounds_ = false, ended_ = false, end_pending_ = false, end_due_ = false, end_taken_ = false;
    bool join_wanted_ = false, carry_wanted_ = false, parked_ = false;
    bool one_up_join_ = false; // ==== online 0.3.7 1-Up join ==== the round is a 1-Up whose graph takes the join's wrappers
    // ==== CE 1-Up time limits ==== (user 2026-12-09: "when a player joins a 1up it stalls the lobby on a black screen", then
    // "Yes, add it" to a time limit). HOST: neither TU3 nor the Rust port has one for a 1-Up (the 0.3.7 server's Stalled
    // report counts in S.K.A.T.E. alone, and a host kick bars the player's address from the game for good).
    // - kStallLimitTicks: a 1-Up round that waits this long at one tick for one player's facts takes that player as gone
    //   (as if they left: playerdisconnected at that tick). Every game of the round waits on the same tick for the same
    //   missing facts, so each one drops the player at that tick.
    // - kHoldLimitTicks: a 1-Up held for a joiner (Online.OneUpHold 1) that the server has not loaded again this many round
    //   ticks after the hold sets its run up as it would have (pc_one_up_unhold); the joiner waits for the 1-Up's end. The
    //   games that held at the same tick go on at the same tick.
    static constexpr int kStallLimitTicks = 15 * 60;
    static constexpr std::uint32_t kHoldLimitTicks = 10 * 60;
    bool one_up_ = false;           // the round is a 1-Up (type 32)
    std::uint32_t parked_at_ = 0;   // the round tick the 1-Up held at
    std::vector<std::string> stalled_out_; // the names of players the stall limit took out, for the game's notice
    std::optional<V> restore_;                              // the carried state for Online.TakeCarry (pc_spot_battle_restore)
    std::optional<std::vector<std::uint8_t>> carry_out_;     // the held battle's state for the server
    // A decoded carry as pc_spot_battle_restore reads it (runtime.rs carry_table): the script's own one-based players.
    V carry_value(const net::SpotBattleCarry& carry) const {
        V root = V::table();
        root.set("Round", V::number(carry.round));
        root.set("Played", V::number(carry.played));
        V order = V::table(), ranking = V::table(), score = V::table(), bonus = V::table();
        for (const std::int32_t index : carry.order) order.items.push_back(V::number(index + 1));
        const std::size_t players = std::max(carry.order.size(), carry.ranking.size());
        score.items.assign(players, V::number(0));
        bonus.items.assign(players, V::boolean(false));
        for (const auto& rank : carry.ranking) {
            ranking.items.push_back(V::number(rank.player + 1));
            if (rank.player >= 0 && static_cast<std::size_t>(rank.player) < players) {
                score.items[static_cast<std::size_t>(rank.player)] = V::number(rank.score);
                bonus.items[static_cast<std::size_t>(rank.player)] = V::boolean(rank.bonus);
            }
        }
        root.set("Order", std::move(order)).set("Ranking", std::move(ranking)).set("Score", std::move(score)).set("Bonus", std::move(bonus));
        if (carry.vote) root.set("VoteScore", V::number(carry.vote->first)).set("VotePlayer", V::number(carry.vote->second + 1));
        return root;
    }
    // ==== online 0.3.7 1-Up join ==== Online.OneUpCarry(pc_one_up_capture's table): where it is a 1-Up's state with a row for
    // every player of the round (runtime.rs one_up_join), the 1-Up holds (parked) and the state goes to the server, its
    // players named by user id (send_challenge_carry); else false, and setup_run sets the run up as ever (the next one asks again).
    bool one_up_carry(const V& table) {
        const auto carry = one_up_carry_from_script(table, player_count());
        if (!carry) {
            log.push_back("ONLINE_CHALLENGE tick " + std::to_string(processed_) + ": the 1-Up's state does not read as one between two runs: it goes on, the player waits");
            return false;
        }
        carry_wanted_ = false;
        auto bytes = net::encode_one_up_carry(*carry, users_);
        if (!bytes) { // ==== CE 1-Up time limits ==== no hold without a state on its way: nothing would load the 1-Up again
            log.push_back("ONLINE_CHALLENGE tick " + std::to_string(processed_) + ": the 1-Up's state names a player its table has not: not sent, the 1-Up goes on, the player waits");
            return false;
        }
        parked_ = true;
        parked_at_ = processed_;
        log.push_back("ONLINE_CHALLENGE tick " + std::to_string(processed_) + ": the 1-Up holds at start " + std::to_string(carry->start) + " for a player joining it (" +
                      std::to_string(bytes->size()) + " bytes)");
        carry_out_ = std::move(*bytes);
        return true;
    }
    // Online.SpotBattleCarry(pc_spot_battle_capture's table): the battle holds (parked) and its state goes to the server,
    // its players named by user id (send_spot_battle_carry); a state naming a player the table has not is not sent.
    void spot_battle_carry(const V& table) {
        const auto whole = [](const V* v) { return v && v->kind == V::Kind::Number && std::isfinite(v->n) ? static_cast<std::int32_t>(v->n) : 0; };
        net::SpotBattleCarry carry;
        carry.round = whole(table.get("Round"));
        carry.played = whole(table.get("Played"));
        if (const V* order = table.get("Order"))
            for (const V& item : order->items) carry.order.push_back(whole(&item));
        if (const V* ranking = table.get("Ranking"))
            for (const V& entry : ranking->items)
                if (entry.items.size() >= 3) carry.ranking.push_back({whole(&entry.items[0]), whole(&entry.items[1]), entry.items[2].truthy()});
        if (const V* score = table.get("VoteScore"); score && table.get("VotePlayer")) carry.vote = std::make_pair(whole(score), whole(table.get("VotePlayer")));
        parked_ = true;
        carry_wanted_ = false;
        if (auto bytes = net::encode_carry(carry, users_)) {
            log.push_back("ONLINE_CHALLENGE tick " + std::to_string(processed_) + ": the battle holds at round " + std::to_string(carry.round) + " for a player joining it (" +
                          std::to_string(bytes->size()) + " bytes)");
            carry_out_ = std::move(*bytes);
        } else {
            log.push_back("ONLINE_CHALLENGE the battle's state names a player its table has not: not sent");
        }
    }
    std::optional<int> trick_pattern_;
    std::map<std::uint8_t, std::int32_t> pending_votes_; // votes to send until a consumed note carries them
    std::uint8_t contributors_ = 0xff;
    std::uint32_t processed_ = 0, produced_ = 0, syncs_ = 0;
    std::optional<std::uint32_t> sync_round_; // the sync point this game waits at
    std::string sync_location_;               // its location (each game's skater goes to its spawn point there when released)
    std::string skate1_waiting_;              // ==== Skate 1 Spot Battles ==== the battle's waiting locator (resume_sync), else empty
    bool skate2_own_ = false, timer_cut_ = false; // ==== Skate 2 timer cut ==== a Skate 2 map challenge (load_skate2_own); the cut's log
    party_play::RunTimerCut cut_;                 // ==== Skate 2 timer cut ====
    bool sync_told_ = false;
    std::set<std::uint32_t> released_;
    int waiting_ = 0;
    bool stopped_ = false;
    net::FactsScope scope_; // everything: every group travels (as the Rust port's own-graph games)
    net::FactsCoder local_coder_;
    std::map<std::uint32_t, net::MissionFrame> local_frames_;
    std::map<std::uint32_t, net::FactsNotes> local_notes_;
    std::vector<std::uint8_t> pending_left_;
    std::vector<OutFacts> outgoing_;
    std::optional<Result> result_;
    std::set<std::string> volumes_;
    std::filesystem::path missions_big_; // the missions.big the round's places come from (empty: a custom map's box)
    mutable std::map<std::uint64_t, std::optional<skate3::viewer::IndicatorSplineTu3>> arena_cache_; // arena_spline's reads
    std::string volume_state_;
    sm::ChallengeFades fades_;
    RoundRandom random_;
    online_facts::FrameBuilder facts_; // ==== online facts ==== the local skater's frames
};

} // namespace online_challenge
#endif
