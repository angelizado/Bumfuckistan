#pragma once
// Per-tick input entry point: mapped gameplay actions -> DerivedControllerInput
// -> ActionGraph intents (listener Fill 825999F0, gesture listener 8259B878).
//
// Order (the Rust reference's tick assembly, skate-game physics/controls.rs
// PlayerControls::update + publish_gestures, then physics/animation_phase.rs):
//   1. DerivedControllerInput::update (825992D8) once per tick;
//   2. GenerateActionGraphIntents 82594310 clears the AG map (82BC1B68), so
//      every AG intent lives exactly one tick;
//   3. riding, manual, gameplay gestures, wipeout, anticipation, trick;
//   4. gesture listener: HoldPattern, then Trick / <pattern> / GestureSpeed per
//      permitted recognition (permission reads the map built so far);
//   5. grind, off-board analog (only with an observation), off-board discrete.
// Inserts are last-write-wins by intent key. The relative native order of the
// Fill emissions in step 3/5 is the reference's assembly, not separately
// recovered; only duplicate names (Pushing, GrabWorld; equal values) depend on it.
#include "skate3/anim/input/controller.hpp"
#include "skate3/anim/input/gesture.hpp"
#include "skate3/anim/input/intent_map.hpp"
#include "skate3/anim/input/intentions.hpp"
#include <optional>
#include <vector>

namespace skate3::anim::input {

// Explicit per-tick host inputs; nothing is defaulted from evidence-free values.
struct ListenerContext {
    float timestep{};                       // actor timestep (Derived timers)
    MagnitudeHeldSettings magnitude_held;   // inputlistener 1F3C1C1C68AF4C23
    bool state_502{}, state_104{};          // bumper arbitration states
    std::uint32_t actor_flags{};            // actor+1908
    PushPreferences preferences;
    std::uint32_t physical_capabilities_204{};
    bool air_reckoning_active{};            // PhysOut bundle+8 byte452
    std::optional<OffboardAnalogObservation> offboard_observation;
    // inputlistener/default's object-pushing curves: with them the listener publishes TU3's OB_ObjectMvZ / X / Rot
    // (8259C4B0). The Rust reference has no such producer, so its parity contexts leave this empty.
    std::optional<ObjectMoveCurves> object_move;
    std::uint32_t gesture_difficulty{};     // physics mode passed to 826972B8
    std::uint32_t physical_state{};         // filtered state (state_16)
    // PROVISIONAL host convention of the Rust reference (PC bail steering):
    // negate WipeoutControlX before publication. TU3 native = false.
    bool reverse_wipeout_control_x{};
};

struct TickIntents {
    std::vector<PublishedIntent> published; // AG map insertion order
    IntentMap action_intents;               // the AG map for this tick
    std::vector<GestureEvent> gestures;     // every recognition this tick
};

class InputListener {
public:
    // The controller is constructed with the 82599718 prefix initialisation.
    // Without a GestureInput no flick intents are published.
    explicit InputListener(std::optional<GestureInput> gestures);
    // `map` supplies actions 64..81 (e.g. GameplayActions, or OffboardActionMap
    // for the PlayerUI off-board remap).
    TickIntents tick(ActionMap& map, const ListenerContext& context);
    const DerivedControllerInput& controller() const { return controller_; }
    const std::optional<GestureInput>& gestures() const { return gestures_; }
    std::optional<GestureInput>& gestures() { return gestures_; } // ==== trick packs ==== (set_pack / set_pack_modifier)
    // ==== bug-scan ==== produce_trick's TU3 Fill rules (Tweak pair, DarkCatch actor gate and per-button edge, native
    // BoardAdjust) are on by default; the Rust-reference parity harness turns them off (its recording predates them).
    void set_rust_reference_trick_intents(bool on) { rust_reference_trick_ = on; }

private:
    DerivedControllerInput controller_;
    std::optional<GestureInput> gestures_;
    bool rust_reference_trick_ = false;
};

// Platform half (skate-game input/controllers.rs collect/publish_actions):
// XboxState -> 8296D5F8 -> one four-device history batch (8296D0D0) ->
// drain and Pad update (82699230) -> GameplayActions of `device`.
class PadInput {
public:
    // `states[i]` nullopt marks a failed poll (count cleared, words kept).
    // `subtype_7[i]` drives device byte 13. Returns nullopt when nothing was
    // drained (cannot happen after a publish).
    std::optional<GameplayActions> tick(const std::array<std::optional<XboxState>, device_slots>& states,
                                        const std::array<bool, device_slots>& subtype_7, std::size_t device);
    const std::array<Pad, device_slots>& pads() const { return pads_; }
    // ==== skate3-phys ==== PlayerInputData Pack / Unpack (player_input_round_trip) is on by default; the Rust-reference
    // parity harness turns it off (the reference has no round trip).
    void set_player_input_round_trip(bool on) { round_trip_ = on; }

private:
    bool round_trip_ = true;
    std::array<std::array<HistoryRecord, device_slots>, 2> cache_{};
    std::size_t active_{};
    PadHistory history_;
    std::array<Pad, device_slots> pads_{};
};

} // namespace skate3::anim::input
