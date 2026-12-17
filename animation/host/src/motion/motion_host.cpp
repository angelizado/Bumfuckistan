// MotionHost construction, controller-host implementation and per-tick entry
// (graph_host/motion.rs, motion_conditions.rs bind_states, motion_fakie_hold.rs,
// skater_animation.rs SkaterAnimation::advance MotionGraph half).
#include "skate3/anim/motion_host.hpp"
#include "skate3/anim/stock_animation.hpp"
#include <algorithm>
#include <bit>
#include <utility>

namespace skate3::anim::motion {

MotionHost::MotionHost(MotionAnimation owner) : animation(std::move(owner)) {}

MotionHost MotionHost::from_graph(const graph::LoadedGraph& graph, MotionSettings settings,
                                  std::shared_ptr<const AnimationMetadata> metadata, PlaybackContext playback_context) {
    if (!metadata) throw std::runtime_error("MotionHost requires the stock animation metadata");
    MotionFactory factory;
    auto operations = graph.binding.instantiate_operations(graph.source, factory);
    bind_states(graph, operations);

    // MotionAnimation::from_metadata: stock trees from the bank metadata.
    auto clip_tag = std::make_shared<std::string>();
    MotionHost host(MotionAnimation([metadata, clip_tag](const std::string& name, std::span<const std::pair<AttributeName, AttributeName>> construction) {
        auto tree = build_stock_tree(*metadata, name, construction);
        if (!clip_tag->empty()) use_twin_clips(tree, *clip_tag, *metadata); // ==== trick packs ====
        return tree;
    }));
    host.host_clip_tag = clip_tag;
    host.metadata = std::move(metadata);
    host.playback_context = std::move(playback_context);

    // Capability report (the reference computes it and keeps lazy diagnostics
    // for optional unsupported branches; it does not gate loading).
    for (const auto& operation : operations) {
        if (is_unsupported(operation)) host.capabilities.unsupported_operations.push_back(describe(operation));
        else ++host.capabilities.supported_operations;
    }
    for (const std::size_t id : graph.runtime.operations.conditions)
        if (id < operations.size() && is_unsupported(operations[id]))
            host.capabilities.unsupported_conditions.push_back(describe(operations[id]));
    for (const std::size_t id : graph.runtime.operations.hooks)
        if (id < operations.size() && is_unsupported(operations[id]))
            host.capabilities.unsupported_hooks.push_back(describe(operations[id]));

    for (const std::size_t id : graph.runtime.operations.behaviors) host.instances.push_back(make_instance(operations.at(id)));

    // 8258F488 and final reset 825953B0 explicitly zero the complete push state.
    host.push_state = push::PushState{};
    host.automatic_fakie_conditions = bind_automatic_fakie_conditions(graph.binding);
    host.state_parents.reserve(graph.binding.states.size());
    for (const auto& state : graph.binding.states) host.state_parents.push_back(state.parent);
    host.operations = std::move(operations);
    host.remap = graph.runtime.operations;
    host.settings = std::move(settings);
    host.next_instance = 1;
    return host;
}

void MotionHost::accept_action_graph(MotionGraphInput input) {
    auto& action = input.action;
    if (input.tick != action.tick) throw std::logic_error("MotionGraph input tick differs from the ActionGraph output tick");
    errors.clear();
    turning_output = action.turning;
    graph_effects = action.effects;
    action_controls = action.controls;
    // One immutable packet for both consumers.
    action_intents = action.controls.authored_intents();
    action.motion_effects.apply_to(animation.motion_intents); // MotionAnimation::accept_action_graph
}

void MotionHost::end_gesture_channels() {
    // EndGesture nodes share the graph-wide gesture channel owner.
    for (auto& slot : instances)
        if (auto* state = std::get_if<gesture::CharacterGesture>(&slot)) state->end(animation);
    gesture_publication.reset();
}

void MotionHost::run(BehaviorId behavior, const Frame& frame, Phase phase) {
    try {
        execute(behavior, frame, phase);
    } catch (const std::runtime_error& error) {
        errors.push("MotionGraph behavior " + std::to_string(behavior) + ": " + error.what());
    }
}

std::uint32_t MotionHost::condition_activation(graph::ConditionId condition, const Frame& frame) {
    // Gate only the authored automatic switch transitions; other fakie
    // conditions (tricks, pushes, dismounts) still see the real stance.
    if (condition < remap.conditions.size() && fakie_blocked(hold_fakie, automatic_fakie_conditions, remap.conditions[condition]))
        return 0;
    try {
        if (condition >= remap.conditions.size() || remap.conditions[condition] >= operations.size())
            throw std::runtime_error("Unbound MotionGraph condition");
        const auto& operation = operations[remap.conditions[condition]];
        const auto* leaf = std::get_if<op::Condition>(&operation);
        if (!leaf) throw std::runtime_error("Unsupported MotionGraph condition " + describe(operation));
        return evaluate(leaf->condition, *this, frame) ? 1u : 0u;
    } catch (const std::runtime_error& error) {
        errors.push(error.what());
        return 0;
    }
}

std::uint32_t MotionHost::allocate(BehaviorId behavior, const Frame&) {
    if (behavior < remap.behaviors.size() && behavior < instances.size())
        instances[behavior] = make_instance(operations.at(remap.behaviors[behavior]));
    const std::uint32_t handle = next_instance;
    next_instance = next_instance + 1u == 0u ? 1u : next_instance + 1u; // wrapping_add(1).max(1)
    return handle;
}

void MotionHost::begin(BehaviorId behavior, const graph::Context&, const Frame& frame) { run(behavior, frame, begin_phase); }
void MotionHost::update(BehaviorId behavior, const graph::Context&, const Frame& frame) { run(behavior, frame, update_phase); }
void MotionHost::end(BehaviorId behavior, const graph::Context&, const Frame& frame) { run(behavior, frame, end_phase); }

void MotionHost::hook(graph::HookId hook_id, const Frame&) {
    const MotionOperation* operation = nullptr;
    if (hook_id < remap.hooks.size() && remap.hooks[hook_id] < operations.size()) operation = &operations[remap.hooks[hook_id]];
    const auto* hook_op = operation ? std::get_if<op::Hook>(operation) : nullptr;
    if (!hook_op) {
        errors.push("Unsupported MotionGraph hook " + (operation ? "Some(" + describe(*operation) + ")" : std::string("None")));
        return;
    }
    if (const auto* grab = std::get_if<hooks::GrabSlide>(&hook_op->hook)) {
        slide_latch.grab(grab->right);
    } else if (const auto* override_hook = std::get_if<hooks::Override>(&hook_op->hook)) {
        playback_context.transition_override = override_hook->settings;
    } else if (const auto* mongo = std::get_if<hooks::MongoPushToAntic>(&hook_op->hook)) {
        // 82BBBBB8 passes the authored name for both channel and tree.
        ChannelSettings channel;
        channel.priority = 0;
        channel.keep_alive = false;
        channel.mirrored = false;
        channel.speed = 1.f;
        channel.blend_in = std::bit_cast<float>(0x3dcccccdu);
        channel.hold_during_blend_in = false;
        channel.blend_out = std::bit_cast<float>(0x3d8f5c29u);
        channel.hold_during_blend_out = false;
        channel.use_attributes = false;
        try {
            animation.new_channel(mongo->animation, mongo->animation, channel);
        } catch (const std::runtime_error& error) {
            errors.push(error.what());
        }
    }
}

MotionGraphPublication MotionHost::update_graph(graph::Controller& controller, const graph::Program& program, float dt,
                                                MotionGraphInput input, float phase) {
    animation.begin_graph_update();
    accept_action_graph(std::move(input));
    if (after_action_graph_handover) after_action_graph_handover(*this); // test-only injection point
    animation_phase = phase;
    controller.update(program, dt, *this);
    if (!errors.is_empty()) throw std::runtime_error(errors.join("\n"));
    MotionGraphPublication publication;
    publication.skater_animation_flags =
        require(animation.skater_animation_flags, "MotionGraph lost the SkaterAnim flag owner");
    publication.air_dismount_revert_frames = std::exchange(animation.air_dismount_revert_frames, std::nullopt);
    publication.relative_stance = animation.relative_stance;
    publication.reset_action_intents = std::exchange(animation.reset_action_intents, false);
    publication.animation_phase = animation_phase;
    return publication;
}

void MotionHost::advance_animation(float dt, float phase) {
    animation.apply_parameters();
    animation.advance(dt, phase);
    // Collected before pose evaluation consumes clip history.
    animation.refresh_tree_attributes();
}

std::vector<bool> bind_automatic_fakie_conditions(const graph::Binding& binding) {
    static const std::vector<std::string_view> path{"Motion", "OnBoard", "OnGround", "RidingIdle", "Riding", "Turning", "Switch"};
    std::vector<bool> gates(binding.operations.size(), false);
    const auto mark = [&](auto& self, std::size_t expression) -> void {
        for (const auto& child : binding.expressions.at(expression).children) {
            if (child.kind == graph::NodeKind::Operation && binding.operations.at(child.index).name == "IsRidingFakie")
                gates[child.index] = true;
            else if (child.kind == graph::NodeKind::Expression)
                self(self, child.index);
        }
    };
    for (const auto& transition : binding.transitions) {
        if (!transition.target) continue;
        std::vector<std::string_view> names;
        for (std::optional<std::size_t> state = transition.target; state; state = binding.states.at(*state).parent)
            names.push_back(binding.states.at(*state).name);
        std::reverse(names.begin(), names.end());
        if (names != path) continue;
        if (transition.expression) mark(mark, *transition.expression);
    }
    return gates;
}

void bind_states(const graph::LoadedGraph& graph, std::vector<MotionOperation>& operations) {
    // GetParentState 82C11B88 climbs expression nodes to the containing state;
    // it does not select that state's parent.
    const auto containing = graph::operation_containing_states(graph.source, graph.binding);
    for (const std::size_t id : graph.runtime.operations.conditions) {
        auto* leaf = id < operations.size() ? std::get_if<op::Condition>(&operations[id]) : nullptr;
        if (!leaf) continue;
        const std::string* name = nullptr;
        std::optional<std::size_t>* target = nullptr;
        if (auto* shared = std::get_if<cond::Shared>(&leaf->condition)) {
            auto* current = std::get_if<shared::CurrentState>(&shared->condition);
            if (!current) continue;
            name = &current->name;
            target = &current->target;
        } else if (auto* in_state = std::get_if<cond::InStateForTime>(&leaf->condition)) {
            name = &in_state->name;
            target = &in_state->target;
        } else if (auto* last = std::get_if<cond::LastState>(&leaf->condition)) {
            name = &last->name;
            target = &last->target;
        } else if (auto* parent = std::get_if<cond::InParentStateForTime>(&leaf->condition)) {
            target = &parent->target;
        } else {
            continue;
        }
        const auto state = containing.at(id);
        if (!state) continue;
        *target = name ? graph.binding.find_state(*state, *name, true) : std::optional<std::size_t>(*state);
    }
}

} // namespace skate3::anim::motion
