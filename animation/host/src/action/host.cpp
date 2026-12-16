// Persistent ActionGraph host (skate-game graph_host/action.rs ActionHost,
// condition_nodes.rs bind_current_states). Provenance in the header.
#include "skate3/anim/action/host.hpp"
#include <algorithm>
#include <bit>
#include <stdexcept>

namespace skate3::anim::action {

namespace {
std::string kind_and_name(graph::OperationKind kind, const std::string& name) {
    return std::string(graph::operation_kind_debug_name(kind)) + " `" + name + "`";
}

// condition_nodes.rs bind_current_states: Node::GetParentState 82C11B88
// climbs through expressions/transitions to the containing state; it is not
// the graph's current leaf. CurrentState then resolves its name from there
// with 82C16C10 (ascent enabled, 82C13728).
void bind_current_states(const graph::LoadedGraph& graph, std::vector<ActionInstance>& instances) {
    const auto containing = graph::operation_containing_states(graph.source, graph.binding);
    for (const std::size_t operation : graph.runtime.operations.conditions) {
        auto& instance = instances.at(operation);
        if (auto* extra = std::get_if<op::ExtraCondition>(&instance.operation)) {
            if (auto* parent_time = std::get_if<leaf::InParentStateForTime>(&extra->condition))
                if (const auto state = containing.at(operation)) parent_time->target = *state;
            continue;
        }
        auto* core = std::get_if<op::Condition>(&instance.operation);
        if (!core) continue;
        auto* current = std::get_if<leaf::CurrentState>(&core->condition);
        if (!current) continue;
        if (const auto state = containing.at(operation))
            current->target = graph.binding.find_state(*state, current->name, true);
    }
}
} // namespace

ActionHost ActionHost::from_graph(const graph::LoadedGraph& graph, std::optional<input::BodyFlipSettings> body_flip_settings) {
    ActionFactory factory;
    auto operations = graph.binding.instantiate_operations(graph.source, factory);
    motion::GraphCapabilityReport report;
    for (const auto& instance : operations) {
        if (const auto unsupported = instance.unsupported())
            report.unsupported_operations.push_back(kind_and_name(unsupported->kind, unsupported->name));
        else
            ++report.supported_operations;
    }
    for (const std::size_t operation : graph.runtime.operations.conditions)
        if (operation < operations.size())
            if (const auto unsupported = operations[operation].unsupported())
                report.unsupported_conditions.push_back(kind_and_name(unsupported->kind, unsupported->name));
    for (const std::size_t operation : graph.runtime.operations.hooks)
        if (operation < operations.size())
            if (const auto unsupported = operations[operation].unsupported())
                report.unsupported_hooks.push_back(kind_and_name(unsupported->kind, unsupported->name));
    bind_current_states(graph, operations);
    ActionHost host(std::move(operations), graph.runtime.operations);
    host.capabilities = std::move(report);
    host.body_flip_settings = body_flip_settings;
    host.state_parents_.reserve(graph.binding.states.size());
    for (const auto& state : graph.binding.states) host.state_parents_.push_back(state.parent);
    return host;
}

input::BodyFlipSettings ActionHost::body_flip_settings_from(const StockCollections& data) {
    // 82BA35E0/3790 read Globals 296; 8289F8F0 binds hash 3FC308E69AEA6385
    // (body_flip).
    return {data.real("anim_motion", "body_flip", "extend_bodyflip_gesture"),
            data.real("anim_motion", "body_flip", "extend_takeoff_point")};
}

ActionHost ActionHost::from_graph(const graph::LoadedGraph& graph, const StockCollections& data) {
    return from_graph(graph, body_flip_settings_from(data));
}

ActionHost::ActionHost(std::vector<ActionInstance> instances_, graph::OperationRemap remap)
    : instances(std::move(instances_)), remap_(std::move(remap)) {
    const std::size_t count = remap_.behaviors.size();
    const_handlers_.reserve(count);
    for (const std::size_t operation : remap_.behaviors) {
        const auto& config = instances.at(operation).config;
        const_handlers_.emplace_back(config.float_bits ? std::bit_cast<float>(*config.float_bits) : 0.0f, config.on_update);
    }
    created_.assign(count, false);
    time_handlers_.assign(count, graph::TimeMgIntent{});
    board_adjust_.assign(count, BoardAdjustState{});
    body_flip_.assign(count, input::BodyFlipSignal{});
    juice_pending_.assign(count, std::string{});
    trick_handlers_.assign(count, input::TrickFromGesture{});
}

void ActionHost::apply(std::string_view name, graph::IntentMutation mutation) {
    switch (mutation.kind) {
    case graph::IntentMutation::Kind::None: break;
    case graph::IntentMutation::Kind::Set: motion_intents.insert(name, mutation.value); break;
    case graph::IntentMutation::Kind::Remove: motion_intents.remove(name); break;
    }
}

void ActionHost::apply(std::string_view name, input::IntentMutation mutation) {
    switch (mutation.kind) {
    case input::IntentMutation::Kind::None: break;
    case input::IntentMutation::Kind::Set: motion_intents.insert(name, mutation.value); break;
    case input::IntentMutation::Kind::Remove: motion_intents.remove(name); break;
    }
}

void ActionHost::apply_writes(const std::vector<input::MotionIntentWrite>& writes) {
    for (const auto& write : writes) {
        if (write.kind == input::MotionIntentWrite::Kind::Set) motion_intents.insert(write.name, write.value);
        else motion_intents.remove(write.name);
    }
}

void ActionHost::prepare_input(ActionHostInput input) {
    errors.clear();
    printed_text.clear();
    tick_ = input.tick;
    action_intents = std::move(input.controls);
    motion_intents = std::move(input.prior_motion);
    animation_attributes = std::move(input.animation_attributes);
}

motion::ActionGraphOutput ActionHost::output() const {
    return motion::ActionGraphOutput::from_host(tick_, IntentMap::from_keys(action_intents.values()), motion_intents,
                                                animation_attributes);
}

motion::ActionGraphOutput ActionHost::advance(graph::Controller& controller, const graph::Program& program, float dt,
                                              ActionHostInput input) {
    prepare_input(std::move(input));
    controller.update(program, dt, *this);
    if (!errors.is_empty()) throw std::runtime_error(errors.join("\n"));
    return output();
}

const ActionInstance* ActionHost::operation(graph::BehaviorId id) const {
    if (id >= remap_.behaviors.size()) return nullptr;
    const std::size_t operation = remap_.behaviors[id];
    return operation < instances.size() ? &instances[operation] : nullptr;
}

void ActionHost::unsupported(std::size_t id, const ActionInstance& instance) {
    if (const auto error = instance.unsupported())
        errors.push("ActionGraph behavior " + std::to_string(id) + ": " + kind_and_name(error->kind, error->name));
}

void ActionHost::publish_board_adjust(graph::BehaviorId behavior, const ActionInstance& instance) {
    const auto& magnitude_name = instance.config.mg_intent_mag;
    const auto& angle_name = instance.config.mg_intent_angle;
    if (!magnitude_name || !angle_name) return;
    const bool mirrored = stance.has_value() && stance->second;
    const auto published = board_adjust_.at(behavior).update(action_intents.get("BoardAdjustMag"),
                                                             action_intents.get("BoardAdjustAngle"),
                                                             instance.config.angle_filter,
                                                             instance.config.negate_on_mirror, mirrored);
    if (published) {
        motion_intents.insert(*magnitude_name, published->first);
        motion_intents.insert(*angle_name, published->second);
    } else {
        motion_intents.remove(*magnitude_name);
        motion_intents.remove(*angle_name);
    }
}

// ---------------------------------------------------------------- ControllerHost
std::uint32_t ActionHost::condition_activation(graph::ConditionId condition, const graph::Frame& frame) {
    try {
        const ActionInstance* instance = nullptr;
        if (condition < remap_.conditions.size() && remap_.conditions[condition] < instances.size())
            instance = &instances[remap_.conditions[condition]];
        if (!instance) throw std::runtime_error("ActionGraph condition " + std::to_string(condition) + " is unbound");
        bool value = false;
        if (const auto* extra = std::get_if<op::ExtraCondition>(&instance->operation)) {
            value = evaluate(extra->condition,
                             ExtraConditionInputs{action_intents, animation_attributes, gameplay_conditions, dropping_in,
                                                  is_tricking, condition_inputs.push_brake},
                             frame);
        } else if (instance->is<op::PhysicsRequestsDismount>()) {
            if (!physical_conditions) throw std::runtime_error("PhysicsRequestsDismount requires published State77");
            value = physical_conditions->requests_dismount;
        } else if (instance->is<op::IsLandingOnBoard>()) {
            if (!physical_conditions) throw std::runtime_error("IsLandingOnBoard requires actual State16");
            value = physical_conditions->state == 503;
        } else if (const auto* core = std::get_if<op::Condition>(&instance->operation)) {
            try {
                value = evaluate(core->condition, condition_inputs, action_intents, frame.current, state_parents_);
            } catch (const std::runtime_error& error) {
                throw std::runtime_error("ActionGraph condition " + std::to_string(condition) + ": " + error.what());
            }
        } else {
            throw std::runtime_error("Unsupported ActionGraph condition " + std::to_string(condition) + ": " +
                                     (instance->config.name ? "Some(" + debug_string(*instance->config.name) + ")"
                                                            : std::string("None")));
        }
        return value ? 1u : 0u;
    } catch (const std::runtime_error& error) {
        errors.push(error.what());
        return 0;
    }
}

std::uint32_t ActionHost::allocate(graph::BehaviorId behavior, const graph::Frame&) {
    // Every activation owns fresh behaviour state: re-entry must not reuse the
    // old pushing clock (TU3 82BBCB50 initialises each instance to zero).
    created_.at(behavior) = false;
    time_handlers_.at(behavior) = graph::TimeMgIntent{};
    body_flip_.at(behavior) = input::BodyFlipSignal{};
    juice_pending_.at(behavior).clear();
    trick_handlers_.at(behavior) = input::TrickFromGesture{};
    const std::uint32_t result = next_instance_;
    next_instance_ = std::max<std::uint32_t>(next_instance_ + 1u, 1u); // wrapping, skipping the null handle
    return result;
}

void ActionHost::begin(graph::BehaviorId behavior, const graph::Context&, const graph::Frame&) {
    const ActionInstance* instance = operation(behavior);
    if (!instance) return;
    if (const auto* trick = std::get_if<op::CreateTrickIntentFromGesture>(&instance->operation)) {
        if (stance) {
            std::optional<std::string_view> override_name;
            bool pack = false;
            if (host_clip_tag) { // ==== trick packs ====
                // No underflip out of a pack trick: its twin clips cover its own route only; the underflip flick does nothing.
                if (!host_clip_tag->empty() && action_intents.contains("Underflip")) return;
                host_clip_tag->clear();
                if (host_pack_pending > 0 && !trick->override_name)
                    if (const auto chosen = input::select_trick(trick->group, action_intents, stance->second))
                        if (const auto it = host_pack_flicks.find(*chosen); it != host_pack_flicks.end()) {
                            override_name = it->second.route;
                            *host_clip_tag = it->second.tag;
                            host_pack_pending = 0;
                            pack = true;
                        }
                host_trick_tag = *host_clip_tag;
            }
            if (pack) {
            } else if (trick->override_name) override_name = *trick->override_name;
            else if (host_random_flip && !action_intents.contains("DarkCatch") && !action_intents.contains("Underflip"))
                if (const auto chosen = input::select_trick(trick->group, action_intents, stance->second)) // HOST (CE): shxsta
                    if (const auto random = input::random_flip_trick(*chosen, *host_random_flip)) {
                        override_name = *random;
                        host_random_flip_picked = std::pair<std::string, std::string>{std::string(*chosen), std::string(*random)};
                    }
            if (pack && action_intents.contains("Underflip")) { // ==== trick packs ==== the pack trick itself, never its underflip
                auto plain = action_intents;
                plain.remove("Underflip");
                apply_writes(trick_handlers_.at(behavior).begin(trick->group, override_name, plain, stance->second));
            } else
                apply_writes(trick_handlers_.at(behavior).begin(trick->group, override_name, action_intents, stance->second));
        } else {
            errors.push("CreateTrickIntentFromGesture requires published skater stance");
        }
        return;
    }
    if (instance->unsupported()) {
        unsupported(behavior, *instance);
        return;
    }
    if (const auto* print = std::get_if<op::PrintText>(&instance->operation)) {
        printed_text.push_back(print->text);
        return;
    }
    if (instance->is<op::BodyFlippingSignal>()) {
        if (body_flip_settings) body_flip_.at(behavior).begin(*body_flip_settings);
        else errors.push("BodyFlippingSignal requires stock anim_motion settings");
        return;
    }
    if (instance->is<op::BoardAdjust>()) {
        board_adjust_.at(behavior).begin();
        return;
    }
    const auto& config = instance->config;
    if (instance->is<op::CreateConstMgIntent>() && config.mg_intent)
        apply(*config.mg_intent, const_handlers_.at(behavior).begin());
    if (instance->is<op::CreateMgIntent>()) {
        if (config.mg_intent && config.ag_intent) {
            const input::CreateMgIntent handler{config.on_update, config.default_value, config.scale.value_or(1.0f),
                                                config.filters};
            bool created = created_.at(behavior);
            const auto mutation = handler.enter(created, action_intents.get(*config.ag_intent), stance);
            created_.at(behavior) = created;
            apply(*config.mg_intent, mutation);
        } else {
            errors.push("ActionGraph behavior " + std::to_string(behavior) + ": missing AGIntent/MGIntent");
        }
    }
}

void ActionHost::update(graph::BehaviorId behavior, const graph::Context&, const graph::Frame& frame) {
    const ActionInstance* instance = operation(behavior);
    if (!instance) return;
    if (instance->is<op::CreateTrickIntentFromGesture>()) {
        apply_writes(trick_handlers_.at(behavior).update());
        return;
    }
    if (instance->unsupported()) {
        unsupported(behavior, *instance);
        return;
    }
    if (instance->is<op::JuiceHook>()) {
        motion_intents.remove(juice_pending_.at(behavior));
        juice_pending_.at(behavior).clear();
        return;
    }
    if (instance->is<op::BodyFlippingSignal>()) {
        if (!body_flip_settings) {
            errors.push("BodyFlippingSignal requires stock anim_motion settings");
            return;
        }
        if (!condition_inputs.physical_state) {
            errors.push("BodyFlippingSignal requires published filtered state");
            return;
        }
        // TU3 initialisers 82F84DA8/82F84DC0 bind these exact keys.
        static constexpr std::string_view names[] = {"FrontFlip", "BackFlip"};
        const std::array<bool, 2> present{action_intents.contains(names[0]), action_intents.contains(names[1])};
        const auto selected = body_flip_.at(behavior).update(present, condition_inputs.physical_state->category, frame.dt,
                                                             *body_flip_settings);
        if (selected) {
            motion_intents.insert(names[*selected], 1.0f);
        } else {
            for (const auto name : names) motion_intents.remove(name);
        }
        return;
    }
    if (instance->is<op::BoardAdjust>()) {
        publish_board_adjust(behavior, *instance);
        return;
    }
    const auto& config = instance->config;
    if (instance->is<op::CreateConstMgIntent>()) {
        if (config.mg_intent) apply(*config.mg_intent, const_handlers_.at(behavior).update());
        return;
    }
    if (!config.ag_intent || !config.mg_intent) return;
    const auto ag = action_intents.get(*config.ag_intent);
    if (instance->is<op::CreateMgIntent>()) {
        const input::CreateMgIntent handler{config.on_update, config.default_value, config.scale.value_or(1.0f),
                                            config.filters};
        bool created = created_.at(behavior);
        const auto mutation = handler.update(created, ag, stance);
        created_.at(behavior) = created;
        apply(*config.mg_intent, mutation);
    } else if (instance->is<op::CreateMgTimeIntent>()) {
        apply(*config.mg_intent, time_handlers_.at(behavior).update(ag, frame.dt));
    }
}

void ActionHost::end(graph::BehaviorId behavior, const graph::Context&, const graph::Frame&) {
    const ActionInstance* instance = operation(behavior);
    if (!instance) return;
    const auto& config = instance->config;
    if (instance->is<op::BoardAdjust>()) {
        // 82BA2EB8: remove both authored names; End does not reset state.
        if (config.mg_intent_mag) motion_intents.remove(*config.mg_intent_mag);
        if (config.mg_intent_angle) motion_intents.remove(*config.mg_intent_angle);
        return;
    }
    if (instance->is<op::CreateTrickIntentFromGesture>()) {
        apply_writes(trick_handlers_.at(behavior).end());
        return;
    }
    if (!config.mg_intent) return;
    if (instance->is<op::CreateConstMgIntent>()) apply(*config.mg_intent, const_handlers_.at(behavior).end());
    else if (instance->is<op::CreateMgTimeIntent>()) apply(*config.mg_intent, time_handlers_.at(behavior).end());
    else apply(*config.mg_intent, graph::IntentMutation::remove());
}

void ActionHost::hook(graph::HookId hook, const graph::Frame&) {
    const ActionInstance* instance = nullptr;
    if (hook < remap_.hooks.size() && remap_.hooks[hook] < instances.size()) instance = &instances[remap_.hooks[hook]];
    if (!instance) {
        errors.push("ActionGraph hook index " + std::to_string(hook) + " is unbound");
        return;
    }
    if (instance->unsupported()) unsupported(hook, *instance);
}

} // namespace skate3::anim::action
