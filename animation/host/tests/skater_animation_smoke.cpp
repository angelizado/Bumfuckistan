// SkaterAnimation smoke run on the owned stock data (never committed): load
// both stock graphs, the banks and the db.big settings, evaluate the rig_Tpose
// initialization pose, then advance the actor for N ticks with every physical
// producer published as a value-initialized (reset) record except ground
// riding (physics state 100, filtered category Ground), a constant board
// speed and an empty AG intent map. Requires that every tick completes (no
// graph diagnostics, no exceptions), the pose stays finite and the packet is
// published; prints the MotionGraph state and current tree when they change.
// This is a wiring check, not a parity oracle (that is the recorded replay).
// Usage: skate3_anim_skater_animation_smoke ASSET_ROOT GAME_DATA_DIR [TICKS] [reference|tu3]
// (controller semantics; reference by default for this existing test).
#include "skate3/anim/skater_animation.hpp"
#include <cmath>
#include <cstdio>
#include <string>

using namespace skate3::anim;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::printf("usage: %s ASSET_ROOT GAME_DATA_DIR [TICKS]\n", argv[0]);
        return 2;
    }
    const std::filesystem::path root = argv[1], game_data = argv[2];
    if (!std::filesystem::exists(root / "private/stock/data/anim/OnBoard.abin") ||
        !std::filesystem::exists(game_data / "big/db.big")) {
        std::printf("skater animation smoke skipped: stock banks or db.big absent\n");
        return 0;
    }
    const int ticks = argc > 3 ? std::stoi(argv[3]) : 600;
    const auto semantics = argc > 4 && std::string(argv[4]) == "tu3" ? graph::ControllerSemantics::Tu3Generated
                                                                       : graph::ControllerSemantics::Reference;
    try {
        const auto collections = StockCollections::load(game_data / "big" / "db.big");
        const auto graphs = StockGraphs::load(root);
        const auto source = std::make_shared<const StockAnimation>(root);
        SkaterAnimation skater(source, graphs, collections, motion::load_motion_settings(collections, source->metadata()),
                               "", KeySampling::VbrBlockBoundary, semantics);
        // Recipe stance changes must preserve style and toggle handedness once.
        const auto original_flags=skater.state.flags;
        const auto no_style=skater.motion.playback_context.pro_skater;
        skater.set_customisation(1,1);
        const auto style=skater.motion.playback_context.pro_skater;
        skater.set_natural_stance(0);
        if(skater.state.publication.natural_stance!=0||skater.state.flags!=(original_flags^0xC0000000u)||skater.motion.playback_context.pro_skater!=style)
            throw std::runtime_error("Recipe stance overwrote style or failed handedness update");
        skater.set_natural_stance(0);
        if(skater.state.flags!=(original_flags^0xC0000000u))throw std::runtime_error("Repeated stance change toggled handedness");
        skater.set_customisation(1,0);
        if(skater.motion.playback_context.pro_skater!=no_style)throw std::runtime_error("Style 0 kept the earlier style's name");
        const auto initial = skater.evaluate_initial_pose();
        std::printf("initial pose: %zu bones\n", initial.size());

        AdditionalResetFields reset{};
        input::IntentMap intents;
        std::string last_state, last_tree;
        for (int tick = 0; tick < ticks; ++tick) {
            auto& m = skater.motion;
            // The producers animation_phase.rs publishes every tick, reset-valued.
            m.score_packet = {};
            m.manual_exit = false;
            m.deck_yaw_pitch = std::array<float, 2>{};
            m.offboard_cadence_phase = 0.f;
            m.offboard_locomotion_state = 0u;
            m.ground_slope_type = 0u;
            m.biped_ground_thin = false;
            skater.action.dropping_in = false;
            m.toggle_board_physical.emplace();
            m.runout_physical.emplace();
            m.wipeout_physical.emplace();
            m.landing_physical.emplace();
            m.prelanding_physical.emplace();
            m.air_leg_physical.emplace();
            // Ground riding: physics state 100, filtered category Ground (1).
            skater.action.physical_conditions.emplace();
            skater.action.physical_conditions->state = 100;
            m.gameplay_conditions.emplace();
            m.gameplay_conditions->state = 100;
            m.gameplay_conditions->wheel_contact = true;
            // No car nearby (a zero time-to-skitch enters the reference's own
            // unimplemented EnterSkitchingBehaviour producer).
            m.gameplay_conditions->time_to_skitch = 1000.f;
            skater.action.gameplay_conditions = m.gameplay_conditions;
            m.native_physical.emplace();
            m.bump_acceleration = std::array<float, 4>{};
            m.gesture_physical.emplace();
            m.shove_physical.emplace();
            m.grind_physical.emplace();
            m.grind_conditions.emplace();
            m.riding_conditions.emplace();

            AnimationPhysical physical{};
            physical.conditions.speeds.emplace();
            physical.conditions.speeds->speed = 3.f;
            physical.conditions.speeds->forward_speed = 3.f;
            physical.conditions.physical_state.emplace();
            physical.conditions.physical_state->category = 1;
            physical.body_tilt.filtered_category = 1;
            physical.fakie.category = 1;
            physical.fakie.grind_state = 100;
            physical.conditions.time_since_last_input = 0.f;
            physical.conditions.mirrored = skater.state.mirrored();
            physical.conditions.riding_fakie = skater.state.fakie();
            physical.conditions.push_brake.emplace();
            physical.board_present = true;

            skater.advance(graphs, std::bit_cast<float>(0x3c888889u), intents, physical, reset);

            const auto& frame = skater.motion_controller.frame;
            const std::string state = frame.current ? graphs.motion.binding.states[*frame.current].name : "(none)";
            const std::string tree = m.animation.current_name().value_or("(none)");
            if (state != last_state || tree != last_tree) {
                std::printf("tick %4d  state %-40s tree %s\n", tick, state.c_str(), tree.c_str());
                last_state = state;
                last_tree = tree;
            }
            for (const auto& bone : skater.pose)
                for (const auto& lane : {bone.scale, bone.rotation, bone.translation})
                    for (const float v : lane)
                        if (!std::isfinite(v)) throw std::runtime_error("non-finite pose at tick " + std::to_string(tick));
        }
        std::printf("skater animation smoke: %d ticks, all passed\n", ticks);
        return 0;
    } catch (const std::exception& error) {
        std::printf("FAIL %s\n", error.what());
        return 1;
    }
}
