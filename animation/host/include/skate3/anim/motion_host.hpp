#pragma once
// Persistent MotionGraph host called by the stock MotionGraph controller
// (skate-game graph_host/motion.rs MotionHost, motion_execute.rs dispatch) and
// its per-tick entry (the MotionGraph half of skater_animation.rs
// SkaterAnimation::advance, actor Phase1/2/3 82592FD8/82593128/82593230).
//
// Structure port, wave 1: every reference field, operation, instance and
// dispatch route exists; family execution bodies not yet ported throw
// "MotionGraph <family> execution not yet ported: <operation>", which `run`
// collects into the tick diagnostics exactly as the reference collects any
// Err, and update_graph then fails the tick. Physical/gameplay observations are
// std::optional: empty means the producer has not published (never a default).
// Provenance: RECOVERED per reference.
#include "skate3/anim/animation_metadata.hpp"
#include "skate3/anim/graph_compile.hpp"
#include "skate3/anim/motion/instances.hpp"
#include "skate3/anim/motion/operations.hpp"
#include "skate3/anim/motion/outputs.hpp"
#include <functional>
#include <map>
#include <memory>

namespace skate3::anim::motion {

// Completed physical outputs the actor publishes before the MotionGraph tick
// (skater_animation.rs publish_physical).
struct MotionPhysical {
    riding::turning::Physical turning;
    std::pair<bool, bool> stance{}; // (fakie, mirrored)
    float forward_speed{};
    float time_since_teleport{};
    bool is_switch{};
    std::optional<push::PushFootFrame> foot_frame;
};

// Stock Attribulator settings the reference MotionHost::from_graph loads from
// skate_data Collections (anim_motion/*, anim_carving/default, anim_wipeout,
// animation/default) plus PushingSettings' authored R_PUSH* clip metadata.
// load_motion_settings fills every entry; an empty entry (hand-built hosts in
// tests) is an absent producer and the consuming family throws.
struct MotionSettings {
    std::optional<push::PushingSettings> pushing;
    std::optional<grind::Settings> grind;
    std::optional<wipeout::Settings> wipeout;
    std::optional<riding::bump::Settings> bump;
    std::optional<riding::turning::Settings> turning;
    std::optional<riding::crouching::Settings> crouching;
    std::optional<riding::body_tilt::Settings> body_tilt;
    std::optional<riding::pumping::Settings> pumping;
    std::optional<sliding::Settings> sliding;
    std::optional<air::SpinSettings> spin;
    std::optional<air::AirLegSettings> air_leg;
    std::optional<riding::kickturn::Settings> kickturn;
    std::optional<riding::manual::Settings> manual;
    std::optional<air::HippyJumpSettings> hippy_jump;
    std::optional<air::FingerFlipSettings> finger_flip;
    std::optional<moving_object::Settings> moving_object; // TU3 (beyond the reference): the MovingObject strength curve
};

// MotionHost::from_graph's settings loads, in the reference's evaluation order
// (PushingSettings::load first, then the struct fields grind, wipeout, bump,
// turning, crouching, body_tilt, pumping, sliding, spin, air_leg, kickturn,
// manual, hippy_jump, finger_flip), so the first failing load reports the same
// error. `metadata` supplies the authored R_PUSH* clip attributes.
MotionSettings load_motion_settings(const StockCollections& data, const AnimationMetadata& metadata);

// What the actor consumes after the MotionGraph tick (skater_animation.rs):
// the SkaterAnim flag owner, the AirDismounting 15184 request, the relative
// stance and the ResetSkaterAnimation request to clear the AG intent map.
struct MotionGraphPublication {
    std::uint32_t skater_animation_flags{};
    std::optional<std::int32_t> air_dismount_revert_frames; // taken from the owner
    std::uint32_t relative_stance{};
    bool reset_action_intents{}; // taken from the owner
    float animation_phase{};
};

class MotionHost final : public graph::ControllerHost {
public:
    // MotionHost::from_graph: instantiate every authored operation through
    // Binding::instantiate_operations(MotionFactory), bind condition states
    // (motion_conditions.rs bind_states), allocate one Instance per runtime
    // behaviour and build the capability report. `metadata` backs the stock
    // tree factory (and the clip queries of later families).
    static MotionHost from_graph(const graph::LoadedGraph& graph, MotionSettings settings,
                                 std::shared_ptr<const AnimationMetadata> metadata, PlaybackContext playback_context);

    // ---------------------------------------------------------------- per tick
    // ActionGraph -> MotionGraph handover (accept_action_graph): clears the
    // diagnostics, copies turning/effects/controls, takes the AG authored values
    // as action_intents and replaces the MG intent map with the AG motion effects.
    void accept_action_graph(MotionGraphInput input);
    // MotionGraph half of SkaterAnimation::advance: begin_graph_update,
    // accept_action_graph, animation_phase in, controller.update(program, dt,
    // *this), phase out; throws std::runtime_error(errors.join("\n")) when the
    // tick produced diagnostics, then the owner publications. `controller`
    // and `program` are the MotionGraph's (graph.runtime.program).
    MotionGraphPublication update_graph(graph::Controller& controller, const graph::Program& program, float dt,
                                        MotionGraphInput input, float animation_phase);
    // Animation half after the actor consumed the publication: apply_parameters,
    // advance(dt, phase), refresh_tree_attributes. Pose evaluation follows via
    // animation.evaluate_pose once the actor applied the stance events.
    void advance_animation(float dt, float phase);

    // EndGesture: the graph-wide gesture channel owner (all CharacterGesture instances).
    void end_gesture_channels();

    // ---------------------------------------------------------------- ControllerHost
    std::uint32_t condition_activation(graph::ConditionId condition, const Frame& frame) override;
    graph::Context context() const override { return {}; }
    std::uint32_t allocate(BehaviorId behavior, const Frame& frame) override;
    void begin(BehaviorId behavior, const graph::Context& context, const Frame& frame) override;
    void update(BehaviorId behavior, const graph::Context& context, const Frame& frame) override;
    void end(BehaviorId behavior, const graph::Context& context, const Frame& frame) override;
    void hook(graph::HookId hook, const Frame& frame) override;
    void release(std::uint32_t) override {}

    // motion_execute.rs dispatch (throws the family error).
    void execute(BehaviorId behavior, const Frame& frame, Phase phase);
    Instance& instance(BehaviorId behavior);

    // ---------------------------------------------------------------- reference fields
    MotionAnimation animation;
    PlaybackContext playback_context;
    ConditionInputs condition_inputs;
    std::optional<stock::GameplayConditions> gameplay_conditions;
    // ==== Realistic Mod ==== HOST (Community Edition): Manual Catch. While a held flip's motion intent (KickflipHold, HeelflipHold,
    // N_KickflipHold, N_HeelflipHold: the flick still held, TrickFromGesture's successor) is set, TimeToLand is false: the catch states'
    // "TimeToLand less 0.525 / 0.8" no longer catch the board for the player near the ground; letting the stick go (the hold intent
    // gone) catches it. False = TU3.
    bool host_manual_catch{};
    std::optional<bool> manual_exit;
    // Completed Skeleton PhysOut 536/540, native yaw-then-pitch order.
    std::optional<std::array<float, 2>> deck_yaw_pitch;
    std::optional<riding::RidingConditionInputs> riding_conditions;
    riding::MotionRandom condition_random;
    std::optional<native::Physical> native_physical;
    std::optional<air::PrelandingPhysical> prelanding_physical;
    std::optional<air::AirLegPhysical> air_leg_physical;
    std::optional<native::GesturePhysical> gesture_physical;
    std::optional<gesture::GesturePublication> gesture_publication;
    std::optional<offboard::ToggleBoardPhysical> toggle_board_physical;
    std::optional<offboard::RunoutObservation> runout_physical;
    std::optional<grind::Physical> grind_physical;
    std::optional<grind::conditions::Physical> grind_conditions;
    std::optional<hand::ShovePhysical> shove_physical;
    hand::HandServices hand_services;
    riding::turning::SlideLatch slide_latch;
    // Specific CA4 bit 26, getter 8258F900 / setter 8258F910; reset clears it.
    bool is_power_sliding{};
    native::ScorePacket score_packet;
    tricks::Requests trick_requests;
    std::pair<bool, bool> trick_height_settings{true, true};
    ActionControls action_controls;
    IntentMap action_intents;
    // Typed turning values transported from the ActionGraph boundary.
    TurningOutput turning_output;
    GraphEffects graph_effects;
    std::optional<std::map<std::string, float, std::less<>>> time_tags;
    std::optional<MotionPhysical> physical;
    // Completed Biped/OffBoard publications (absent until their owner exists).
    std::optional<float> offboard_cadence_phase;
    std::optional<std::uint32_t> offboard_locomotion_state;
    std::optional<std::uint32_t> ground_slope_type;
    std::optional<bool> biped_ground_thin;
    float animation_phase{};
    // SkaterAnim::MovingObjectsCoefficients (+15280; ISkaterAnim vt+88 / vt+92), shared by the MovingObject nodes.
    moving_object::Coefficients moving_object_coefficients;
    std::optional<push::PushState> push_state;
    bool applying_body_tilt{};
    std::optional<riding::crouching::Physical> crouching_physical;
    std::optional<riding::body_tilt::Physical> body_tilt_physical;
    // Trainer gate for the authored automatic fakie-to-switch transitions.
    bool hold_fakie{};
    std::vector<bool> automatic_fakie_conditions; // by binding operation id
    std::optional<riding::riding_fakie::Physical> fakie_physical;
    // PhysOutAnimation 158/157, used directly by IsRidingGoofy 82BA5AA8.
    std::optional<std::pair<bool, bool>> physical_stance;
    landing::Flags flags;
    std::optional<landing::Physical> landing_physical;
    std::optional<wipeout::Physical> wipeout_physical;
    wipeout::Controls wipeout_controls;
    // Native PhysOutGround pumping acceleration 268.
    std::optional<float> pumping_acceleration;
    // Completed PhysOutAnimation 112 acceleration before bump conditioning.
    std::optional<std::array<float, 4>> bump_acceleration;
    // 8258F488 seeds bit 24 and reset 825953B0 preserves it.
    bool allow_pumping{true};
    riding::RidingState riding;
    GraphDiagnostics errors;
    std::vector<std::optional<std::size_t>> state_parents;
    std::vector<MotionOperation> operations; // by binding operation id
    std::vector<Instance> instances;         // by runtime behaviour id
    graph::OperationRemap remap;
    MotionSettings settings;
    std::shared_ptr<const AnimationMetadata> metadata;
    // ==== trick packs ==== HOST (docs/MODDING.md "Trick packs"): while non-empty, every tree this host builds plays each clip's twin
    // "<tag>_<clip>" where a trick pack's bank has one (the ActionHost sets it when a pack trick begins; shared with it). Empty = TU3.
    std::shared_ptr<std::string> host_clip_tag = std::make_shared<std::string>();
    // Computed at load (the reference computes and discards it; retained here
    // for diagnostics only, it does not gate loading).
    GraphCapabilityReport capabilities;
    std::uint32_t next_instance{1};
    // TEST-ONLY hook (graph-level parity replay): called in update_graph after
    // the AG->MG handover (accept_action_graph) and before controller.update,
    // where the reference's actor-level scripted scenarios inject MG intents.
    // Empty by default; production never sets it.
    std::function<void(MotionHost&)> after_action_graph_handover;

private:
    explicit MotionHost(MotionAnimation animation);
    void run(BehaviorId behavior, const Frame& frame, Phase phase);
};

// motion_fakie_hold.rs bind: IsRidingFakie leaves in the transition
// expressions targeting Motion.OnBoard.OnGround.RidingIdle.Riding.Turning.Switch.
std::vector<bool> bind_automatic_fakie_conditions(const graph::Binding& binding);
inline bool fakie_blocked(bool enabled, const std::vector<bool>& gates, std::size_t operation) {
    return enabled && operation < gates.size() && gates[operation];
}

// motion_conditions.rs bind_states: CurrentState / InStateForTime / LastState
// resolve their name from the containing state (82C16C10, ascent enabled);
// InParentStateForTime takes the containing state itself (GetParentState 82C11B88).
void bind_states(const graph::LoadedGraph& graph, std::vector<MotionOperation>& operations);

} // namespace skate3::anim::motion
