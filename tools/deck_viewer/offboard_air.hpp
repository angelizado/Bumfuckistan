#pragma once
// TU3 off-board air for the deck viewer: BipedAir 501 (the LIVE recovered path), the Ground air
// launch, the persistent off-board air trajectory selector, the hippy jump and LandingOnDeck 503.
// Ported one to one from the Rust reference (read only):
//   skate-core player/offboard/
//     air_launch.rs + air_launch/{jump,math,packet}.rs     Biped launch 82D7BA78 (mode 82D7BA90..BB38,
//                                                          jump 82D7C0C0..C7F4, limit angle 82BD3E78,
//                                                          rotation 82D7C724..C7F4, packet 82D2DB98)
//     biped_air/recovered.rs + recovered submodules        BipedAir 501 82D2E5C0 / EF38 / FFF8 / 30300 /
//       {height,post,post/checks,result,sampling,          EF20, reset 82D2EDD8, height 82D2FF50 / FDD0,
//        selection,collision,orientation,feet}.rs          checks 82D8FEE8 / 82D90000, result 82D2DAB8,
//                                                          sampling 82D6E3F8, commit 82D6CC50, collision
//                                                          82D2F748, orientation 82D2EF38 / E968 / E7C8,
//                                                          feet 82D773F8 / 82D77558 / 82D77AE8 / 82BEDB78
//     air_selector.rs + air_selector/{adjustment,         selector 72: 82D6BD78..82D6EA6C (constructor
//       candidates,completion,ledge,math}.rs                82D6B870, candidates 82D6BF90, launch 82D6CA58,
//                                                          scoring 82D6D020, requery 82D6E798 / E8A0,
//                                                          animation 82D6DE08 / E018 / E178, ledge
//                                                          82D6D4D0 / 82C1F310 / 82C20728 / 82C20C08 /
//                                                          82D60C80 / 82D60B98, adjust 82D609E0)
//     hippy_jump.rs                                       Toolkit_CalcHippyJumpVel 82D79F00
//     landing_deck.rs + landing_deck/{query,trajectory,   LandingOnDeckManager 68: reset 82D78B28, correct
//       types,update}.rs                                   82D78C38, assist 82D78D30, consider 82D78EE8,
//                                                          IK 82D792D0, fill 82D79420, update 82D794A0,
//                                                          query 82D79948, sync 82D79B40 / 79E30
//     landing_state.rs                                    LandingOnDeck 503 82D4D418..82D4E100
//   skate-core physics/skeleton_biped_air.rs (82BDDD70..DF54) and skeleton_landing_on_board.rs
//     (82BDDC68, 82BE0858, 82BE0CC0, 82BDCC28): the numerical skeleton placement of 501 / 503.
//   skate-game (crate-private there; ported as functions / owners with explicit inputs):
//     physics/offboard/air_selector.rs + settings.rs      AirSelector (the ONE persistent selector)
//     physics/offboard/air_feet.rs                        Air feet update / enter 82D770D8 / publish 82D785F8
//     physics/offboard/landing_deck.rs + {input,output,   landing manager host (query submission and
//       query}.rs                                          ordered PostPhysics completion)
//     physics/offboard/skeleton_air.rs                    BipedAir Skeleton 82BDDD70 (numerical part)
//     physics/biped_air.rs + biped_air/{input,post,       BipedAir lifecycle (consume_selector 82DB3C78,
//       publication,settings,update}.rs                    enter, update, post, exit, fill)
//     physics/landing_on_deck.rs + {publication,          LandingOnDeck lifecycle (enter, advance, post,
//       skeleton}.rs                                       exit, fill 82D4DFC8, skeleton 82BDE428)
//     physics/biped_ground/sync.rs prepare_air (82D32338) and services.rs launch_input / submit_air
//       (82D6CA58) / feet_input / enter_feet, physics/biped_ground/feet.rs (82D77330, 82D775D8).
// NOT ported (not compiled by the reference): skate-core air_state / air_collision / air_prediction /
// air_queries / air_completion / air_ledge and skate-game offboard/{air_state,air_trajectory,
// air_diagnostics,runtime}.rs are absent from their mod.rs; the legacy biped_air.rs top-level owner
// ("known defects NOT repaired") is not imported by recovered.rs and is not ported.
// Arithmetic: every module keeps its own Rust helpers: air_launch::math (the wipeout_state math.rs
// leaves through the verified wipeout::math port, four lanes), recovered::height (FMA dot), hippy_jump
// (reverse FMA dot). std::fma exactly where the reference uses mul_add; reference HOST estimates
// (reciprocal_estimate = 1/x, reciprocal_sqrt::estimate = 1/sqrt(x)) with the recovered refinements.
// Rust f32::min / max (NaN-ignoring, first operand on ties), clamp (panics are std::logic_error),
// signum, `as i32` (saturating) and wrapping integer arithmetic are reproduced. Trigonometry:
// trigonometry.rs sin_cos / acos / sin / cos through reference::sin_cos, reference::native_acos,
// anim::input::native_sin and anim::input::turn_remap_cosine (the standalone 82473930 tree); tan is
// the reference's own f32::tan (std::tan). Errors (Rust Err) are std::runtime_error carrying the
// reference's message, thrown after the same side effects.
// World queries go through the contacts slice (offboard_contacts.hpp: contact_toolkit::StaticScene,
// ground_query_scene::with_world_scene, board_world::BoardWorld); the single-player vehicle / dynamic
// edge providers are empty (PrimaryEdges::normal({}, {})), so the network `vehicles` parameter of
// the skate-game AirSelector is dropped.
// Differential test: offboard_air_vs_rust.cpp (CTest offboard_air_vs_rust) against
// research/private/offboard-ref-stage/air.
#include "offboard_types.hpp"
#include "offboard_controller.hpp" // controller::State, air_launch::Settings, cadence, ground_entry, ground_query, settings::curves, contact_correction
#include "offboard_contacts.hpp"   // board_world::BoardWorld, contact_toolkit::StaticScene, ground_query_scene::with_world_scene
#include "offboard_possession.hpp" // board_possession::manager::State (Ground state56 feet manager)
#include "air_trajectory.hpp"      // trajectory::{Trajectory, QueryRequest, QueryResult, Prediction}
#include "foot_ik.hpp"             // foot_ik::{FootIkState, ExternalTarget, interpolate, interpolate_affine}
#include "skeleton_root.hpp"       // reference::{SkeletonRootFrames, sin_cos, compose_affine, transform_point, orthonormalize, inverse_rigid}
#include "wipeout.hpp"             // wipeout::{math, orientation, Requests, Frame, Mode, regional_force}
#include "skate3/anim/input/native_math.hpp"
#include "skate3/anim/input/turning.hpp"
#include "skate3/anim/stock_collections.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace skate3::viewer::reference::offboard {

// ---------------------------------------------------------------- private helpers (this slice)
namespace air_detail {
inline constexpr float f32(std::uint32_t w) { return std::bit_cast<float>(w); }
// Rust f32::min / f32::max: NaN-ignoring, the first operand on ties (x86 minss/maxss lowering).
inline float min_rs(float a, float b) { return std::isnan(a) ? b : (b < a ? b : a); }
inline float max_rs(float a, float b) { return std::isnan(a) ? b : (b > a ? b : a); }
// Rust f32::clamp: panics unless min <= max (a std::logic_error here); NaN self is returned.
inline float clamp_rs(float v, float low, float high) {
    if (!(low <= high)) throw std::logic_error("min > max, or either was NaN");
    if (v < low) v = low;
    if (v > high) v = high;
    return v;
}
inline float signum_rs(float v) { return std::isnan(v) ? v : std::copysign(1.f, v); }
// Rust `as i32`: saturating, NaN -> 0.
inline std::int32_t as_i32(float v) {
    if (std::isnan(v)) return 0;
    if (v >= 2147483648.f) return std::numeric_limits<std::int32_t>::max();
    if (v <= -2147483648.f) return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(v);
}
inline std::int32_t wrapping_add(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}
inline std::int32_t wrapping_sub(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
}
inline std::int32_t wrapping_neg(std::int32_t a) { return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(a)); }
inline Vector negate(const Vector& v) { return {-v[0], -v[1], -v[2], -v[3]}; }
// skate-core player/wipeout_state/math.rs (the verified wipeout::math port), re-declared here so a
// using-directive of this namespace hides the zero-W reference:: helpers of riding_reference.hpp.
namespace wm {
using wipeout::math::add;
using wipeout::math::clamp;
using wipeout::math::cross;
using wipeout::math::dot;
using wipeout::math::length;
using wipeout::math::limit_length;
using wipeout::math::madd;
using wipeout::math::normalize;
using wipeout::math::normalize_or;
using wipeout::math::reciprocal;
using wipeout::math::scale;
using wipeout::math::sub;
using wipeout::math::wrap_angle;
} // namespace wm
} // namespace air_detail

using RawVector = std::array<std::uint32_t, 4>;
inline RawVector to_raw(const Vector& v) { return {to_bits(v[0]), to_bits(v[1]), to_bits(v[2]), to_bits(v[3])}; }

// skate-core player/input_phase/types.rs OffBoardOutputFields: exactly the fields this slice's Fill
// producers write (BipedAir 82D30300, feet 82D785F8, landing manager 82D79420, LandingOnDeck
// 82D4DFC8). The coordinator owns the full PhysOut and copies these; unwritten fields stay untouched.
struct OffBoardFields {
    float scalar_32{};
    RawVector vector_64{};
    float scalar_92{};
    RawVector vector_96{};
    std::uint32_t word_144{};
    float scalar_148{};
    float scalar_152{};
    float scalar_156{};
    RawVector vector_160{};
    RawVector vector_176{};
    RawVector vector_192{};
    RawVector vector_208{};
    RawVector vector_224{};
    RawVector vector_240{};
    std::array<std::uint8_t, 2> flags_306_307{};
    std::uint8_t flag_315{};
    std::uint8_t flag_316{};
    std::uint8_t hippy_hurdling_317{};
    std::uint8_t flag_318{};
    std::uint8_t flag_320{};
    std::uint8_t flag_328{};
    std::uint8_t trajectory_valid_331{};
    bool operator==(const OffBoardFields&) const = default;
};
// GroundOutputFields written by LandingOnDeck Fill.
struct GroundFields {
    std::int32_t landing_half_turns_312{};
    std::uint8_t hippy_jumping_322{};
    std::uint8_t hippy_takeoff_323{};
    bool operator==(const GroundFields&) const = default;
};

// ================================================================ air_launch.rs (+ jump, math, packet)
// Original Biped launch 82D7BA78. This is separate from onboard LaunchInfo. Produces the full packet
// before Sync replaces position32 with its body point. (Settings: offboard_controller.hpp.)
namespace air_launch {
// air_launch/math.rs: recovered leaf expressions (wipeout_state::math re-exports + these).
namespace math {
using wipeout::math::add;
using wipeout::math::clamp;
using wipeout::math::cross;
using wipeout::math::dot;
using wipeout::math::length;
using wipeout::math::madd;
using wipeout::math::normalize;
using wipeout::math::normalize_or;
using wipeout::math::scale;
using wipeout::math::sub;
using wipeout::math::wrap_angle;
// math.rs ZERO / UP are offboard::ZERO / UP (the same words).
inline constexpr float DT = air_detail::f32(0x3c888889u);
inline constexpr float RADIANS = air_detail::f32(0x3c8efa35u);
inline float select(float test, float positive, float negative) { return test >= 0.f ? positive : negative; }
inline Vector flatten(Vector v) {
    v[1] = 0.f;
    return v;
}
inline bool xyz_finite(const Vector& v) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }
// Preserve finite packed lanes; drop non-finite SIMD scratch in lane 3.
inline Vector sanitize_w_lane(Vector v) {
    if (!std::isfinite(v[3])) v[3] = 0.f;
    return v;
}
inline float magnitude(float q) {
    const float value = q * reference::inverse_length_squared(q, 2);
    return q == 0.f ? 0.f : value;
}
// 82E0A4E8: normalize axis safely, then separate multiplication / subtraction.
inline Vector reject(const Vector& v, const Vector& axis_in) {
    const Vector axis = normalize_or(axis_in, ZERO);
    return sub(v, scale(axis, dot(v, axis)));
}
// 82BD3E78, including its strict angle comparison and raw quaternion W insert.
inline Vector limit_angle(const Vector& target, const Vector& from, float maximum) {
    using air_detail::f32;
    const Vector a = normalize_or(target, ZERO);
    const Vector b = normalize_or(from, ZERO);
    const Vector axis = cross(a, b);
    const float angle = reference::native_acos(air_detail::min_rs(air_detail::max_rs(dot(a, b), -1.f), 1.f));
    const float turns = std::floor(std::fma(angle, f32(0x3e22f983u), 0.5f));
    const float closest = std::fma(-turns, f32(0x40c90fdbu), angle);
    if (std::fabs(closest) < maximum || dot(axis, axis) < f32(0x37800000u)) return target;
    const auto [s, c] = reference::sin_cos(-maximum * 0.5f);
    Vector q = scale(normalize(axis), s);
    q[3] = c;
    const Vector first = cross(q, from);
    const Vector middle = madd(from, c, first);
    return scale(madd(cross(q, middle), 2.f, from), length(target));
}
// 82D7C724..C7F4 XYZ Rodrigues rotation; the geometric vector keeps W = 0 at this producer.
inline Vector rotate(const Vector& v, const Vector& axis, float angle) {
    const float x = axis[0], y = axis[1], z = axis[2];
    const auto [s, c] = reference::sin_cos(angle);
    const float t = 1.f - c;
    const float tx = t * x, ty = t * y, tz = t * z;
    const float sx = s * x, sy = s * y, sz = s * z;
    const float xx = std::fma(tx, x, c);
    const float yx = ty * x - sz;
    const float zx = std::fma(tz, x, sy);
    const Vector right{xx, std::fma(tx, y, sz), tx * z - sy, 0.f};
    const Vector up{yx, std::fma(ty, y, c), std::fma(ty, z, sx), 0.f};
    const Vector forward{zx, tz * y - sx, std::fma(tz, z, c), 0.f};
    return madd(forward, v[2], madd(up, v[1], scale(right, v[0])));
}
} // namespace math

// air_launch/packet.rs: native 118-byte logical packet; W lanes and the two trailing bytes are real.
struct Packet {
    Vector velocity_0{};
    Vector secondary_velocity_16{};
    Vector position_32{};
    Vector up_48{0.f, 1.f, 0.f, 0.f};
    Vector forward_64{};
    Vector board_position_80{};
    float scalar_96{};
    float scalar_100{};
    float scalar_104{};
    std::uint32_t kind_108{1};
    std::uint32_t kind_112{};
    bool has_board_position_116{};
    bool flag_117{};
    bool operator==(const Packet&) const = default;
    // 82D2DB98 does not write 104; the caller supplies its retained value.
    static Packet initialized(float retained_104) {
        Packet p;
        p.velocity_0 = ZERO;
        p.secondary_velocity_16 = ZERO;
        p.position_32 = ZERO;
        p.up_48 = {0.f, 1.f, 0.f, 0.f};
        p.forward_64 = ZERO;
        p.board_position_80 = ZERO;
        p.scalar_96 = 0.f;
        p.scalar_100 = 0.f;
        p.scalar_104 = retained_104;
        p.kind_108 = 1;
        p.kind_112 = 0;
        p.has_board_position_116 = false;
        p.flag_117 = false;
        return p;
    }
};

// Source 1120 is a point and 1136 the axis used by mode 1's rejection. Absence means the host has
// no source-backed departure geometry.
struct DepartureGeometry {
    Vector point_1120{};
    Vector axis_1136{};
    bool operator==(const DepartureGeometry&) const = default;
};
// A per-call snapshot from the canonical processed input; no persistent copy.
struct Processed {
    Vector board_position_112{};
    Vector forward_224{};
    Vector up_544{};
    Vector position_592{};
    Vector velocity_608{};
    Vector velocity_912{};
    std::optional<DepartureGeometry> departure_geometry;
    std::uint32_t flags_2472{};
    std::uint32_t flags_2476{};
    std::uint32_t flags_2480{};
    std::uint32_t previous_state_2504{};
    std::uint32_t current_state_2508{};
    std::uint32_t current_category_2512{};
    std::uint32_t previous_category_2516{};
    float raw_x_2692{};
    float raw_z_2688{};
};

// 82D7BA90..BB38, including the current / previous selector used by its callers.
inline std::uint8_t mode(const Processed& p, bool current) {
    const std::uint32_t state = current ? p.current_state_2508 : p.previous_state_2504;
    const std::uint32_t category = current ? p.current_category_2512 : p.previous_category_2516;
    switch (category) {
    case 100: return 0;
    case 400: return 1;
    case 200: return 2;
    case 500:
        if ((p.flags_2480 & 0x80u) != 0 || state == 503) return 3;
        if ((p.flags_2476 & 0x80000u) != 0) return 4;
        return 5;
    default: return 6;
    }
}

// air_launch/jump.rs: mode 4 82D7C0C0..C7F4. Secondary obstacle direction and primary impulse
// intentionally have different dataflow, and the source compares signed angles.
namespace jump {
inline std::pair<Vector, Vector> calculate(const controller::State& state, const PointGraph<8>& turn, const Settings& settings, const Processed& p,
                                           const Vector& forward) {
    using namespace math;
    using air_detail::f32;
    const Vector reference_up = state.frame_output.frame[1]; // Biped144
    // Preserve the explicit zero multiply and fallback to the original reference.
    const Vector blend = madd(reference_up, 1.f, scale(state.motion.frame_0[1], 0.f));
    const Vector up = normalize_or(blend, reference_up);
    const Vector planar = sub(p.velocity_912, scale(up, dot(up, p.velocity_912)));
    const float backward = dot(planar, forward);
    const float amount = select(-backward, 0.f, backward) - backward;
    Vector base = madd(forward, amount, planar);
    Vector secondary = base;
    const float speed_squared = dot(base, base);
    if ((p.flags_2472 & 0x1000'0000u) == 0) {
        const Vector control{p.raw_x_2692, 0.f, p.raw_z_2688, 0.f};
        if (!(speed_squared >= 1.f)) {
            base = contact_correction::clamp_length(madd(control, 1.f, base), 1.f);
            secondary = base;
        } else if (state.contact.active && dot(control, control) > f32(0x3f4f5c28u)) {
            const float angle = wrap_angle(wipeout::orientation::projected_angle(control, base, up));
            if (45.f * RADIANS > angle) {
                secondary = scale(normalize(reject(control, up)), magnitude(speed_squared));
            } else if (90.f * RADIANS > angle) {
                const Vector direction = normalize(reject(control, up));
                // C4E4 supplies 45.0 exactly, with no radians conversion.
                secondary = scale(limit_angle(direction, base, 45.f), magnitude(speed_squared));
            }
        }
    }
    const float launch_speed = magnitude(settings.jump_height * f32(0x419ccccdu));
    float vertical = up[1] * launch_speed;
    vertical = select(-vertical, 0.f, vertical);
    secondary = normalize_or(flatten(secondary), ZERO);
    const float requested_turn = (turn.evaluate(state.motion.speed_704) * state.intent.steering) * RADIANS;
    // 82D7C6C4 reads Biped+688; +672 is the unrelated edge-position vector.
    const float turn_center = state.motion.angular_velocity_688;
    const float window = f32(0x3fdf66f3u);
    const float angle =
        clamp(clamp(requested_turn, turn_center - window, turn_center + window) * 0.4f, f32(0xbe860a92u), f32(0x3e860a92u));
    const Vector impulse = madd(base, settings.jump_speed_scalar, scale(up, vertical));
    return {rotate(impulse, up, angle), secondary};
}
} // namespace jump

// Borrow the existing controller state and its movement_velocity.turn_vs_speed. Fields 80/116/117
// retain the caller's packet unless the original mode writes them. Common scalars, both velocities,
// position, up and forward always write.
inline void produce(Packet& packet, const controller::State& state, const PointGraph<8>& turn_vs_speed, const Settings& settings, const Processed& p,
                    bool current) {
    using namespace math;
    using air_detail::f32;
    const std::uint8_t selected_mode = mode(p, current);
    // Validate the host contract before ANY packet field changes.
    std::optional<DepartureGeometry> departure;
    if (selected_mode == 1) {
        if (!p.departure_geometry) throw std::runtime_error("Offboard launch mode1 requires source-backed departure geometry1120/1136");
        departure = p.departure_geometry;
    }
    const Vector forward = normalize_or(flatten(p.forward_224), ZERO);
    packet.up_48 = p.up_544;
    packet.forward_64 = forward;
    packet.scalar_96 = f32(0x3db2b8c2u);
    packet.scalar_100 = f32(0x3f5f66f3u);
    packet.scalar_104 = f32(0x3f32b8c2u);
    packet.kind_108 = 1;
    packet.kind_112 = 0;
    packet.position_32 = p.position_592;
    Vector velocity = p.velocity_608;
    Vector secondary = velocity;
    switch (selected_mode) {
    case 0: {
        // BC84..BCC0 is a boost, not a conventional [-3,3] clamp.
        const float lower = select(velocity[1] - 3.f, velocity[1], 3.f);
        velocity[1] = select((velocity[1] + 3.f) - lower, lower, velocity[1] + 3.f);
        packet.board_position_80 = p.board_position_112;
        packet.has_board_position_116 = true;
        packet.position_32 = madd(velocity, DT, packet.position_32);
        break;
    }
    case 1: {
        const Vector delta = sub(p.position_592, departure->point_1120);
        const Vector projected = sub(delta, scale(departure->axis_1136, dot(delta, departure->axis_1136)));
        const Vector normal = normalize_or(flatten(projected), ZERO);
        velocity = add(madd(normal, 2.f, velocity), UP);
        packet.position_32 = madd(velocity, DT, packet.position_32);
        packet.kind_108 = 6;
        break;
    }
    case 3: {
        const Vector side = cross(UP, velocity);
        const float speed = length(side);
        if (!(speed <= f32(0x3a83126fu))) {
            const float offset = (p.flags_2476 & 4u) != 0 ? 0.75f : -0.75f;
            velocity = madd(side, offset / speed, velocity);
        }
        break;
    }
    case 4: {
        std::tie(velocity, secondary) = jump::calculate(state, turn_vs_speed, settings, p, forward);
        packet.kind_108 = 6;
        packet.kind_112 = 3;
        break;
    }
    case 5: {
        const Vector horizontal = flatten(velocity);
        if (!(length(horizontal) >= 1.875f)) {
            velocity = scale(normalize_or(horizontal, forward), 2.5f);
            velocity[1] = select(1.f - velocity[1], 1.f, velocity[1]);
            packet.scalar_96 = f32(0x3f060a92u);
        } else {
            velocity = scale(p.velocity_912, 0.75f);
            velocity[1] = clamp(velocity[1], -10.f, 5.f);
        }
        packet.kind_108 = 6;
        break;
    }
    default: break; // 2 | 6
    }
    packet.velocity_0 = velocity;
    packet.secondary_velocity_16 = secondary;
}
} // namespace air_launch

// ================================================================ biped_air/recovered.rs (+ submodules)
// BipedAir 501 state from original TU3 IDA, build SHA256 431b8eba...0395a. Native result offsets
// identify fields; 288 is velocity, 304 is a normal.
namespace biped_air::recovered {
using Trajectory = reference::trajectory::Trajectory;
using Prediction = reference::trajectory::Prediction;
inline constexpr float DT = air_detail::f32(0x3c888889u);

// ---------------------------------------------------------------- result.rs
// TU3 82D2DAB8 result storage and 82D30300 OffBoard publication.
namespace result {
struct TrajectoryResult {
    Vector position_272{};
    Vector velocity_288{};
    Vector normal_304{};
    Vector contact_velocity_320{};
    Vector contact_position_336{};
    Vector adjustment_352{};
    Vector apex_368{};
    float time_remaining_384{};
    float duration_388{};
    float scalar_392{};
    float apex_time_396{};
    std::int32_t frame_400{};
    bool valid_404{};
    std::uint32_t word_408{};
    bool operator==(const TrajectoryResult&) const = default;
    // 82D2DAB8 retains result+80/+96/+124. Do not zero the whole packet.
    void reset() {
        position_272 = ZERO;
        velocity_288 = ZERO;
        normal_304 = ZERO;
        contact_velocity_320 = ZERO;
        contact_position_336 = ZERO;
        time_remaining_384 = 0.f;
        duration_388 = 0.f;
        scalar_392 = 0.f;
        frame_400 = 0;
        valid_404 = false;
        word_408 = 0;
    }
};
// Every offset is relative to PhysOut's OffBoard child, never Air.
struct OffBoardOutput {
    float scalar_32{};
    Vector vector_64{};
    float scalar_92{};
    Vector vector_96{};
    std::uint32_t word_144{};
    float scalar_148{};
    float scalar_152{};
    float scalar_156{};
    Vector vector_160{};
    Vector vector_176{};
    Vector vector_192{};
    Vector vector_208{};
    Vector vector_224{};
    Vector vector_240{};
    bool flag_320{};
    bool flag_328{};
    bool flag_331{};
    bool operator==(const OffBoardOutput&) const = default;
};
} // namespace result
using result::OffBoardOutput;
using result::TrajectoryResult;

// ---------------------------------------------------------------- selection.rs (types / helpers)
// Offboard selector commit 82D6CC50, after scoring 82D6D020.
namespace selection {
// Candidate 4032 + 128 * i. The trajectory occupies 0..63; 100 is contact-position Y.
struct Candidate {
    Trajectory trajectory{};
    Vector normal_64{};
    Vector contact_velocity_80{};
    Vector contact_position_96{};
    std::int32_t start_frame_112{};
    std::int32_t landing_frame_116{};
    bool valid_120{};
    bool special_121{};
    static Candidate reset();
};
inline Trajectory cleared_trajectory() { return Trajectory{ZERO, ZERO, ZERO, -1.f}; }
// 82D6BD78 clears every candidate, independently of the launch packet.
inline Candidate Candidate::reset() {
    Candidate c;
    c.trajectory = cleared_trajectory();
    c.normal_64 = ZERO;
    c.contact_velocity_80 = ZERO;
    c.contact_position_96 = ZERO;
    c.start_frame_112 = 0;
    c.landing_frame_116 = 0;
    c.valid_120 = false;
    c.special_121 = false;
    return c;
}
// 82D6CC88..CCBC uses a strict comparison; equal scores keep the earlier index.
inline std::optional<std::size_t> selected_index(std::span<const float> scores) {
    if (scores.empty()) return std::nullopt;
    float best = air_detail::f32(0xccbebc20u); // Original 822F9420, -100000000.
    std::size_t index = 0;
    for (std::size_t candidate = 0; candidate < scores.size(); ++candidate)
        if (scores[candidate] > best) {
            best = scores[candidate];
            index = candidate;
        }
    return index;
}
inline void shift(Trajectory& trajectory, float time) {
    const Vector position = trajectory.position_at(time);
    const Vector velocity = trajectory.velocity_at(time);
    trajectory.position = position;
    trajectory.velocity = velocity;
}
} // namespace selection

// ---------------------------------------------------------------- sampling.rs (+ selection.rs impl)
// Original offboard selector GetTrajectoryResultAtFrame 82D6E3F8 (distinct from the on-board
// TrajectorySelector 82D67848).
namespace sampling {
// Retained data produced by offboard selection 82D6CC50 and adjustment 82D6DE08.
struct Selection {
    Trajectory trajectory_8144{};
    Vector normal_6144{};
    Vector velocity_6160{};
    Vector position_6176{};
    bool valid_6200{};
    bool result_present_3888{};
    std::int32_t landing_frame_8480{};
    float scalar_8392{};
    std::uint32_t word_8396{};
    // Selected candidate+100, or launch packet+100 when index 8476 is -1.
    float candidate_scalar_100{};
};
struct SelectorState {
    bool pending_8492{};
    bool restart_allowed_8493{};
    bool preinitialized_8494{};
    Trajectory fallback_8208{};
    Selection selection{};
    Vector adjustment_8336{};
    float blend_8384{};
    float elapsed_8388{};
    std::int32_t frame_8484{};

    // The game constructs this from the actual launch / selection producer.
    void sample(std::int32_t frame, float timestep, const PointGraph<8>& blend, TrajectoryResult& out) {
        frame_8484 = frame;
        const float time = static_cast<float>(frame) * DT;
        const Selection s = selection;
        if (pending_8492) {
            out.position_272 = fallback_8208.position_at(time);
            out.velocity_288 = fallback_8208.velocity_at(time);
            out.valid_404 = false;
            out.contact_position_336 = ZERO;
            out.normal_304 = {0.f, 1.f, 0.f, 0.f};
            out.contact_velocity_320 = ZERO;
        } else {
            elapsed_8388 += timestep;
            blend_8384 = blend.evaluate(elapsed_8388);
            const Vector first = s.trajectory_8144.position_at(time);
            const Vector second = fallback_8208.position_at(time);
            const float weight = blend_8384;
            for (std::size_t i = 0; i < 4; ++i) out.position_272[i] = std::fma(second[i], 1.f - weight, first[i] * weight);
            // The velocity is the selected trajectory velocity, NOT the derivative of the position
            // blend and NOT the launch velocity.
            out.velocity_288 = s.trajectory_8144.velocity_at(time);
            out.valid_404 = s.valid_6200;
            out.contact_position_336 = s.position_6176;
            out.normal_304 = s.normal_6144;
            out.contact_velocity_320 = s.velocity_6160;
        }
        out.time_remaining_384 = s.result_present_3888 ? static_cast<float>(air_detail::wrapping_sub(s.landing_frame_8480, frame)) * DT : 0.f;
        out.duration_388 = s.scalar_8392;
        out.frame_400 = frame;
        out.adjustment_352 = adjustment_8336;
        const auto [apex, apex_time] = s.trajectory_8144.highest_position();
        out.apex_368 = apex;
        out.apex_time_396 = apex_time;
        out.word_408 = s.word_8396;
        out.scalar_392 = s.candidate_scalar_100;
    }

    // selection.rs: 82D6BD78's sample-visible reset. Packet 3904 is NOT reset by that function; when
    // index 8476 is -1, sampling still reads its retained scalar 4004.
    static SelectorState reset_sampling(float retained_launch_scalar_100) {
        SelectorState s;
        s.pending_8492 = false;
        s.restart_allowed_8493 = true;
        s.preinitialized_8494 = false;
        s.fallback_8208 = selection::cleared_trajectory();
        s.selection = Selection{selection::cleared_trajectory(), ZERO, ZERO, ZERO, false, false, 1000, 0.f, 0, retained_launch_scalar_100};
        s.adjustment_8336 = ZERO;
        s.blend_8384 = 0.f;
        s.elapsed_8388 = 0.f;
        s.frame_8484 = 0;
        return s;
    }
    // 82D6CA58's fallback seed. Call once per actual launch, never per Update.
    void seed_fallback(const Vector& position, const Vector& velocity, const Vector& gravity) {
        fallback_8208 = Trajectory{position, velocity, gravity, air_detail::f32(0x40000000u)}; // Original 82060C50 = 2 seconds.
        pending_8492 = true;
    }
    // Commit the candidate chosen by 82D6D020 / CC50. Return native byte 8497's set event; a miss
    // does not clear that retained flag or 8392 / 8396.
    bool commit(const selection::Candidate& candidate, Prediction& prediction, const Vector& offset_8272) {
        pending_8492 = false;
        const float time = static_cast<float>(air_detail::wrapping_neg(candidate.start_frame_112)) * DT;
        if (prediction.result.valid()) {
            prediction.result.contact_frame = air_detail::wrapping_add(prediction.result.contact_frame, candidate.start_frame_112);
            prediction.result.contact_time -= time;
        }
        // The query trajectory is shifted back but does not receive body offset.
        selection::shift(prediction.request.trajectory, time);
        Trajectory trajectory = candidate.trajectory;
        selection::shift(trajectory, time);
        for (std::size_t i = 0; i < 4; ++i) trajectory.position[i] = trajectory.position[i] + (-offset_8272[i]);
        float duration = selection.scalar_8392;
        std::uint32_t word = selection.word_8396;
        const bool contact = prediction.result.valid();
        if (contact) {
            duration = static_cast<float>(candidate.landing_frame_116) * DT;
            word = candidate.special_121 ? 2u : ((prediction.result.surface >> 7) & 0x1fu);
        }
        selection = Selection{trajectory, candidate.normal_64, candidate.contact_velocity_80, candidate.contact_position_96, candidate.valid_120, true,
                              candidate.landing_frame_116, duration, word, candidate.contact_position_96[1]};
        preinitialized_8494 = true;
        return contact;
    }
};
} // namespace sampling
namespace selection {
using sampling::Selection;
using sampling::SelectorState;
} // namespace selection

// ---------------------------------------------------------------- height.rs (helpers)
// Original TU3 82D2FF50 and 82D2FDD0, recovered from disassembly.
namespace height {
inline float dot(const Vector& a, const Vector& b) { return std::fma(a[2], b[2], std::fma(a[1], b[1], a[0] * b[0])); }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector madd(const Vector& a, float b, const Vector& c) {
    return {std::fma(a[0], b, c[0]), std::fma(a[1], b, c[1]), std::fma(a[2], b, c[2]), std::fma(a[3], b, c[3])};
}
inline float select(float test, float positive, float negative) { return test >= 0.f ? positive : negative; }
// Translations returned by 82BE3220 for bones 15 / 19, in that order.
inline float projected_height(const Vector& bone15, const Vector& bone19, const Vector& reference_point, const Vector& up) {
    const float a = dot(up, sub(bone15, reference_point));
    const float b = dot(up, sub(bone19, reference_point));
    return select(a - b, b, a);
}
struct HeightInput {
    Vector bone15{};
    Vector bone19{};
    Vector bone1{}; // 82BE3170(skeleton, 1) translation
    Vector up_544{};
    Vector velocity_608{};
};
} // namespace height

// ---------------------------------------------------------------- post.rs / post/checks.rs (types)
// Air Post 82D2FFF8 and its two approved offboard checks; canonical request storage.
namespace post {
// S3 82D8FEE8 / 82D90000; S2 82DD8C90 / 82DD8EF0 cross-check. Air's called checks, not
// replacements for general wipeout.
namespace checks {
struct Thresholds {
    float squash{};
    float displacement{};
    float body_contact{};
    float arm_contact{};
};
struct Settings {
    Thresholds skeleton_air{};
    Thresholds offboard_air{};
    float offboard_min_speed{};
};
inline void collision(wipeout::Requests& requests, const Thresholds& thresholds, const wipeout::Mode& mode, const wipeout::Frame& frame) {
    // FF48 / 9009C: squash is first and gated by the actual physics mode.
    if (mode.check_squash && frame.maximum_pose_error > thresholds.squash) {
        requests.request(18, 0.f);
    } else if (height::dot(frame.pose_error, frame.pose_error) <= thresholds.displacement * thresholds.displacement) {
        // FFA4 / 900EC uses <=; retain its unordered-comparison behavior.
        if (wipeout::regional_force(frame, thresholds.body_contact, thresholds.arm_contact)) requests.request(0, 0.f);
    } else {
        requests.request(1, 0.f);
    }
}
inline void skeleton_air(wipeout::Requests& requests, const Settings& settings, const wipeout::Mode& mode, const wipeout::Frame& frame) {
    // 82D8FEE8 has neither a mode write nor a speed gate.
    collision(requests, settings.skeleton_air, mode, frame);
}
inline void offboard_air(wipeout::Requests& requests, const Settings& settings, const wipeout::Mode& mode, const wipeout::Frame& frame,
                         const Vector& root_velocity) {
    // 90018..20 occurs even below the speed threshold.
    requests.mode = 4;
    // 90028..5C reads Skeleton16336, not COM velocity.
    if (height::dot(root_velocity, root_velocity) > settings.offboard_min_speed * settings.offboard_min_speed)
        collision(requests, settings.offboard_air, mode, frame);
}
} // namespace checks
using checks::Settings;
struct PostInput {
    std::uint32_t flags_2484{};
    float state_timer_2664{};
    Vector forward_224{};
    Vector side_192{};
    float input_2708{};
    float input_2704{};
};
} // namespace post

// ---------------------------------------------------------------- collision.rs (types)
namespace collision {
struct Response {
    // 82D2F93C..950: byte 52 / value 184 / request counter 200.
    bool request_52{};
    std::optional<Vector> restart;
};
// 82C1E170: remove only a positive component along the supplied direction. Its dot uses the
// normalized direction, subtraction uses the original one.
inline Vector remove_positive(const Vector& value, const Vector& direction) {
    using namespace air_launch::math;
    const float component = dot(value, normalize_or(direction, ZERO));
    return component > 0.f ? sub(value, scale(direction, component)) : value;
}
} // namespace collision

// ---------------------------------------------------------------- recovered.rs State
struct EnterInput {
    Frame animation_frame{};
    Vector body_position_15872{};
    Vector body_position_15936{};
    Vector position_592{};
    Vector up_544{};
    std::uint32_t flags_2484{};
};

struct State {
    Frame frame_80{IDENTITY};
    Frame frame_144{IDENTITY};
    Frame frame_208{IDENTITY};
    TrajectoryResult result{};
    Vector body_target_416{};
    float height_432{};
    float body_offset_436{};
    float blend_440{};
    float time_remaining_444{};
    float duration_448{-1.f};
    std::int32_t frame_452{};
    Vector local_contact_464{};
    Vector initial_up_480{};
    Vector adjustment_496{};
    Vector vector_512{};
    Vector restart_normal_528{};
    std::array<bool, 7> flags_544_550{};
    // Host publication of the shared Biped cadence; never reset on Air entry.
    cadence::BipedCadence cadence{};
    bool active{};

    State() { reset(); }

    // recovered.rs
    void reset();
    void begin_enter(const EnterInput& input);
    void begin_enter_after_reset(const EnterInput& input);
    void finish_enter(const EnterInput& input);
    air_launch::Packet launch_packet(const air_launch::Processed& input, const controller::State& biped, const PointGraph<8>& turn,
                                     const air_launch::Settings& settings) const;
    void exit(sampling::SelectorState& selector);
    std::int32_t begin_update();
    void update_times();
    void update_cadence(controller::State& biped, float requested_phase);
    OffBoardOutput output() const;
    // height.rs
    void correct_height(const height::HeightInput& input);
    // post.rs
    void post_physics(const post::PostInput& input, const post::Settings& settings, const wipeout::Frame& frame, const wipeout::Mode& mode,
                      const Vector& root_velocity, wipeout::Requests& requests) const;
    // collision.rs
    collision::Response collision_response(const std::array<Vector, 2>& errors_16288_16304, const Vector& up_544, bool restart_allowed_8493);
    air_launch::Packet restart_packet(air_launch::Packet packet, const Vector& normal, const Vector& position_592, const Vector& up_544,
                                      float foot_height);
    void finish_restart(const Frame& effective_animation_frame, const Vector& normal);
    void correct_restarted_sample();
    // orientation.rs
    std::optional<Vector> animation_adjustment(const Vector& value_2880);
    void orient_sample(float start_angle_2936, std::uint32_t flags_2476);
    static float landing_assist_limit(float elapsed_2664);
    void finish_landing_latch();

private:
    void landing_orientation(const Vector& velocity, const Vector& up, float remaining, float start_angle, std::uint32_t flags_2476);
};

// 82D2EDD8, including selective result reset and byte 548 = true.
inline void State::reset() {
    flags_544_550 = {false, false, false, false, true, false, false};
    height_432 = 0.f;
    body_offset_436 = 0.f;
    blend_440 = 0.f;
    time_remaining_444 = 0.f;
    duration_448 = -1.f;
    frame_452 = 0;
    body_target_416 = ZERO;
    result.reset();
    local_contact_464 = ZERO;
    adjustment_496 = ZERO;
    vector_512 = {0.f, 0.f, 1.f, 0.f};
    restart_normal_528 = {0.f, 0.f, 1.f, 0.f};
}
// State-local 82D2E5C0. Caller performs manager / feet reset and conditional launch, then
// Biped.place between these two explicit entry stages.
inline void State::begin_enter(const EnterInput& input) {
    reset();
    begin_enter_after_reset(input);
}
// Host places the shared landing reset between Air reset and initialization.
inline void State::begin_enter_after_reset(const EnterInput& input) {
    frame_80 = input.animation_frame;
    flags_544_550[6] = (input.flags_2484 & 0x4000u) != 0;
    frame_144 = IDENTITY;
    frame_208 = input.animation_frame;
    initial_up_480 = input.animation_frame[1];
    active = true;
}
inline void State::finish_enter(const EnterInput& input) {
    body_target_416 = input.body_position_15872;
    height_432 = height::dot(height::sub(input.body_position_15872, input.position_592), input.up_544);
    body_offset_436 = height::dot(height::sub(input.body_position_15936, input.body_position_15872), input.up_544);
}
// Only Enter's !selector 8494 branch and contact restart call this producer. 82D7BA78 overwrites
// 104 unconditionally, so the initializer's unwritten 104 cannot escape the producer.
inline air_launch::Packet State::launch_packet(const air_launch::Processed& input, const controller::State& biped, const PointGraph<8>& turn,
                                               const air_launch::Settings& settings) const {
    air_launch::Packet packet = air_launch::Packet::initialized(0.f);
    air_launch::produce(packet, biped, turn, settings, input, false);
    return packet;
}
// 82D2EF20 clears the shared selector, not the landing manager or result.
inline void State::exit(sampling::SelectorState& selector) {
    selector.pending_8492 = false;
    selector.preinitialized_8494 = false;
    active = false;
}
inline std::int32_t State::begin_update() {
    frame_452 = air_detail::wrapping_add(frame_452, 1);
    return frame_452;
}
// 82D2F170..434, after frame sampling and first-valid orientation setup.
inline void State::update_times() {
    using height::select;
    const float duration = result.duration_388;
    duration_448 = select(duration - DT, duration, DT);
    if (result.valid_404) {
        time_remaining_444 = result.time_remaining_384;
        const float blend = 1.f - time_remaining_444 / duration_448;
        const float lower = select(-blend, 0.f, blend);
        blend_440 = select(1.f - lower, lower, 1.f);
    } else {
        blend_440 = 0.f;
        time_remaining_444 = 10.f;
        duration_448 = 10.f;
    }
}
// 82D2F564..650. Receives the SAME Biped cadence used while walking.
inline void State::update_cadence(controller::State& biped, float requested_phase) {
    if (result.valid_404) {
        biped.correction_target_592 = result.contact_position_336;
        cadence::BipedPhase& phase = biped.cadence.phase;
        if (requested_phase >= 0.f && time_remaining_444 > 0.f) {
            phase.forward_target = true;
            const float delta = requested_phase - phase.phase;
            phase.target = requested_phase;
            phase.duration = time_remaining_444;
            phase.rate = delta < 0.f ? (delta + 1.f) / time_remaining_444 : delta / time_remaining_444;
        }
        phase.advance();
        const Frame frame = biped.motion.frame_0;
        const Vector delta = height::sub(result.contact_position_336, frame[3]);
        local_contact_464 = {height::dot(frame[0], delta), height::dot(frame[1], delta), height::dot(frame[2], delta), 0.f};
    } else {
        local_contact_464 = {0.f, 0.f, 1.f, 0.f};
    }
    cadence = biped.cadence;
}
inline OffBoardOutput State::output() const {
    OffBoardOutput o;
    o.scalar_32 = time_remaining_444;
    o.vector_64 = result.velocity_288;
    o.scalar_92 = duration_448;
    o.vector_96 = local_contact_464;
    o.word_144 = result.word_408;
    o.scalar_148 = result.scalar_392;
    o.scalar_152 = static_cast<float>(frame_452) * DT;
    o.scalar_156 = result.apex_time_396;
    o.vector_160 = initial_up_480;
    o.vector_176 = frame_80[3];
    o.vector_192 = result.normal_304;
    o.vector_208 = result.contact_position_336;
    o.vector_224 = frame_144[2];
    o.vector_240 = result.apex_368;
    o.flag_320 = time_remaining_444 <= DT;
    o.flag_328 = flags_544_550[4];
    o.flag_331 = true;
    return o;
}

// ---------------------------------------------------------------- height.rs impl
inline void State::correct_height(const height::HeightInput& input) {
    using namespace height;
    const float h = projected_height(input.bone15, input.bone19, result.position_272, input.up_544);
    const float limit = std::fabs(dot(input.up_544, input.velocity_608) * DT) + 0.05f;
    const float delta = (h + 0.79f) - height_432;
    const float lower = select(-limit - delta, -limit, delta);
    height_432 += select(limit - lower, lower, limit);
    body_target_416 = madd(input.up_544, height_432, result.position_272);
    const Vector predicted = madd(result.velocity_288, DT, input.bone1);
    const Vector lowered = madd(input.up_544, -0.4f, predicted);
    body_offset_436 = dot(sub(lowered, body_target_416), input.up_544);
}

// ---------------------------------------------------------------- post.rs impl
// Caller synchronizes the canonical landing manager immediately before this.
inline void State::post_physics(const post::PostInput& input, const post::Settings& settings, const wipeout::Frame& frame,
                                const wipeout::Mode& mode, const Vector& root_velocity, wipeout::Requests& requests) const {
    using height::dot;
    using air_detail::f32;
    if ((input.flags_2484 & 2u) != 0) post::checks::skeleton_air(requests, settings, mode, frame);
    if (!result.valid_404 && input.state_timer_2664 > f32(0x3ff33333u)) requests.request(26, 0.f);
    if (flags_544_550[3]) requests.request(30, 0.f);
    post::checks::offboard_air(requests, settings, mode, frame, root_velocity);
    if ((input.flags_2484 & 0x400u) != 0 && time_remaining_444 > DT) requests.request(31, 0.f);
    if (flags_544_550[5] && result.velocity_288[1] < 0.f) requests.request(31, 0.f);
    if (result.valid_404 && -dot(result.normal_304, result.contact_velocity_320) > f32(0x41473333u) && time_remaining_444 < f32(0x3e23d70au))
        requests.request(33, 0.f);
    if (time_remaining_444 <= 0.f && !flags_544_550[6]) {
        const float forward = dot(input.forward_224, result.contact_velocity_320);
        const float side = dot(input.side_192, result.contact_velocity_320);
        // 82D30248 compares forward again. The decompiler aliases both.
        if (forward > 20.f || side > 4.f || forward < -2.f) requests.request(31, 0.f);
    }
    if (time_remaining_444 < 0.f && flags_544_550[4]) requests.request(31, 0.f);
    if (time_remaining_444 > 4.f && (std::fabs(input.input_2708) > 0.01f || std::fabs(input.input_2704) > 0.01f)) requests.request(26, 0.f);
}

// ---------------------------------------------------------------- collision.rs impl
// Air-owned response 82D2F748; never changes the shared contact / joint solver.
inline collision::Response State::collision_response(const std::array<Vector, 2>& errors_16288_16304, const Vector& up_544,
                                                     bool restart_allowed_8493) {
    using namespace air_launch::math;
    // 82D2F7A8..888: the sign masks take ABSOLUTE projections and absolute component products.
    std::array<float, 2> vertical{};
    std::array<float, 2> residual{};
    for (std::size_t i = 0; i < 2; ++i) vertical[i] = std::fabs(dot(errors_16288_16304[i], up_544));
    for (std::size_t i = 0; i < 2; ++i) {
        Vector scaled = scale(up_544, vertical[i]);
        for (float& v : scaled) v = std::fabs(v);
        residual[i] = length(sub(errors_16288_16304[i], scaled));
    }
    // 82D2F918..938 tests BOTH projections and BOTH residual lengths.
    const bool request_52 = vertical[0] > 0.2f || vertical[1] > 0.2f || residual[0] > 0.2f || residual[1] > 0.2f;
    // 82D2F810/818/830/838: original permute inserts zero Y and repeats X in W.
    std::array<Vector, 2> planar{};
    std::array<float, 2> sizes{};
    for (std::size_t i = 0; i < 2; ++i) {
        const Vector& v = errors_16288_16304[i];
        planar[i] = {v[0], 0.f, v[2], v[0]};
        sizes[i] = length(planar[i]);
    }
    collision::Response response{request_52, std::nullopt};
    // 82098E1C, 82098E28, 82098E2C all contain 3C23D70A in original S3.
    if (!(sizes[0] > 0.01f || sizes[1] > 0.01f)) return response;
    if (flags_544_550[6]) {
        flags_544_550[3] = true; // 82D2FA10..20
        return response;
    }
    // 82D2FA24..40: strict greater; a tie chooses 16304.
    const Vector normal = normalize(sizes[0] > sizes[1] ? planar[0] : planar[1]);
    const Vector velocity = result.velocity_288;
    if ((sizes[0] > 0.01f || sizes[1] > 0.01f) && dot(normal, velocity) < -10.f) flags_544_550[3] = true; // 82D2FA70..FB44
    if (!(dot(velocity, normal) < 0.f)) return response; // 82D2FB4C..5C
    const bool above_root = result.scalar_392 > frame_208[3][1] && result.normal_304[1] > 0.7f; // 82D2FB64..BF0
    if (restart_allowed_8493 && !above_root) response.restart = normal; // 82D2FBF8..FC14
    return response;
}
// 82D2FC18..FD58: caller first produces the complete native launch packet. Secondary velocity and
// all other producer fields retain their own values.
inline air_launch::Packet State::restart_packet(air_launch::Packet packet, const Vector& normal, const Vector& position_592, const Vector& up_544,
                                                float foot_height) {
    using namespace air_launch::math;
    flags_544_550[2] = true;
    // The source computes two normalized directions; the second explicitly zeros Y. Both are planar
    // here because F810..838 already removed Y.
    const Vector horizontal = normal;
    const Vector first = collision::remove_positive(result.velocity_288, scale(horizontal, -1.f));
    const Vector second = collision::remove_positive(first, scale(normal, -1.f));
    packet.velocity_0 = madd(normal, 1.f, second);                         // 82D2FCC4
    packet.board_position_80 = madd(up_544, foot_height, position_592);    // FD44
    packet.position_32 = madd(packet.velocity_0, DT, position_592);        // FD48
    packet.has_board_position_116 = true;                                  // FD30
    restart_normal_528 = normal;                                           // FD28
    return packet;
}
// Only after the host successfully submits the restart 82D6CA58.
inline void State::finish_restart(const Frame& effective_animation_frame, const Vector& normal) {
    frame_452 = 0; // 82D2FD5C
    flags_544_550[0] = false;
    flags_544_550[1] = false;
    frame_80 = effective_animation_frame; // 82D2FD70..DA4
    initial_up_480 = normal;              // 82D2FDA8, NOT frame 80's up
}
// 82D2F490..534 adjusts the current sample after a restart; it does NOT resample or overwrite the
// persistent selector's new trajectory.
inline void State::correct_restarted_sample() {
    using namespace air_launch::math;
    if (flags_544_550[2]) {
        const Vector step = scale(result.velocity_288, DT);
        result.position_272 = add(sub(result.position_272, step), collision::remove_positive(step, scale(restart_normal_528, -1.f)));
    }
}

// ---------------------------------------------------------------- orientation.rs impl
// Original TU3 82D2EF38 first-contact orientation and 82D2E968 / 82D2E7C8.
// Return the actual adjustment to submit to selector 82D6DE08.
inline std::optional<Vector> State::animation_adjustment(const Vector& value_2880) {
    using namespace air_launch::math;
    if (flags_544_550[1]) {
        if (value_2880[1] > 0.1f) {
            const Vector delta = sub(value_2880, adjustment_496);
            if (dot(delta, delta) > 0.001f) {
                adjustment_496 = add(adjustment_496, wipeout::math::limit_length(delta, 0.2f));
                return adjustment_496;
            }
        }
    } else if (flags_544_550[0] && value_2880[1] > 0.1f) {
        flags_544_550[1] = true;
        adjustment_496 = value_2880;
        return value_2880;
    }
    return std::nullopt;
}
// Called immediately after selector sampling; frames remain animation targets.
inline void State::orient_sample(float start_angle_2936, std::uint32_t flags_2476) {
    using namespace air_launch::math;
    if (!flags_544_550[0] && result.valid_404) {
        frame_80 = frame_208;
        Vector up = UP;
        if (result.normal_304[1] > 0.85f) {
            up = limit_angle(normalize_or(add(result.normal_304, UP), frame_80[1]), frame_80[1], (result.time_remaining_384 * 180.f) * RADIANS);
        } else if (frame_80[1][1] < 0.71f) {
            flags_544_550[5] = true;
        }
        landing_orientation(result.contact_velocity_320, up, result.time_remaining_384, start_angle_2936, flags_2476);
        flags_544_550[0] = true;
        flags_544_550[2] = false;
    }
    update_times();
    frame_208 = foot_ik::interpolate(frame_80, frame_144, blend_440).first;
    // The shared interpolation helper preserves native SIMD scratch lanes. Air publishes a
    // geometric frame, not a register image: convert here.
    for (Vector& v : frame_208) v[3] = 0.f;
}
inline void State::landing_orientation(const Vector& velocity, const Vector& up, float remaining, float start_angle, std::uint32_t flags_2476) {
    using namespace air_launch::math;
    if (flags_544_550[6]) {
        vector_512 = frame_80[2];
        const Vector horizontal = flatten(velocity);
        if (dot(horizontal, horizontal) > 0.01f) {
            const float angle = (flags_2476 & 4u) != 0 ? -start_angle : start_angle;
            vector_512 = normalize(rotate(normalize(horizontal), UP, -angle));
        }
        frame_144 = controller::build_frame(up, vector_512);
        return;
    }
    const float degrees = std::fabs(wrap_angle(wipeout::orientation::projected_angle(frame_208[2], velocity, up)) * air_detail::f32(0x42652ee1u));
    if (flags_544_550[2]) {
        frame_80 = frame_208;
        if (degrees > 90.f) return;
    }
    frame_144 = frame_208;
    if (remaining < 0.033f) {
        frame_80 = frame_208;
        return;
    }
    const Vector tangent = sub(velocity, scale(up, dot(velocity, up)));
    Vector right = length(tangent) > 1.f ? normalize_or(cross(up, velocity), frame_144[0]) : normalize_or(cross(up, frame_208[2]), frame_144[0]);
    if (length(tangent) > 1.f && degrees > 90.f && degrees / remaining > 540.f) {
        flags_544_550[5] = true;
        right = scale(right, -1.f);
    }
    frame_144[0] = right;
    frame_144[1] = up;
    frame_144[2] = normalize_or(cross(right, up), frame_144[2]);
}
// 82D2F698..6CC: the larger early assist decays over the source interval.
inline float State::landing_assist_limit(float elapsed_2664) {
    using namespace air_launch::math;
    const float time = select(-(elapsed_2664 - 0.034f), 0.f, elapsed_2664 - 0.034f);
    const float blend = clamp(-(time * 6.25f - 1.f), 0.f, 1.f);
    return (1.f - blend) * 0.5f + blend * 3.5f;
}
inline void State::finish_landing_latch() {
    if (time_remaining_444 <= 0.f && result.valid_404 && result.normal_304[1] > 0.1f) flags_544_550[4] = false;
}

// ---------------------------------------------------------------- feet.rs
// Native foot placement 82D773F8 / 82D77558 / 82D77AE8. The persistent storage is shared with the
// original state56 manager (board_possession::manager::State); all contacts come from Processed.
// Also called by the Ground state (skate-game biped_ground/feet.rs, services.rs feet_input).
namespace feet {
using ManagerState = board_possession::manager::State;
struct Line {
    Vector position{};
    Vector normal{};
    std::uint32_t surface{};
    bool valid{};
};
struct Input {
    std::array<Line, 2> lines{};
    std::array<std::array<Vector, 2>, 2> local_foot_pairs{};
    std::array<std::array<Vector, 2>, 2> world_foot_pairs{};
    Frame root{};
    Frame inverse_root{};
    Frame effective_root{};
    Vector position{};
    Vector velocity{};
    std::uint32_t flags_2476{};
    std::uint32_t flags_2480{};
    std::uint32_t flags_2484{};
    std::uint32_t state{};
};
struct Target {
    Vector position{};
    bool world{};
    float blend{};
    std::optional<Vector> normal;
};
namespace detail {
inline float foot_height(const ManagerState& s, const Input& i, float ground, float desired) {
    using air_detail::max_rs;
    using air_detail::min_rs;
    const float base = ground + 0.02f;
    const float proposed = (desired - s.scalars_288_to_296[0]) + ground;
    const float limited = max_rs(min_rs(proposed, base + 0.08f), base);
    const float output = max_rs(desired, limited);
    const float ceiling = std::fma(i.velocity[1], air_detail::f32(0x3c888889u), i.position[1]) - 0.46f;
    return (output - desired > 0.4f || output > ceiling) ? desired : output;
}
inline Vector clamp_normal(Vector normal) {
    using namespace air_launch::math;
    if (normal[1] >= 0.9f) return normal;
    normal[1] = 0.f;
    // 82D78260 does NOT safe-normalize this flattened normal. Verified image 822F8BD8 = 3E428F5F;
    // retain the unguarded reciprocal.
    normal = scale(normal, wipeout::math::reciprocal(length(normal)) * std::sqrt(air_detail::f32(0x3e428f5fu)));
    normal[1] = 0.9f;
    return normal;
}
inline float height_correction(ManagerState& s, const Input& i) {
    using namespace air_launch::math;
    if (!s.hands[0].flag_84 && !s.hands[1].flag_84) return 0.f;
    float highest = air_detail::f32(0x501502f9u);
    for (auto& foot : s.hands) {
        foot.scalars_96_100[0] = 0.f;
        if (!foot.flag_84) continue;
        if (foot.flags_104_to_107[0]) {
            const Vector& side = i.effective_root[0];
            const Vector normal = wipeout::math::normalize_or(sub(foot.vectors_0_to_64[4], scale(side, dot(side, foot.vectors_0_to_64[4]))), ZERO);
            foot.scalars_96_100[0] = dot(normal, i.effective_root[2]) * 0.2f;
        }
        highest = air_detail::min_rs(highest, foot.vectors_0_to_64[3][1] + foot.scalars_96_100[0]);
    }
    return s.scalars_288_to_296[0] - highest;
}
} // namespace detail
// Caller clears both 100 timers and 308/312/316 for the Air-specific entry. GeneralUpdate
// consumes these targets only when the 2484 sign bit is clear.
inline std::array<Target, 2> update(ManagerState& s, const Input& i) {
    using namespace air_launch::math;
    using air_detail::max_rs;
    constexpr float step = air_detail::f32(0x3c888889u);
    for (std::size_t index = 0; index < 2; ++index) {
        auto& foot = s.hands[index];
        const Line& line = i.lines[index];
        foot.vectors_0_to_64[1] = i.world_foot_pairs[index][0];
        foot.vectors_0_to_64[3] = line.position;
        foot.vectors_0_to_64[4] = line.normal;
        foot.word_80 = line.surface;
        foot.flag_84 = line.valid;
        const std::size_t side = index ^ static_cast<std::size_t>((i.flags_2476 & 4u) != 0);
        foot.flags_104_to_107[2] = (i.flags_2484 & (1u << (6 + side))) != 0;
        foot.flags_104_to_107[3] = (i.flags_2484 & (1u << (2 + side))) != 0;
    }
    if (s.words_308_to_316[0] == 0) {
        s.vectors_224_to_272[2] = i.effective_root[3];
        s.flags_304_to_307[3] = true;
    }
    // 82D783A8: evaluate the old support mode before 82D77CE0 replaces it.
    for (std::size_t index = 0; index < 2; ++index) {
        auto& foot = s.hands[index];
        const bool low = s.word_300 != 3 && i.local_foot_pairs[index][0][1] < 0.09f && i.local_foot_pairs[index][1][1] < 0.09f;
        foot.flags_104_to_107[0] = low;
        bool supported = false;
        if (foot.flag_84) {
            const Vector normal = detail::clamp_normal(foot.vectors_0_to_64[4]);
            foot.vectors_0_to_64[2] = normal;
            std::array<float, 2> distances{};
            for (std::size_t k = 0; k < 2; ++k) distances[k] = dot(normal, sub(i.world_foot_pairs[index][k], foot.vectors_0_to_64[3]));
            const float distance = max_rs(distances[0], distances[1]);
            supported = distance < 0.09f || (low && distance < 0.2f);
        } else {
            foot.vectors_0_to_64[2] = {0.f, 1.f, 0.f, 0.f};
            supported = low;
        }
        foot.flags_104_to_107[1] = supported;
    }
    const bool mirrored = (i.flags_2476 & 4u) != 0;
    const bool forced_left = (i.flags_2480 & (mirrored ? (1u << 5) : (1u << 6))) != 0;
    const bool forced_right = (i.flags_2480 & (mirrored ? (1u << 6) : (1u << 5))) != 0;
    if (forced_left) {
        s.hands[0].flags_104_to_107[1] = true;
        s.hands[1].flags_104_to_107[1] = false;
    } else if (forced_right) {
        s.hands[0].flags_104_to_107[1] = false;
        s.hands[1].flags_104_to_107[1] = true;
    }
    s.scalars_288_to_296[1] += step;
    std::uint32_t support = 2;
    if (i.state == 501) {
        support = 3;
    } else if (s.flags_304_to_307[0]) {
        const bool a = s.hands[0].flags_104_to_107[1], b = s.hands[1].flags_104_to_107[1];
        support = (a && !b) ? 0u : (!a && b) ? 1u : 2u;
    }
    if (support != s.word_300) {
        s.word_300 = support;
        s.scalars_288_to_296[1] = 0.f;
        s.vectors_224_to_272[3] = support < 2 ? i.world_foot_pairs[support][0] : ZERO;
    }
    for (std::size_t index = 0; index < 2; ++index) {
        const auto support_index = static_cast<std::uint32_t>(index);
        const auto foot = s.hands[index];
        Vector desired = foot.vectors_0_to_64[1];
        if (s.word_300 == support_index) {
            Vector flat = sub(s.vectors_224_to_272[3], desired);
            flat[1] = 0.f;
            if (dot(flat, flat) < air_detail::f32(0x3bd1b717u)) {
                desired = s.vectors_224_to_272[3];
            } else {
                const Vector old = s.vectors_224_to_272[3];
                const float distance = length(flat);
                desired = madd(flat, 0.08f / distance, desired);
                desired[1] = old[1];
                s.vectors_224_to_272[3] = desired;
            }
            s.hands[index].vectors_0_to_64[0] = desired;
        } else {
            if (foot.flag_84)
                desired[1] = detail::foot_height(s, i, foot.vectors_0_to_64[3][1], desired[1] - max_rs(foot.scalars_96_100[0], 0.f));
            const float time = max_rs(foot.scalars_96_100[1] - step, 0.f);
            s.hands[index].scalars_96_100[1] = time;
            const float weight = 1.f - time * 10.f;
            s.hands[index].vectors_0_to_64[0] = madd(desired, weight, scale(foot.vectors_0_to_64[0], 1.f - weight));
        }
    }
    std::array<Target, 2> targets{};
    for (std::size_t index = 0; index < 2; ++index) {
        auto& foot = s.hands[index];
        const bool world = s.word_300 == static_cast<std::uint32_t>(index);
        if (world && (i.flags_2484 & 0x80000000u) == 0) foot.scalars_96_100[1] = 0.1f;
        Target t;
        t.position = world ? foot.vectors_0_to_64[0] : reference::transform_point(i.inverse_root, foot.vectors_0_to_64[0]);
        t.world = world;
        t.blend = world ? 1.f : 0.3f;
        if (foot.flags_104_to_107[1] && foot.flag_84) t.normal = foot.vectors_0_to_64[2];
        targets[index] = t;
    }
    s.scalars_288_to_296[0] = i.root[3][1];
    s.scalars_288_to_296[2] = detail::height_correction(s, i);
    return targets;
}
// 82BEDB78 normal setter, shared by both feet after placement.
inline void set_normal(foot_ik::ExternalTarget& target, const Vector& normal) {
    if (target.normal_blend > 0.f) target.normal = air_launch::math::limit_angle(normal, target.normal, 0.1f);
    target.normal_set = true;
    target.normal_blend = air_detail::min_rs(target.normal_blend + 0.2f, 1.f);
}
} // namespace feet
} // namespace biped_air::recovered

// ================================================================ air_selector.rs (+ submodules)
// Persistent offboard selector 72: S3 82D6BD78..82D6EA6C. Separate from onboard Air. World work is
// submitted / staged by the game host; only explicit consume calls publish results.
namespace air_selector {
using Trajectory = reference::trajectory::Trajectory;
using QueryRequest = reference::trajectory::QueryRequest;
using QueryResult = reference::trajectory::QueryResult;
using Prediction = reference::trajectory::Prediction;
using biped_air::recovered::TrajectoryResult;
using biped_air::recovered::sampling::SelectorState;
using biped_air::recovered::selection::Candidate;
inline constexpr float DT = air_detail::f32(0x3c888889u);
inline constexpr std::size_t MAX_CANDIDATES = 16;
inline constexpr std::uint32_t MESH_REJECT_MASK = 0x6000u;

// Original stock attributes, not incoming material policy.
struct Settings {
    float height{};               // AB0D9EAEBFC584E9
    float sphere_radius{};        // 620EEA2E27A371A2
    std::int32_t start_index{};   // 1B6E3FF7EC72CDE1
};
struct Context {
    std::uint32_t selection_flags_2948{};
    std::int32_t matching_group_2952{};
    Vector up_544{};
    Vector forward_224{};
};

// air_selector/math.rs: ordinary native-arithmetic leaves.
namespace math {
using wipeout::math::add;
using wipeout::math::cross;
using wipeout::math::dot;
using wipeout::math::length;
using wipeout::math::madd;
using wipeout::math::normalize;
using wipeout::math::normalize_or;
using wipeout::math::reciprocal;
using wipeout::math::scale;
using wipeout::math::sub;
using wipeout::math::wrap_angle;
// math.rs UP is offboard::UP (the same words).
inline Vector flatten(Vector v) {
    v[1] = 0.f;
    return v;
}
inline void shift(Trajectory& t, float time) {
    const Vector p = t.position_at(time);
    t.velocity = t.velocity_at(time);
    t.position = p;
}
// 82D609E0: velocity correction only, bounded at the caller's maximum.
inline void adjust(Trajectory& t, std::int32_t frame, const Vector& delta, float maximum) {
    if (frame <= 0) return;
    const Vector correction = scale(delta, reciprocal(static_cast<float>(frame) * DT));
    const float scalar = dot(correction, correction) > maximum * maximum ? maximum / length(correction) : 1.f;
    t.velocity = madd(correction, scalar, t.velocity);
}
} // namespace math

inline QueryRequest request(Trajectory trajectory, float radius) {
    // 82D6CBxx / E844: f1 radius, f2 .25, f3 1.2, f4 duration 2.
    trajectory.duration = 2.f;
    return QueryRequest{trajectory, radius, 0.25f, 1.2f};
}
inline void validate_request(const QueryRequest& q) {
    const Trajectory& t = q.trajectory;
    bool bad = false;
    for (const float x : {t.duration, q.radius, q.start_error, q.end_error})
        if (!std::isfinite(x) || x <= 0.f) bad = true;
    for (const Vector* v : {&t.position, &t.velocity, &t.acceleration})
        for (std::size_t k = 0; k < 3; ++k)
            if (!std::isfinite((*v)[k])) bad = true;
    if (bad) throw std::runtime_error("Invalid native BipedAir trajectory request");
}

// ---------------------------------------------------------------- candidates.rs
// 82D6BF90; S2 82DBB358 verifies packet / index-shift roles, not S3's new cone.
namespace candidates {
inline air_launch::Packet sanitize_packet(air_launch::Packet p) {
    using air_launch::math::sanitize_w_lane;
    p.velocity_0 = sanitize_w_lane(p.velocity_0);
    p.secondary_velocity_16 = sanitize_w_lane(p.secondary_velocity_16);
    p.position_32 = sanitize_w_lane(p.position_32);
    p.up_48 = sanitize_w_lane(p.up_48);
    p.forward_64 = sanitize_w_lane(p.forward_64);
    p.board_position_80 = sanitize_w_lane(p.board_position_80);
    return p;
}
struct Prepared {
    std::vector<Candidate> candidates;
    Vector offset{};
    Vector correction{};
};
inline Prepared prepare(const air_launch::Packet& packet, const Vector& gravity_in, const Settings& s) {
    using namespace math;
    using air_launch::math::xyz_finite;
    const air_launch::Packet p = sanitize_packet(packet);
    const Vector gravity = air_launch::math::sanitize_w_lane(gravity_in);
    if (p.kind_108 > std::numeric_limits<std::uint32_t>::max() - p.kind_112) throw std::runtime_error("BipedAir candidate count overflow");
    const std::size_t count = static_cast<std::size_t>(p.kind_108 + p.kind_112);
    if (p.kind_108 == 0 || count > MAX_CANDIDATES || !std::isfinite(s.height) || !std::isfinite(s.sphere_radius) || s.sphere_radius <= 0.f)
        throw std::runtime_error("Invalid authored BipedAir selector settings");
    if (!std::isfinite(p.scalar_96) || !std::isfinite(p.scalar_100) || !std::isfinite(p.scalar_104) || !xyz_finite(p.velocity_0) ||
        !xyz_finite(p.secondary_velocity_16) || !xyz_finite(p.position_32) || !xyz_finite(p.up_48) || !xyz_finite(p.forward_64) ||
        !xyz_finite(p.board_position_80) || !xyz_finite(gravity))
        throw std::runtime_error("Nonfinite BipedAir launch packet");
    const Vector initial = scale(UP, -(s.height - s.sphere_radius));
    Vector correction{0.f, 0.1f, 0.f, 0.f};
    if (p.has_board_position_116) correction = add(correction, sub(p.board_position_80, add(p.position_32, initial)));
    const Vector offset = add(initial, correction);
    const Vector base = sub(p.velocity_0, scale(correction, reciprocal(1.f)));
    std::vector<Vector> velocities(count, base);
    if (count > 1) {
        const float speed = length(p.velocity_0);
        Vector axis{}, right{};
        if (speed >= 0.001f) {
            axis = scale(p.velocity_0, reciprocal(speed));
            right = cross(UP, axis);
            if (length(right) < 0.1f) right = cross(axis, p.forward_64);
            right = scale(right, reciprocal(length(right)));
        } else {
            axis = UP;
            right = scale(p.forward_64, -1.f);
        }
        const Vector vertical = cross(axis, right);
        // 8252D980 is tan; Biped launch already supplies radians.
        const std::array<float, 3> tangents{std::tan(p.scalar_96), std::tan(p.scalar_100), std::tan(p.scalar_104)};
        const float base_speed = length(base);
        float minimum = length(flatten(p.velocity_0));
        for (std::size_t i = 1; i < p.kind_108; ++i) {
            const float angle = (1.f - (static_cast<float>(i) / static_cast<float>(p.kind_108 - 1)) * 2.f) * air_detail::f32(0x40490fdbu);
            const float sine = anim::input::native_sin(angle);
            const float cosine = anim::input::turn_remap_cosine(angle);
            const float cone = cosine <= 0.f ? tangents[1] : tangents[2];
            const Vector v = madd(vertical, cosine * cone, madd(right, sine * tangents[0], base));
            velocities[i] = scale(v, base_speed * reciprocal(length(v)));
            minimum = air_detail::min_rs(minimum, length(flatten(velocities[i])));
        }
        if (p.kind_112 > 0) {
            const Vector secondary = flatten(p.secondary_velocity_16);
            const float n = length(secondary);
            const Vector direction = n > 0.01f ? scale(secondary, reciprocal(n)) : normalize_or(p.forward_64, ZERO);
            const float increment = air_detail::min_rs(air_detail::max_rs(minimum, 1.f), 4.f) / static_cast<float>(p.kind_112 + 1);
            float speed_i = 0.f;
            // Original 822F9444 = 41A95811: fixed native secondary vertical seed.
            const float square = air_detail::f32(0x41a95811u);
            const float vertical_seed = square * reference::inverse_length_squared(square, 2);
            for (std::size_t i = p.kind_108; i < count; ++i) {
                speed_i += increment;
                velocities[i] = madd(direction, speed_i, Vector{0.f, vertical_seed, 0.f, 0.f});
            }
        }
    }
    Prepared out;
    out.candidates.reserve(count);
    for (const Vector& velocity : velocities) {
        Trajectory trajectory{add(p.position_32, offset), velocity, gravity, 2.f};
        shift(trajectory, static_cast<float>(s.start_index) * DT);
        validate_request(request(trajectory, s.sphere_radius));
        Candidate c = Candidate::reset();
        c.trajectory = trajectory;
        c.start_frame_112 = s.start_index;
        out.candidates.push_back(c);
    }
    out.offset = offset;
    out.correction = initial;
    return out;
}
} // namespace candidates

// ---------------------------------------------------------------- ledge.rs
// Air-only ledge correction 82D6D4D0, filtering 82C1F310, six-line 82C20728. Candidate 0 only.
// Closest-point / plane formulas read from 82E09D28 / 09DF0.
namespace ledge {
inline Vector lanes(const Vector3& v) { return {v.x, v.y, v.z, 0.f}; }
inline Vector3 vec3(const Vector& v) { return Vector3{v[0], v[1], v[2]}; }
inline std::optional<ground_query::EdgeSearch> search(const Candidate& candidate, const Prediction& prediction, const Context& context) {
    if (!prediction.result.valid() || prediction.result.contact_frame < 16) return std::nullopt;
    const Vector collision = prediction.collision_position();
    const Vector apex = candidate.trajectory.highest_position().first;
    Vector lo{}, hi{};
    for (std::size_t i = 0; i < 4; ++i) {
        lo[i] = air_detail::min_rs(collision[i], apex[i]) - 2.f;
        hi[i] = air_detail::max_rs(collision[i], apex[i]) + 2.f;
    }
    ground_query::EdgeSearch s;
    s.min = vec3(lo);
    s.max = vec3(hi);
    s.frame = ground_query::IDENTITY;
    s.frame.position = vec3(candidate.trajectory.position);
    s.context = ground_query::QueryContext{context.selection_flags_2948, context.matching_group_2952};
    s.narrow_forward = false;
    return s;
}
// 82C1F310 removes a parallel edge only with native separation, overlap, reference-distance and
// oriented-height tests. Retains provider order.
inline std::vector<ground_query::Edge> filter_edges(std::span<const ground_query::Edge> edges, const Vector& reference_point) {
    using namespace math;
    std::vector<Vector> directions;
    directions.reserve(edges.size());
    for (const auto& e : edges) directions.push_back(normalize(sub(lanes(e.end), lanes(e.start))));
    std::vector<ground_query::Edge> kept;
    for (std::size_t i = 0; i < edges.size() && kept.size() < 40; ++i) {
        const auto& edge = edges[i];
        const Vector start = lanes(edge.start);
        const Vector midpoint = scale(add(start, lanes(edge.end)), 0.5f);
        bool rejected = false;
        for (std::size_t j = 0; j < edges.size() && !rejected; ++j) {
            if (i == j) continue;
            const auto& other = edges[j];
            const Vector parallel = cross(directions[i], directions[j]);
            if (!(dot(parallel, parallel) < 0.0001f)) continue;
            const Vector delta = sub(lanes(other.start), start);
            const Vector off = sub(delta, scale(directions[j], dot(directions[j], delta)));
            const float distance = dot(off, off);
            if (!(distance > 0.0001f && distance < 0.010000001f)) continue;
            const Vector from_mid = sub(lanes(other.start), midpoint);
            if (!(dot(from_mid, sub(lanes(other.end), midpoint)) < 0.f)) continue;
            const Vector other_point = add(midpoint, sub(from_mid, scale(directions[j], dot(directions[j], from_mid))));
            const Vector a = sub(midpoint, reference_point);
            const Vector b = sub(other_point, reference_point);
            const Vector normal = normalize_or(cross(directions[i], cross(UP, directions[i])), ZERO);
            const float h = dot(delta, normal);
            if ((h > -0.02f && dot(a, a) > dot(b, b)) || h > 0.02f) rejected = true;
        }
        if (!rejected) kept.push_back(edge);
    }
    return kept;
}
// 82D60C80 / B98: exact discriminant branches, larger root for two roots.
inline std::optional<float> plane_time(const Trajectory& t, const Vector& point, const Vector& normal) {
    using namespace math;
    const float a = dot(normal, scale(t.acceleration, 0.5f));
    const float b = dot(normal, t.velocity);
    const float c = dot(normal, t.position) - dot(point, normal);
    const float discriminant = b * b - (4.f * a) * c;
    if (discriminant < 0.f) return std::nullopt;
    const float denominator = reciprocal(2.f * a);
    if (discriminant > 0.f) {
        const float root = discriminant * reference::inverse_length_squared(discriminant, 2);
        return air_detail::max_rs(denominator * (-b + root), denominator * (-b - root));
    }
    const float time = denominator * (-b);
    if (time > 0.f) return time;
    return std::nullopt;
}
inline Vector closest(const Vector& point, const ground_query::Edge& edge) {
    using namespace math;
    const Vector start = lanes(edge.start);
    Vector delta = sub(lanes(edge.end), start);
    const float n = length(delta);
    if (n > air_detail::f32(0x37800000u)) delta = scale(delta, reciprocal(n));
    return madd(delta, air_detail::max_rs(air_detail::min_rs(dot(delta, sub(point, start)), n), 0.f), start);
}
inline float angle(const Vector& new_v, const Vector& old_v, const Vector& up) {
    using namespace math;
    if (!(dot(new_v, new_v) * dot(old_v, old_v) > air_detail::f32(0x37800000u))) return 0.f;
    Vector a = sub(new_v, scale(up, dot(up, new_v)));
    Vector b = sub(old_v, scale(up, dot(up, old_v)));
    const float aa = dot(a, a), bb = dot(b, b);
    if (!(aa > 0.0001f && bb > 0.0001f)) return 0.f;
    // 8296EC98 uses ONE refinement, not the two-refinement generic normalize.
    a = scale(a, reference::inverse_length_squared(aa, 1));
    b = scale(b, reference::inverse_length_squared(bb, 1));
    float result = reference::native_acos(air_detail::min_rs(air_detail::max_rs(dot(a, b), -1.f), 1.f));
    if (dot(cross(a, b), up) < 0.f) result = air_detail::f32(0x40c90fdbu) - result;
    return std::fabs(wrap_angle(result));
}
struct Adjustment {
    ground_query::Edge edge{};
    Vector point{};
    Trajectory lowered_trajectory{};
    std::int32_t landing_frame{};
    float radius{};
    void apply(Candidate& candidate) const {
        using namespace math;
        candidate.trajectory = lowered_trajectory;
        candidate.trajectory.position = add(candidate.trajectory.position, Vector{0.f, radius, 0.f, 0.f});
        const Vector d = sub(lanes(edge.end), lanes(edge.start));
        candidate.normal_64 = normalize_or(cross(d, cross(UP, d)), UP);
        candidate.contact_position_96 = point;
        candidate.landing_frame_116 = landing_frame;
        candidate.contact_velocity_80 = lowered_trajectory.velocity_at(static_cast<float>(landing_frame) * DT);
        candidate.special_121 = true;
    }
};
inline std::optional<Adjustment> choose(const Candidate& candidate, const Prediction& prediction, const Context& context, float radius,
                                        std::span<const ground_query::Edge> edges) {
    using namespace math;
    if (!prediction.result.valid() || prediction.result.contact_frame < 16) return std::nullopt;
    const Trajectory t = candidate.trajectory;
    Trajectory lowered = t;
    lowered.position = add(t.position, Vector{0.f, -radius, 0.f, 0.f});
    std::optional<Adjustment> best;
    for (const ground_query::Edge& edge : edges) {
        const Vector delta = sub(lanes(edge.end), lanes(edge.start));
        const Vector normal = normalize_or(cross(delta, cross(UP, delta)), UP);
        const auto time = plane_time(t, lanes(edge.start), normal);
        if (!time) continue;
        const Vector intersection = t.position_at(*time);
        const Vector point = closest(intersection, edge);
        if (!(normal[1] > 0.71f)) continue;
        const Vector horizontal = flatten(sub(point, lowered.position));
        const float distance = length(horizontal);
        if (!(distance > 0.3f)) continue;
        const Vector direction = scale(horizontal, 1.f / distance);
        if (!(dot(direction, normalize_or(flatten(context.forward_224), ZERO)) > 0.71f)) continue;
        const std::int32_t frame = air_detail::as_i32(*time * 59.999996f);
        Trajectory adjusted = lowered;
        // Original delta uses the UNLOWERED continuous intersection, not a rounded frame sample of
        // the lowered working trajectory.
        adjust(adjusted, frame, sub(point, intersection), 10.f);
        const Vector velocity_delta = sub(adjusted.velocity, t.velocity);
        const float height = point[1] - prediction.result.contact_position[1];
        if (!(height > -0.05f && dot(velocity_delta, velocity_delta) < 2.25f)) continue;
        const bool near_height = height < 0.05f;
        const float maximum = near_height ? 10.f : 40.f;
        if (near_height && !(dot(direction, normalize_or(flatten(delta), ZERO)) >= 0.71f)) continue;
        if (!(angle(adjusted.velocity, t.velocity, context.up_544) < maximum * air_detail::f32(0x3c8efa35u))) continue;
        if (best && best->point[1] > point[1]) continue;
        best = Adjustment{edge, point, adjusted, frame, radius};
    }
    return best;
}
// 82C20530 clears byte 64: Air does not append Ground's downward seventh line.
inline std::optional<std::array<ground_query::Line, 6>> lines(const Adjustment& adjustment, float half_wheelbase) {
    using namespace math;
    const ground_query::Edge& edge = adjustment.edge;
    const Vector delta = sub(lanes(edge.end), lanes(edge.start));
    const Vector raw_up = cross(delta, cross(UP, delta));
    if (0.00001f > length(raw_up)) return std::nullopt;
    const Vector up = normalize_or(raw_up, raw_up);
    const Vector tangent = normalize_or(delta, delta);
    const Vector start = lanes(edge.start);
    const Vector projection = madd(tangent, dot(sub(adjustment.point, start), tangent), start);
    const Vector center = sub(adjustment.point, sub(adjustment.point, projection));
    const Vector side = cross(up, tangent);
    const Vector near_v = scale(side, 0.09f);
    const Vector far_v = scale(side, half_wheelbase);
    const Vector short_up = scale(up, 0.04f);
    const Vector far_up = scale(up, half_wheelbase * air_detail::f32(0x3f87ae14u));
    const auto line = [](const Vector& c, const Vector& d, float r) { return ground_query::Line{vec3(add(c, d)), vec3(sub(c, d)), r}; };
    return std::array<ground_query::Line, 6>{line(add(center, near_v), short_up, 0.f),       line(sub(center, near_v), short_up, 0.f),
                                             line(add(center, far_v), far_up, 0.f),          line(sub(center, far_v), far_up, 0.f),
                                             line(center, short_up, 0.f), line(add(center, scale(up, 0.09f)), near_v, 0.001f)};
}
// 82C20C08: return 1 after consuming a submitted batch, even with six misses.
inline void consume_lines(std::span<const std::optional<ground_query::LineHit>> hits) {
    if (hits.size() != 6) throw std::runtime_error("BipedAir ledge completion requires exactly six lines");
}
} // namespace ledge

// ---------------------------------------------------------------- air_selector.rs Selector
struct Selector {
    SelectorState sampling{};
    air_launch::Packet launch{};
    std::vector<Candidate> candidates;
    std::vector<Prediction> predictions;
    std::vector<float> scores;
    std::optional<std::size_t> selected_index;
    // 6080 is NOT the shifted / animation-adjusted sampling trajectory 8144.
    Candidate selected_candidate{};
    Vector offset_8272{};
    Vector correction_8304{};
    Vector ledge_normal_8320{};
    bool ledge_selected_8496{};
    bool just_changed_8497{};
    bool requery_pending_8499{};
    std::int32_t requery_count_8488{};
    Vector requery_position_8352{};
    Vector requery_normal_8368{};

    Selector() : Selector(air_launch::Packet::initialized(0.f)) {}
    explicit Selector(const air_launch::Packet& launch_packet) {
        // Constructor 82D6B870 differs from Reset 82D6BD78 at these fields.
        sampling = SelectorState::reset_sampling(launch_packet.scalar_100);
        sampling.restart_allowed_8493 = false;
        sampling.selection.landing_frame_8480 = 0;
        launch = launch_packet;
        selected_candidate = Candidate::reset();
        offset_8272 = ZERO;
        correction_8304 = ZERO;
        ledge_normal_8320 = UP;
    }
    // 82D6BD78 retains packet 3904. Reset does not invent a new launch.
    void reset() {
        *this = Selector(launch);
        sampling = SelectorState::reset_sampling(launch.scalar_100);
    }
    // 82D2EF20 clears only these two selector flags; retained predictions survive.
    void exit() {
        sampling.pending_8492 = false;
        sampling.preinitialized_8494 = false;
    }
    // 82D6CA58: once per launch. Invalid authored inputs fail, never get clamped.
    std::vector<QueryRequest> begin_launch(const air_launch::Packet& launch_packet, const Vector& gravity, const Settings& settings) {
        candidates::Prepared prepared = candidates::prepare(launch_packet, gravity, settings);
        reset();
        launch = launch_packet;
        sampling.selection.candidate_scalar_100 = launch_packet.scalar_100;
        sampling.seed_fallback(launch_packet.position_32, launch_packet.velocity_0, gravity);
        offset_8272 = prepared.offset;
        correction_8304 = prepared.correction;
        candidates = std::move(prepared.candidates);
        std::vector<QueryRequest> requests;
        requests.reserve(candidates.size());
        for (const Candidate& c : candidates) requests.push_back(request(c.trajectory, settings.sphere_radius));
        predictions.clear();
        for (const QueryRequest& r : requests) predictions.push_back(Prediction{QueryResult::miss(), r});
        scores.assign(requests.size(), 0.f);
        return requests;
    }
    void sample(std::int32_t frame, float timestep, const PointGraph<8>& curve, TrajectoryResult& out) { sampling.sample(frame, timestep, curve, out); }
    // 82D6E798. Caller supplies current processed suppression flags.
    std::optional<QueryRequest> begin_requery(std::uint32_t flags_2472, std::uint32_t flags_2488, float radius) {
        if ((flags_2472 & 0x10000000u) != 0 || (flags_2488 & 0x400000u) != 0 || !sampling.restart_allowed_8493) return std::nullopt;
        const QueryRequest r = request(selected_candidate.trajectory, radius);
        validate_request(r);
        sampling.restart_allowed_8493 = false;
        requery_pending_8499 = true;
        // Native requery replaces slot 0; it does not replace the winning candidate.
        if (!predictions.empty()) predictions.front() = Prediction{QueryResult::miss(), r};
        return r;
    }
    // adjustment.rs 82D6DE08 / E018 / E178: animation displacement adjusts the sampling arc only.
    void adjust_animation(std::int32_t frame, const Vector& animation, const Frame& axes, float radius);
    // completion.rs (S3 82D6D020 / CC50 / E8A0).
    void observe_launch(std::span<const QueryResult> results);
    std::size_t select_launch(const Context& context, const Candidate& original_first, const std::optional<ledge::Adjustment>& ledge);
    void complete_requery(const Prediction& prediction);
};

inline void Selector::adjust_animation(std::int32_t frame, const Vector& animation, const Frame& axes, float radius) {
    using namespace math;
    using air_detail::f32;
    sampling.adjustment_8336 = scale(axes[2], animation[2]);
    // 82D6DF40 is one vmaddfp after the separate forward multiply.
    correction_8304 = scale(madd(axes[1], animation[1] - radius, sampling.adjustment_8336), -1.f);
    correction_8304[1] -= 0.08f;
    auto& s = sampling.selection;
    const Vector delta = sub(sub(s.position_6176, correction_8304), s.trajectory_8144.position_at(static_cast<float>(s.landing_frame_8480) * DT));
    shift(s.trajectory_8144, static_cast<float>(frame) * DT);
    adjust(s.trajectory_8144, air_detail::wrapping_sub(s.landing_frame_8480, frame), delta, 0.5f);
    shift(s.trajectory_8144, static_cast<float>(air_detail::wrapping_neg(frame)) * DT);
    const Trajectory t = s.trajectory_8144;
    const Vector end = t.position_at(static_cast<float>(s.landing_frame_8480) * DT);
    if (launch.up_48[1] < 0.8f && dot(launch.up_48, flatten(t.velocity)) <= 0.f && s.normal_6144[1] > 0.9f && end[1] - t.position[1] > -0.2f) {
        // Runtime constants 830BD400 / 330 are initialized by 82F82588 / 826B0: splat(-9.8),
        // [0, -9.8, 0, 0]; not the launch gravity attribute.
        const float g = f32(0x411ccccdu);
        const float distance = length(sub(t.position, end));
        const float square = 2.f * distance * reciprocal(g);
        const float root = square == 0.f ? 0.f : square * reference::inverse_length_squared(square, 2);
        const float duration = root * 0.66f + static_cast<float>(s.landing_frame_8480) * 0.0056666667f;
        if (duration > 0.2f) {
            const Vector acceleration{0.f, -g, 0.f, 0.f};
            s.trajectory_8144.velocity = sub(scale(sub(end, t.position), reciprocal(duration)), scale(scale(acceleration, 0.5f), duration));
            s.trajectory_8144.acceleration = acceleration;
            s.trajectory_8144.duration = -1.f;
            s.landing_frame_8480 = air_detail::as_i32(duration * 59.999996f);
            s.scalar_8392 = static_cast<float>(s.landing_frame_8480) * DT;
        }
    }
}
// Populate native landing observations before candidate 0's ledge stage.
inline void Selector::observe_launch(std::span<const QueryResult> results) {
    if (!sampling.pending_8492 || results.size() != candidates.size())
        throw std::runtime_error("BipedAir launch completion does not match pending batch");
    const std::size_t n = std::min(candidates.size(), predictions.size());
    for (std::size_t k = 0; k < n; ++k) {
        Candidate& candidate = candidates[k];
        Prediction& prediction = predictions[k];
        const QueryResult& result = results[k];
        prediction.result = result;
        if (result.valid()) {
            candidate.contact_position_96 = result.contact_position;
            candidate.normal_64 = result.suggested_normal();
            prediction.result.contact_normal = candidate.normal_64;
            candidate.contact_velocity_80 = candidate.trajectory.velocity_at(static_cast<float>(result.contact_frame) * DT);
            candidate.landing_frame_116 = result.contact_frame;
            candidate.valid_120 = true;
        } else {
            candidate.normal_64 = UP;
            candidate.contact_velocity_80 = ZERO;
            candidate.landing_frame_116 = 120;
            candidate.valid_120 = false;
        }
    }
}
// Native scoring uses the pre-ledge normal / displacement even if candidate 0 is subsequently
// adjusted. Caller passes the original observations.
inline std::size_t Selector::select_launch(const Context& context, const Candidate& original_first, const std::optional<ledge::Adjustment>& ledge) {
    using namespace math;
    if (!sampling.pending_8492 || candidates.empty()) throw std::runtime_error("BipedAir select without pending launch");
    if (ledge) {
        ledge->apply(candidates[0]);
        ledge_normal_8320 = candidates[0].normal_64;
        ledge_selected_8496 = true;
    }
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const Candidate c = candidates[i];
        scores[i] = 0.f;
        if (!c.valid_120) continue;
        const Candidate& original = i == 0 ? original_first : c;
        const Vector displacement = sub(original.contact_position_96, original.trajectory.position);
        const Vector normal = original.normal_64;
        const float time = static_cast<float>(c.landing_frame_116) * DT;
        float ledge_bonus = (i == 0 && ledge_selected_8496) ? 1.f : 0.f;
        float time_penalty = 0.f;
        if (time <= 0.5f) {
            ledge_bonus = 0.f;
            time_penalty = -1.f - (0.5f - time) * 2.f;
        }
        const float center_bonus = i == 0 ? 1.f : 0.f;
        if ((predictions[i].result.surface & 0xf80u) == 0x300u) predictions[i].result.contact_normal = context.up_544;
        float normal_penalty = air_detail::min_rs(2.2222223f * ((normal[1] - 0.45f) * 5.f), 0.f);
        if (dot(normal, launch.forward_64) > 0.f) normal_penalty = 0.f;
        float forward = air_detail::max_rs(dot(launch.forward_64, displacement), 1.f);
        float height = air_detail::max_rs(displacement[1], 0.f);
        if (i >= static_cast<std::size_t>(launch.kind_108)) {
            if (displacement[1] < 0.4f) {
                height -= 10000.f;
            } else {
                height *= 8.f;
                forward = dot(launch.secondary_velocity_16, displacement);
            }
        }
        scores[i] = ((((0.f + forward) + height) + normal_penalty) + center_bonus) + time_penalty + ledge_bonus;
    }
    const auto index = biped_air::recovered::selection::selected_index(scores);
    if (!index) throw std::runtime_error("BipedAir empty candidate batch");
    selected_index = *index;
    selected_candidate = candidates[*index];
    if (sampling.commit(selected_candidate, predictions[*index], offset_8272)) just_changed_8497 = true;
    return *index;
}
// 82D6E8A0. A miss clears pending only. First hit seeds comparison state; subsequent moved hits
// update landing observations, not trajectory 8144.
inline void Selector::complete_requery(const Prediction& prediction) {
    using namespace math;
    if (!requery_pending_8499) throw std::runtime_error("BipedAir requery completion without submission");
    requery_pending_8499 = false;
    if (!predictions.empty()) predictions.front() = prediction;
    if (!prediction.result.valid()) return;
    const QueryResult& result = prediction.result;
    if (requery_count_8488 <= 0) {
        requery_position_8352 = result.contact_position;
        requery_normal_8368 = result.suggested_normal();
    } else {
        const Vector delta = sub(requery_position_8352, result.contact_position);
        if (dot(delta, delta) > 0.0001f) {
            requery_position_8352 = result.contact_position;
            requery_normal_8368 = result.suggested_normal();
            auto& s = sampling.selection;
            s.landing_frame_8480 = result.contact_frame;
            s.scalar_8392 = static_cast<float>(result.contact_frame) * DT;
            s.velocity_6160 = prediction.request.trajectory.velocity_at(static_cast<float>(result.contact_frame) * DT);
            s.position_6176 = result.contact_position;
            s.normal_6144 = result.suggested_normal();
        }
    }
    requery_count_8488 = air_detail::wrapping_add(requery_count_8488, 1);
}
} // namespace air_selector

// ================================================================ skate-game physics/offboard/air_selector.rs
// Concrete BipedAir selector host over the canonical BoardWorld. The parent owns the Air facade
// and phase schedule. Native completion is explicit, so a synchronous fixed-step backend never adds
// an automatic frame delay. Single player: the network / mod solid vehicle edge cache is empty
// (PrimaryEdges::normal({}, {})), so its `vehicles` parameter is dropped.
namespace air_selector_game {
using air_selector::Context;
using air_selector::Prediction;
using air_selector::QueryResult;

// air_selector/settings.rs: selector-owned stock settings. Missing authored fields are errors.
struct Settings {
    air_selector::Settings query{};
    PointGraph<8> blend{};
    // 82C209E4: physics_grinds+636, not measured board geometry.
    float deck_center_to_truck{};
    static Settings load(const anim::StockCollections& data) {
        const char* cls = "physics_state_offboard_air";
        Settings s;
        s.query.height = data.real(cls, "default", "Hash_AB0D9EAEBFC584E9");
        s.query.sphere_radius = data.real(cls, "default", "TrajectorySphereRadius");
        s.query.start_index = static_cast<std::int32_t>(data.integer(cls, "default", "TrajectoryStartIndex"));
        if (!std::isfinite(s.query.height) || !std::isfinite(s.query.sphere_radius) || s.query.sphere_radius <= 0.f)
            throw std::runtime_error("Invalid stock BipedAir height/radius");
        s.blend = offboard::settings::curves::load<8>(data, cls, "TrajBlendAmountVsTime").first;
        s.deck_center_to_truck = data.real("physics_grinds", "default", "DeckCenterToTruck");
        if (!std::isfinite(s.deck_center_to_truck) || s.deck_center_to_truck <= 0.f) throw std::runtime_error("Invalid stock DeckCenterToTruck");
        return s;
    }
};

class AirSelector {
public:
    air_selector::Selector core{};
    Settings settings{};
    // Private in the reference; public here for the differential test's state record.
    std::optional<std::vector<QueryResult>> completed_launch;
    std::optional<Prediction> completed_requery;

    explicit AirSelector(const Settings& s) : settings(s) {}
    void reset() {
        core = air_selector::Selector{};
        completed_launch.reset();
        completed_requery.reset();
    }
    // 82D6CA58 submits; results stay staged until consume_launch at native Sync.
    void launch(const board_world::BoardWorld& world, const air_launch::Packet& packet, const Vector& gravity, const Context& context) {
        air_selector::Selector next = core;
        // Producer rejection propagates; no packet fields substituted.
        const std::vector<air_selector::QueryRequest> requests = next.begin_launch(packet, gravity, settings.query);
        const contact_toolkit::StaticScene scene(world);
        std::vector<QueryResult> results;
        results.reserve(requests.size());
        for (const auto& request : requests) results.push_back(scene.trajectory(request, context.matching_group_2952, air_selector::MESH_REJECT_MASK));
        core = std::move(next);
        completed_launch = std::move(results);
        completed_requery.reset();
    }
    // 82D6CC50 / D020 / D4D0. The current authored level has no dynamic edge providers; static
    // metadata remains mandatory and is never fabricated.
    std::optional<std::size_t> consume_launch(const board_world::BoardWorld& world, const Context& context, float deck_half_wheelbase) {
        if (!completed_launch) return std::nullopt;
        if (!core.sampling.pending_8492) return std::nullopt;
        air_selector::Selector next = core;
        next.observe_launch(*completed_launch);
        const air_selector::Candidate first = next.candidates[0];
        const Prediction prediction = next.predictions[0];
        std::optional<air_selector::ledge::Adjustment> adjustment;
        if (const auto search = air_selector::ledge::search(first, prediction, context)) {
            const std::vector<ground_query::Edge> edges = ground_query_scene::with_world_scene(
                world, ground_query_scene::PrimaryEdges::normal({}, {}), std::span<const ground_query_scene::IndexedEdgeBody>{},
                [&](const ground_query_scene::WorldScene& scene) { return scene.edge_candidates(*search); });
            const std::vector<ground_query::Edge> filtered = air_selector::ledge::filter_edges(edges, first.trajectory.position);
            if (const auto chosen = air_selector::ledge::choose(first, prediction, context, settings.query.sphere_radius, filtered)) {
                if (!std::isfinite(deck_half_wheelbase) || deck_half_wheelbase <= 0.f)
                    throw std::runtime_error("BipedAir ledge requires actual positive board half-wheelbase");
                if (const auto lines = air_selector::ledge::lines(*chosen, deck_half_wheelbase)) {
                    const auto hits = contact_toolkit::StaticScene(world).lines(*lines, context.matching_group_2952);
                    air_selector::ledge::consume_lines(hits);
                    adjustment = *chosen;
                }
            }
        }
        const std::size_t index = next.select_launch(context, first, adjustment);
        core = std::move(next);
        completed_launch.reset();
        return index;
    }
    void adjust_animation(std::int32_t frame, const Vector& animation, const Frame& axes) {
        core.adjust_animation(frame, animation, axes, settings.query.sphere_radius);
    }
    void sample(std::int32_t frame, float dt, air_selector::TrajectoryResult& out) { core.sample(frame, dt, settings.blend, out); }
    // 82D6E798 permits both pending 8492 and 8499. Its destination is the same query slot 0, so the
    // later requery replaces that slot before consumption.
    bool requery(const board_world::BoardWorld& world, const Context& context, std::uint32_t flags_2472, std::uint32_t flags_2488) {
        air_selector::Selector next = core;
        const auto request = next.begin_requery(flags_2472, flags_2488, settings.query.sphere_radius);
        if (!request) return false;
        const QueryResult result =
            contact_toolkit::StaticScene(world).trajectory(*request, context.matching_group_2952, air_selector::MESH_REJECT_MASK);
        core = std::move(next);
        completed_requery = Prediction{result, *request};
        if (completed_launch && !completed_launch->empty()) completed_launch->front() = result;
        if (!core.predictions.empty()) core.predictions.front() = Prediction{result, *request};
        return true;
    }
    bool consume_requery() {
        if (!completed_requery) return false;
        // CC50 precedes E8A0 and may shift slot 0's trajectory / contact time.
        const Prediction prediction = core.predictions.empty() ? *completed_requery : core.predictions.front();
        core.complete_requery(prediction);
        completed_requery.reset();
        return true;
    }
    // 82DB3C78: clear ready before launch / requery consumption, then rearm. Call at the original
    // selector consume phase; never use elapsed frames as a synthetic readiness condition.
    std::optional<std::size_t> consume(const board_world::BoardWorld& world, const Context& context, float deck_half_wheelbase) {
        core.sampling.preinitialized_8494 = false;
        std::optional<std::size_t> selected;
        if (core.sampling.pending_8492) selected = consume_launch(world, context, deck_half_wheelbase);
        if (core.requery_pending_8499) consume_requery();
        core.sampling.restart_allowed_8493 = true;
        return selected;
    }
    void exit() { core.exit(); }
};
} // namespace air_selector_game

// ================================================================ hippy_jump.rs
// TU3 Skateboard::Toolkit_CalcHippyJumpVel 0x82D79F00: the rider trajectory velocity used by
// PhysState_LandingOnDeck::InitTraj; it does not write board-body velocity.
namespace hippy_jump {
struct Input {
    float desired_height{};
    Vector board_position{};
    Vector centre_of_mass_position{};
    Vector reference_up{};
    Vector current_velocity{};
    float two_g = 19.6f; // ==== Realistic Mod ==== the launch's 2 g (Krinsher's "Hippy Jump Height"; 19.6: TU3)
};
namespace detail {
inline float dot3(const Vector& a, const Vector& b) { return std::fma(a[0], b[0], std::fma(a[1], b[1], a[2] * b[2])); }
inline Vector add(const Vector& a, const Vector& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]}; }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector scale(const Vector& v, float s) { return {v[0] * s, v[1] * s, v[2] * s, v[3] * s}; }
} // namespace detail
inline Vector calculate(const Input& input) {
    using namespace detail;
    const Vector& up = input.reference_up;
    const Vector displacement = sub(input.centre_of_mass_position, input.board_position);
    const float current_height = dot3(up, displacement);
    const float vertical_velocity = dot3(up, input.current_velocity);
    const Vector planar_velocity = sub(input.current_velocity, scale(up, vertical_velocity));
    const float launch_speed = std::sqrt((input.desired_height - current_height) * input.two_g);
    return add(planar_velocity, scale(up, launch_speed));
}
} // namespace hippy_jump

// ================================================================ landing_deck.rs (+ submodules)
// Shared LandingOnDeckManager 68 for BipedAir 501 and LandingOnDeck 503. Original S3 TU3 SHA256
// 431b8eba...0395a. Host submits returned queries and acknowledges success; no world / solver owner.
namespace landing_deck {
using Trajectory = reference::trajectory::Trajectory;
using QueryRequest = reference::trajectory::QueryRequest;
using QueryResult = reference::trajectory::QueryResult;
inline constexpr float STEP = air_detail::f32(0x3c888889u);
inline constexpr Vector GRAVITY{0.f, air_detail::f32(0xc11ccccdu), 0.f, 0.f};
inline constexpr Trajectory EMPTY{{0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, -1.f};

// types.rs: typed boundaries of original 82D78xxx / 82D79xxx. No synthetic input defaults.
struct Settings {
    float deck_min_uprightness{};   // physics_landingondeck layout+4; strict board-up.Y comparison
    float approximate_com_height{}; // physics_landingondeck layout+24; plane point = deck112 + up544 * height
    bool operator==(const Settings&) const = default;
};
struct Input {
    Vector board_up_80{};
    Vector board_position_112{};
    Vector board_velocity_400{};
    Vector up_544{};
    std::int32_t support_1776{};
    std::uint32_t flags_2480{};
    std::uint32_t mode_2540{};
    std::uint32_t wheel_contacts_2556{};
};
inline float deck_alignment_limit(const Input& p) { return p.support_1776 < 0 ? 0.55f : 0.5f; }

struct AssistInput {
    Input processed{};
    Vector position{};
    Vector velocity{};
    float maximum_velocity_change{};
    bool require_deck_intercept{}; // HOST No Board Magnetism (Mods > Other); false = retail
};
struct IkInput {
    Input processed{};
    float time_to_land{};
    Frame animation_root{};
    Vector animation_com_10960{};
    Vector mapped_position_12608{};
};
struct SyncInput {
    Vector position_592{};
    std::uint32_t flags_2488{};
};
// Complete numeric result 82D794A0; offsets describe original output, not the host ABI.
struct UpdateOutput {
    bool can_land{};           // 0
    bool trajectory_valid{};   // 1
    float time_to_land{};      // 4
    float elapsed{};           // 8
    float landing_time{};      // 12
    float apex_time{};         // 16
    Vector position{};         // 32
    Vector landing_velocity{}; // 48
    Vector launch_position{};  // 64
    Vector landing_position{}; // 80
    Vector normal{};           // 96
    Vector apex_position{};    // 112
    Vector direction{};        // 128
    Vector up{};               // 144
    // Host must additionally use actual processed filter 2952 and submit before query_submitted().
    // Native request has radius .3, start / end error .5.
    std::optional<QueryRequest> query;
};
struct FillOutput {
    bool can_land_316{};
    bool hippy_hurdling_317{};
    // Some sets skeleton 3482 and writes skeleton 48; None leaves both untouched.
    std::optional<Vector> moving_contact;
};

// trajectory.rs: original 82D78EE8 and its 82D60B98 / 82D60C80, 82D609E0, 82D60B00 arithmetic.
namespace trajectory_ops {
using namespace air_detail::wm;
inline std::int32_t frames(float time) { return air_detail::as_i32(time * air_detail::f32(0x426fffffu)); }
inline float square_root(float value) { return value == 0.f ? 0.f : value * reference::inverse_length_squared(value, 2); }
// 82D60C80 -> 82D60B98. No invented linear / zero-acceleration fallback. The one-root wrapper
// requires positive time; the two-root wrapper does not.
inline std::optional<float> greatest_plane_time(const Trajectory& t, const Vector& point, const Vector& normal) {
    const float a = dot(normal, scale(t.acceleration, reciprocal(2.f)));
    const float b = dot(normal, t.velocity);
    const float c = dot(normal, t.position) - dot(point, normal);
    const float discriminant = b * b - (4.f * a) * c;
    if (discriminant < 0.f) return std::nullopt;
    if (discriminant > 0.f) {
        const float root = square_root(discriminant);
        const float inverse = reciprocal(2.f * a);
        return air_detail::max_rs(inverse * (-b + root), inverse * (-b - root));
    }
    const float time = reciprocal(2.f * a) * -b;
    if (time > 0.f) return time;
    return std::nullopt;
}
inline void adjust(Trajectory& t, std::int32_t frame, const Vector& delta, float maximum) {
    if (frame <= 0) return;
    const Vector correction = scale(delta, reciprocal(static_cast<float>(frame) * STEP));
    const float factor = dot(correction, correction) > maximum * maximum ? maximum / length(correction) : 1.f;
    t.velocity = madd(correction, factor, t.velocity);
}
// 82D60B00 leaves duration untouched.
inline void shift(Trajectory& t, std::int32_t frame) {
    const float time = static_cast<float>(frame) * STEP;
    const Vector position = t.position_at(time);
    t.velocity = t.velocity_at(time);
    t.position = position;
}
} // namespace trajectory_ops

// One retained owner. Public fields permit the source-backed 503 InitTraj producer to initialize
// this SAME trajectory and force flag, not a parallel state object.
struct Manager {
    Trajectory trajectory_32{EMPTY};
    Trajectory proposed_96{EMPTY};
    float elapsed_160{};
    bool trajectory_valid_164{};
    Vector ik_offset_176{};
    Vector vector_192{};
    Vector moving_contact_208{};
    Vector vector_224{};
    float obstruction_height_240{};
    float time_to_land_244{};
    float proposed_time_248{};
    std::uint32_t completed_queries_252{};
    bool can_land_256{};
    bool force_257{};
    bool blocked_258{};
    bool tested_259{};
    bool hippy_hurdling_260{};
    bool publish_moving_contact_261{};
    bool pending_262{};

    // 82D78B28: notably does NOT clear proposed 96 or outstanding query 262.
    void reset() {
        trajectory_32 = EMPTY;
        elapsed_160 = 0.f;
        trajectory_valid_164 = false;
        ik_offset_176 = ZERO;
        vector_192 = ZERO;
        moving_contact_208 = ZERO;
        vector_224 = ZERO;
        obstruction_height_240 = 0.f;
        time_to_land_244 = 0.f;
        proposed_time_248 = 0.f;
        completed_queries_252 = 0;
        can_land_256 = false;
        force_257 = false;
        blocked_258 = false;
        tested_259 = false;
        hippy_hurdling_260 = false;
        publish_moving_contact_261 = false;
    }
    // 82D78C38: preserve the native correction sign and positive-frame guard.
    void correct_trajectory(const Vector& com) {
        using namespace air_detail::wm;
        const Vector error = sub(trajectory_32.position_at(elapsed_160), com);
        const std::int32_t remaining = trajectory_ops::frames(time_to_land_244);
        if (remaining > 0) {
            trajectory_32.position = add(trajectory_32.position, error);
            trajectory_ops::adjust(trajectory_32, remaining, air_detail::negate(error), 0.5f);
        }
    }
    // 82D79420. None means no write to skeleton 3482 / 48, not clear those fields.
    FillOutput fill() const {
        FillOutput o;
        o.can_land_316 = can_land_256 && !blocked_258;
        o.hippy_hurdling_317 = hippy_hurdling_260 && !blocked_258;
        if (publish_moving_contact_261) o.moving_contact = moving_contact_208;
        return o;
    }
    // trajectory.rs 82D78EE8. Failed intersection clears only can-land; other fields retain.
    bool consider_board(const Input& p, const Settings& settings, const Vector& position, const Vector& velocity) {
        using namespace air_detail::wm;
        using trajectory_ops::square_root;
        const bool airborne_board = p.wheel_contacts_2556 == 0;
        Vector board_velocity = p.board_velocity_400;
        if (airborne_board) board_velocity[1] = 0.f;
        const Trajectory relative{position, sub(velocity, board_velocity), airborne_board ? scale(GRAVITY, 0.5f) : GRAVITY, -1.f};
        const Vector target = madd(p.up_544, settings.approximate_com_height, p.board_position_112);
        auto time = trajectory_ops::greatest_plane_time(relative, target, p.up_544);
        if (time && !(*time > 0.f)) time.reset();
        if (!time) {
            can_land_256 = false;
            return false;
        }
        // 822F8BD4 = 9.8; 82060C50 = 2. Min-speed time is clamped to [.75t, 1.3t].
        const float distance = length(sub(position, target));
        const float optimal = square_root(reciprocal(air_detail::f32(0x411ccccdu)) * (2.f * distance));
        const float proposed_time = air_detail::min_rs(*time * 1.3f, air_detail::max_rs(*time * 0.75f, optimal));
        proposed_96 = Trajectory{position,
                                 add(sub(scale(sub(target, position), reciprocal(proposed_time)), scale(scale(GRAVITY, 0.5f), proposed_time)),
                                     p.board_velocity_400),
                                 GRAVITY, -1.f};
        ik_offset_176 = sub(target, relative.position_at(*time));
        ik_offset_176[1] = 0.f;
        time_to_land_244 = *time;
        proposed_time_248 = proposed_time;
        return true;
    }
    // query.rs 82D79948 numeric request. Host submits with processed filter 2952. Native radius
    // .3, duration = time, start / end error .5. Pending is NOT changed here.
    QueryRequest prepare_query(const Input& p, const Vector& position, float time) {
        using namespace air_detail::wm;
        const Vector target = add(madd(p.board_velocity_400, time, p.board_position_112), Vector{0.f, air_detail::f32(0x3e4cccceu), 0.f, 0.f});
        blocked_258 = false;
        obstruction_height_240 = target[1] + -0.1f;
        return QueryRequest{
            Trajectory{position, sub(scale(sub(target, position), reciprocal(time)), scale(scale(GRAVITY, 0.5f), time)), GRAVITY, time}, 0.3f, 0.5f,
            0.5f};
    }
    // Call only after the returned request has actually been submitted.
    void query_submitted() { pending_262 = true; }
    // Consume one COMPLETED real query. nullopt (or an invalid result) means no collision; it never
    // means "query not ready". The callback is the real 79F00 provider, invoked only by 79E30's
    // gate. Its exception leaves manager state unchanged.
    template <class HippyVelocity>
    void sync(std::optional<QueryResult> hit, const SyncInput& input, HippyVelocity&& hippy_velocity) {
        Manager next = *this;
        if (hit && !hit->valid()) hit.reset();
        next.sync_completed(hit, input, hippy_velocity);
        *this = next;
    }
    // update.rs 82D78D30. No pending guard is added: the host's real batch must preserve the
    // original Begin / submit ordering when replacing an outstanding request.
    std::optional<QueryRequest> assist(const AssistInput& input, const Settings& settings) {
        using namespace air_detail::wm;
        completed_queries_252 = 0;
        tested_259 = false;
        const Input& p = input.processed;
        if ((force_257 || (p.flags_2480 & 0x8000u) == 0) && p.board_up_80[1] > settings.deck_min_uprightness) {
            const bool intersects_landing_plane = consider_board(p, settings, input.position, input.velocity);
            // PROVISIONAL HOST gameplay policy: use the existing deck alignment tolerance before
            // steering the jump. A nearby board alone should not pull the skater off that jump.
            if (input.require_deck_intercept &&
                (!intersects_landing_plane || !(length(ik_offset_176) < deck_alignment_limit(p)))) {
                can_land_256 = false;
                return std::nullopt;
            }
            if (time_to_land_244 > 0.4f) {
                const float error = length(sub(input.velocity, proposed_96.velocity));
                trajectory_32 = proposed_96;
                trajectory_valid_164 = true;
                time_to_land_244 = proposed_time_248;
                can_land_256 = error < input.maximum_velocity_change;
            }
            if (can_land_256 && !tested_259) {
                tested_259 = true;
                return prepare_query(p, input.position, proposed_time_248);
            }
        } else if (input.require_deck_intercept) {
            can_land_256 = false;
        }
        return std::nullopt;
    }
    // 82D794A0. This returns ALL numeric fields consumed by 503; no target-frame input is consumed.
    UpdateOutput update(const Input& p, const Settings& settings) {
        using namespace air_detail::wm;
        publish_moving_contact_261 = false;
        elapsed_160 += STEP;
        if (hippy_hurdling_260) {
            const float past_apex = elapsed_160 - trajectory_32.highest_position().second;
            if (past_apex > 0.3f || (past_apex > 0.f && time_to_land_244 < 0.2f)) hippy_hurdling_260 = false;
        }
        const Vector position = trajectory_32.position_at(elapsed_160);
        const Vector velocity = trajectory_32.velocity_at(elapsed_160);
        can_land_256 = !(p.mode_2540 == 6 || p.mode_2540 == 9 || p.mode_2540 == 12);
        consider_board(p, settings, position, velocity);
        // Native query decision precedes the final error / possession / upright gate.
        std::optional<QueryRequest> query;
        if (!pending_262 && !tested_259 && can_land_256) query = prepare_query(p, position, time_to_land_244);
        can_land_256 = length(ik_offset_176) < deck_alignment_limit(p) && (force_257 || (p.flags_2480 & 0x8000u) == 0) &&
                       p.board_up_80[1] > settings.deck_min_uprightness;
        const float landing_time = time_to_land_244 + elapsed_160;
        const Vector landing_velocity = trajectory_32.velocity_at(landing_time);
        const auto [apex_position, apex_time] = trajectory_32.highest_position();
        UpdateOutput o;
        o.can_land = can_land_256 && !blocked_258;
        o.trajectory_valid = trajectory_valid_164;
        o.time_to_land = time_to_land_244;
        o.elapsed = elapsed_160;
        o.landing_time = landing_time;
        o.apex_time = apex_time;
        o.position = position;
        o.landing_velocity = landing_velocity;
        o.launch_position = trajectory_32.position;
        o.landing_position = trajectory_32.position_at(landing_time);
        o.normal = UP;
        o.apex_position = apex_position;
        o.direction = normalize_or(landing_velocity, UP);
        o.up = UP;
        o.query = query;
        return o;
    }
    // 82D792D0. Disassembly 792DC..79308 restores the decompiler's lost elapsed sum. Root
    // transforms the LOCAL mapped-position-minus-animation-COM vector.
    Vector calculate_accurate_ik_offset(const IkInput& input) {
        using namespace air_detail::wm;
        const Input& p = input.processed;
        const float trajectory_time = elapsed_160 + input.time_to_land;
        const float deck_time = input.time_to_land + STEP;
        const Vector local = sub(input.mapped_position_12608, input.animation_com_10960);
        const Frame& root = input.animation_root;
        const Vector offset = madd(root[2], local[2], madd(root[1], local[1], scale(root[0], local[0])));
        const Vector tangent_velocity = sub(p.board_velocity_400, scale(p.up_544, dot(p.up_544, p.board_velocity_400)));
        ik_offset_176 = sub(madd(tangent_velocity, deck_time, p.board_position_112), add(trajectory_32.position_at(trajectory_time), offset));
        ik_offset_176[1] = 0.f;
        return ik_offset_176;
    }
private:
    template <class HippyVelocity>
    void sync_completed(const std::optional<QueryResult>& hit, const SyncInput& input, HippyVelocity& hippy_velocity) {
        using namespace air_detail::wm;
        if (hit) {
            // 82D79B9C uses strict less-than: equality is an obstruction.
            if (hit->contact_position[1] < obstruction_height_240) {
                blocked_258 = false;
                tested_259 = true;
            } else if (tested_259) {
                blocked_258 = true;
            } else if (completed_queries_252 == 0) {
                moving_contact_208 = hit->contact_transform[3];
                publish_moving_contact_261 = true;
            } else {
                const Vector contact = hit->contact_transform[3]; // native result+112, NOT normal
                const Vector velocity = scale(sub(contact, moving_contact_208), 60.f);
                if (dot(velocity, velocity) > air_detail::f32(0x3efae147u)) {
                    hippy_hurdling_260 = true;
                    if (completed_queries_252 == 1) {
                        if ((input.flags_2488 & 0x0400'0000u) != 0) {
                            // 79E30 compares full-precision elapsed velocity BEFORE quantizing the
                            // epoch shift to integer frames.
                            const Vector current = trajectory_32.velocity_at(elapsed_160);
                            const Vector replacement = hippy_velocity(static_cast<const Manager&>(*this));
                            if (replacement[1] > current[1]) {
                                const std::int32_t frame = trajectory_ops::frames(elapsed_160);
                                trajectory_ops::shift(trajectory_32, frame);
                                trajectory_32.velocity = replacement;
                                trajectory_ops::shift(trajectory_32, air_detail::wrapping_neg(frame));
                            }
                        }
                    } else {
                        const float landing_time = time_to_land_244 + elapsed_160;
                        const Vector predicted_contact = madd(velocity, time_to_land_244, contact);
                        Vector separation = sub(trajectory_32.position_at(landing_time), predicted_contact);
                        separation[1] = 0.f;
                        const float square = dot(separation, separation);
                        if (trajectory_32.velocity_at(elapsed_160)[1] < 0.f) {
                            if (input.position_592[1] - hit->contact_position[1] < 0.7f) {
                                blocked_258 = true;
                                tested_259 = true;
                            }
                        } else if (square < 1.f) {
                            blocked_258 = true;
                            tested_259 = true;
                        } else if (square > 6.25f) {
                            // Saved disassembly 79DDC / DE0 proves these two stores.
                            blocked_258 = false;
                            tested_259 = true;
                        }
                        // Intermediate separation [1, 6.25] retains both flags.
                    }
                } else {
                    hippy_hurdling_260 = false;
                    blocked_258 = true;
                    tested_259 = true;
                }
                moving_contact_208 = contact;
            }
        } else {
            blocked_258 = false;
            tested_259 = true;
        }
        pending_262 = false;
        completed_queries_252 = completed_queries_252 + 1u;
    }
};
} // namespace landing_deck

// ================================================================ landing_state.rs
// State 503, original TU3 82D4D418..82D4E100. The manager owns the trajectory; this state owns
// alignment and landing decisions.
namespace landing_state {
inline constexpr float EPSILON = air_detail::f32(0x37800000u);
inline constexpr Vector UP_{0.f, 1.f, 0.f, 0.f};
struct Settings {
    float minimum_auto_angle{};
    float automatic_speed{};
    float input_speed{};
    float input_delta{};
    float automatic_delta{};
    float maximum_landing_speed{};
    bool operator==(const Settings&) const = default;
};
struct Entry {
    std::uint32_t previous_category{};
    bool hippy{};
    // (the trailing host fields below: ==== Realistic Mod ====)
    float strength{};
    Vector board_position{};
    Vector com_position{};
    Vector com_velocity{};
    Vector board_velocity{};
    Vector up{};
    Vector hips_up{};
    Vector animation_right{};
    bool reversed{};
    float host_two_g = 19.6f;      // ==== Realistic Mod ==== Krinsher's "Hippy Jump Height" (the launch's 2 g)
    float host_gravity_k = 1.f;    // ==== Realistic Mod ==== Krinsher's "Hippy Jump Gravity" (x the hippy trajectory's gravity)
};
struct State {
    std::optional<landing_deck::UpdateOutput> output;
    float time_to_land{};
    bool dangerous{};
    bool near_deck{};
    bool turning{};
    bool hippy{};
    std::int32_t takeoff_frames{};
    float spin_rate{};
    float applied_spin{};
    float transition_angle{};
    float accumulated_spin{};
    std::int32_t half_turns{};
    std::int32_t next_half_turns{};

    // 82D4D418 / 530 / 668: same manager as BipedAir; preservation depends on category.
    void enter(landing_deck::Manager& manager, const Entry& input) {
        using wipeout::math::wrap_angle;
        const bool preserve = input.previous_category == 500;
        if (!preserve) manager.reset();
        *this = State{};
        Vector right = input.animation_right;
        if (input.reversed) right = air_detail::negate(right);
        transition_angle = wrap_angle(wipeout::orientation::projected_angle(input.hips_up, right, UP_));
        if (input.hippy || !preserve) {
            Vector velocity = input.com_velocity;
            if (input.hippy)
                velocity = hippy_jump::calculate(hippy_jump::Input{(1.f - input.strength) * 1.35f + input.strength * 1.65f, input.board_position,
                                                                   input.com_position, input.up, input.board_velocity, input.host_two_g});
            const Vector gravity = input.hippy && input.host_gravity_k != 1.f
                                       ? Vector{landing_deck::GRAVITY[0], landing_deck::GRAVITY[1] * input.host_gravity_k, landing_deck::GRAVITY[2], landing_deck::GRAVITY[3]}
                                       : landing_deck::GRAVITY; // (==== Realistic Mod ==== host_gravity_k)
            manager.trajectory_32 = landing_deck::Trajectory{input.com_position, velocity, gravity, -1.f};
            manager.elapsed_160 = 0.f;
            manager.trajectory_valid_164 = true;
            manager.force_257 = input.hippy;
            if (input.hippy) takeoff_frames = 2;
        } else {
            manager.elapsed_160 += landing_deck::STEP;
            manager.correct_trajectory(input.com_position);
        }
        hippy = input.hippy;
    }
    // 82D4D838..DAFC, after the manager update and before Skeleton 82BDE428.
    void align(const Settings& s, const Vector& board_forward, const Vector& animation_forward, float state_time, float com_velocity_y,
               float input_spin) {
        using wipeout::math::wrap_angle;
        using air_detail::clamp_rs;
        constexpr float frac_pi_2 = air_detail::f32(0x3fc90fdbu);
        constexpr float pi = air_detail::f32(0x40490fdbu);
        const float frames = time_to_land * 59.999996f;
        float angle = wipeout::orientation::projected_angle(board_forward, animation_forward, UP_);
        if (state_time < 0.28f) angle -= (1.f - state_time * 3.5714285f) * transition_angle;
        angle = wrap_angle(spin_rate * frames + angle);
        turning = std::fabs(angle) > frac_pi_2;
        if (time_to_land > EPSILON) {
            const bool rising = com_velocity_y > 0.f;
            const float input = (rising && hippy) ? input_spin : 0.f;
            float target = 0.f, delta = 0.f;
            if (std::fabs(input) > EPSILON) {
                target = -s.input_speed * input;
                delta = s.input_delta;
            } else {
                if (rising) {
                    // 82E09C80 folds the wrapped angle modulo pi, not modulo 2pi.
                    angle = wrap_angle(angle);
                    if (std::fabs(angle) > frac_pi_2) angle = (std::fabs(angle) - pi) * air_detail::signum_rs(angle);
                }
                const float tolerance = s.minimum_auto_angle * 0.017453292f;
                if (std::fabs(angle) > tolerance) {
                    const float excess = angle > 0.f ? air_detail::max_rs(angle - tolerance, 0.f) : air_detail::min_rs(angle + tolerance, 0.f);
                    target = clamp_rs(spin_rate - excess / frames, -s.automatic_speed, s.automatic_speed);
                } else {
                    target = spin_rate;
                }
                delta = s.automatic_delta;
            }
            spin_rate = clamp_rs(target, spin_rate - delta, spin_rate + delta);
            applied_spin = spin_rate;
            if (state_time < 0.28f) applied_spin = std::fma(-transition_angle, 0.059523813f, spin_rate);
        }
    }
    // 82D4DB10..DB74, called only after the skeleton update completes.
    void advance_spin(const landing_deck::UpdateOutput& o) {
        accumulated_spin += applied_spin;
        half_turns = air_detail::as_i32(accumulated_spin * 0.31830987f);
        next_half_turns = half_turns;
        if (accumulated_spin < 0.f && applied_spin < 0.f)
            next_half_turns = air_detail::wrapping_sub(next_half_turns, 1);
        else if (accumulated_spin > 0.f && applied_spin > 0.f)
            next_half_turns = air_detail::wrapping_add(next_half_turns, 1);
        time_to_land = o.time_to_land;
        output = o;
    }
    // 82D4DD80: actual physical toe-volume positions 15 / 19, not IK targets.
    static float accurate_time(float board_y, float board_velocity_y, float com_velocity_y, const std::array<float, 2>& toe_y,
                               std::uint32_t wheel_contacts) {
        const float feet = (toe_y[0] + toe_y[1]) * 0.5f - 0.15000001f;
        const float velocity = com_velocity_y - board_velocity_y;
        const float displacement = board_y - feet;
        const float gravity = wheel_contacts != 0 ? -9.8f : -4.9f;
        const float discriminant = velocity * velocity + (displacement * gravity) * 2.f;
        if (discriminant > 0.f) {
            const float root = discriminant * reference::inverse_length_squared(discriminant, 2);
            return (-velocity - root) / gravity;
        }
        return 0.f;
    }
    // 82D4DCBC..DD58; leaves near_deck untouched while rising.
    void finish(const Settings& s, float com_velocity_y) {
        if (takeoff_frames > 0) takeoff_frames -= 1;
        dangerous = time_to_land < 0.07f && com_velocity_y < -s.maximum_landing_speed;
    }
    std::int32_t landing_half_turns() const { return time_to_land >= 0.05f ? half_turns : next_half_turns; }
    bool requests_board_flip() const { return turning && time_to_land < 0.02f; }
};
} // namespace landing_state

// ================================================================ skate-game physics/offboard/landing_deck.rs
// Offboard host for original LandingOnDeckManager 82D78B28..82D79E30. One retained manager and real
// scene-query completion; no physical-state facade.
namespace landing_deck_game {
// input.rs: the actual completed PlayerInput / BoardToolkit fields read by 82D78xxx (the caller
// builds `processed` from the toolkit deck and processed fields; its absence is the caller's error
// "Landing manager requires the current processed BoardToolkit").
struct Sources {
    landing_deck::Input processed{};   // input::processed: deck[1], deck[3], 400, 544, 1616 flags as i32, 2480, 2540, 2556
    Vector position_592{};             // input::position
    Vector velocity_608{};             // input::velocity
    std::uint32_t actor_query_2952{};  // query::execute matching group (as i32)
    std::uint32_t flags_2488{};        // post_physics SyncInput
    float vector_928_y{};              // post_physics hippy height source vectors_880..944[3][1]
    bool require_deck_intercept{};      // HOST No Board Magnetism, defaults to the stock catch
};
// output.rs: borrow actual shared output storage; this type retains no parallel state.
struct PublishTargets {
    OffBoardFields& off_board;
    RawVector& skeleton_position_48;
    std::uint8_t& skeleton_flag_3482;
};
class Owner {
public:
    // Air and transitions must mutate this same manager, including Reset / force.
    landing_deck::Manager manager{};
    landing_deck::Settings settings{};
    // Some is an actually executed query, including an actual miss. Retained until the ordered
    // PostPhysics phase, never a fabricated seed. (Private in the reference.)
    std::optional<landing_deck::QueryResult> completion;

    static Owner load(const anim::StockCollections& data) {
        Owner o;
        o.settings.deck_min_uprightness = data.real("physics_landingondeck", "default", "DeckMinUprightness");
        o.settings.approximate_com_height = data.real("physics_landingondeck", "default", "ApproxCOMHeightOnLanding");
        return o;
    }
    // 82D78B28 deliberately retains proposed trajectory AND pending completion.
    void reset() { manager.reset(); }
    // query.rs execute: 79948 stack54 = processed 2952; stack5C = 0; stack64 = null. Use the
    // accelerated arc provider, NOT Ground's sweep-oriented Scene batch.
    static landing_deck::QueryResult execute(const contact_toolkit::StaticScene& scene, const landing_deck::QueryRequest& request,
                                             const Sources& input) {
        return scene.trajectory(request, static_cast<std::int32_t>(input.actor_query_2952), 0);
    }
    // 82D78D30. Query failure propagates without committing the speculative state.
    void assist(const contact_toolkit::StaticScene& scene, const Sources& input, float maximum_velocity_change) {
        landing_deck::Manager next = manager;
        const auto request = next.assist(
            landing_deck::AssistInput{input.processed, input.position_592, input.velocity_608, maximum_velocity_change,
                                      input.require_deck_intercept}, settings);
        if (request) {
            const landing_deck::QueryResult result = execute(scene, *request, input);
            // Native Assist starts a new batch even if an older one was pending.
            completion = result;
            next.query_submitted();
        }
        manager = next;
    }
    // 82D794A0: returns EVERY numeric output. A returned query has already run; the caller must
    // not submit UpdateOutput.query a second time.
    landing_deck::UpdateOutput update(const contact_toolkit::StaticScene& scene, const Sources& input) {
        landing_deck::Manager next = manager;
        const landing_deck::UpdateOutput output = next.update(input.processed, settings);
        if (output.query) {
            const landing_deck::QueryResult result = execute(scene, *output.query, input);
            completion = result;
            next.query_submitted();
        }
        manager = next;
        return output;
    }
    // 82D792D0. mapped_position_12608 is the PRE-adjustment mapped board translation copied by
    // 82BD8CB0..8D14, not animation_board after offsets.
    Vector calculate_accurate_ik_offset(const Sources& input, const Frame& animation_to_world, const Vector& animation_com_10960,
                                        const Vector& mapped_position_12608, float time_to_land) {
        return manager.calculate_accurate_ik_offset(
            landing_deck::IkInput{input.processed, time_to_land, animation_to_world, animation_com_10960, mapped_position_12608});
    }
    landing_deck::FillOutput fill() const { return manager.fill(); }
    // output.rs 82D79420 writes into caller-owned physical output fields.
    void publish(const PublishTargets& output) const {
        const landing_deck::FillOutput values = manager.fill();
        output.off_board.flag_316 = static_cast<std::uint8_t>(values.can_land_316);
        output.off_board.hippy_hurdling_317 = static_cast<std::uint8_t>(values.hippy_hurdling_317);
        if (values.moving_contact) {
            output.skeleton_flag_3482 = 1;
            output.skeleton_position_48 = to_raw(*values.moving_contact);
        }
        // Native 261 false leaves 48 AND 3482 untouched.
    }
    // query.rs submit: run the actual query before acknowledging native pending 262.
    void submit(const contact_toolkit::StaticScene& scene, const landing_deck::QueryRequest& request, const Sources& input) {
        const landing_deck::QueryResult result = execute(scene, request, input);
        completion = result;
        manager.query_submitted();
    }
    // Native caller tests 262 before Sync. Host completes work synchronously at submission but
    // preserves its consumption phase.
    void post_physics(const Sources& input) {
        if (!manager.pending_262) {
            if (completion) throw std::runtime_error("Landing query completion exists without native pending262");
            return;
        }
        if (!completion) throw std::runtime_error("Landing pending262 has no submitted world-query completion");
        const landing_deck::QueryResult result = *completion;
        std::optional<landing_deck::QueryResult> hit;
        if (result.valid()) hit = result;
        manager.sync(hit, landing_deck::SyncInput{input.position_592, input.flags_2488}, [&](const landing_deck::Manager&) {
            // Only the original 79E30 gate inside Sync invokes this existing numeric provider.
            return hippy_jump::calculate(hippy_jump::Input{input.vector_928_y + air_detail::f32(0x3e4ccccdu), input.processed.board_position_112,
                                                           input.position_592, input.processed.up_544, input.processed.board_velocity_400});
        });
        completion.reset();
    }
};
} // namespace landing_deck_game

// ================================================================ skate-core physics/skeleton_biped_air.rs
// Biped Skeleton 82BDDD70: COM-constrained animation root, not a body teleport.
namespace skeleton_biped_air {
// 82BDDDC8..DF54. The frame's translation is replaced by the trajectory COM minus the rotated LOCAL
// animation COM 10960. Mapped board 12624 is independent.
inline Frame prepare(reference::SkeletonRootFrames& roots, Frame frame, const Vector& trajectory_position, const Vector& local_com,
                     const Frame& mapped_board, std::uint32_t flags_2476, std::uint32_t& flags_2468) {
    roots.initialize_heading = true;
    if ((flags_2476 & 4u) != 0)
        for (const std::size_t axis : {std::size_t{0}, std::size_t{2}}) frame[axis] = air_detail::negate(frame[axis]);
    for (std::size_t lane = 0; lane < 4; ++lane) {
        const float x = frame[0][lane] * local_com[0];
        const float y = std::fma(frame[1][lane], local_com[1], x);
        frame[3][lane] = trajectory_position[lane] - std::fma(frame[2][lane], local_com[2], y);
    }
    // SkeletonRootFrames::reset_initial_alignment.
    roots.animation_to_world = reference::orthonormalize(frame);
    roots.world_to_animation = reference::inverse_rigid(roots.animation_to_world);
    flags_2468 |= 0x80000u;
    return reference::compose_affine(roots.animation_to_world, mapped_board);
}
} // namespace skeleton_biped_air

// ================================================================ skate-core physics/skeleton_landing_on_board.rs
// Skeleton 82BDDC68, 82BE0858, 82BE0CC0 and 82BDCC28: animation targets; the existing skeleton
// drives own physics.
namespace skeleton_landing_on_board {
struct Settings {
    float root_y_offset{};
    float capsule_radius{};
    float capsule_length{};
    bool operator==(const Settings&) const = default;
};
// 82BDDC68 changes only skate-root and invokes COM-lift on the OLD animation root.
inline Frame skate_root(const Frame& old, const Vector& physical_com, std::uint32_t flags2480, float ground_y, const Settings& settings) {
    Vector position = physical_com;
    position[1] = old[3][1] + settings.root_y_offset;
    if ((flags2480 & 1u) != 0) {
        const float requested = (ground_y + settings.capsule_length) + settings.capsule_radius;
        position[1] = air_detail::clamp_rs(requested, position[1], position[1] + 0.3f);
    }
    return {old[2], old[0], old[1], position};
}
// 82BE0858. Packet trajectory reset is performed by the owning host before this.
inline void update_root(reference::SkeletonRootFrames& roots, const Vector& com, const Vector& local_com, float spin,
                        std::optional<std::uint32_t> revert_frames, bool reversed) {
    using namespace air_detail::wm;
    roots.initialize_heading = true;
    float angle = spin;
    if (revert_frames) {
        const float magnitude = air_detail::f32(0x40490fdbu) / static_cast<float>(*revert_frames);
        angle = reversed ? magnitude : -magnitude;
    }
    const auto [sine, cosine] = reference::sin_cos(angle);
    const Frame yaw{{{cosine, 0.f, -sine, 0.f}, {0.f, 1.f, 0.f, 0.f}, {sine, 0.f, cosine, 0.f}, {0.f, 0.f, 0.f, 0.f}}};
    Frame frame = reference::compose_affine(roots.animation_to_world, yaw);
    if (revert_frames) frame = reference::orthonormalize(frame);
    // 82BE0CC0: world-up correction with two independent degeneracy tests.
    constexpr Vector up{0.f, 1.f, 0.f, 0.f};
    const Vector deviation = cross(frame[1], up);
    if (dot(deviation, deviation) > air_detail::f32(0x37800000u)) {
        Vector right = cross(up, frame[2]);
        const float sq = dot(right, right);
        if (sq > air_detail::f32(0x37800000u)) {
            right = scale(right, reference::inverse_length_squared(sq, 2));
            const Frame target{right, up, cross(right, up), frame[3]};
            frame = foot_ik::interpolate_affine(frame, target, 0.1f);
        }
    }
    Frame rotation = frame;
    rotation[3] = ZERO;
    frame[3] = sub(com, reference::transform_point(rotation, local_com));
    roots.animation_to_world = reference::orthonormalize(frame);
    roots.world_to_animation = reference::inverse_rigid(roots.animation_to_world);
}
// 82BDCC28 returns no write outside its descending / unsuppressed branch.
inline std::optional<Frame> pose_adjustment(const Frame& world_to_animation, const Frame& actual_board, const Frame& mapped_board,
                                            const Vector& ik_offset, float com_velocity_y, std::uint32_t flags2480, float time,
                                            const PointGraph<8>& blend) {
    if (!(com_velocity_y < 0.f) || (flags2480 & 2u) != 0) return std::nullopt;
    Frame target = reference::compose_affine(world_to_animation, actual_board);
    Frame rotation = world_to_animation;
    rotation[3] = ZERO;
    Vector correction = reference::transform_point(rotation, ik_offset);
    correction[1] = 0.f;
    if (target[3][1] > mapped_board[3][1]) correction[1] = target[3][1] - mapped_board[3][1];
    for (std::size_t lane = 0; lane < 4; ++lane) target[3][lane] = mapped_board[3][lane] + correction[lane];
    const Frame blended = foot_ik::interpolate_affine(mapped_board, target, blend.evaluate(time));
    Frame offset = reference::compose_affine(blended, reference::inverse_rigid(mapped_board));
    offset[3][1] = -offset[3][1];
    return offset;
}
} // namespace skeleton_landing_on_board

// ================================================================ skate-game physics/offboard/air_feet.rs
// State56 manager updates real foot targets before Skeleton GeneralUpdate.
namespace air_feet {
using biped_air::recovered::feet::ManagerState;
// The line tests / bones the input extraction reads (processed 960/1008/1056 line tests, animated
// root / inverse root, animation record local pose 15 / 16 / 19 / 20, processed 592 / 608, flags,
// state 2508). `effective_root` is the root with axes 0 / 2 negated (-v) when 2476 bit 2 is set.
struct Sources {
    std::array<biped_air::recovered::feet::Line, 2> lines{};
    Frame root{};
    Frame inverse_root{};
    std::array<Frame, 4> pose_15_16_19_20{};
    Vector position_592{};
    Vector velocity_608{};
    std::uint32_t flags_2476{};
    std::uint32_t flags_2480{};
    std::uint32_t flags_2484{};
    std::uint32_t state_2508{};
};
inline biped_air::recovered::feet::Input input(const Sources& src) {
    biped_air::recovered::feet::Input i;
    i.lines = src.lines;
    i.root = src.root;
    i.inverse_root = src.inverse_root;
    i.effective_root = src.root;
    if ((src.flags_2476 & 4u) != 0)
        for (const std::size_t axis : {std::size_t{0}, std::size_t{2}}) i.effective_root[axis] = air_detail::negate(i.effective_root[axis]);
    for (std::size_t k = 0; k < 2; ++k) {
        const Frame& a = src.pose_15_16_19_20[2 * k];
        const Frame& b = src.pose_15_16_19_20[2 * k + 1];
        i.local_foot_pairs[k] = {a[3], b[3]};
        i.world_foot_pairs[k] = {reference::compose_affine(src.root, a)[3], reference::compose_affine(src.root, b)[3]};
    }
    i.position = src.position_592;
    i.velocity = src.velocity_608;
    i.flags_2476 = src.flags_2476;
    i.flags_2480 = src.flags_2480;
    i.flags_2484 = src.flags_2484;
    i.state = src.state_2508;
    return i;
}
// Apply targets exactly as update_air does (shared with the Ground feet update).
inline void apply_targets(const std::array<biped_air::recovered::feet::Target, 2>& targets, foot_ik::FootIkState& ik) {
    for (std::size_t index = 0; index < 2; ++index) {
        const auto& target = targets[index];
        foot_ik::LimbStatus& status = ik.limbs[index];
        foot_ik::ExternalTarget& external = ik.external_targets[index];
        if (target.world) {
            external.world_position = target.position;
            status.external_target_set = true;
        } else {
            external.animation_position = target.position;
            status.local_target_set = true;
        }
        status.target_blend = target.blend;
        if (target.normal) biped_air::recovered::feet::set_normal(external, *target.normal);
    }
}
inline void update_air(ManagerState& manager, foot_ik::FootIkState& ik, const Sources& src) {
    const biped_air::recovered::feet::Input in = input(src);
    for (auto& foot : manager.hands) foot.scalars_96_100[1] = 0.f;
    manager.words_308_to_316 = {0, 0, 0};
    const auto targets = biped_air::recovered::feet::update(manager, in);
    if ((src.flags_2484 & 0x80000000u) == 0) apply_targets(targets, ik);
}
// 82D770D8: retain state56 across 500 / 501 / 502; clear actual IK reset fields otherwise.
inline void enter(ManagerState& manager, foot_ik::FootIkState& ik, std::uint32_t state_2504, std::uint32_t state_2508) {
    if (!(state_2504 == 500 || state_2504 == 501 || state_2504 == 502)) {
        manager.reset();
        ik.enable_feet(false);
        for (auto& limb : ik.limbs) {
            limb.board_blend = 0.f;
            limb.external_blend = 0.f;
            limb.mode = foot_ik::Mode::disabled;
        }
    }
    manager.flags_304_to_307[0] = state_2508 == 502;
}
// 82D785F8: only these two output bytes belong to the feet service.
inline void publish(const ManagerState& manager, OffBoardFields& output) {
    for (std::size_t k = 0; k < 2; ++k) {
        const auto& f = manager.hands[k].flags_104_to_107;
        output.flags_306_307[k] = static_cast<std::uint8_t>((f[1] && !f[2]) || f[3]);
    }
}
} // namespace air_feet

// ================================================================ skate-game physics/biped_ground/feet.rs (+ services.rs)
// Ground-only conditioning 82D77330 and history 82D775D8 around the shared FeetIK evaluator. Air's
// per-update timer resets do NOT belong here.
namespace ground_feet {
using biped_air::recovered::feet::ManagerState;
namespace detail {
// Both invalid deliberately leaves 316 unchanged; 312 still increments.
inline void update_history(ManagerState& s) {
    bool both_bad = true;
    if (s.hands[0].flag_84 || s.hands[1].flag_84) {
        s.words_308_to_316[2] = s.words_308_to_316[2] + 1u;
        for (const auto& foot : s.hands) {
            const float height = foot.vectors_0_to_64[1][1] - foot.vectors_0_to_64[3][1];
            if (foot.flag_84 && !(height > 0.18f)) s.words_308_to_316[2] = 0;
            const bool bad = !foot.flag_84 || height > 1.f || foot.vectors_0_to_64[4][1] < 0.6f;
            both_bad = both_bad && bad;
        }
    }
    if (both_bad) {
        s.words_308_to_316[1] = s.words_308_to_316[1] + 1u;
        if (static_cast<std::int32_t>(s.words_308_to_316[1]) > 20 || static_cast<std::int32_t>(s.words_308_to_316[2]) > 40) s.flags_304_to_307[1] = true;
    } else {
        s.flags_304_to_307[1] = false;
        s.words_308_to_316[1] = 0;
    }
    s.words_308_to_316[0] = 0;
    s.flags_304_to_307[2] = false;
    s.vectors_224_to_272[0] = ZERO;
    s.vectors_224_to_272[1] = ZERO;
}
} // namespace detail
// The host supplies actual current bone / line / root observations to the core Input. This borrows
// state56; it never creates or retains another FeetIK owner.
inline void update(ManagerState& manager, biped_air::recovered::feet::Input input, foot_ik::FootIkState& ik) {
    // 82D77330 only conditions when BOTH incoming line tests are valid.
    if (input.lines[0].valid && input.lines[1].valid) {
        const std::array<float, 2> d{input.lines[0].position[1] - input.world_foot_pairs[0][0][1],
                                     input.lines[1].position[1] - input.world_foot_pairs[1][0][1]};
        for (std::size_t i = 0; i < 2; ++i)
            if (std::fabs(d[i]) > 0.3f && std::fabs(d[i] - d[1 - i]) > 0.3f) input.lines[i].valid = false;
    }
    const auto targets = biped_air::recovered::feet::update(manager, input);
    // 82D77558 applies IK before Ground correction / history 82D775D8.
    if ((input.flags_2484 & 0x80000000u) == 0) air_feet::apply_targets(targets, ik);
    detail::update_history(manager);
}
// services.rs feet_input: same extraction as air_feet, except entry::effective_root negates axes
// 0 / 2 as `v * -1.` (not `-v`).
inline biped_air::recovered::feet::Input feet_input(const air_feet::Sources& src) {
    biped_air::recovered::feet::Input i = air_feet::input(src);
    i.effective_root = src.root;
    if ((src.flags_2476 & 4u) != 0)
        for (const std::size_t axis : {std::size_t{0}, std::size_t{2}})
            for (float& v : i.effective_root[axis]) v = v * -1.f;
    return i;
}
// services.rs enter_feet 82D770D8 (S2 OffBoardFeetIK::ConsiderReset 82DCD110 corroborates the owner).
inline void enter_feet(ManagerState& manager, foot_ik::FootIkState& ik, std::uint32_t state_2504, std::uint32_t state_2508) {
    air_feet::enter(manager, ik, state_2504, state_2508);
}
} // namespace ground_feet

// ================================================================ skate-game physics/biped_ground/sync.rs + services.rs (air launch)
// Ground-owned Sync stage 82D32338. The caller executes the returned launch on its ONE persistent
// AirSelector before frame correction; no speculative transition.
namespace ground_air {
struct LaunchInput {
    air_launch::Processed processed{};
    float elapsed_2664{};
    Vector skeleton_point_10960{};
};
// 82D32338. This writes state 146 on every call, including the no-launch path. `result` is the
// Ground owner's completed GroundResult, `contact` its retained ContactPrefix (flags 176), `state`
// / `turn_vs_speed` / `settings` its controller state, movement_velocity.turn_vs_speed and stock
// air_launch settings.
inline std::optional<air_launch::Packet> prepare_air(ground_entry::State& ground, const std::optional<controller::GroundResult>& result,
                                                     const ContactPrefix& contact, const controller::State& state, const PointGraph<8>& turn_vs_speed,
                                                     const air_launch::Settings& settings, const LaunchInput& input) {
    if (!result) throw std::runtime_error("Ground Sync requires completed Ground job");
    const controller::GroundResult& motion = *result;
    const air_launch::Processed& p = input.processed;
    const std::uint32_t flags = contact.flags_176;
    bool launch = (flags & 1u) == 0 && input.elapsed_2664 > air_detail::f32(0x3d4ccccdu);
    launch = launch || motion.alternate;
    if ((flags & 8u) == 0 && (p.flags_2480 & 0x20180u) == 0 && !ground.flags_144_to_150[6]) launch = launch || (p.flags_2476 & 0x80000u) != 0;
    ground.flags_144_to_150[2] = launch;
    if (!launch) return std::nullopt;
    // 104 is uninitialized by 82D2DB98 and overwritten on every produce path.
    air_launch::Packet packet = air_launch::Packet::initialized(0.f);
    air_launch::produce(packet, state, turn_vs_speed, settings, p, false);
    const Frame& frame = motion.animation_frame;
    const Vector& point = input.skeleton_point_10960;
    for (std::size_t i = 0; i < 4; ++i)
        packet.position_32[i] = std::fma(frame[2][i], point[2], std::fma(frame[1][i], point[1], std::fma(frame[0][i], point[0], frame[3][i])));
    if (!std::isfinite(packet.position_32[3])) packet.position_32[3] = 0.f;
    return packet;
}
// services.rs launch_input: the Ground launch snapshot (departure geometry is always absent from
// Ground: the current authored scene has no grind edges; no fabricated departure vectors).
// board_position_112 = completed BoardToolkit deck[3]; forward_224 = processed 192[2]; up / position
// / velocity = processed 544 / 592 / 608; velocity_912 = processed 880..944[2]; raw x / z =
// animation_input.extra.biped_world_x / z; elapsed = processed state_timer_2664; skeleton point =
// animated skeleton record centre_of_mass (10960).
// submit_air 82D6CA58: copies the actual gravity vector and submits through the persistent selector.
inline void submit_air(air_selector_game::AirSelector& selector, const board_world::BoardWorld& world, const air_launch::Packet& packet,
                       const Vector3& gravity, const air_selector::Context& context) {
    selector.launch(world, packet, Vector{gravity.x, gravity.y, gravity.z, 0.f}, context);
}
} // namespace ground_air

// ================================================================ skate-game physics/biped_air.rs (+ input, post, publication, settings, update)
// Distinct State 501 lifecycle: original S3 82D2E5C0 / EF38 / FFF8 / 30300 / EF20.
namespace biped_air_game {
namespace recovered = biped_air::recovered;

// biped_air/settings.rs: stock physics_wipeout fields read by 82D8FEE8 / 82D90000 only.
inline recovered::post::Settings load_checks(const anim::StockCollections& data) {
    const auto f = [&](const char* name) { return data.real("physics_wipeout", "default", name); };
    recovered::post::Settings s;
    s.skeleton_air = {f("Wipeout_AirMaxSquash"), f("Wipeout_AirSkeletonMaxDisp"), f("Wipeout_AirSkeletonMaxContact"),
                      f("Wipeout_AirSkeletonMaxContactArms")};
    s.offboard_air = {f("Wipeout_OB_MaxSquash"), f("Wipeout_OB_Air_SkelMaxDisp"), f("Wipeout_OB_Air_SkelMaxContact"),
                      f("Wipeout_OB_SkeletonMaxContactArms")};
    s.offboard_min_speed = f("Wipeout_OB_Air_MinSpeed");
    return s;
}
struct BipedAir {
    recovered::State state{};
    recovered::post::Settings checks{};
    static BipedAir load(const anim::StockCollections& data) {
        BipedAir b;
        b.checks = load_checks(data);
        return b;
    }
};

// ---------------------------------------------------------------- input.rs (direct inputs)
// context: processed actor_query 2948 / 2952 (as i32), 544, 192[2].
inline air_selector::Context context(std::uint32_t actor_query_2948, std::uint32_t actor_query_2952, const Vector& up_544, const Vector& forward_224) {
    return air_selector::Context{actor_query_2948, static_cast<std::int32_t>(actor_query_2952), up_544, forward_224};
}
// 82BE3650: actual animation root, with effective stance axes 0 / 2.
inline Frame effective_frame(Frame animation_to_world, std::uint32_t flags_2476) {
    if ((flags_2476 & 4u) != 0)
        for (const std::size_t axis : {std::size_t{0}, std::size_t{2}}) animation_to_world[axis] = air_detail::negate(animation_to_world[axis]);
    return animation_to_world;
}
// enter: effective frame, board_frames com_frame[3] / lifted_com_frame[3], processed 592 / 544 / 2484.
// height: world bones 15 / 19 = compose(root, record.pose[15 / 19])[3]; bone 1 = compose(root,
// skeleton_input.drive_frames[1])[3] (82BE3170 reads mapped physical target 12624; NOT record
// 6480); processed 544 / 608.
// launch_packet: the Air launch snapshot (departure geometry ALWAYS present: processed grind
// point_1120 / direction_1136), otherwise as ground_air::launch_input.
inline air_launch::Packet launch_packet(const recovered::State& state, const air_launch::Processed& input, const controller::State& biped,
                                        const PointGraph<8>& turn, const air_launch::Settings& settings) {
    return state.launch_packet(input, biped, turn, settings);
}
inline void submit(air_selector_game::AirSelector& selector, const board_world::BoardWorld& world, const air_launch::Packet& packet,
                   const Vector3& gravity, const air_selector::Context& context) {
    selector.launch(world, packet, Vector{gravity.x, gravity.y, gravity.z, 0.f}, context);
}

// 82DB3C78 at the early fixed-step phase, before current ProcessInput (8285A06C / A080 completes
// earlier trajectory work, A0D0 calls Player slot 16 = 82DB3C78). 82C209E4 supplies the stock Air
// clearance parameter, not guessed geometry.
inline void consume_selector(air_selector_game::AirSelector& selector, const board_world::BoardWorld& world, const air_selector::Context& context) {
    selector.consume(world, context, selector.settings.deck_center_to_truck);
}

// ---------------------------------------------------------------- enter
struct EnterSources {
    recovered::EnterInput entry{};       // input::enter (the same values are read again after placement)
    std::uint32_t state_2504{};          // processed previous state
    std::uint32_t state_2508{};          // processed current state
    air_launch::Processed launch{};      // input::launch_packet sources (used when !selector 8494)
    Vector3 gravity{};                   // physics.settings.step.simulation.gravity_acceleration
    air_selector::Context context{};     // input::context
    Vector velocity_608{};               // placement velocity
    Frame previous_frame_192{};          // processed effective_anim_transform_192 (placement previous frame)
};
// Order (biped_air.rs enter): Air reset; landing manager reset (state 68 is the SAME manager as
// 503); begin_enter_after_reset; air_feet::enter; [coordinator: ground_lifecycle.skeleton_controller
// .request(4, skeleton_collision) here]; launch + submit only when !selector.core.sampling.
// preinitialized_8494; Biped placement 82D7B7A0; finish_enter.
inline void enter(BipedAir& air, landing_deck_game::Owner& landing, air_feet::ManagerState& feet, foot_ik::FootIkState& ik,
                  air_selector_game::AirSelector& selector, const board_world::BoardWorld& world, controller::State& biped,
                  const PointGraph<8>& turn, const air_launch::Settings& launch_settings, const EnterSources& src) {
    air.state.reset();
    landing.reset();
    air.state.begin_enter_after_reset(src.entry);
    air_feet::enter(feet, ik, src.state_2504, src.state_2508);
    if (!selector.core.sampling.preinitialized_8494) {
        const air_launch::Packet packet = launch_packet(air.state, src.launch, biped, turn, launch_settings);
        submit(selector, world, packet, src.gravity, src.context);
    }
    biped.place(controller::PlacementInput{src.entry.animation_frame, src.velocity_608, src.entry.body_position_15872, src.state_2508,
                                           src.state_2504, src.previous_frame_192});
    air.state.finish_enter(src.entry);
}
inline void exit(BipedAir& air, air_selector_game::AirSelector& selector) { air.state.exit(selector.core.sampling); }

// ---------------------------------------------------------------- update.rs (82D2EF38)
// skeleton_air.rs Input: what the BipedAir Skeleton 82BDDD70 consumes.
struct SkeletonInput {
    Frame frame_208{};
    Vector trajectory_position_272{};
    Vector body_target_416{};
    float lift_436{};
    Vector board_forward_96{}; // actual processed board-forward 96 (toolkit deck[2]), NOT 224
};
struct UpdateSources {
    std::uint32_t flags_2472{};
    std::uint32_t flags_2476{};
    std::uint32_t flags_2488{};
    Vector animation_end_com{};                 // processed+0xB40 AnimEndCOM (not AnimTrans 0xB30)
    float biped_start_angle{};                  // animation_input.extra.biped_start_angle
    Vector up_544{};
    Vector position_592{};
    std::array<Vector, 2> collision_extra_errors{}; // skeleton 16288 / 16304
    air_selector::Context context{};
    air_launch::Processed launch{};             // input::launch_packet (restart only)
    recovered::height::HeightInput height{};    // input::height (read twice by the reference; same values)
    Frame effective_frame{};                    // input::effective_frame (restart only)
    Vector3 gravity{};
    Frame board_deck{};                         // toolkit deck: [2] is the Skeleton board forward
    air_feet::Sources feet{};                   // air_feet::update_air sources
};
// The first half of 82D2EF38, up to the skeleton. Coordinator, BEFORE this: skeleton_controller
// .request(flags_2484 & 2 ? 7 : 4); the shared board steering update (ground.steering.update(0,
// steering_blend, 2468, 2472)) runs after the feet in the reference and touches no owner used here.
// Returns the skeleton input; the coordinator then runs the BipedAir Skeleton (see
// skeleton_air_prepare) and calls update_finish.
inline SkeletonInput update_begin(BipedAir& air, air_selector_game::AirSelector& selector, air_feet::ManagerState& feet, foot_ik::FootIkState& ik,
                                  const board_world::BoardWorld& world, const controller::State& biped, const PointGraph<8>& turn,
                                  const air_launch::Settings& launch_settings, wipeout::Requests& requests, const UpdateSources& src) {
    recovered::State& state = air.state;
    const std::int32_t frame = state.begin_update();
    air_feet::update_air(feet, ik, src.feet);
    // 82D2EFF0 / 82D2F014 load processed+0xB40 (AnimEndCOM), not AnimTrans at 0xB30.
    if (const auto adjustment = state.animation_adjustment(src.animation_end_com))
        selector.adjust_animation(air_detail::wrapping_sub(frame, 1), *adjustment, state.frame_144);
    state.result.reset();
    selector.sample(frame, recovered::DT, state.result);
    state.orient_sample(src.biped_start_angle, src.flags_2476);
    const recovered::collision::Response response =
        state.collision_response(src.collision_extra_errors, src.up_544, selector.core.sampling.restart_allowed_8493);
    if (response.request_52) requests.request(32, 0.f);
    if (response.restart) {
        const air_launch::Packet packet = launch_packet(state, src.launch, biped, turn, launch_settings);
        const float h = recovered::height::projected_height(src.height.bone15, src.height.bone19, src.position_592, src.up_544);
        const air_launch::Packet restarted = state.restart_packet(packet, *response.restart, src.position_592, src.up_544, h);
        submit(selector, world, restarted, src.gravity, src.context);
        state.finish_restart(src.effective_frame, *response.restart);
    }
    state.correct_restarted_sample();
    state.correct_height(src.height);
    selector.requery(world, src.context, src.flags_2472, src.flags_2488);
    return SkeletonInput{state.frame_208, state.result.position_272, state.body_target_416, state.body_offset_436, src.board_deck[2]};
}
// The second half of 82D2EF38, after the skeleton: cadence (the SAME Biped cadence), the landing
// assistance 82D78D30 (landing_assist_limit of processed state_timer_2664) and the landing latch.
inline void update_finish(BipedAir& air, controller::State& biped, landing_deck_game::Owner& landing, const contact_toolkit::StaticScene& scene,
                          const landing_deck_game::Sources& landing_input, float cadence_end_percent, float state_timer_2664) {
    air.state.update_cadence(biped, cadence_end_percent);
    landing.assist(scene, landing_input, recovered::State::landing_assist_limit(state_timer_2664));
    air.state.finish_landing_latch();
}

// ---------------------------------------------------------------- skeleton_air.rs (numerical part)
// BipedAir Skeleton 82BDDD70: Old-root skate / COM -> new animation root -> held-board target ->
// GeneralUpdate -> shared Reckoning -> clear next trajectory 12176. This performs the numerical
// root placement only; the coordinator supplies / runs, in this order:
//   1. board_frames.skate_root = compose(roots.animation_to_world (OLD), record.pose[0]) (returned);
//   2. board_frames.update_com_lift(OLD animation_to_world, input.body_target_416, input.lift_436)
//      (its existing skeleton_board_frames ComLift port);
//   3. this prepare (skeleton_biped_air::prepare with record.centre_of_mass and drive_frames[0]);
//   4. board_frames.animation_target = target; if processed 2480 & 0x8000: physical_board =
//      skeleton_air.apply_board(board, target, true);
//   5. skeleton_input.general_update; 6. finish_reckoning(ReckoningUpdate{up: animation_to_world[1],
//      forward: input.board_forward_96, blend 0.5}, processed, physical_body_spin) (82D8E3E0, the SAME
//      callee as Ground); 7. animated.finish_ground(); animation_input.fields.flags2468 = 2468.
struct SkeletonPlacement {
    Frame skate_root{};
    Frame target{};
};
inline SkeletonPlacement skeleton_air_prepare(reference::SkeletonRootFrames& roots, const SkeletonInput& input, const Frame& record_pose_0,
                                              const Vector& local_com_10960, const Frame& drive_frame_0, std::uint32_t flags_2476,
                                              std::uint32_t& flags_2468) {
    SkeletonPlacement out;
    // 82BDEE08 and 82BDE310 use the OLD root, before 82BDDDC8 changes it.
    out.skate_root = reference::compose_affine(roots.animation_to_world, record_pose_0);
    out.target = skeleton_biped_air::prepare(roots, input.frame_208, input.trajectory_position_272, local_com_10960, drive_frame_0, flags_2476,
                                             flags_2468);
    return out;
}

// ---------------------------------------------------------------- post.rs (82D2FFF8)
// After completed physical skeleton feedback. 82D30018..30: synchronize the SAME manager state 503
// will consume. `mode` is the coordinator's wipeout.mode(processed); `root_velocity` is
// skeleton_input.root_velocity (16336); `frame` the shared wipeout observation frame.
inline void post(BipedAir& air, landing_deck_game::Owner& landing, const landing_deck_game::Sources& landing_input,
                 const recovered::post::PostInput& input, const wipeout::Frame& frame, const wipeout::Mode& mode, const Vector& root_velocity,
                 wipeout::Requests& requests) {
    landing.post_physics(landing_input);
    air.state.post_physics(input, air.checks, frame, mode, root_velocity, requests);
}

// ---------------------------------------------------------------- publication.rs + fill
// 82D30300 writes OffBoard, not the overlapping on-board Air packet. Common Biped cadence 80 /
// state 84 publication remains coordinator-owned.
inline void publish(const recovered::OffBoardOutput& output, OffBoardFields& off_board) {
    off_board.scalar_32 = output.scalar_32;
    off_board.vector_64 = to_raw(output.vector_64);
    off_board.scalar_92 = output.scalar_92;
    off_board.vector_96 = to_raw(output.vector_96);
    off_board.word_144 = output.word_144;
    off_board.scalar_148 = output.scalar_148;
    off_board.scalar_152 = output.scalar_152;
    off_board.scalar_156 = output.scalar_156;
    off_board.vector_160 = to_raw(output.vector_160);
    off_board.vector_176 = to_raw(output.vector_176);
    off_board.vector_192 = to_raw(output.vector_192);
    off_board.vector_208 = to_raw(output.vector_208);
    off_board.vector_224 = to_raw(output.vector_224);
    off_board.vector_240 = to_raw(output.vector_240);
    off_board.flag_320 = static_cast<std::uint8_t>(output.flag_320);
    off_board.flag_328 = static_cast<std::uint8_t>(output.flag_328);
    off_board.trajectory_valid_331 = static_cast<std::uint8_t>(output.flag_331);
}
// biped_air.rs fill: 82D7948C / 98: the landing manager destination is PhysOut24 collision, NOT
// Skeleton20.
inline void fill(const BipedAir& air, const air_feet::ManagerState& feet, const landing_deck_game::Owner& landing, OffBoardFields& off_board,
                 RawVector& collision_vector_48, std::uint8_t& collision_flag_3482) {
    publish(air.state.output(), off_board);
    air_feet::publish(feet, off_board);
    landing.publish(landing_deck_game::PublishTargets{off_board, collision_vector_48, collision_flag_3482});
}
} // namespace biped_air_game

// ================================================================ skate-game physics/landing_on_deck.rs (+ publication, skeleton)
// State 503 lifecycle from original TU3 82D4D418..82D4E100.
namespace landing_on_deck {
struct Runtime {
    landing_state::State state{};
    landing_state::Settings settings{};
    skeleton_landing_on_board::Settings root_settings{};
    float host_hippy_two_g = 19.6f, host_hippy_gravity_k = 1.f; // ==== Realistic Mod ==== (the player's runtime: landing_state::Entry)
    static Runtime load(const anim::StockCollections& data) {
        const auto get = [&](const char* name) { return data.real("physics_landingondeck", "default", name); };
        Runtime r;
        r.settings.minimum_auto_angle = get("MinAngleToAutoTurn");
        r.settings.automatic_speed = get("BodySpinSpeedAuto");
        r.settings.input_speed = get("BodySpinSpeed");
        r.settings.input_delta = get("BodySpinDeltaInput");
        r.settings.automatic_delta = get("BodySpinDeltaAuto");
        r.settings.maximum_landing_speed = data.real("physics_wipeout", "default", "MaxSpeedLandingOnBoard");
        r.root_settings.root_y_offset = data.real("physics_skeleton", "default", "SkateRootYOffset");
        r.root_settings.capsule_radius = data.real("physics_skeleton", "default", "SkateRootCapsuleRadius");
        r.root_settings.capsule_length = data.real("physics_skeleton", "default", "SkateRootCapsuleLength");
        return r;
    }
};
inline void clear_ik(foot_ik::FootIkState& ik) {
    for (auto& limb : ik.limbs) {
        limb.board_blend = 0.f;
        limb.external_blend = 0.f;
        limb.mode = foot_ik::Mode::disabled;
    }
    ik.enable_feet(false);
}
// The wobble the coordinator triggers through skeleton_output.trigger_wobble(near_deck, mirrored).
struct Wobble {
    bool near_deck{};
    bool mirrored{}; // ((2468 >> 20) ^ (2476 >> 2)) & 1
};
struct EnterSources {
    std::uint32_t category_2516{};
    std::uint32_t flags_2468{};
    std::uint32_t flags_2476{};
    std::uint32_t flags_2480{};
    float jump_strength{};          // animation_input.extra.jump_strength
    Frame board_deck{};             // completed toolkit deck (missing: "Landing entry requires the completed board toolkit")
    Vector position_592{};
    Vector velocity_608{};
    Vector board_velocity_400{};
    Vector up_544{};
    Frame hips{};                   // compose(animated roots.animation_to_world, record.pose[23])
    Vector animation_right_192{};   // processed effective_anim_transform_192[0]
};
// enter: [coordinator first: skeleton_controller.request(6)]; state.enter on the SAME manager;
// clear IK; [coordinator: board possession effects disable_animation + standard_board, then
// board_possession_live.publish_volumes]; a hippy entry returns the wobble to trigger.
inline std::optional<Wobble> enter(Runtime& runtime, landing_deck::Manager& manager, foot_ik::FootIkState& ik, const EnterSources& p) {
    landing_state::Entry entry{p.category_2516, (p.flags_2480 & 0x1000u) != 0, p.jump_strength, p.board_deck[3], p.position_592,
                               p.velocity_608, p.board_velocity_400, p.up_544, p.hips[1], p.animation_right_192,
                               (p.flags_2476 & 4u) != 0};
    entry.host_two_g = runtime.host_hippy_two_g; // ==== Realistic Mod ====
    entry.host_gravity_k = runtime.host_hippy_gravity_k;
    runtime.state.enter(manager, entry);
    clear_ik(ik);
    if (runtime.state.hippy) return Wobble{false, (((p.flags_2468 >> 20) ^ (p.flags_2476 >> 2)) & 1u) != 0};
    return std::nullopt;
}
struct AdvanceSources {
    landing_deck_game::Sources landing{};  // the manager's processed / toolkit inputs
    Vector toolkit_effective_forward{};     // toolkit.effective[2]
    Vector animation_forward_224{};         // processed effective_anim_transform_192[2]
    float state_timer_2664{};
    float physical_body_spin{};             // animation_input.extra.physical_body_spin
    std::uint32_t flags_2468{};             // the tick-start copy
    std::uint32_t flags_2476{};
    std::uint32_t flags_2484{};
};
// advance, first half: manager update 82D794A0 then align (82D4D838..DAFC). The coordinator then
// runs the 503 Skeleton 82BDE428 with output.position (see skeleton_prepare) and calls
// advance_finish.
inline landing_deck::UpdateOutput advance_begin(Runtime& runtime, landing_deck_game::Owner& landing, const contact_toolkit::StaticScene& scene,
                                                const AdvanceSources& p) {
    const landing_deck::UpdateOutput output = landing.update(scene, p.landing);
    runtime.state.align(runtime.settings, p.toolkit_effective_forward, p.animation_forward_224, p.state_timer_2664, p.landing.velocity_608[1],
                        p.physical_body_spin);
    return output;
}
struct FinishSources {
    std::array<float, 2> physical_toe_y{};  // skeleton.record.pose[15][3][1] / pose[19][3][1] AFTER the skeleton update
    Frame animation_to_world{};             // animated roots after the skeleton update
    Vector animation_com_10960{};           // animated record centre_of_mass
    Frame unadjusted_board{};               // animated_skeleton.unadjusted_board
};
// advance, second half (82D4DB10..DD58): spin, accurate landing time, accurate IK offset, feet IK
// gate, finish. Returns the near-deck wobble to trigger, if any.
inline std::optional<Wobble> advance_finish(Runtime& runtime, landing_deck_game::Owner& landing, foot_ik::FootIkState& ik,
                                            const landing_deck::UpdateOutput& output, const AdvanceSources& p, const FinishSources& f) {
    runtime.state.advance_spin(output);
    std::optional<Wobble> wobble;
    const landing_deck::Manager& manager = landing.manager;
    if (manager.trajectory_32.velocity_at(manager.elapsed_160)[1] < 0.f) {
        const landing_deck::Input& in = p.landing.processed;
        const float time = landing_state::State::accurate_time(in.board_position_112[1], in.board_velocity_400[1], p.landing.velocity_608[1], f.physical_toe_y,
                                                               in.wheel_contacts_2556);
        runtime.state.time_to_land = time;
        runtime.state.near_deck = time < 0.016000001f;
        landing.calculate_accurate_ik_offset(p.landing, f.animation_to_world, f.animation_com_10960, f.unadjusted_board[3], time);
        if (runtime.state.near_deck) wobble = Wobble{true, (((p.flags_2468 >> 20) ^ (p.flags_2476 >> 2)) & 1u) != 0};
    }
    if (std::fabs(f.unadjusted_board[2][2]) >= 0.97000003f) {
        if ((p.flags_2484 & 2u) == 0 && runtime.state.time_to_land < 0.2f) ik.enable_feet(true);
    } else {
        clear_ik(ik);
    }
    runtime.state.finish(runtime.settings, p.landing.velocity_608[1]);
    return wobble;
}
// skeleton.rs 82BDE428 (numerical part): old-root COM, new root, shared drives, shared reckoning.
// The coordinator supplies / runs, in order: s.roots.initialize_heading = true; board_frames
// .skate_root = skate_root(OLD root, skeleton.record.centre_of_mass (physical), 2480, processed
// 880..944[0][1], root_settings) (returned); board_frames.update_com_lift(OLD root, board_frames
// .centre_of_mass, 0); motion.trajectory = IDENTITY and packet hierarchy[0] / local[0] = IDENTITY
// (inverse trajectory 12112 survives); revert = packet.flags & 0x10000000 ? air_dismount_revert_frames
// : none; update_root (returned roots); target = compose(new root, drive_frames[0]); 2468 |= 0x80000;
// if 2480 & 0x8000: physical_board = skeleton_air.apply_board(board, target, true); general_update;
// finish_reckoning(ReckoningUpdate{up: root[1], forward: toolkit deck[2], blend 0.5}, processed,
// physical_body_spin); animated.finish_ground(); animation_input.fields.flags2468 = 2468.
struct SkeletonPlacement {
    Frame skate_root{};
    Frame target{};
};
inline SkeletonPlacement skeleton_prepare(const Runtime& runtime, reference::SkeletonRootFrames& roots, const Vector& position,
                                          const Vector& physical_com, const Vector& local_com_10960, std::uint32_t flags_2476,
                                          std::uint32_t flags_2480, float ground_y_880, std::optional<std::uint32_t> revert_frames,
                                          const Frame& drive_frame_0, std::uint32_t& flags_2468) {
    SkeletonPlacement out;
    const Frame old = roots.animation_to_world;
    roots.initialize_heading = true;
    out.skate_root = skeleton_landing_on_board::skate_root(old, physical_com, flags_2480, ground_y_880, runtime.root_settings);
    skeleton_landing_on_board::update_root(roots, position, local_com_10960, runtime.state.applied_spin, revert_frames, (flags_2476 & 4u) != 0);
    out.target = reference::compose_affine(roots.animation_to_world, drive_frame_0);
    flags_2468 |= 0x80000u;
    return out;
}
// 82D4DF08: synchronize actual query completion before rejection / collision tests. The coordinator
// then calls wipeout.check_air_collision(processed, frame).
inline void post(const Runtime& runtime, landing_deck_game::Owner& landing, const landing_deck_game::Sources& input, wipeout::Requests& requests) {
    landing.post_physics(input);
    if (!landing.fill().can_land_316) requests.request(24, 0.f);
    if (runtime.state.dangerous) requests.request(27, 0.f);
}
// 82D4D830 resets only the shared manager; outgoing state data is not another trajectory.
inline void exit(landing_deck_game::Owner& landing) { landing.reset(); }
// publication.rs: FillPhysOut 82D4DFC8. No output is inferred from render transforms.
inline void fill(const Runtime& runtime, const landing_deck_game::Owner& landing, OffBoardFields& off, GroundFields& ground,
                 RawVector& collision_vector_48, std::uint8_t& collision_flag_3482) {
    const landing_state::State& state = runtime.state;
    if (!state.output) throw std::runtime_error("Landing Fill requires its completed Update");
    const landing_deck::UpdateOutput& output = *state.output;
    off.trajectory_valid_331 = static_cast<std::uint8_t>(output.trajectory_valid);
    off.scalar_152 = output.elapsed;
    off.vector_176 = to_raw(output.launch_position);
    off.vector_208 = to_raw(output.landing_position);
    off.scalar_92 = output.landing_time;
    off.vector_192 = to_raw(output.normal);
    off.vector_240 = to_raw(output.apex_position);
    off.scalar_156 = output.apex_time;
    off.vector_224 = to_raw(output.direction);
    off.vector_160 = to_raw(output.up);
    off.scalar_32 = state.time_to_land;
    off.flag_315 = static_cast<std::uint8_t>(state.near_deck);
    off.flag_318 = static_cast<std::uint8_t>(state.turning);
    ground.hippy_takeoff_323 = static_cast<std::uint8_t>(state.takeoff_frames > 0);
    ground.hippy_jumping_322 = static_cast<std::uint8_t>(state.hippy);
    ground.landing_half_turns_312 = state.landing_half_turns();
    landing.publish(landing_deck_game::PublishTargets{off, collision_vector_48, collision_flag_3482});
}
} // namespace landing_on_deck

} // namespace skate3::viewer::reference::offboard
