// Graph-phase transport records (outputs.rs).
#include "skate3/anim/motion/outputs.hpp"
#include <stdexcept>

namespace skate3::anim::motion {

void GraphDiagnostics::push(std::string message) {
    if (messages_.size() < capacity) messages_.push_back(std::move(message));
    else overflowed_ = true;
}

std::string GraphDiagnostics::join(std::string_view separator) const {
    std::string message;
    for (std::size_t i = 0; i < messages_.size(); ++i) {
        if (i) message += separator;
        message += messages_[i];
    }
    if (overflowed_) {
        if (!message.empty()) message += separator;
        message += "graph diagnostics truncated after 64 entries";
    }
    return message;
}

namespace {
std::string debug_list(const std::vector<std::string>& values) {
    std::string text = "[";
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) text += ", ";
        text += '"' + values[i] + '"';
    }
    return text + "]";
}
} // namespace

ActionGraphOutput ActionGraphOutput::from_host(std::uint64_t tick, const IntentMap& action_intents,
                                               const IntentMap& motion_intents,
                                               std::span<const AnimationAttribute> animation_attributes) {
    ActionGraphOutput output;
    output.tick = tick;
    auto& wipeout = output.controls.wipeout;
    wipeout.request = action_intents.contains("WipeOutRequest");
    wipeout.air_body_tweak = {action_intents.get("OB_AirBodyTweakX").value_or(0.f),
                              action_intents.get("OB_AirBodyTweakY").value_or(0.f)};
    const auto x = action_intents.get("WipeoutGestureX");
    const auto y = action_intents.get("WipeoutGestureY");
    if (x && y) wipeout.gesture = std::array<float, 2>{*x, *y};
    output.controls.board = {action_intents.contains("OB_DropBoard"), action_intents.contains("OB_ThrowBoard"),
                             action_intents.contains("OB_RetrieveBoard")};
    output.controls.authored_values = AuthoredSignals::from_values(action_intents);
    output.motion_effects = MotionEffects::from_values(motion_intents);
    output.turning = {motion_intents.get("Turn").value_or(0.f), motion_intents.get("RawTurn").value_or(0.f),
                      motion_intents.get("HardTurn").value_or(0.f)};
    output.animation_attributes.assign(animation_attributes.begin(), animation_attributes.end());
    return output;
}

} // namespace skate3::anim::motion
