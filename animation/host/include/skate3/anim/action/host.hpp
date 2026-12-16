#pragma once
#include <memory>
#include <map>
// Persistent ActionGraph host called by the stock ActionGraph controller.
// Port of skate-game graph_host/action.rs (ActionHost) and the ActionGraph
// half of skater_animation.rs SkaterAnimation::advance (actor Phase1/2/3
// 82592FD8/82593128/82593230). Implements graph::ControllerHost directly, as
// the reference does: concrete operations are reached through
// CompiledGraph::operations (OperationRemap).
//
// Per-tick protocol (skater_animation.rs advance + physics/animation_phase.rs):
//   1. the owner publishes the completed physical outputs into the public
//      fields: `stance` (fakie, mirrored), `condition_inputs`,
//      `physical_conditions` (State77 / State16), `gameplay_conditions`
//      (the same record the MotionGraph host receives) and `dropping_in`
//      (grind output +324);
//   2. prepare_input(ActionHostInput): clears the diagnostics, takes the tick,
//      the AG intent map (GenerateActionGraphIntents output, alive one tick),
//      the prior MG intent map and the cached animation attributes;
//   3. `is_tricking` = MotionGraph flag 27 observed before this frame's MG update;
//   4. Controller::update(program, dt, host); a non-empty `errors` fails the
//      tick (the reference returns errors.join("\n"));
//   5. output() -> ActionGraphOutput for MotionHost::accept_action_graph.
// advance() performs 2, 4 and 5. When the MotionGraph requests
// ResetSkaterAnimation the owner clears `action_intents` after the MG tick.
//
// Absent publications stay explicit (std::optional); a condition or behaviour
// that needs one records the reference's diagnostic instead of assuming a value.
// Provenance: RECOVERED per reference; leaves marked VERIFIED in their headers.
#include "skate3/anim/action/board_adjust.hpp"
#include "skate3/anim/action/nodes.hpp"
#include "skate3/anim/graph_compile.hpp"
#include "skate3/anim/input/graph_intents.hpp"
#include "skate3/anim/motion/outputs.hpp"
#include "skate3/anim/stock_collections.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace skate3::anim::action {

// Original State output consumed by 82BA1680 (+77) / 82BA16F0 (+16).
struct PhysicalConditions {
    bool requests_dismount{};
    std::uint32_t state{};
};

// outputs.rs ActionGraphInput with the AG map in the input module's
// name-keyed map: the gesture helpers (HasGestureIntent, select_trick,
// CreateTrickIntentFromGesture) consume input::IntentMap, which cannot be
// rebuilt from motion::ActionInput's already-keyed values.
struct ActionHostInput {
    std::uint64_t tick{};
    input::IntentMap controls;       // ActionInput: this tick's AG intents
    IntentMap prior_motion;          // PriorMotionState: MG intents carried from the MotionGraph
    // HasAnimAttribute 82BA3A78 reads the preceding cached tree attributes.
    std::vector<AnimationAttribute> animation_attributes;
};

class ActionHost final : public graph::ControllerHost {
public:
    // action.rs from_graph: instantiate every authored operation through
    // ActionFactory (throws GraphError with source context), build the
    // capability report, bind CurrentState / InParentStateForTime targets
    // (bind_current_states), and take the state parent table.
    // `body_flip_settings`: anim_motion/body_flip extend_bodyflip_gesture and
    // extend_takeoff_point (82BA35E0/3790 read Globals 296; 8289F8F0 binds
    // hash 3FC308E69AEA6385). An empty value is an absent producer and
    // BodyFlippingSignal records "BodyFlippingSignal requires stock anim_motion
    // settings".
    static ActionHost from_graph(const graph::LoadedGraph& graph,
                                 std::optional<input::BodyFlipSettings> body_flip_settings);
    // The reference signature: settings read from the stock vault (throws the
    // Collections error when a field is missing or not a finite float).
    static ActionHost from_graph(const graph::LoadedGraph& graph, const StockCollections& data);
    static input::BodyFlipSettings body_flip_settings_from(const StockCollections& data);
    // action.rs ActionHost::new: `remap.behaviors` selects the operation of
    // each compact behaviour id; per-behaviour state is sized from it.
    ActionHost(std::vector<ActionInstance> instances, graph::OperationRemap remap);

    // ---------------------------------------------------------------- per tick
    void prepare_input(ActionHostInput input);
    motion::ActionGraphOutput output() const;
    // prepare_input, controller.update(program, dt, *this), then throws
    // std::runtime_error(errors.join("\n")) when the tick produced
    // diagnostics, else returns output(). `controller` is the ActionGraph's
    // (state count = graph.runtime.program.topology.states.size()).
    motion::ActionGraphOutput advance(graph::Controller& controller, const graph::Program& program, float dt,
                                      ActionHostInput input);

    // MG intent write (None / Set inserts / Remove erases).
    void apply(std::string_view name, graph::IntentMutation mutation);
    void apply(std::string_view name, input::IntentMutation mutation);

    std::uint64_t tick() const { return tick_; }

    // ---------------------------------------------------------------- ControllerHost
    std::uint32_t condition_activation(graph::ConditionId condition, const graph::Frame& frame) override;
    graph::Context context() const override { return {}; }
    std::uint32_t allocate(graph::BehaviorId behavior, const graph::Frame& frame) override;
    void begin(graph::BehaviorId behavior, const graph::Context& context, const graph::Frame& frame) override;
    void update(graph::BehaviorId behavior, const graph::Context& context, const graph::Frame& frame) override;
    void end(graph::BehaviorId behavior, const graph::Context& context, const graph::Frame& frame) override;
    void hook(graph::HookId hook, const graph::Frame& frame) override;
    void release(std::uint32_t) override {}

    // ---------------------------------------------------------------- reference fields
    std::vector<ActionInstance> instances; // by binding operation id
    input::IntentMap action_intents;
    IntentMap motion_intents;
    motion::ConditionInputs condition_inputs;
    std::optional<PhysicalConditions> physical_conditions;
    std::optional<motion::stock::GameplayConditions> gameplay_conditions;
    std::vector<AnimationAttribute> animation_attributes;
    std::optional<bool> is_tricking;
    std::optional<bool> dropping_in;
    std::optional<std::pair<bool, bool>> stance; // (fakie, mirrored)
    motion::GraphDiagnostics errors;
    // Load-time declaration (from_graph); the reference computes and drops it.
    motion::GraphCapabilityReport capabilities;
    // PrintText2D texts begun this tick (presentation only; the reference
    // logs them). Cleared by prepare_input.
    std::vector<std::string> printed_text;
    // anim_motion/body_flip settings (see from_graph); empty = absent producer.
    std::optional<input::BodyFlipSettings> body_flip_settings;
    // ==== cheat codes ==== HOST (CE, the "shxsta" cheat): set (a random word, new every tick) = a CreateTrickIntentFromGesture that
    // selects a board flip, without an authored override, DarkCatch or Underflip, begins input::random_flip_trick's flip instead;
    // empty (the default, and always for the living world / online / a playback) = TU3. The last swap, (selected, begun), for the
    // host's log; the host clears it.
    std::optional<std::uint32_t> host_random_flip;
    std::optional<std::pair<std::string, std::string>> host_random_flip_picked;
    // ==== trick packs ==== HOST (docs/MODDING.md "Trick packs"): while `host_pack_pending` > 0 (the host sets it when the gesture layer
    // published a pack flick, and counts it down), the next gesture trick whose selection (the mapping, mirroring included) is one of
    // `host_pack_flicks` begins that entry's route instead and puts its tag in `host_clip_tag` (the MotionHost's: its trees then play
    // the pack's twin clips). Any other gesture trick clears the tag. No pack flicks = TU3.
    struct PackFlick {
        std::string tag, route;
    };
    std::map<std::string, PackFlick, std::less<>> host_pack_flicks;
    int host_pack_pending = 0;
    std::shared_ptr<std::string> host_clip_tag;
    std::string host_trick_tag; // the last gesture trick's pack tag ("" for a stock trick): kept after the landing, for its HUD name

private:
    const ActionInstance* operation(graph::BehaviorId id) const;
    void unsupported(std::size_t id, const ActionInstance& instance);
    void publish_board_adjust(graph::BehaviorId behavior, const ActionInstance& instance);
    void apply_writes(const std::vector<input::MotionIntentWrite>& writes);

    std::uint64_t tick_{};
    graph::OperationRemap remap_;
    std::vector<std::optional<std::size_t>> state_parents_;
    std::uint32_t next_instance_{1};
    // Per compact behaviour id.
    std::vector<bool> created_;
    std::vector<graph::ConstMgIntent> const_handlers_;
    std::vector<graph::TimeMgIntent> time_handlers_;
    std::vector<BoardAdjustState> board_adjust_;
    std::vector<input::BodyFlipSignal> body_flip_;
    // JuiceHook instance+8 starts with the native null intent name; its update
    // removes that pending key and resets it (82BA39A8).
    std::vector<std::string> juice_pending_;
    std::vector<input::TrickFromGesture> trick_handlers_;
};

} // namespace skate3::anim::action
