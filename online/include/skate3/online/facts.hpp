#pragma once
// Online play: the facts a player's skater gives an online challenge each tick, as the Skate 2 Rust port codes them
// (skate2-core `online/facts.rs`, `docs/online/facts.md`): what the challenge reads of another player's completed
// PhysOutModule_MissionSystem output. Each player sends that part of its own; every game runs the challenge on all of
// them in the same tick order.
//
// What a challenge reads depends on its type (FactsScope). The rest stays at its default on every game, the owner's
// included (FactsScope::shared), so every game runs the challenge on the same values. A frame is coded against the
// player's previous one, losslessly: the smooth values the scope reads as the Elias gamma code of their distance (in
// the order of their float bits) from where the two values before extrapolate, everything else as the XOR of a fixed
// layout with the previous tick's, its zero runs skipped.
#include "skate3/online/crypto.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace skate3::online {

// The context lists of an air (the objectives' contextual records): five groups of eight (uid, kind) and their counts.
struct ContextUidLists {
    std::array<std::array<std::pair<std::uint32_t, std::int32_t>, 8>, 5> uids{};
    std::array<std::uint32_t, 5> counts{};
    bool operator==(const ContextUidLists&) const = default;
};

struct FinishedGrind { // cMsgGrindCompleted
    float length = 0.f;
    std::uint64_t pathed_guid = 0, local_guid = 0;
    bool operator==(const FinishedGrind&) const = default;
};

struct FinishedAir { // mAirFinishedData (cMsgAirCompleted)
    bool landed_successfully = false;
    std::int32_t first_scorable_id = 0;
    bool landing_was_sketchy = false;
    std::int32_t player_spin180_count = 0;
    bool started_switched = false, grab_occured = false, tweak_occured = false;
    std::int32_t in_air_frames = 0;
    float height_to_peak = 0.f, horizontal_distance = 0.f, grab_time = 0.f;
    std::int32_t player_num_flips = 0;
    std::array<std::array<bool, 2>, 10> big_trick_thresholds{};
    ContextUidLists initial_context, end_context, accumulated_context;
    bool operator==(const FinishedAir&) const = default;
};

struct FinishedSequence { // cMsgSequenceComplete
    std::uint32_t score = 0, start_visual_tick = 0, start_sim_tick = 0, replay_start_frame = 0, trick_count = 0, stored_trick_count = 0;
    bool successfully = false;
    bool operator==(const FinishedSequence&) const = default;
};

struct EndedTrick { // cMsgTrickComplete
    bool is_valid = false, was_a_tap_trick = false;
    std::uint32_t trick_index = 0;
    std::int32_t trick_type = 0;
    float score = 0.f;
    bool started_switched = false;
    std::uint64_t trick_attrib_key = 0;
    bool operator==(const EndedTrick&) const = default;
};

struct HomBail { // the Hall of Meat bail (without its save image)
    std::array<std::int32_t, 25> bone_damage_levels{};
    std::uint32_t score = 0;
    std::array<std::uint32_t, 6> bone_scores{};
    std::array<std::uint32_t, 9> bonus_scores{};
    float overall_duration = 0.f;
    std::uint32_t max_air_frames = 0;
    float accumulated_air_drop_height = 0.f, rotation = 0.f, moving_duration = 0.f, skeleton_over_duration = 0.f, severe_duration = 0.f;
    std::array<std::uint32_t, 3> entity_counts{};
    std::uint32_t security_guards_hit = 0;
    float max_air_drop_height = 0.f;
    std::uint32_t accumulated_air_drop_frames = 0, bone_score = 0, bonus_score = 0, rotation_score = 0, num_body_tweaks_performed = 0;
    float bail_speed = 0.f;
    std::int32_t current_body_tweak = 0;
    bool operator==(const HomBail&) const = default;
};

inline constexpr std::int32_t GESTURE_NONE = 35; // eAnimGestureNames::Count: no gesture

// One tick of a skater's mission system output, as the challenge reads it.
struct MissionFrame {
    std::int32_t player = 0;
    bool local = false;
    std::array<float, 3> position{};
    // The trigger tester's three points (every game runs every player's trigger volume tests) and their validity.
    std::array<float, 3> tester_base{}, tester_top{}, tester_centre_of_mass{};
    bool tester_valid = false;
    // Core, always sent.
    bool physics_requested_teleport = false, teleporting = false, is_regular_stance = false, just_wiped_out = false;
    bool hom_bail_in_progress = false, hom_bail_completed = false, is_teleport_finished = false;
    // Local only (never sent): MissionSystem::Update's local branch.
    bool is_pushing = false, is_physically_pushing = false, is_new_auto_pump = false;
    // By group.
    float deck_speed = 0.f, surface_speed = 0.f;
    bool is_wipeout_teleport_pending = false;
    float time_until_wipeout_teleport = 0.f;
    std::optional<FinishedGrind> finished_grind;
    bool is_in_state_grinding = false;
    float finished_grind_length = 0.f;
    bool filtered_grinding = false;
    std::uint64_t filtered_grind_pathed_guid = 0, filtered_grind_local_guid = 0;
    std::optional<FinishedAir> finished_air;
    std::array<std::array<bool, 2>, 15> big_trick_achieved{};
    struct GrindObject {
        bool valid = false;
        std::int32_t kind = 0;
        std::uint32_t id = 0;
        bool operator==(const GrindObject&) const = default;
    } finished_grind_object;
    std::optional<float> finished_manual, finished_powerslide;
    bool is_in_state_air = false;
    std::int32_t current_air_initial_scorable = 0;
    bool skateboard_airborne = false;
    std::vector<EndedTrick> tricks_ended;
    bool in_a_current_trick = false;
    std::vector<std::int32_t> active_trick_types;
    std::vector<std::pair<bool, std::int32_t>> active_tricks;
    bool sequence_begun = false;
    std::optional<FinishedSequence> sequence_completed;
    bool in_sequence = false;
    std::uint32_t finished_sequence_score = 0;
    std::array<bool, 3> finished_pattern_matches{}, current_pattern_matches{};
    std::array<std::uint8_t, 14> trick_types_in_completed_sequence{};
    std::int32_t banked_point_change = 0;
    std::uint32_t hom_score = 0;
    HomBail hom_bail;
    std::optional<std::int32_t> performed_gesture;
    std::int32_t current_gesture = 0;
    bool is_onboard_or_hippy_jumping = false, was_onboard_or_hippy_jumping = false;
    bool is_offboard_and_not_hippy_jumping = false, was_offboard_and_not_hippy_jumping = false;
    bool is_grabbing_object = false;
    // PLAYER_STATE.
    bool sequence_completed_successfully = false, is_in_state_ground = false;
    float moving_wipeout_duration = 0.f, manual_length = 0.f, manual_time = 0.f;
    std::uint32_t anim_trick_bits = 0;
    bool wiping_out = false, is_riding_fakie = false, is_riding_switch = false;
    std::optional<std::int32_t> vote; // votes travel as FactsNotes
    bool operator==(const MissionFrame&) const = default;
};

// The groups of a frame one challenge type reads of another player.
namespace facts_group {
inline constexpr std::uint32_t DECK_SPEED = 1u << 0, SURFACE_SPEED = 1u << 1, WIPEOUT_ALMOST_OVER = 1u << 3, GRIND = 1u << 4, GRIND_STATE = 1u << 5, GRIND_DISTANCE = 1u << 6,
                               GRINDING = 1u << 7, AIR = 1u << 8, AIR_CONTEXTS = 1u << 9, ACHIEVEMENTS = 1u << 10, AIR_STATE = 1u << 11, AIRBORNE = 1u << 12, TRICKS = 1u << 13,
                               TRICK_ACTIVE = 1u << 14, ACTIVE_TRICKS = 1u << 15, SEQUENCE = 1u << 16, IN_SEQUENCE = 1u << 17, SEQUENCE_SCORE = 1u << 18, PATTERNS = 1u << 19,
                               SEQUENCE_TYPES = 1u << 20, POINTS = 1u << 21, HOM_SCORE = 1u << 22, HOM_BAIL = 1u << 23, GESTURES = 1u << 24, GESTURE_STATE = 1u << 25,
                               BOARD = 1u << 26, GRABBING = 1u << 27, PLAYER_STATE = 1u << 28;
inline constexpr std::uint32_t OBJECTIVES = GRIND | AIR | TRICKS | SEQUENCE | SEQUENCE_SCORE | POINTS | BOARD | GRABBING;
} // namespace facts_group

// What the challenges of one type read of another player's facts.
class FactsScope {
public:
    constexpr FactsScope() = default; // everything
    explicit constexpr FactsScope(std::uint32_t groups) : groups_(groups) {}
    // The scope of a game challenge type (challenge_global_data.ChallengeType): S.K.A.T.E. 4, Best Trick 8, Spot Battle
    // 9, Jam 15, Death Race 19, Hall of Meat 31 and 1-Up 32. Any other type reads everything.
    static constexpr FactsScope for_challenge_type(std::int32_t challenge_type) {
        using namespace facts_group;
        switch (challenge_type) {
        case 4: return FactsScope(DECK_SPEED | AIR | AIR_STATE | SEQUENCE | IN_SEQUENCE | SEQUENCE_SCORE | PATTERNS);
        case 8:
        case 15: return FactsScope(OBJECTIVES | SURFACE_SPEED | SEQUENCE_TYPES | HOM_SCORE);
        case 9: return FactsScope(OBJECTIVES | WIPEOUT_ALMOST_OVER);
        case 19: return FactsScope(OBJECTIVES | GRIND_DISTANCE | TRICK_ACTIVE | AIRBORNE);
        case 31: return FactsScope(OBJECTIVES | WIPEOUT_ALMOST_OVER | HOM_SCORE);
        case 32: return FactsScope(SEQUENCE | AIR_STATE | AIRBORNE | GRIND_STATE);
        default: return FactsScope();
        }
    }
    // Everything the facts can carry (FactsScope::ALL).
    static constexpr FactsScope all() { return FactsScope(); }
    // The scope of a round as the Rust port picks it (session/online/online_challenge.rs start_online_round): a game that
    // runs Skate 3's own graph (the 1-Up) reads everything; else the scope of the game challenge type of the lobby's net
    // challenge type (online/catalog.rs game_challenge_type: own the spot 0 -> 9, slap 1 -> 12, best trick 2 -> 8, jam 3
    // -> 15, 1-Up 4 -> 32, S.K.A.T.E. 5 -> 4, death race 6 -> 19, hall of meat 7 -> 31, free skate 8 -> 22); an unknown
    // net type reads everything.
    static constexpr FactsScope for_round(std::uint8_t net_type, bool own_graph) {
        if (own_graph) return all();
        constexpr std::int32_t game_types[] = {9, 12, 8, 15, 32, 4, 19, 31, 22};
        return net_type < 9 ? for_challenge_type(game_types[net_type]) : all();
    }
    constexpr std::uint32_t groups() const { return groups_; }
    constexpr bool operator==(const FactsScope&) const = default;
    constexpr bool has(std::uint32_t group) const { return (groups_ & group) != 0; }
    constexpr bool reads_smooth(std::size_t index) const {
        using namespace facts_group;
        return index <= 8 ? true : index == 9 ? has(DECK_SPEED) : index == 10 ? has(SURFACE_SPEED) : index == 11 ? has(WIPEOUT_ALMOST_OVER) : index <= 19 ? has(HOM_BAIL) : has(PLAYER_STATE);
    }
    // The frame every game runs the challenge on: the groups outside the scope at their defaults, the root position at
    // the tester's base, no vote. The owner's own frame keeps the pushes MissionSystem::Update reads of the local skater.
    MissionFrame shared(const MissionFrame& frame) const;

private:
    std::uint32_t groups_ = 0xffffffffu;
};

// The frame of a tick a player sends no facts for (pinned, watching another player's turn): its last facts' state
// with nothing new happening in it.
MissionFrame standing_frame(const MissionFrame& frame);

// ==== Skate 2 timer cut ==== a frame whose tricks score nothing (no finished air / grind / manual / powerslide, ended tricks,
// gesture, begun or landed line, banked points) and that keeps everything else live: the bail's end (wipeoutover), the
// teleports and a bailed line's end, which the round's script waits on to end the turn.
MissionFrame scoreless_frame(const MissionFrame& frame);

// A player's frames as they are coded, each against the one before; alike on the sending and receiving side.
class FactsCoder {
public:
    static constexpr std::size_t smooth_values = 23;
    explicit FactsCoder(FactsScope scope = FactsScope()) : scope_(scope) {}
    // The next tick's frame, coded. The frame is expected in its shared form.
    Bytes encode(const MissionFrame& frame);
    // The next tick's frame, decoded as player `player`; nullopt for data that is not a coded frame (the coder is then
    // out of step with its sender).
    std::optional<MissionFrame> decode(ByteSpan data, std::int32_t player);

private:
    struct History {
        std::uint8_t samples = 0;
        std::array<std::uint32_t, smooth_values> last{}, before{};
        std::int64_t predict(std::size_t index) const;
        void push(const std::array<std::uint32_t, smooth_values>& values);
    };
    struct Sticky { // the events' last values, which they keep in the layout while absent
        FinishedGrind grind;
        FinishedAir air;
        float manual = 0.f, powerslide = 0.f;
        std::int32_t gesture = 0;
        FinishedSequence sequence;
    };
    FactsScope scope_;
    Bytes previous_;
    History history_;
    Sticky sticky_;
};

} // namespace skate3::online
