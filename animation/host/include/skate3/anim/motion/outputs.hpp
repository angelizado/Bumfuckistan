#pragma once
// Explicit graph-phase transport (skate-game graph_host/outputs.rs). Typed
// boundary between the ActionGraph and MotionGraph phases; graph hosts publish
// complete records. RECOVERED per reference.
#include "skate3/anim/playback.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::anim::motion {

// AuthoredSignals: the authored intent values a phase hands over.
class AuthoredSignals {
public:
    AuthoredSignals() = default;
    static AuthoredSignals from_values(const IntentMap& values) { AuthoredSignals s; s.values_ = values; return s; }
    IntentMap into_values() const { return values_; }
    std::optional<float> get(std::string_view name) const { return values_.get(name); }
    bool contains(std::string_view name) const { return values_.contains(name); }
    bool operator==(const AuthoredSignals&) const = default;

private:
    IntentMap values_;
};

struct WipeoutControls {
    bool request{};
    std::array<float, 2> air_body_tweak{};
    std::optional<std::array<float, 2>> gesture;
    bool operator==(const WipeoutControls&) const = default;
};

struct BoardControls {
    bool drop_requested{};
    bool throw_requested{};
    bool retrieve_requested{};
    bool operator==(const BoardControls&) const = default;
};

struct ActionControls {
    WipeoutControls wipeout;
    BoardControls board;
    AuthoredSignals authored_values;
    bool has(std::string_view name) const { return authored_values.contains(name); }
    std::optional<float> value(std::string_view name) const { return authored_values.get(name); }
    IntentMap authored_intents() const { return authored_values.into_values(); }
    bool operator==(const ActionControls&) const = default;
};

struct MotionEffects {
    AuthoredSignals values;
    static MotionEffects from_values(const IntentMap& v) { return {AuthoredSignals::from_values(v)}; }
    void apply_to(IntentMap& destination) const { destination = values.into_values(); }
};

struct ActionInput {
    AuthoredSignals values;
    static ActionInput from_values(const IntentMap& v) { return {AuthoredSignals::from_values(v)}; }
};

struct PriorMotionState {
    AuthoredSignals values;
    static PriorMotionState from_values(const IntentMap& v) { return {AuthoredSignals::from_values(v)}; }
};

// Tick-scoped graph diagnostics, bounded at 64 entries.
class GraphDiagnostics {
public:
    static constexpr std::size_t capacity = 64;
    void push(std::string message);
    bool is_empty() const { return messages_.empty() && !overflowed_; }
    void clear() { messages_.clear(); overflowed_ = false; }
    // Appends "graph diagnostics truncated after 64 entries" after an overflow.
    std::string join(std::string_view separator) const;
    const std::vector<std::string>& messages() const { return messages_; }

private:
    std::vector<std::string> messages_;
    bool overflowed_{};
};

// Load-time declaration of what a stock graph can execute in this build.
// Entries are formatted as the reference: "<Kind:?> `<name>`".
struct GraphCapabilityReport {
    std::size_t supported_operations{};
    std::vector<std::string> unsupported_operations;
    std::vector<std::string> unsupported_conditions;
    std::vector<std::string> unsupported_hooks;
    bool operator==(const GraphCapabilityReport&) const = default;
};

struct TurningOutput {
    float turn{};
    float raw_turn{};
    float hard_turn{};
    bool operator==(const TurningOutput&) const = default;
};

// skate-core player/state.rs PhysicalStateId (SetPhysicsState 82DB8540).
enum class PhysicalStateId : std::uint32_t {
    PhysicsGround = 100, SlideGround = 101, RevertGround = 102, GroundAnimation = 103, Skitching = 104,
    FollowPath = 105, PhysicsAir = 200, KnownAir = 201, PhysicsAirSecondary = 202, WipeoutGround = 300,
    GrindBoardslide = 400, GrindFiftyFifty = 401, GrindTipslide = 402, GrindFiveO = 403, GrindBackslash = 404,
    GrindDarkslide = 405, BipedGround = 500, BipedAir = 501, OffBoardPushing = 502, LandingOnDeck = 503,
    HandPlant = 600, FootPlant = 601, Boneless = 602, Sleeping = 700, Nonspecific = 701, Teleporting = 702,
};

// Typed graph effects with declared destinations.
struct GraphEffects {
    std::vector<PhysicalStateId> state_requests;
    bool operator==(const GraphEffects&) const = default;
};

struct ActionGraphInput {
    std::uint64_t tick{};
    ActionInput controls;
    PriorMotionState prior_motion;
    std::vector<AnimationAttribute> animation_attributes;
};

struct ActionGraphOutput {
    std::uint64_t tick{};
    ActionControls controls;
    MotionEffects motion_effects;
    TurningOutput turning;
    std::vector<AnimationAttribute> animation_attributes;
    GraphEffects effects;

    // Projects WipeOutRequest, OB_AirBodyTweakX/Y, WipeoutGestureX/Y,
    // OB_DropBoard/OB_ThrowBoard/OB_RetrieveBoard and Turn/RawTurn/HardTurn.
    static ActionGraphOutput from_host(std::uint64_t tick, const IntentMap& action_intents, const IntentMap& motion_intents,
                                       std::span<const AnimationAttribute> animation_attributes);
};

struct MotionGraphInput {
    std::uint64_t tick{};
    ActionGraphOutput action;
};

} // namespace skate3::anim::motion
