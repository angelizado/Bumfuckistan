#pragma once
// TU3 off-board Biped ground controller (BipedGround 500) for the deck viewer, ported one to
// one from the Rust reference (read only), skate-core player/offboard:
//   cadence             cadence.rs (82D80720, phase helpers 82D7AA18..82D7AFD0)
//   contact_correction  contact_correction.rs (82D7C9E0, 82BD3D90)
//   position_output     position_output.rs (82D80360, 82D80548)
//   ground_branch       ground_branch.rs (82D7D868, 82D7E1A8)
//   slide               slide.rs (82D7C8E8, 82D7CC18)
//   movement_intent     movement_intent.rs + math.rs (82D7CF50, 82D7D5A0, 82D7D608)
//   movement_velocity   movement_velocity.rs + math.rs (82D7D9B0, 82BD41B0, 82C1E170)
//   surface_frame       surface_frame.rs + math.rs (82D7E2A8, 82D7E840, 82BD3E78)
//   ground_motion       ground_motion.rs + {approach,math,publication,support}.rs
//                       (82D7EDC8, 82D800C0, 82D80EB0, 82D80CE0)
//   controller          controller.rs + {output,placement,state,step}.rs (dispatcher 82D7C818,
//                       constructor 82D7AFD8, reset 82D7B1C0, place 82D7B7A0, export 82D80F48,
//                       frame helper 82D2CDC0)
//   ground_entry        ground_entry.rs + math.rs (Enter 82D30808, reset fields 82D30BD0)
//   ground_input        ground_input.rs + math.rs (82D310F8, atan 82473B98)
//   ground_query        ground_query.rs + {consume,geometry,math,packet}.rs (82D32808,
//                       82C20728, 82C20C08, 82D31620, 82E09D28)
//   ground_job          ground_job.rs (PreUpdate 82D30D30, prefix copy 82D31040)
//   ground_sync         ground_sync.rs + math.rs (Sync 82D31DC0, air 82D32338, board 82D324B0)
//   ground_reckoning    ground_reckoning.rs (Reckoning::UpdateBiped 82D8E3E0)
//   ground_lifecycle    ground_lifecycle.rs + {collision,exit,post,publication}.rs (82D90148,
//                       Exit 82D30CC0, PostPhysics 82D32AA0, FillPhysOut 82D32D38/82D785F8)
// and the stock loaders of skate-game physics/offboard/settings.rs + settings/{board,curves,
// metrics}.rs (82D7B630, 82D7AFD8/82D16680) and offboard/collision_settings.rs (physics_wipeout).
// Every module keeps its own Rust math helpers (four-lane VMX arithmetic, W kept where the
// reference keeps it; std::fma exactly where the reference uses mul_add; reference HOST estimate
// policy reciprocal_estimate = 1/x, reciprocal_sqrt::estimate = 1/sqrt(x) with the recovered
// refinements). Trigonometry: trigonometry.rs acos/asin/sin_cos through the verified existing
// ports (reference::native_acos, anim::action::native_asin, reference::sin_cos); atan 82473B98
// through anim::input::native_atan (same operation tree as ground_input/math.rs rational_atan).
// World queries are never made here: the ground_job geometry consumer, the ground_sync services
// and the ground_query scene are caller-supplied (templates). Errors are exceptions (the Rust
// `Result` `?` early-returns after the same side effects).
// Differential test: offboard_controller_vs_rust.cpp (CTest offboard_controller_vs_rust)
// against research/private/offboard-ref-stage/controller.
#include "offboard_types.hpp"
#include "air_reckoning.hpp"  // GroundOrientation, ReckoningFrames, BodySpinState, AirState
#include "riding_reference.hpp"
#include "skeleton_root.hpp"
#include "wipeout.hpp"        // wipeout::Requests / Frame / regional_force
#include "skate3/anim/action/conditions.hpp"
#include "skate3/anim/animation_metadata.hpp"
#include "skate3/anim/input/native_math.hpp"
#include "skate3/anim/stock_collections.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace skate3::viewer::reference::offboard {

// ---------------------------------------------------------------- private helpers (this slice)
namespace biped_detail {
inline constexpr float f32(std::uint32_t w) { return std::bit_cast<float>(w); }
// trigonometry.rs acos / asin / sin_cos (verified identical operation trees).
inline float acos(float v) { return reference::native_acos(v); }
inline float asin(float v) { return anim::action::native_asin(v); }
inline std::pair<float, float> sin_cos(float a) { return reference::sin_cos(a); }
// physics/skeleton_root.rs orthonormalize (825C5710) and inverse_rigid.
inline Frame orthonormalize(const Frame& f) { return reference::orthonormalize(f); }
inline Frame inverse_rigid(const Frame& f) { return reference::inverse_rigid(f); }
// Rust `f32 as i32`: saturating, NaN -> 0.
inline std::int32_t as_i32(float v) {
    if (std::isnan(v)) return 0;
    if (v >= 2147483648.f) return std::numeric_limits<std::int32_t>::max();
    if (v < -2147483648.f) return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(v);
}
inline std::int32_t wrapping_neg(std::int32_t v) { return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(v)); }
inline float flip_sign_bits(float v) { return std::bit_cast<float>(std::bit_cast<std::uint32_t>(v) ^ 0x8000'0000u); }
// Rust `v * -1.0` (scale(v, -1.0), `*= -1.0`): exactly the sign flip for every non-NaN
// value, and what the reference build executes (LLVM folds the product into fneg, which
// also flips a NaN's sign; an MSVC mulss would keep it).
inline Vector times_minus_one(const Vector& v) { return {-v[0], -v[1], -v[2], -v[3]}; }
inline Vector3 times_minus_one(const Vector3& v) { return {-v.x, -v.y, -v.z}; }
} // namespace biped_detail

// ================================================================ cadence.rs
// Biped cadence producer 82D80720 and phase helpers 82D7AA18..82D7AFD0.
namespace cadence {
using Vector = std::array<float, 3>;
inline constexpr float DT = biped_detail::f32(0x3c888889u);
inline constexpr float EPSILON = biped_detail::f32(0x3a83126fu);

namespace detail {
inline float select(float test, float positive, float negative) { return test >= 0.f ? positive : negative; }
inline float clamp(float value, float lower, float upper) {
    const float v = select(lower - value, lower, value);
    return select(upper - v, v, upper);
}
// 82D7AF18: closed endpoints and signed floor count, not rem_euclid.
inline float wrap(float lower, float value, float upper) {
    std::int32_t count = 0;
    if (value < lower) count = biped_detail::as_i32(std::floor((upper - value) / (upper - lower)));
    else if (value > upper) count = biped_detail::wrapping_neg(biped_detail::as_i32(std::floor((value - lower) / (upper - lower))));
    return clamp(std::fma(upper - lower, static_cast<float>(count), value), lower, upper);
}
inline float select_rate(float a, float b, float lower, float upper, float both) {
    if (a >= lower && a <= upper) return (b >= lower && b <= upper) ? both : a;
    if (b >= lower && b <= upper) return b;
    const float da = a < lower ? lower - a : a - upper;
    const float db = b < lower ? lower - b : b - upper;
    return clamp(da < db ? a : b, lower, upper);
}
inline Vector subtract(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline float dot(const Vector& a, const Vector& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vector reject(const Vector& vector, const Vector& axis) {
    const float projection = dot(axis, vector);
    return {vector[0] - axis[0] * projection, vector[1] - axis[1] * projection, vector[2] - axis[2] * projection};
}
inline float square_root(float squared) {
    float inverse = 1.f / std::sqrt(squared);
    for (int i = 0; i < 2; ++i) inverse = std::fma(inverse * 0.5f, std::fma(-squared, inverse * inverse, 1.f), inverse);
    const float result = squared * inverse;
    return squared == 0.f ? 0.f : result;
}
inline float length(const Vector& v) { return square_root(dot(v, v)); }
} // namespace detail

// Retained Biped720..736; duration is unwritten by constructor 82D7AFD8.
struct BipedPhase {
    float phase{0.f};
    float rate{0.f};
    float target{-1.f};
    std::optional<float> duration{};
    bool forward_target{false};
    bool operator==(const BipedPhase&) const = default;

    void request(float target_value, float duration_value) {
        if (duration_value > 0.1f) duration_value -= 0.1f;
        if (target == target_value && duration.has_value() && *duration == duration_value) return;
        const float delta = target_value - phase;
        target = target_value;
        duration = duration_value;
        forward_target = true;
        rate = delta < 0.f ? (delta + 1.f) / duration_value : delta / duration_value;
    }
    void stop(float rate_factor = 5.f) { // ==== Realistic Mod ==== rate_factor: Krinsher's "Stops Running" (5: TU3)
        using detail::wrap;
        float chosen = 0.f;
        float best = biped_detail::f32(0x7149f2cau);
        for (const float candidate : {0.f, 0.5f}) {
            const float raw = candidate - phase;
            const float wrapped = wrap(0.f, raw + 1.f, 1.f);
            const float distance = std::fabs(raw) < std::fabs(wrapped) ? std::fabs(raw) : std::fabs(wrapped);
            if (distance < best) {
                chosen = candidate;
                best = distance;
            }
        }
        forward_target = false;
        duration = 0.2f;
        target = chosen;
        const float distance = std::fabs(chosen - phase);
        rate = detail::select(distance - (1.f - distance), 1.f - distance, distance) * rate_factor;
    }
    // 82D7AD90: this fixed retail phase step is also used by Biped Air.
    void advance() {
        using detail::wrap;
        if (target < 0.f) {
            const float next = std::fma(rate, DT, phase);
            phase = next - std::floor(next);
        } else if (forward_target) {
            if (phase == target) return;
            const float goal = target < phase ? target + 1.f : target;
            const float old = phase;
            const float next = std::fma(rate, DT, old);
            phase = (old < goal && next >= goal) ? target : next - std::floor(next);
        } else {
            const float old = phase;
            float next = old + wrap(-0.5f, target - old, 0.5f);
            const float step = rate * DT;
            if (old > next + step) next = old - step;
            else if (old < next - step) next = old + step;
            phase = wrap(0.f, next, 1.f);
        }
    }
    // 82D7AB48, with 82D7AA18's two candidate rates when neither wraps to 1.
    void adjust_targets(float a, float b, float time, float upper) {
        using detail::wrap;
        const float da = wrap(0.f, a - phase, 1.f);
        const float db = wrap(0.f, b - phase, 1.f);
        if (da >= 1.f) rate = detail::clamp(db / time, 0.f, upper);
        else if (db >= 1.f) rate = detail::clamp(da / time, 0.f, upper);
        else {
            const float inverse = 1.f / time;
            const float ra = da * inverse;
            const float rb = db * inverse;
            rate = detail::select_rate(ra, rb, 0.f, upper, detail::select(ra - rb, rb, ra));
        }
    }
    // 82D7AC30 selects the legal contact target closest to the current rate.
    void adjust_contact(float time, float lower, float upper) {
        using detail::wrap;
        const float inverse = 1.f / time;
        const float a = wrap(0.f, 0.45f - phase, 1.f) * inverse;
        const float b = wrap(0.f, 0.95f - phase, 1.f) * inverse;
        const float preferred = std::fabs(rate - a) < std::fabs(rate - b) ? a : b;
        rate = detail::select_rate(a, b, lower, upper, preferred);
    }
};

struct CadenceThresholds {
    std::array<float, 4> values{};
    bool operator==(const CadenceThresholds&) const = default;
    // 82D7AFD8: metrics come from actual walk/run/sprint AnimTransZ attributes.
    static CadenceThresholds from_clip_speeds(float walk, float run, float sprint) {
        return {{biped_detail::f32(0x3c23d70au), (run + walk) * 0.5f, (sprint + run) * 0.5f, biped_detail::f32(0x501502f9u)}};
    }
};

struct CadenceInput {
    Vector motion_512{};
    Vector motion_reference_272{};
    Vector reject_axis_400{};
    bool reject_enabled_708{};
    Vector up_144{};
    std::array<Vector, 3> frame_rows_0_16_32{};
    Vector frame_position_48{};
    Vector animation_motion_224{};
    float requested_duration_288{};
    float requested_phase_296{};
    bool suppress_adjustment_353{};
    std::uint32_t contact_flags_176{};
    Vector contact_point_96{};
};

// Part of the physical Biped owner, not a MotionGraph phase clock.
struct BipedCadence {
    BipedPhase phase{};
    std::uint32_t locomotion_index{}; // original enum 716
    bool operator==(const BipedCadence&) const = default;

    // 82D80720. Called after movement stage 82D80548, before common publication.
    void update(const CadenceInput& input, const CadenceThresholds& thresholds, float stop_rate = 5.f) { // (==== Realistic Mod ==== stop_rate)
        using namespace detail;
        Vector motion = subtract(input.motion_512, input.motion_reference_272);
        if (input.reject_enabled_708) motion = reject(motion, input.reject_axis_400);
        float magnitude = length(reject(motion, input.up_144));
        for (std::uint32_t index = 0; index < 4; ++index)
            if (magnitude <= thresholds.values[index]) {
                locomotion_index = index;
                break;
            }
        if (!(input.requested_phase_296 < 0.f)) {
            phase.request(input.requested_phase_296, input.requested_duration_288);
        } else if (locomotion_index == 0) {
            if (!(phase.target >= 0.f)) phase.stop(stop_rate);
        } else {
            const Vector& animation = input.animation_motion_224;
            const Vector horizontal{animation[0], 0.f, animation[2]};
            const float horizontal_length = length(horizontal);
            if (horizontal_length > EPSILON) {
                // 82D80A58..AA8 transposes rows, then accumulates x, y, z.
                Vector local{};
                for (std::size_t r = 0; r < 3; ++r) {
                    const Vector& row = input.frame_rows_0_16_32[r];
                    local[r] = std::fma(row[2], motion[2], std::fma(row[1], motion[1], row[0] * motion[0]));
                }
                const float projection = (1.f / horizontal_length) * dot(local, horizontal);
                magnitude = square_root(std::fma(local[1], local[1], projection * projection));
            }
            const float animation_length = length(animation);
            phase.rate = animation_length < EPSILON ? 0.f : magnitude / animation_length;
            phase.target = -1.f;
            if (!input.reject_enabled_708 && !input.suppress_adjustment_353 && (input.contact_flags_176 & 0x180u) != 0) {
                const float time = (length(subtract(input.contact_point_96, input.frame_position_48)) - 0.2f) / magnitude;
                const float lower = phase.rate * 0.4f;
                const float upper = phase.rate * 2.5f;
                if (time > biped_detail::f32(0x3c088889u)) {
                    if ((input.contact_flags_176 & 0x100u) != 0) {
                        const float target = (phase.phase > 0.37f && phase.phase <= 0.87f) ? 0.9f : 0.4f;
                        phase.adjust_targets(target, target, time, upper);
                    } else {
                        phase.adjust_contact(time, lower, upper);
                    }
                }
            }
        }
        phase.advance();
    }
};
} // namespace cadence

// ================================================================ contact_correction.rs
// Biped contact correction 82D7C9E0, called before slide/movement/cadence.
namespace contact_correction {
namespace detail {
inline float select(float test, float positive, float negative) { return test >= 0.f ? positive : negative; }
inline Vector reject(const Vector& vector, const Vector& axis) {
    const float projection = dot3(axis, vector);
    Vector out{};
    for (std::size_t i = 0; i < 4; ++i) out[i] = vector[i] - axis[i] * projection;
    return out;
}
} // namespace detail
inline float inverse_length(float squared) {
    float inverse = rsqrt_estimate(squared);
    for (int i = 0; i < 2; ++i) inverse = std::fma(inverse * 0.5f, std::fma(-squared, inverse * inverse, 1.f), inverse);
    return inverse;
}
inline float magnitude(float squared) {
    const float length = squared * inverse_length(squared);
    return squared == 0.f ? 0.f : length;
}
// Original 82BD3D90, preserving four lanes and two reciprocal refinements.
inline Vector clamp_length(const Vector& vector, float maximum) {
    const float length = magnitude(dot3(vector, vector));
    if (!(length >= biped_detail::f32(0x37800000u))) return vector;
    const float bounded = detail::select(maximum - length, length, maximum);
    float inverse = reciprocal_estimate(length);
    for (int i = 0; i < 2; ++i) inverse = std::fma(inverse, std::fma(-inverse, length, 1.f), inverse);
    Vector out{};
    for (std::size_t i = 0; i < 4; ++i) out[i] = (vector[i] * bounded) * inverse;
    return out;
}

struct Input {
    std::array<Vector, 2> collision_displacements{}; // ground job 192/208 from skeleton 16288/16304
    Vector projection_axis_416{};
    Vector up_axis_16{};
};

struct ContactCorrection {
    bool active{};         // Biped708, copied by common ProcessOutput into OffBoard333
    Vector direction{};    // Biped400, retained when inactive
    Vector displacement{}; // Biped384, recomputed every ground update
    bool operator==(const ContactCorrection&) const = default;

    void update(const Input& input) {
        displacement = ZERO;
        const Vector& a = input.collision_displacements[0];
        const Vector& b = input.collision_displacements[1];
        const float square_a = dot3(a, a);
        const float square_b = dot3(b, b);
        // The second vector wins equality and unordered comparison.
        const Vector selected = square_a > square_b ? a : b;
        const float maximum = detail::select(square_a - square_b, square_a, square_b);
        active = false;
        // 82D7CA7C ble skips the branch only for ordered <=.
        if (!(maximum <= biped_detail::f32(0x38d1b717u))) {
            const float inverse = inverse_length(dot3(selected, selected));
            for (std::size_t i = 0; i < 4; ++i) direction[i] = selected[i] * inverse;
            active = true;
            const float length = magnitude(maximum);
            float excess = length - biped_detail::f32(0x3d4ccccdu);
            excess = detail::select(excess, excess, 0.f);
            Vector scaled{};
            for (std::size_t i = 0; i < 4; ++i) scaled[i] = (direction[i] * excess) * 0.5f;
            displacement = clamp_length(detail::reject(scaled, input.projection_axis_416), biped_detail::f32(0x3dcccccdu));
        }
        displacement = detail::reject(displacement, input.up_axis_16);
    }
};
} // namespace contact_correction

// ================================================================ position_output.rs
// Biped frame/position output stages 82D80360 and 82D80548.
namespace position_output {
inline constexpr float DT = biped_detail::f32(0x3c888889u);
namespace detail {
inline Vector subtract(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline float select(float test, float positive, float negative) { return test >= 0.f ? positive : negative; }
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
            std::fma(-a[3], b[3], a[3] * b[3])};
}
inline Vector normalize(const Vector& vector) {
    const float squared = dot3(vector, vector);
    float inverse = rsqrt_estimate(squared);
    for (int i = 0; i < 2; ++i) inverse = std::fma(inverse * 0.5f, std::fma(-squared, inverse * inverse, 1.f), inverse);
    return {vector[0] * inverse, vector[1] * inverse, vector[2] * inverse, vector[3] * inverse};
}
} // namespace detail

struct FrameOutput {
    Frame frame{};   // Biped128..176; common cadence reads this frame's up vector 144
    Vector velocity{}; // Biped512; common physical publication copies this to OffBoard64
    bool operator==(const FrameOutput&) const = default;

    // 82D80360 after movement, before 82D80548 and cadence 82D80720.
    void update(const Vector& forward_32, const Vector& frame_up_448, const Vector& projection_axis_416, const Vector& position_48) {
        using namespace detail;
        const Vector right = normalize(cross(frame_up_448, forward_32));
        const Vector forward = normalize(cross(right, projection_axis_416));
        frame = biped_detail::orthonormalize(Frame{right, frame_up_448, forward, frame[3]});
        Vector change{};
        for (std::size_t i = 0; i < 4; ++i) change[i] = (position_48[i] - frame[3][i]) * 60.f - velocity[i];
        change[1] = select(change[1] - -1.f, change[1], -1.f);
        for (std::size_t i = 0; i < 4; ++i) velocity[i] = velocity[i] + change[i];
        for (std::size_t i = 0; i < 4; ++i) frame[3][i] = std::fma(velocity[i], DT, frame[3][i]);
    }
};

struct PositionInput {
    Vector previous_origin_112{};
    Vector override_origin_592{};
    bool use_override_711{};
    Vector projection_axis_416{};
    std::uint32_t contact_flags_176{};
    Vector contact_origin_0{};
    Vector contact_origin_96{};
    Vector frame_position_176{};
    Vector animation_position_272{};
};

// 82D80548 updates retained Biped368 using actual ground-job contact/pose data.
inline void update_position(Vector& position_368, const PositionInput& input) {
    using namespace detail;
    const Vector& up = input.projection_axis_416;
    Vector origin = input.previous_origin_112;
    if (input.use_override_711) {
        origin = input.override_origin_592;
    } else if ((input.contact_flags_176 & 1u) != 0) {
        if (dot3(subtract(input.contact_origin_0, origin), up) > 0.f) origin = input.contact_origin_0;
    }
    if ((input.contact_flags_176 & 2u) != 0) {
        const float contact_height = dot3(subtract(input.contact_origin_96, origin), up);
        const float frame_height = dot3(subtract(input.frame_position_176, origin), up);
        float height = select(contact_height - frame_height, contact_height, frame_height);
        height = select(height - 0.3f, 0.3f, height);
        // 82D80638 ble: unordered takes the update branch.
        if (!(height <= 0.f))
            for (std::size_t i = 0; i < 4; ++i) origin[i] = std::fma(up[i], height, origin[i]);
    }
    const Vector delta = subtract(input.animation_position_272, origin);
    const float projection = dot3(up, delta);
    Vector target{};
    for (std::size_t i = 0; i < 4; ++i) {
        const float planar = delta[i] - up[i] * projection;
        target[i] = std::fma(up[i], 0.95f, origin[i] + planar);
    }
    const Vector step = subtract(target, position_368);
    const float height = dot3(step, up);
    const float lower = select(-0.1f - height, -0.1f, height);
    const float bounded = select(0.1f - lower, lower, 0.1f);
    const float correction = bounded - height;
    for (std::size_t i = 0; i < 4; ++i) position_368[i] = position_368[i] + std::fma(up[i], correction, step[i]);
}
} // namespace position_output

// ================================================================ ground_branch.rs
// Original 82D7D868 branch selector and 82D7E1A8 alternate integration.
namespace ground_branch {
inline constexpr float DT = biped_detail::f32(0x3c888889u);
struct BranchInput {
    Vector movement_velocity_480{};
    Vector output_velocity_512{};
    Vector right_0{};
    Vector position_48{};
    Vector contact_point_96{};
    std::uint32_t contact_flags_176{};
    bool suppressed_317{};
};
// Recomputed Biped709. This selects a ground-controller branch, not a physical state.
inline bool select_alternate(const BranchInput& input) {
    const Vector velocity =
        input.movement_velocity_480[1] > input.output_velocity_512[1] ? input.output_velocity_512 : input.movement_velocity_480;
    if (input.suppressed_317 || (input.contact_flags_176 & 2u) == 0) return false;
    Vector delta{};
    for (std::size_t i = 0; i < 4; ++i) delta[i] = input.contact_point_96[i] - input.position_48[i];
    if (dot3(delta, delta) <= biped_detail::f32(0x3b23d70bu)) return false;
    // Native permuted multiply/subtract computes delta cross right.
    const Vector& right = input.right_0;
    const Vector normal{std::fma(-delta[2], right[1], delta[1] * right[2]), std::fma(-delta[0], right[2], delta[2] * right[0]),
                        std::fma(-delta[1], right[0], delta[0] * right[1]), std::fma(-delta[3], right[3], delta[3] * right[3])};
    const float square = dot3(normal, normal);
    const float inverse = contact_correction::inverse_length(square);
    Vector unit = ZERO;
    if (contact_correction::magnitude(square) > biped_detail::f32(0x358637bdu))
        for (std::size_t i = 0; i < 4; ++i) unit[i] = normal[i] * inverse;
    return dot3(velocity, unit) > 4.f;
}
// 82D7E1A8 writes 480/704/48 and then calls 82D80360. The caller skips 82D80548 and
// cadence on this branch, but still publishes 82D80F48 afterward.
inline void integrate_alternate(Vector& velocity_480, float& speed_704, Vector& position_48, position_output::FrameOutput& output,
                                const Vector& forward_32, const Vector& frame_up_448, const Vector& projection_axis_416) {
    // 830BD330 initializer 82F826B0 stores [0,-9.8,0,0] (82165A10 zero, 822F8B40 C11CCCCD).
    const Vector gravity{0.f, biped_detail::f32(0xc11ccccdu), 0.f, 0.f};
    for (std::size_t i = 0; i < 4; ++i) velocity_480[i] = std::fma(gravity[i], DT, velocity_480[i]);
    speed_704 = contact_correction::magnitude(dot3(velocity_480, velocity_480));
    for (std::size_t i = 0; i < 4; ++i) position_48[i] = std::fma(velocity_480[i], DT, position_48[i]);
    output.update(forward_32, frame_up_448, projection_axis_416, position_48);
}
} // namespace ground_branch

// ================================================================ slide.rs
// Biped special-mode latch 82D7C8E8 and sliding velocity 82D7CC18.
namespace slide {
namespace detail {
inline float select(float test, float positive, float negative) { return test >= 0.f ? positive : negative; }
inline Vector safe_unit(const Vector& vector) {
    const float square = dot3(vector, vector);
    const float inverse = contact_correction::inverse_length(square);
    if (contact_correction::magnitude(square) > biped_detail::f32(0x358637bdu))
        return {vector[0] * inverse, vector[1] * inverse, vector[2] * inverse, vector[3] * inverse};
    return ZERO;
}
// 82C1E170: project against safe unit, subtract the original supplied direction.
inline Vector reject_positive(const Vector& vector, const Vector& direction) {
    const float projection = dot3(vector, safe_unit(direction));
    if (projection > 0.f) {
        Vector out{};
        for (std::size_t i = 0; i < 4; ++i) out[i] = vector[i] - direction[i] * projection;
        return out;
    }
    return vector;
}
} // namespace detail

struct SpecialMode {
    bool enabled_714{};
    float elapsed_788{};
    bool operator==(const SpecialMode&) const = default;
    void update(float move_input_308, std::uint32_t contact_flags_176, float forward_y) {
        if (enabled_714) {
            elapsed_788 += biped_detail::f32(0x3c888889u);
            if (!(move_input_308 >= 0.5f) || (!(elapsed_788 <= 0.5f) && (contact_flags_176 & 0x200u) == 0)) enabled_714 = false;
        } else if (!(elapsed_788 <= 0.f)) {
            if (biped_detail::f32(0x3e19999au) > forward_y) elapsed_788 = 0.f;
        } else if ((contact_flags_176 & 0x200u) != 0) {
            elapsed_788 = 0.f;
            enabled_714 = true;
        }
    }
};

struct Input {
    bool special_mode_714{};
    Vector surface_normal_560{};
    Vector movement_velocity_480{};
    std::optional<Vector> contact_direction_400{};
};

struct Sliding {
    Vector velocity_528{};
    bool active_710{};
    bool operator==(const Sliding&) const = default;
    void update(const Input& input, const PointGraph<8>& slide_vs_slope, const PointGraph<8>& slide_vs_speed) {
        using detail::select;
        // 82D7CC44 returns without changing either retained field in this mode.
        if (input.special_mode_714) return;
        const Vector down{0.f, -1.f, 0.f, 0.f};
        const Vector& normal = input.surface_normal_560;
        const float projection = dot3(normal, down);
        Vector downhill{};
        for (std::size_t i = 0; i < 4; ++i) downhill[i] = down[i] - normal[i] * projection;
        const float tilt = -downhill[1];
        const float lower = select(-tilt, 0.f, tilt);
        const float slope = select(1.f - lower, lower, 1.f);
        Vector uphill = detail::safe_unit(downhill);
        for (float& v : uphill) v = biped_detail::flip_sign_bits(v);
        const float speed = dot3(input.movement_velocity_480, uphill);
        const float factor = -(slide_vs_slope.evaluate(slope) * slide_vs_speed.evaluate(speed));
        // 82F82588 initializes 830BD400 by splatting 822F8B40 (-9.8).
        Vector scaled{};
        for (std::size_t i = 0; i < 4; ++i) scaled[i] = downhill[i] * (biped_detail::f32(0xc11ccccdu) * factor);
        const Vector acceleration = contact_correction::clamp_length(scaled, 5.f);
        for (std::size_t i = 0; i < 4; ++i)
            velocity_528[i] = std::fma(acceleration[i], biped_detail::f32(0x3d4ccccdu), velocity_528[i] * 0.95f);
        const float threshold = biped_detail::f32(0x3c23d70bu);
        if (threshold > dot3(acceleration, acceleration))
            for (float& v : velocity_528) v = v * 0.9f;
        if (input.contact_direction_400) {
            const Vector& direction = *input.contact_direction_400;
            velocity_528 = detail::reject_positive(velocity_528, {-direction[0], -direction[1], -direction[2], -direction[3]});
        }
        active_710 = dot3(velocity_528, velocity_528) > threshold;
    }
};
} // namespace slide

// ================================================================ movement_intent.rs (+ math.rs)
// Biped movement producer 82D7CF50, steering merge 82D7D5A0 and slide 82D7D608.
namespace movement_intent {
namespace math {
inline constexpr float HALF_PI = biped_detail::f32(0x3fc90fdbu);
inline constexpr float EPSILON = biped_detail::f32(0x358637bdu); // 82F826F8 -> 830BD350
inline float select(float test, float yes, float no) { return test >= 0.f ? yes : no; }
inline float clamp(float value, float low, float high) {
    const float lower = select(low - value, low, value);
    return select(high - lower, lower, high);
}
inline float dot(const Vector& a, const Vector& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vector scale(const Vector& a, float s) { return {a[0] * s, a[1] * s, a[2] * s, a[3] * s}; }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector madd(const Vector& a, float s, const Vector& b) {
    return {std::fma(a[0], s, b[0]), std::fma(a[1], s, b[1]), std::fma(a[2], s, b[2]), std::fma(a[3], s, b[3])};
}
inline float inverse_squared(float value, int refinements) {
    float r = rsqrt_estimate(value);
    for (int i = 0; i < refinements; ++i) {
        const float error = std::fma(-value, r * r, 1.f);
        r = std::fma(r * 0.5f, error, r);
    }
    return r;
}
inline float length(const Vector& v) {
    const float squared = dot(v, v);
    const float value = squared * inverse_squared(squared, 2);
    return squared == 0.f ? 0.f : value;
}
inline Vector normalize_or(const Vector& v, const Vector& fallback) {
    const float squared = dot(v, v);
    const float r = inverse_squared(squared, 2);
    const float len = squared == 0.f ? 0.f : squared * r;
    return len > EPSILON ? scale(v, r) : fallback;
}
// 8269A4F0 permute [x,zero,x,x], then vrlimi mask 2 restores Z. W is X, not zero.
inline Vector horizontal(const Vector& v) { return normalize_or({v[0], 0.f, v[2], v[0]}, ZERO); }
inline float wrap_angle(float angle) {
    const float turns = angle * biped_detail::f32(0x3e22f983u);
    const float fraction = turns - std::floor(turns);
    return (fraction - (fraction > 0.5f ? 1.f : 0.f)) * biped_detail::f32(0x40c90fdbu);
}
inline float signed_angle(const Vector& a_in, const Vector& b_in, const Vector& axis) {
    const float aa = dot(a_in, a_in);
    const float bb = dot(b_in, b_in);
    const float threshold = biped_detail::f32(0x38d1b717u);
    if (!(aa > threshold && bb > threshold)) return 0.f;
    const Vector a = scale(a_in, inverse_squared(aa, 1));
    const Vector b = scale(b_in, inverse_squared(bb, 1));
    const float angle = biped_detail::acos(std::fmin(std::fmax(dot(a, b), -1.f), 1.f));
    const Vector cross{std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
                       std::fma(-a[3], b[3], a[3] * b[3])};
    return dot(cross, axis) < 0.f ? biped_detail::f32(0x40c90fdbu) - angle : angle;
}
inline float projected_angle(const Vector& a, const Vector& b, const Vector& axis) {
    if (!(dot(a, a) * dot(b, b) > biped_detail::f32(0x37800000u))) return 0.f;
    return signed_angle(sub(a, scale(axis, dot(axis, a))), sub(b, scale(axis, dot(axis, b))), axis);
}
} // namespace math

struct Settings {
    PointGraph<4> sprint_speed;  // Biped320 <- physics_biped 350, x+16/y+32
    PointGraph<16> normal_speed; // Biped5D0 <- physics_biped 90, x+16/y+80
    PointGraph<8> sprint_blend;  // Biped3F0 <- physics_biped 1C0, x+16/y+48; header+8 is cap
    float sprint_time_cap{};
    PointGraph<8> slide_steering; // Biped440 <- physics_biped 300, x+16/y+48
    // ==== Realistic Mod ==== HOST (Krinsher's on-foot tunables, the player's settings only; stock = TU3): sprint without the button
    // ("Infinite Sprint"), the stride's settle rate on a stop (BipedPhase::stop's x5, "Stops Running"), x the walk -> run and run -> sprint
    // speed thresholds ("Start jogging speed", "Stops Running Fast")
    bool host_always_sprint = false;
    float host_stop_rate = 5.f;
    std::array<float, 2> host_thresholds{1.f, 1.f};
};

struct Input {
    std::uint32_t flags{};      // input176
    bool suppress_minimum{};    // input318
    float magnitude{};          // input308
    float steering{};           // input312
    bool sprint_pressed{};      // input316
    bool edge_active{};         // input353; also disables sprint
    bool ignore_obstacle{};     // input432
    Vector direction{};         // input256
    Vector edge_tangent{};      // input400
    Vector edge_point{};        // input416
    Vector right{};             // Biped0
    Vector up{};                // Biped16
    Vector forward{};           // Biped32
    Vector position{};          // Biped48
    bool obstacle{};            // Biped708
    Vector obstacle_normal{};   // Biped400
    bool sliding{};             // Biped710
    Vector slide_velocity{};    // Biped528
};

// Retained outputs and timers; native Reset 82D7B1C0 initializes these to zero.
struct State {
    float speed{};             // 756
    float steering{};          // 760
    float sprint_time{};       // 764
    float sprint_grace{};      // 768
    float secondary_speed{};   // 776
    float original_steering{}; // 780
    bool obstacle_centered{};  // 712
    bool edge_aligned{};       // 713
    Vector edge_target{};      // 672
    bool operator==(const State&) const = default;

    void update(const Settings& settings, const Input& input);
    // 82D7D5A0: opposite signs replace; same signs retain larger magnitude.
    void merge_steering(float correction) {
        using math::select;
        if (!(steering * correction >= 0.f)) {
            steering = correction;
        } else {
            const float sign = correction <= 0.f ? -1.f : 1.f;
            const float old = steering * sign;
            const float next = correction * sign;
            steering = select(old - next, old, next) * sign;
        }
    }
    void apply_slide(const Settings& settings, const Input& input);
};

// Once per original physical tick; source uses literal 1/60, not graph dt.
inline void State::update(const Settings& settings, const Input& input) {
    using namespace math;
    const float minimum = (!input.suppress_minimum && (input.flags & 8u) != 0) ? 0.5f : 0.f;
    const float magnitude = select(minimum - input.magnitude, minimum, input.magnitude);
    const float dt = biped_detail::f32(0x3c888889u);
    sprint_grace = input.sprint_pressed ? biped_detail::f32(0x3e99999au) : sprint_grace - dt;
    const bool sprint = (sprint_grace > 0.f || input.sprint_pressed || settings.host_always_sprint) && !input.edge_active; // (==== Realistic Mod ==== host_always_sprint)
    sprint_time = clamp(sprint_time + (sprint ? dt : -dt), 0.f, settings.sprint_time_cap);
    const float fast = settings.sprint_speed.evaluate(magnitude);
    const float normal = settings.normal_speed.evaluate(magnitude);
    const float blend = sprint ? settings.sprint_blend.evaluate(sprint_time) : 0.f;
    speed = std::fma(1.f - blend, normal, blend * fast);
    secondary_speed = 0.f;
    steering = input.steering;
    original_steering = input.steering;
    edge_aligned = false;
    const Vector world_up{0.f, 1.f, 0.f, 0.f};
    if (input.obstacle && !input.ignore_obstacle && !(speed <= 0.f)) {
        const Vector opposite = biped_detail::times_minus_one(input.obstacle_normal);
        const float desired = wrap_angle(signed_angle(opposite, input.direction, world_up));
        const float degrees = obstacle_centered ? 55.f : 25.f;
        obstacle_centered = degrees * biped_detail::f32(0x3c8efa35u) > std::fabs(desired);
        const float facing = wrap_angle(signed_angle(opposite, input.forward, world_up));
        if (!(std::fabs(facing) >= HALF_PI)) {
            const float correction = obstacle_centered
                                         ? (facing * biped_detail::f32(0xbf22f983u)) * 0.5f
                                         : std::fma(-facing, biped_detail::f32(0x3f22f983u), desired <= 0.f ? -1.f : 1.f) * 0.5f;
            merge_steering(clamp(correction, -1.f, 1.f));
            if (obstacle_centered) speed = 0.f;
        }
    } else {
        obstacle_centered = false;
        if (input.sliding) {
            apply_slide(settings, input);
        } else if (input.edge_active && !(speed <= 0.f)) {
            const Vector direction = input.magnitude == 0.f ? input.forward : input.direction;
            const Vector tangent = dot(input.edge_tangent, direction) >= 0.f ? input.edge_tangent : biped_detail::times_minus_one(input.edge_tangent);
            edge_target = madd(tangent, 0.5f, input.edge_point);
            const Vector delta = sub(edge_target, input.position);
            if (!(dot(horizontal(direction), horizontal(delta)) <= biped_detail::f32(0x3f666666u))) {
                edge_aligned = true;
                const Vector normalized = normalize_or(delta, input.forward);
                steering = clamp(dot(normalized, input.right) * 0.5f, -1.f, 1.f);
            }
        }
    }
}

inline void State::apply_slide(const Settings& settings, const Input& input) {
    using namespace math;
    const float angle = wrap_angle(projected_angle(input.slide_velocity, input.forward, input.up));
    const float original = steering;
    speed = (1.f - std::fabs(original)) * speed;
    const float sign = select(angle, 1.f, -1.f);
    if (!(original * sign <= 0.f)) {
        const float limit = 45.f * biped_detail::f32(0x3c8efa35u);
        const float weight = std::fma(-angle, sign, limit) / limit;
        steering = clamp(weight, 0.f, 1.f) * original;
    }
    const float correction = settings.slide_steering.evaluate(sign * (angle * biped_detail::f32(0x3ea2f983u)));
    steering = clamp(std::fma(-correction, sign, steering), -1.f, 1.f);
    if (!(std::fabs(angle) >= HALF_PI)) speed += length(input.slide_velocity);
}
} // namespace movement_intent

// ================================================================ movement_velocity.rs (+ math.rs)
// Original Biped velocity/turn producer 82D7D9B0.
namespace movement_velocity {
namespace math {
inline float select(float test, float yes, float no) { return test >= 0.f ? yes : no; }
inline float clamp(float value, float low, float high) {
    const float lower = select(low - value, low, value);
    return select(high - lower, lower, high);
}
inline float dot(const Vector& a, const Vector& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vector scale(const Vector& a, float s) { return {a[0] * s, a[1] * s, a[2] * s, a[3] * s}; }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector madd(const Vector& a, float s, const Vector& b) {
    return {std::fma(a[0], s, b[0]), std::fma(a[1], s, b[1]), std::fma(a[2], s, b[2]), std::fma(a[3], s, b[3])};
}
// Subnormal squared lengths are exponent-normalized before the recovered refinements
// (rsqrt(x * 2^24) * 2^12 = rsqrt(x)); normal inputs keep the plain path.
inline float inverse_squared(float value) {
    float rescale = 1.f;
    if (value > 0.f && std::fpclassify(value) == FP_SUBNORMAL) {
        value = value * 16777216.f;
        rescale = 4096.f;
    }
    float r = rsqrt_estimate(value);
    for (int i = 0; i < 2; ++i) {
        const float error = std::fma(-value, r * r, 1.f);
        r = std::fma(r * 0.5f, error, r);
    }
    return r * rescale;
}
inline float length(const Vector& v) {
    const float squared = dot(v, v);
    const float value = squared * inverse_squared(squared);
    return squared == 0.f ? 0.f : value;
}
inline Vector normalize_or(const Vector& v, const Vector& fallback) {
    const float squared = dot(v, v);
    const float r = inverse_squared(squared);
    const float magnitude = squared == 0.f ? 0.f : squared * r;
    return magnitude > biped_detail::f32(0x358637bdu) ? scale(v, r) : fallback;
}
// 82BD41B0 delta bound.
inline Vector limit_delta(const Vector& target, const Vector& current, float maximum) {
    const Vector delta = sub(target, current);
    const float magnitude = length(delta);
    return maximum >= magnitude ? target : madd(delta, maximum / magnitude, current);
}
// 82C1E170: native subtracts the original direction, NOT the normalized direction.
inline Vector remove_positive(const Vector& value, const Vector& direction) {
    const float projection = dot(value, normalize_or(direction, ZERO));
    return projection > 0.f ? sub(value, scale(direction, projection)) : value;
}
} // namespace math

struct Settings {
    PointGraph<8> slope_speed_scalar;  // Biped0x490 <- layout 0x2B0 Hash_31309236050A8F09
    PointGraph<8> slope_mode_speed;    // Biped0x4E0 <- attribute Hash_CE45C724B30F9134
    PointGraph<8> turn_vs_speed;       // Biped0x530 <- layout 0x120 TurnVsSpeed
    PointGraph<8> turn_delta_vs_speed; // Biped0x580 <- layout 0x170 TurnDeltaVsSpeed
};

struct Input {
    Vector forward{};          // Biped32
    Vector right{};            // Biped0
    Vector plane_normal{};     // Biped544
    float desired_speed{};     // Biped756
    float steering{};          // Biped760
    bool slope_mode{};         // Biped714
    bool obstacle{};           // Biped708
    Vector obstacle_normal{};  // Biped400
    float override_gate{};     // input296
    float override_duration{}; // input300
    Vector override_velocity{}; // input240
    std::uint32_t flags{};     // input176
};

// Actual Biped fields, decimal offsets. Reset 82D7B1C0 sets timer=-1, others 0.
struct State {
    Vector velocity{};          // 480
    float turn{};               // 688
    float forward_delta{};      // 692
    float right_delta{};        // 696
    float speed{};              // 704
    float override_remaining{-1.f}; // 772
    bool operator==(const State&) const = default;

    void update(const Settings& settings, const Input& input) {
        using namespace math;
        const float dt = biped_detail::f32(0x3c888889u);
        const float radians = biped_detail::f32(0x3c8efa35u);
        const Vector projected = sub(input.forward, scale(input.plane_normal, dot(input.forward, input.plane_normal)));
        const Vector direction = normalize_or(projected, input.forward);
        // 82D7DB08..DB94 inlines the same recovered asin polynomial.
        const float slope_degrees = biped_detail::asin(direction[1]) * biped_detail::f32(0x42652ee1u);
        float target_speed;
        if (input.slope_mode) {
            target_speed = settings.slope_mode_speed.evaluate(std::fabs(slope_degrees));
        } else {
            float target = settings.slope_speed_scalar.evaluate(slope_degrees) * input.desired_speed;
            if (!(input.desired_speed <= 0.5f) && !(target >= speed)) {
                const float gravity_delta =
                    velocity[1] > 0.f ? (biped_detail::f32(0xc11ccccdu) * dt) * select(-direction[1], 0.f, direction[1]) : 0.f;
                const float delta = target - speed;
                const float limited_delta = select(delta - -2.f, delta, -2.f) * dt;
                target = speed + select(gravity_delta - limited_delta, limited_delta, gravity_delta);
            }
            target_speed = target;
        }
        const Vector original = velocity;
        Vector target = madd(original, 0.f, scale(direction, target_speed));
        const float turn_error = std::fma(settings.turn_vs_speed.evaluate(speed) * input.steering, radians, -turn);
        float maximum_delta = input.slope_mode ? 0.5f : biped_detail::f32(0x3e4ccccdu);
        if (!(input.override_gate < 0.f) && !input.slope_mode) {
            const bool first = override_remaining < 0.f;
            if (first) override_remaining = input.override_duration;
            const float ratio =
                input.override_duration < biped_detail::f32(0x3a83126fu) ? 0.f : override_remaining / input.override_duration;
            const float amount = ratio * 1.25f;
            float blend = select(1.f - amount, amount, 1.f);
            if (!first && !(length(input.override_velocity) <= length(original) * biped_detail::f32(0x3f8ccccdu)))
                blend = select(blend - 0.5f, 0.5f, blend);
            target = madd(original, blend, scale(input.override_velocity, 1.f - blend));
            maximum_delta = 100.f;
            if ((input.flags & 8u) != 0) {
                const float target_length = length(target);
                if (!(target_length >= biped_detail::f32(0x3c23d70au))) target = scale(direction, 1.f);
                else if (!(target_length >= 1.f)) target = scale(target, 1.f / target_length);
            }
            const float remaining = override_remaining - dt;
            override_remaining = select(-remaining, 0.f, remaining);
        } else {
            override_remaining = -1.f;
        }
        const float turn_delta = settings.turn_delta_vs_speed.evaluate(speed) * radians;
        Vector limited = limit_delta(target, original, maximum_delta);
        turn += clamp(turn_error, -turn_delta, turn_delta);
        if (input.obstacle) {
            const Vector opposite = biped_detail::times_minus_one(input.obstacle_normal);
            target = remove_positive(target, opposite);
            limited = remove_positive(limited, opposite);
        }
        right_delta = dot(sub(limited, original), input.right);
        forward_delta = dot(sub(target, original), input.forward);
        velocity = limited;
        speed = length(limited);
    }
};
} // namespace movement_velocity

// ================================================================ surface_frame.rs (+ math.rs)
// Original Biped 82D7E2A8 surface normal and 82D7E840 spring/lean stages.
namespace surface_frame {
namespace math {
inline float select(float test, float yes, float no) { return test >= 0.f ? yes : no; }
inline float clamp(float v, float low, float high) {
    v = select(low - v, low, v);
    return select(high - v, v, high);
}
inline float dot(const Vector& a, const Vector& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vector scale(const Vector& v, float s) { return {v[0] * s, v[1] * s, v[2] * s, v[3] * s}; }
inline Vector add(const Vector& a, const Vector& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]}; }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector madd(const Vector& a, float s, const Vector& b) {
    return {std::fma(a[0], s, b[0]), std::fma(a[1], s, b[1]), std::fma(a[2], s, b[2]), std::fma(a[3], s, b[3])};
}
// vpermwi 0x63 preserves lane w; its fused subtraction is retained too.
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
            std::fma(-a[3], b[3], a[3] * b[3])};
}
inline float inverse(float value, int steps) {
    float r = rsqrt_estimate(value);
    for (int i = 0; i < steps; ++i) {
        const float e = std::fma(-value, r * r, 1.f);
        r = std::fma(r * 0.5f, e, r);
    }
    return r;
}
inline float square_root(float value) {
    const float result = value * inverse(value, 2);
    return value == 0.f ? 0.f : result;
}
inline float length(const Vector& v) { return square_root(dot(v, v)); }
inline Vector normalize_or(const Vector& v, const Vector& fallback) {
    const float sq = dot(v, v);
    const float r = inverse(sq, 2);
    const float len = sq == 0.f ? 0.f : sq * r;
    return len > biped_detail::f32(0x358637bdu) ? scale(v, r) : fallback;
}
inline float unsigned_angle(const Vector& a, const Vector& b) {
    const float aa = dot(a, a);
    const float bb = dot(b, b);
    const float gate = biped_detail::f32(0x38d1b717u);
    if (!(aa > gate && bb > gate)) return 0.f;
    return biped_detail::acos(std::fmin(std::fmax(dot(scale(a, inverse(aa, 1)), scale(b, inverse(bb, 1))), -1.f), 1.f));
}
inline float wrap_angle(float a) {
    const float t = a * biped_detail::f32(0x3e22f983u);
    const float f = t - std::floor(t);
    return (f - (f > 0.5f ? 1.f : 0.f)) * biped_detail::f32(0x40c90fdbu);
}
inline Vector clamp_axis(const Vector& value, const Vector& axis, float low, float high) {
    const float projection = dot(value, axis);
    return madd(axis, clamp(projection, low, high), sub(value, scale(axis, projection)));
}
// 82BD3E78 returns the original target when close or cross-axis degenerate.
inline Vector clamp_angle(const Vector& target, const Vector& reference_vector, float limit) {
    const Vector a = normalize_or(target, ZERO);
    const Vector b = normalize_or(reference_vector, ZERO);
    const Vector axis = cross(a, b);
    const float angle = biped_detail::acos(std::fmin(std::fmax(dot(a, b), -1.f), 1.f));
    const float turns = std::floor(std::fma(angle, biped_detail::f32(0x3e22f983u), 0.5f));
    const float wrapped = std::fma(-turns, biped_detail::f32(0x40c90fdbu), angle);
    if (std::fabs(wrapped) < limit || biped_detail::f32(0x37800000u) > dot(axis, axis)) return target;
    const Vector unit = scale(axis, inverse(dot(axis, axis), 2));
    const auto [sin, cos] = biped_detail::sin_cos(-limit * 0.5f);
    Vector q = scale(unit, sin);
    q[3] = cos;
    const Vector first = cross(q, reference_vector);
    const Vector middle = madd(reference_vector, cos, first);
    const Vector rotated = madd(cross(q, middle), 2.f, reference_vector);
    return scale(rotated, length(target));
}
} // namespace math

struct SurfaceInput {
    std::uint32_t flags{}; // input176
    Vector normal{};       // input16
    Vector origin{};       // input0
    Vector edge_point{};   // input128
    Vector edge_normal{};  // input144
};
struct SpringInput {
    Vector velocity{};       // Biped480
    Vector up{};             // Biped16
    Vector right{};          // Biped0
    Vector forward{};        // Biped32
    Vector spring_right{};   // Biped128
    Vector spring_forward{}; // Biped160
    float right_delta{};     // Biped696
    float forward_delta{};   // Biped692
    bool suppress_lean{};    // input317
};

struct State {
    Vector surface_normal{UP}; // 544
    Vector source_normal{UP};  // 560
    Vector spring_normal{UP};  // 416
    Vector spring_delta{};     // 432
    Vector final_up{UP};       // 448
    Vector lean{};             // 464
    bool operator==(const State&) const = default;

    void update_surface(const SurfaceInput& input) {
        using namespace math;
        if ((input.flags & 1u) == 0) return;
        source_normal = input.normal;
        Vector target = input.normal;
        if ((input.flags & 4u) != 0) {
            const Vector delta = sub(input.edge_point, input.origin);
            const Vector right = normalize_or(cross(UP, delta), ZERO);
            const Vector candidate = normalize_or(cross(delta, right), input.normal);
            const float limit = 45.f * biped_detail::f32(0x3c8efa35u);
            const Vector first = clamp_angle(candidate, input.normal, limit);
            const Vector second = clamp_angle(input.edge_normal, input.normal, limit);
            const Vector lateral = scale(right, dot(right, input.normal));
            target = normalize_or(sub(input.normal, lateral), UP);
            if (first[1] > target[1]) target = first;
            if (second[1] > target[1]) target = second;
            const float remaining = clamp(1.f - dot(lateral, lateral), 0.f, 1.f);
            target = madd(target, square_root(remaining), lateral);
        }
        const float angle = std::fabs(wrap_angle(unsigned_angle(surface_normal, target)));
        if (angle < biped_detail::f32(0x3f490fdbu) || target[1] > biped_detail::f32(0x3f35c28fu))
            surface_normal = normalize_or(madd(surface_normal, 0.5f, scale(target, 0.5f)), surface_normal);
    }

    void update_spring(const SpringInput& input) {
        using namespace math;
        const float blend = clamp(length(input.velocity) * 0.125f, 0.f, 1.f);
        const Vector candidate = madd(surface_normal, blend, scale(UP, 1.f - blend));
        const Vector limited = clamp_angle(candidate, surface_normal, 36.f * biped_detail::f32(0x3c8efa35u));
        const Vector target = normalize_or(limited, input.up);
        Vector desired_delta = scale(sub(target, spring_normal), biped_detail::f32(0x3e4ccccdu));
        desired_delta = clamp_axis(desired_delta, input.spring_right, biped_detail::f32(0xbccccccdu), biped_detail::f32(0x3ccccccdu));
        Vector acceleration = sub(desired_delta, spring_delta);
        acceleration = clamp_axis(acceleration, input.spring_right, biped_detail::f32(0xbbc49ba6u), biped_detail::f32(0x3bc49ba6u));
        acceleration = clamp_axis(acceleration, input.spring_forward, biped_detail::f32(0xbd4ccccdu), biped_detail::f32(0x3d4ccccdu));
        spring_delta = add(spring_delta, acceleration);
        spring_normal = normalize_or(add(spring_normal, spring_delta), spring_normal);
        const Vector lean_target = input.suppress_lean
                                       ? ZERO
                                       : madd(input.forward, input.forward_delta * biped_detail::f32(0x3d23d70au),
                                              scale(input.right, input.right_delta * biped_detail::f32(0x3f333333u)));
        lean = madd(lean_target, biped_detail::f32(0x3d4ccccdu), scale(lean, biped_detail::f32(0x3f733333u)));
        final_up = normalize_or(add(lean, spring_normal), spring_normal);
    }
};
} // namespace surface_frame

// ================================================================ ground_motion.rs (+ submodules)
// Original TU3 Biped movement 82D7EDC8 and leaves 800C0 / 80EB0 / 80CE0.
namespace ground_motion {
namespace math {
inline constexpr float DT = biped_detail::f32(0x3c888889u);
inline constexpr float RATE = biped_detail::f32(0x426fffffu);
inline constexpr float EPSILON = biped_detail::f32(0x3a83126fu);
inline constexpr float NORMAL_EPSILON = biped_detail::f32(0x358637bdu);
inline Vector add(const Vector& a, const Vector& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]}; }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector scale(const Vector& a, float b) { return {a[0] * b, a[1] * b, a[2] * b, a[3] * b}; }
inline Vector madd(const Vector& a, float b, const Vector& c) {
    return {std::fma(a[0], b, c[0]), std::fma(a[1], b, c[1]), std::fma(a[2], b, c[2]), std::fma(a[3], b, c[3])};
}
inline float dot(const Vector& a, const Vector& b) { return (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2]; }
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
            std::fma(-a[3], b[3], a[3] * b[3])};
}
inline float inverse_sqrt(float q) {
    float r = 1.f / std::sqrt(q);
    for (int i = 0; i < 2; ++i) {
        const float square = r * r;
        const float half = r * 0.5f;
        r = std::fma(half, std::fma(-q, square, 1.f), r);
    }
    return r;
}
inline float reciprocal(float d) {
    float r = 1.f / d;
    for (int i = 0; i < 2; ++i) r = std::fma(r, std::fma(-d, r, 1.f), r);
    return r;
}
inline float length(const Vector& v) {
    const float q = dot(v, v);
    const float x = q * inverse_sqrt(q);
    return q == 0.f ? 0.f : x;
}
inline Vector normalize(const Vector& v) { return scale(v, inverse_sqrt(dot(v, v))); }
inline Vector normalize_safe(const Vector& v, const Vector& fallback) {
    const float q = dot(v, v);
    const float r = inverse_sqrt(q);
    const Vector n = scale(v, r);
    const float len = q == 0.f ? 0.f : q * r;
    return len > NORMAL_EPSILON ? n : fallback;
}
inline float select(float test, float positive, float negative) { return test >= 0.f ? positive : negative; }
inline float clamp_signed(float v) {
    const float low = select(-1.f - v, -1.f, v);
    return select(1.f - low, low, 1.f);
}
inline Vector transform_vector(const Vector& v, const Frame& f) { return madd(f[2], v[2], madd(f[1], v[1], scale(f[0], v[0]))); }
inline Vector transform_point(const Vector& v, const Frame& f) { return madd(f[2], v[2], madd(f[1], v[1], madd(f[0], v[0], f[3]))); }
inline Frame compose(const Frame& a, const Frame& b) {
    return {transform_vector(a[0], b), transform_vector(a[1], b), transform_vector(a[2], b), transform_point(a[3], b)};
}
inline Frame inverse_rigid(const Frame& f) { return biped_detail::inverse_rigid(f); }
// 82D7FEE0..FFCC XYZ Rodrigues rotation, using the host's geometric W=0 representation.
inline Vector rotate(const Vector& v, const Vector& axis, float angle) {
    const float x = axis[0], y = axis[1], z = axis[2];
    const auto [s, c] = biped_detail::sin_cos(angle);
    const float t = 1.f - c;
    const float tx = t * x, ty = t * y, tz = t * z;
    const float sx = s * x, sy = s * y, sz = s * z;
    const float xx = std::fma(tx, x, c);
    const float yx = ty * x - sz;
    const float zx = std::fma(tz, x, sy);
    const Frame columns{{{xx, std::fma(tx, y, sz), tx * z - sy, 0.f},
                         {yx, std::fma(ty, y, c), std::fma(ty, z, sx), 0.f},
                         {zx, tz * y - sx, std::fma(tz, z, c), 0.f},
                         ZERO}};
    return transform_vector(v, columns);
}
// Original 82BD3E78, independently checked against its full raw body.
inline Vector limit_angle(const Vector& target, const Vector& from, float maximum) {
    const Vector a = normalize_safe(target, ZERO);
    const Vector b = normalize_safe(from, ZERO);
    const Vector axis = cross(a, b);
    const float cosine = std::fmin(std::fmax(dot(a, b), -1.f), 1.f);
    const float angle = biped_detail::acos(cosine);
    const float tau = biped_detail::f32(0x40c90fdbu);
    const float turns = std::floor(std::fma(angle, biped_detail::f32(0x3e22f983u), 0.5f));
    const float closest = std::fma(-turns, tau, angle);
    if (std::fabs(closest) < maximum || dot(axis, axis) < biped_detail::f32(0x37800000u)) return target;
    const Vector unit = normalize(axis);
    const auto [s, c] = biped_detail::sin_cos(-maximum * 0.5f);
    Vector q = scale(unit, s);
    q[3] = c; // 82BD4130 vrlimi inserts cosine in the quaternion W lane.
    const Vector first = cross(q, from);
    const Vector intermediate = madd(from, c, first);
    const Vector second = cross(q, intermediate);
    return scale(madd(second, 2.f, from), length(target));
}
} // namespace math

// Only fields written by this stage (integrated into the one Biped owner).
struct GroundMotionState {
    Frame frame_0{};
    Frame published_frame_64{};
    Frame previous_support_frame_192{};
    Vector support_velocity_256{};
    Vector predicted_support_velocity_272{};
    Vector previous_support_velocity_288{};
    Vector support_acceleration_304{};
    Vector filtered_local_acceleration_320{};
    float support_yaw_336{};
    float previous_support_yaw_340{};
    float predicted_support_yaw_344{};
    float support_speed_348{};
    std::uint32_t support_id_352{};
    Vector velocity_480{};
    Vector correction_576{};
    Frame target_frame_608{};
    float angular_velocity_688{};
    float speed_704{};
    bool correction_enabled_711{};
    bool support_velocity_removed_715{};
    float target_scale_784{};
    bool operator==(const GroundMotionState&) const = default;
};

// Actual job values and external-controller fields, never query placeholders.
struct GroundMotionInput {
    Vector contact_position_0{};
    Frame contact_frame_32{};
    Vector contact_target_96{};
    Vector contact_normal_112{};
    std::uint32_t contact_flags_176{};
    std::uint32_t contact_id_180{};
    Vector animation_motion_224{};
    Vector animation_motion_240{};
    float requested_duration_288{};
    bool mirrored_292{};
    bool animation_directed_304{};
    bool target_frame_present_352{};
    Frame target_frame_368{};
    Frame reference_frame_128{};       // externally produced Biped frame 128..176
    Vector contact_displacement_384{}; // contact correction producer 384
    Vector velocity_addition_528{};
    Vector desired_up_544{};
    Vector correction_target_592{};
    Vector obstacle_target_672{};
    bool obstacle_enabled_713{};
};

// ground_motion/support.rs: 82D7EEAC..F454 moving support history and 800C0 output filtering.
namespace support {
// 82D800C0: reference-frame local acceleration, mirrored X/Z, cap then filter.
inline void filter(GroundMotionState& s, const GroundMotionInput& i) {
    using namespace math;
    const Frame& f = i.reference_frame_128;
    const Frame columns{{{f[0][0], f[1][0], f[2][0], 0.f}, {f[0][1], f[1][1], f[2][1], 0.f}, {f[0][2], f[1][2], f[2][2], 0.f}, ZERO}};
    Vector local = transform_vector(s.support_acceleration_304, columns);
    local[1] = 0.f;
    if (i.mirrored_292) {
        local[0] = -local[0]; // Rust `*= -1.0` (see biped_detail::times_minus_one)
        local[2] = -local[2];
    }
    Vector request = scale(local, biped_detail::f32(0x3ccccccdu));
    const float magnitude = length(request);
    if (!(magnitude <= 1.f)) request = scale(request, 1.f / magnitude);
    s.filtered_local_acceleration_320 =
        madd(request, biped_detail::f32(0x3d23d70au), scale(s.filtered_local_acceleration_320, biped_detail::f32(0x3f75c28fu)));
    const float speed = length({s.support_velocity_256[0], 0.f, s.support_velocity_256[2], s.support_velocity_256[0]}) *
                        biped_detail::f32(0x3d4ccccdu);
    const float nonnegative = select(-speed, 0.f, speed);
    s.support_speed_348 = select(1.f - nonnegative, nonnegative, 1.f);
}
inline Frame update(GroundMotionState& s, const GroundMotionInput& i) {
    using namespace math;
    Frame delta = IDENTITY;
    if ((i.contact_flags_176 & 1u) == 0) return delta;
    if (s.support_id_352 != i.contact_id_180) {
        if (s.support_velocity_removed_715) {
            s.velocity_480 = add(s.velocity_480, s.predicted_support_velocity_272);
            s.speed_704 = length(s.velocity_480);
        }
        s.support_yaw_336 = 0.f;
        s.previous_support_yaw_340 = 0.f;
        s.predicted_support_yaw_344 = 0.f;
        s.support_acceleration_304 = ZERO;
        s.predicted_support_velocity_272 = ZERO;
        s.support_velocity_256 = ZERO;
        s.support_id_352 = i.contact_id_180;
        s.support_velocity_removed_715 = false;
    } else {
        delta = compose(inverse_rigid(s.previous_support_frame_192), i.contact_frame_32);
        const Vector moved = transform_point(s.frame_0[3], delta);
        Vector velocity = scale(sub(moved, s.frame_0[3]), reciprocal(DT));
        // Host geometric W=0 convention (see math::rotate); the reference zeroes this lane.
        velocity[3] = 0.f;
        const Vector acceleration = madd(sub(velocity, s.support_velocity_256), reciprocal(DT), s.support_acceleration_304);
        s.support_acceleration_304 = scale(acceleration, biped_detail::f32(0x3f733333u));
        s.support_velocity_256 = velocity;
        s.predicted_support_velocity_272 = add(velocity, sub(velocity, s.previous_support_velocity_288));
        s.previous_support_velocity_288 = velocity;
        const Vector rotated = transform_vector(s.frame_0[2], delta);
        const Vector flat = sub(rotated, scale(UP, dot(rotated, UP)));
        const Vector direction = normalize_safe(flat, ZERO);
        const float sine = clamp_signed(dot(cross(s.frame_0[2], direction), UP));
        const float yaw = biped_detail::asin(sine) * RATE;
        s.support_yaw_336 = yaw;
        s.predicted_support_yaw_344 = std::fma(yaw, 2.f, -s.previous_support_yaw_340);
        s.previous_support_yaw_340 = yaw;
        if (dot(s.predicted_support_velocity_272, s.predicted_support_velocity_272) > EPSILON && !s.support_velocity_removed_715) {
            const Vector& p = s.predicted_support_velocity_272;
            s.velocity_480 = add(s.velocity_480, Vector{-p[0], -p[1], -p[2], -p[3]});
            s.support_velocity_removed_715 = true;
            s.speed_704 = length(s.velocity_480);
        }
    }
    filter(s, i);
    s.previous_support_frame_192 = i.contact_frame_32;
    return delta;
}
} // namespace support

// ground_motion/approach.rs: 82D7F458..FDD0 animation-directed movement and ground/obstacle approach.
namespace approach {
// 82D80EB0. No state change when the job has no target frame.
inline void refresh_target(GroundMotionState& s, const GroundMotionInput& i) {
    if (i.target_frame_present_352) {
        s.target_frame_608 = i.target_frame_368;
        s.target_frame_608[3] = math::madd(i.target_frame_368[0], biped_detail::f32(0x3e4ccccdu), i.target_frame_368[3]);
    }
}
inline Vector height_adjustment(const GroundMotionState& s, const GroundMotionInput& i, const Vector& position) {
    using namespace math;
    return scale(s.frame_0[1], dot(sub(i.contact_position_0, position), s.frame_0[1]) * biped_detail::f32(0x3d4ccccdu));
}
inline std::pair<Vector, Vector> calculate(GroundMotionState& s, const GroundMotionInput& i, const Vector& position, const Frame& delta) {
    using namespace math;
    Vector step = scale(s.velocity_480, DT);
    Vector height = ZERO;
    if (i.animation_directed_304) {
        const float animation_speed = length(i.animation_motion_224);
        const bool stationary = animation_speed < EPSILON;
        Vector difference = sub(s.target_frame_608[3], position);
        float distance = length(difference);
        if (!(s.target_scale_784 >= 0.f)) {
            refresh_target(s, i);
            difference = sub(s.target_frame_608[3], position);
            distance = length(difference);
            s.target_scale_784 = distance / (stationary ? i.requested_duration_288 : animation_speed);
        }
        step = ZERO;
        if (!(distance <= EPSILON)) {
            float step_length = s.target_scale_784 * DT;
            if (!stationary) step_length = length(i.animation_motion_240) * step_length;
            step = scale(scale(difference, reciprocal(distance)), step_length);
        }
        const float sine = clamp_signed(dot(cross(s.target_frame_608[0], s.frame_0[2]), s.frame_0[1]));
        const float angle = biped_detail::asin(sine);
        const float denominator = stationary ? i.requested_duration_288 * s.target_scale_784 : s.target_scale_784 * animation_speed;
        s.angular_velocity_688 = 0.f;
        if (!(denominator <= EPSILON)) s.angular_velocity_688 = ((1.f - distance / denominator) * angle) * RATE;
        s.target_frame_608 = compose(s.target_frame_608, delta);
        return {step, height};
    }
    s.target_scale_784 = -1.f;
    refresh_target(s, i);
    if ((i.contact_flags_176 & 2u) == 0 && !i.obstacle_enabled_713) {
        if ((i.contact_flags_176 & 1u) != 0) height = height_adjustment(s, i, position);
        return {step, height};
    }
    Vector target;
    if (i.obstacle_enabled_713) {
        target = i.obstacle_target_672;
    } else {
        const Vector side = normalize_safe(cross(UP, s.frame_0[2]), s.frame_0[0]);
        const Vector point = s.correction_enabled_711 ? i.correction_target_592 : i.contact_target_96;
        target = sub(point, scale(side, dot(sub(point, position), side)));
    }
    const Vector difference0 = sub(target, position);
    if (dot(difference0, difference0) < biped_detail::f32(0x37800000u) || !(dot(difference0, s.velocity_480) >= -0.5f)) {
        const Vector predicted = madd(scale(s.velocity_480, DT), 2.f, position);
        target = {predicted[0], target[1], predicted[2], predicted[3]};
    }
    const Vector difference = sub(target, position);
    const float budget = length(step);
    const float distance = length(difference);
    if (!(distance <= budget)) {
        step = scale(normalize_safe(difference, ZERO), budget);
    } else {
        const Vector normal0 = i.obstacle_enabled_713 ? i.target_frame_368[1] : i.contact_normal_112;
        const float angle = biped_detail::f32(0x42340000u) * biped_detail::f32(0x3c8efa35u);
        const Vector limited = limit_angle(normal0, i.reference_frame_128[1], angle);
        const Vector normal = normalize_safe(limited, ZERO);
        const Vector tangent = sub(s.velocity_480, scale(normal, dot(s.velocity_480, normal)));
        step = madd(normalize_safe(tangent, ZERO), budget - distance, difference);
    }
    if (!(budget >= biped_detail::f32(0x3c23d70au))) height = height_adjustment(s, i, position);
    return {step, height};
}
} // namespace approach

// ground_motion/publication.rs: 82D80CE0 published frame copy and positional correction decay.
namespace publication {
inline void update(GroundMotionState& s, const Vector& displacement) {
    using namespace math;
    s.published_frame_64 = s.frame_0;
    if (!s.correction_enabled_711) return;
    const float magnitude = length(s.correction_576);
    if (magnitude <= biped_detail::f32(0x3c23d70au)) {
        s.correction_576 = ZERO;
        s.correction_enabled_711 = false;
    } else {
        const Vector unit = scale(s.correction_576, 1.f / magnitude);
        const float proportional = magnitude * biped_detail::f32(0xbd4ccccdu);
        const float minimum = biped_detail::f32(0xbba3d70au);
        const float decay = select(minimum - proportional, proportional, minimum);
        const float projected = dot(displacement, unit);
        const float amount = select(projected - decay, decay, projected);
        if (amount > -magnitude) {
            s.correction_576 = madd(unit, amount, s.correction_576);
        } else {
            s.correction_576 = ZERO;
            s.correction_enabled_711 = false;
        }
    }
    s.published_frame_64[3] = sub(s.published_frame_64[3], s.correction_576);
}
} // namespace publication

// 82D7EDC8. Order: support history, approach, displacement/heading, publication.
inline void update(GroundMotionState& state, const GroundMotionInput& input) {
    using namespace math;
    const Frame support_delta = support::update(state, input);
    const Vector old_position = state.frame_0[3];
    state.frame_0[3] = ZERO;
    const auto [step, height] = approach::calculate(state, input, old_position, support_delta);
    Vector displacement = add(ZERO, step);
    displacement = add(displacement, height);
    displacement = add(displacement, input.contact_displacement_384);
    displacement = madd(input.velocity_addition_528, DT, displacement);
    displacement = madd(state.predicted_support_velocity_272, DT, displacement);
    const float angle = (state.angular_velocity_688 + state.predicted_support_yaw_344) * DT;
    const Vector axis = state.frame_0[1];
    for (Vector& row : state.frame_0) row = rotate(row, axis, angle);
    state.frame_0[0] = normalize(cross(input.desired_up_544, state.frame_0[2]));
    state.frame_0[1] = input.desired_up_544;
    state.frame_0[2] = normalize(cross(state.frame_0[0], input.desired_up_544));
    state.frame_0 = biped_detail::orthonormalize(state.frame_0);
    state.frame_0[3] = add(old_position, displacement);
    publication::update(state, displacement);
}
} // namespace ground_motion

// ================================================================ air_launch.rs Settings (plain struct)
// The air-launch owner itself belongs to another slice; its stock settings are loaded here.
namespace air_launch {
struct Settings {
    float jump_speed_scalar{}; // Biped796 <- layout 896 (0x380), JumpSpeedScalar
    float jump_height{};       // Biped792 <- layout 900 (0x384), JumpHeight
};
} // namespace air_launch

// ================================================================ controller.rs (+ submodules)
// Canonical Biped owner and original ground dispatcher 82D7C818; constructor 82D7AFD8,
// reset 82D7B1C0.
namespace controller {
// Validated stock physics_biped curves, supplied by the data boundary.
struct Settings {
    movement_intent::Settings movement_intent;
    movement_velocity::Settings movement_velocity;
    PointGraph<8> slide_vs_slope;
    PointGraph<8> slide_vs_speed;
};

// Actual 448-byte ground-job content as typed values. No default: a caller supplies its
// actual observations.
struct GroundJob {
    Vector contact_position{};                 // 0
    Vector contact_normal{};                   // 16
    Frame support_frame{};                     // 32..80
    Vector target_position{};                  // 96
    Vector target_normal{};                    // 112
    Vector edge_position{};                    // 128
    Vector edge_normal{};                      // 144
    std::uint32_t flags{};                     // 176
    std::uint32_t support_id{};                // 180
    std::array<Vector, 2> collision_displacements{}; // 192/208
    Vector animation_motion{};                 // 224
    Vector animation_velocity{};               // 240
    Vector desired_direction{};                // 256
    Vector animation_position{};               // 272
    float requested_duration{};                // 288
    bool mirrored{};                           // 292
    float requested_phase{};                   // 296
    float override_duration{};                 // 300
    bool animation_directed{};                 // 304
    float movement{};                          // 308
    float steering{};                          // 312
    bool sprint_pressed{};                     // 316
    bool suppress_lean{};                      // 317
    bool suppress_minimum{};                   // 318
    bool target_frame_present{};               // 352
    bool edge_active{};                        // 353
    Frame target_frame{};                      // 368..416
    bool ignore_obstacle{};                    // 432
};

struct ClipMetric {
    float translation_z{};
    float end_time{};
    float speed() const { return (-1.f / end_time) * translation_z; }
};

// controller/output.rs: original result exporter 82D80F48.
struct GroundResult {
    Frame physical_frame{};   // result0 <- Biped64
    Frame animation_frame{};  // 64 <- 128
    Frame surface_frame{};    // 128 <- 82D2CDC0(axis416, forward32)
    Vector velocity{};        // 192 <- 512
    Vector position{};        // 208 <- 368
    float angular_velocity{}; // 224 <- 688
    bool alternate{};         // 228 <- 709
    bool sliding{};           // 229 <- 710
    bool operator==(const GroundResult&) const = default;
};

// controller/placement.rs: original 82D7B7A0, called with real GroundEnter frame/velocity/body position.
struct PlacementInput {
    Frame frame{};             // entry0..48
    Vector velocity{};         // entry64
    Vector body_position{};    // entry80, actual skeleton body position
    std::uint32_t current_state{};  // processed2508
    std::uint32_t previous_state{}; // processed2504
    Frame previous_frame{};    // processed192..240
};

namespace output {
inline float dot(const Vector& a, const Vector& b) { return (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2]; }
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
            std::fma(-a[3], b[3], a[3] * b[3])};
}
inline float invsqrt(float q) {
    float r = 1.f / std::sqrt(q);
    for (int i = 0; i < 2; ++i) r = std::fma(r * 0.5f, std::fma(-q, r * r, 1.f), r);
    return r;
}
inline Vector normalize(const Vector& v) {
    const float r = invsqrt(dot(v, v));
    return {v[0] * r, v[1] * r, v[2] * r, v[3] * r};
}
// Frame helper 82D2CDC0.
inline Frame build_frame(const Vector& up_in, const Vector& forward) {
    const Vector right0 = cross(up_in, forward);
    const float q = dot(right0, right0);
    const float raw_length = q * invsqrt(q);
    const float length = q == 0.f ? 0.f : raw_length;
    // 830BD300 initialized 82F82690 from 821647E0, bits 37800000.
    if (!(length > biped_detail::f32(0x37800000u))) return IDENTITY;
    float inverse = 1.f / length;
    for (int i = 0; i < 2; ++i) inverse = std::fma(inverse, std::fma(-inverse, length, 1.f), inverse);
    const Vector right{right0[0] * inverse, right0[1] * inverse, right0[2] * inverse, right0[3] * inverse};
    const Vector up = normalize(up_in);
    const Vector forward_out = normalize(cross(right, up));
    return {right, up, forward_out, ZERO};
}
} // namespace output
using output::build_frame;

// Each persistent original field has one owner.
struct State {
    ground_motion::GroundMotionState motion;
    movement_intent::State intent;
    surface_frame::State surface;
    contact_correction::ContactCorrection contact;
    slide::SpecialMode special;
    slide::Sliding sliding;
    position_output::FrameOutput frame_output;
    cadence::BipedCadence cadence;
    cadence::CadenceThresholds thresholds;
    Vector position_368{};
    Vector correction_target_592{};
    float forward_delta_692{};
    float right_delta_696{};
    float velocity_override_remaining_772{};
    bool alternate_709{};

    static ground_motion::GroundMotionState reset_motion(const Vector& correction_576) {
        ground_motion::GroundMotionState m;
        m.frame_0 = IDENTITY;
        m.published_frame_64 = IDENTITY;
        m.previous_support_frame_192 = IDENTITY;
        m.support_velocity_256 = ZERO;
        m.predicted_support_velocity_272 = ZERO;
        m.previous_support_velocity_288 = ZERO;
        m.support_acceleration_304 = ZERO;
        m.filtered_local_acceleration_320 = ZERO;
        m.support_yaw_336 = 0.f;
        m.previous_support_yaw_340 = 0.f;
        m.predicted_support_yaw_344 = 0.f;
        m.support_speed_348 = 0.f;
        m.support_id_352 = 0;
        m.velocity_480 = ZERO;
        m.correction_576 = correction_576;
        m.target_frame_608 = IDENTITY;
        m.angular_velocity_688 = 0.f;
        m.speed_704 = 0.f;
        m.correction_enabled_711 = false;
        m.support_velocity_removed_715 = false;
        m.target_scale_784 = -1.f;
        return m;
    }
    // State::new: metrics are actual OffBoard walk/run/sprint AnimTransZ query results;
    // an absent query's native speed is 0.
    explicit State(const std::array<std::optional<ClipMetric>, 3>& metrics) {
        std::array<float, 3> speeds{};
        for (std::size_t i = 0; i < 3; ++i) speeds[i] = metrics[i] ? metrics[i]->speed() : 0.f;
        motion = reset_motion(ZERO);
        intent = movement_intent::State{};
        surface = surface_frame::State{};
        contact = contact_correction::ContactCorrection{false, ZERO, ZERO};
        special = slide::SpecialMode{false, 0.f};
        sliding = slide::Sliding{ZERO, false};
        frame_output = position_output::FrameOutput{IDENTITY, ZERO};
        cadence = cadence::BipedCadence{};
        thresholds = cadence::CadenceThresholds::from_clip_speeds(speeds[0], speeds[1], speeds[2]);
        position_368 = ZERO;
        correction_target_592 = ZERO;
        forward_delta_692 = 0.f;
        right_delta_696 = 0.f;
        velocity_override_remaining_772 = -1.f;
        alternate_709 = false;
    }
    // 82D7B1C0 deliberately leaves phase 716..736 and vectors 576/592 alone.
    void reset() {
        motion = reset_motion(motion.correction_576);
        intent = movement_intent::State{};
        surface = surface_frame::State{};
        contact = contact_correction::ContactCorrection{false, ZERO, ZERO};
        special = slide::SpecialMode{false, 0.f};
        sliding = slide::Sliding{ZERO, false};
        frame_output = position_output::FrameOutput{IDENTITY, ZERO};
        position_368 = ZERO;
        forward_delta_692 = 0.f;
        right_delta_696 = 0.f;
        velocity_override_remaining_772 = -1.f;
        alternate_709 = false;
    }
    // controller/placement.rs 82D7B7A0.
    void place(const PlacementInput& i) {
        const auto pdot = [](const Vector& a, const Vector& b) { return (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2]; };
        const auto psub = [](const Vector& a, const Vector& b) { return Vector{a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; };
        const auto plength = [&](const Vector& v) {
            const float q = pdot(v, v);
            float r = 1.f / std::sqrt(q);
            for (int k = 0; k < 2; ++k) r = std::fma(r * 0.5f, std::fma(-q, r * r, 1.f), r);
            const float n = q * r;
            return q == 0.f ? 0.f : n;
        };
        if (i.current_state == 500) {
            reset();
            const Vector delta = psub(correction_target_592, i.previous_frame[3]);
            const bool eligible = i.previous_state == 501 && !(pdot(i.frame[2], delta) <= 0.f) &&
                                  !(pdot(i.frame[2], i.previous_frame[2]) <= biped_detail::f32(0x3f666666u));
            if (eligible) {
                const Vector difference = psub(i.previous_frame[3], correction_target_592);
                const float amount = pdot(i.previous_frame[2], difference);
                for (std::size_t k = 0; k < 4; ++k) motion.correction_576[k] = i.previous_frame[2][k] * amount;
                motion.correction_enabled_711 = true;
            } else {
                clear_entry_correction();
            }
        } else if (i.current_state == 501) {
            clear_entry_correction();
        }
        motion.frame_0 = i.frame;
        motion.published_frame_64 = i.frame;
        frame_output.frame = i.frame;
        position_368 = i.body_position;
        motion.velocity_480 = i.velocity;
        motion.speed_704 = plength(i.velocity);
        surface.spring_normal = i.frame[1];
        surface.spring_delta = ZERO;
    }
    void clear_entry_correction() {
        motion.correction_576 = ZERO;
        correction_target_592 = ZERO;
        motion.correction_enabled_711 = false;
    }
};

namespace output {
inline GroundResult export_result(const State& s) {
    GroundResult r;
    r.physical_frame = s.motion.published_frame_64;
    r.animation_frame = s.frame_output.frame;
    r.surface_frame = build_frame(s.surface.spring_normal, s.motion.frame_0[2]);
    r.velocity = s.frame_output.velocity;
    r.position = s.position_368;
    r.angular_velocity = s.motion.angular_velocity_688;
    r.alternate = s.alternate_709;
    r.sliding = s.sliding.active_710;
    return r;
}
} // namespace output

// controller/step.rs: 82D7C818 ordering. Every shared writeback precedes its next reader.
namespace step {
inline cadence::Vector xyz(const Vector& v) { return {v[0], v[1], v[2]}; }
inline void velocity(State& s, const Settings& c, const GroundJob& j) {
    movement_velocity::State state;
    state.velocity = s.motion.velocity_480;
    state.turn = s.motion.angular_velocity_688;
    state.forward_delta = s.forward_delta_692;
    state.right_delta = s.right_delta_696;
    state.speed = s.motion.speed_704;
    state.override_remaining = s.velocity_override_remaining_772;
    movement_velocity::Input in;
    in.forward = s.motion.frame_0[2];
    in.right = s.motion.frame_0[0];
    in.plane_normal = s.surface.surface_normal;
    in.desired_speed = s.intent.speed;
    in.steering = s.intent.steering;
    in.slope_mode = s.special.enabled_714;
    in.obstacle = s.contact.active;
    in.obstacle_normal = s.contact.direction;
    in.override_gate = j.requested_phase;
    in.override_duration = j.override_duration;
    in.override_velocity = j.animation_velocity;
    in.flags = j.flags;
    state.update(c.movement_velocity, in);
    s.motion.velocity_480 = state.velocity;
    s.motion.angular_velocity_688 = state.turn;
    s.motion.speed_704 = state.speed;
    s.forward_delta_692 = state.forward_delta;
    s.right_delta_696 = state.right_delta;
    s.velocity_override_remaining_772 = state.override_remaining;
}
inline void update(State& s, const Settings& c, const GroundJob& j) {
    s.intent.speed = 0.f;
    s.intent.steering = 0.f;
    s.special.update(j.movement, j.flags, s.motion.frame_0[2][1]);
    s.contact.update(contact_correction::Input{j.collision_displacements, s.surface.spring_normal, s.motion.frame_0[1]});
    {
        slide::Input in;
        in.special_mode_714 = s.special.enabled_714;
        in.surface_normal_560 = s.surface.source_normal;
        in.movement_velocity_480 = s.motion.velocity_480;
        if (s.contact.active) in.contact_direction_400 = s.contact.direction;
        s.sliding.update(in, c.slide_vs_slope, c.slide_vs_speed);
    }
    {
        movement_intent::Input in;
        in.flags = j.flags;
        in.suppress_minimum = j.suppress_minimum;
        in.magnitude = j.movement;
        in.steering = j.steering;
        in.sprint_pressed = j.sprint_pressed;
        in.edge_active = j.edge_active;
        in.ignore_obstacle = j.ignore_obstacle;
        in.direction = j.desired_direction;
        in.edge_tangent = j.target_frame[2];
        in.edge_point = j.target_frame[3];
        in.right = s.motion.frame_0[0];
        in.up = s.motion.frame_0[1];
        in.forward = s.motion.frame_0[2];
        in.position = s.motion.frame_0[3];
        in.obstacle = s.contact.active;
        in.obstacle_normal = s.contact.direction;
        in.sliding = s.sliding.active_710;
        in.slide_velocity = s.sliding.velocity_528;
        s.intent.update(c.movement_intent, in);
    }
    {
        ground_branch::BranchInput in;
        in.movement_velocity_480 = s.motion.velocity_480;
        in.output_velocity_512 = s.frame_output.velocity;
        in.right_0 = s.motion.frame_0[0];
        in.position_48 = s.motion.frame_0[3];
        in.contact_point_96 = j.target_position;
        in.contact_flags_176 = j.flags;
        in.suppressed_317 = j.suppress_lean;
        s.alternate_709 = ground_branch::select_alternate(in);
    }
    if (s.alternate_709) {
        const Vector forward = s.motion.frame_0[2];
        ground_branch::integrate_alternate(s.motion.velocity_480, s.motion.speed_704, s.motion.frame_0[3], s.frame_output, forward,
                                           s.surface.final_up, s.surface.spring_normal);
        return;
    }
    velocity(s, c, j);
    s.surface.update_surface(surface_frame::SurfaceInput{j.flags, j.contact_normal, j.contact_position, j.edge_position, j.edge_normal});
    {
        surface_frame::SpringInput in;
        in.velocity = s.motion.velocity_480;
        in.up = s.motion.frame_0[1];
        in.right = s.motion.frame_0[0];
        in.forward = s.motion.frame_0[2];
        in.spring_right = s.frame_output.frame[0];
        in.spring_forward = s.frame_output.frame[2];
        in.right_delta = s.right_delta_696;
        in.forward_delta = s.forward_delta_692;
        in.suppress_lean = j.suppress_lean;
        s.surface.update_spring(in);
    }
    {
        ground_motion::GroundMotionInput in;
        in.contact_position_0 = j.contact_position;
        in.contact_frame_32 = j.support_frame;
        in.contact_target_96 = j.target_position;
        in.contact_normal_112 = j.target_normal;
        in.contact_flags_176 = j.flags;
        in.contact_id_180 = j.support_id;
        in.animation_motion_224 = j.animation_motion;
        in.animation_motion_240 = j.animation_velocity;
        in.requested_duration_288 = j.requested_duration;
        in.mirrored_292 = j.mirrored;
        in.animation_directed_304 = j.animation_directed;
        in.target_frame_present_352 = j.target_frame_present;
        in.target_frame_368 = j.target_frame;
        in.reference_frame_128 = s.frame_output.frame;
        in.contact_displacement_384 = s.contact.displacement;
        in.velocity_addition_528 = s.sliding.velocity_528;
        in.desired_up_544 = s.surface.surface_normal;
        in.correction_target_592 = s.correction_target_592;
        in.obstacle_target_672 = s.intent.edge_target;
        in.obstacle_enabled_713 = s.intent.edge_aligned;
        ground_motion::update(s.motion, in);
    }
    s.frame_output.update(s.motion.frame_0[2], s.surface.final_up, s.surface.spring_normal, s.motion.frame_0[3]);
    {
        position_output::PositionInput in;
        in.previous_origin_112 = s.motion.published_frame_64[3];
        in.override_origin_592 = s.correction_target_592;
        in.use_override_711 = s.motion.correction_enabled_711;
        in.projection_axis_416 = s.surface.spring_normal;
        in.contact_flags_176 = j.flags;
        in.contact_origin_0 = j.contact_position;
        in.contact_origin_96 = j.target_position;
        in.frame_position_176 = s.frame_output.frame[3];
        in.animation_position_272 = j.animation_position;
        position_output::update_position(s.position_368, in);
    }
    {
        cadence::CadenceInput in;
        in.motion_512 = xyz(s.frame_output.velocity);
        in.motion_reference_272 = xyz(s.motion.predicted_support_velocity_272);
        in.reject_axis_400 = xyz(s.contact.direction);
        in.reject_enabled_708 = s.contact.active;
        in.up_144 = xyz(s.frame_output.frame[1]);
        in.frame_rows_0_16_32 = {xyz(s.motion.frame_0[0]), xyz(s.motion.frame_0[1]), xyz(s.motion.frame_0[2])};
        in.frame_position_48 = xyz(s.motion.frame_0[3]);
        in.animation_motion_224 = xyz(j.animation_motion);
        in.requested_duration_288 = j.requested_duration;
        in.requested_phase_296 = j.requested_phase;
        in.suppress_adjustment_353 = j.edge_active;
        in.contact_flags_176 = j.flags;
        in.contact_point_96 = xyz(j.target_position);
        const auto& host = c.movement_intent; // ==== Realistic Mod ==== Krinsher's thresholds and stop rate (stock: TU3's call)
        if (host.host_stop_rate != 5.f || host.host_thresholds[0] != 1.f || host.host_thresholds[1] != 1.f) {
            auto thresholds = s.thresholds;
            thresholds.values[1] *= host.host_thresholds[0];
            thresholds.values[2] *= host.host_thresholds[1];
            s.cadence.update(in, thresholds, host.host_stop_rate);
        } else
            s.cadence.update(in, s.thresholds);
    }
}
} // namespace step

// Run the recovered ground producer against an externally owned state.
inline GroundResult step_ground(State& state, const Settings& settings, const GroundJob& job) {
    step::update(state, settings, job);
    return output::export_result(state);
}

struct Controller {
    State state;
    Settings settings;
    // Metrics are actual OffBoard walk/run/sprint AnimTransZ query results.
    Controller(Settings s, const std::array<std::optional<ClipMetric>, 3>& metrics) : state(metrics), settings(std::move(s)) {}
    // Original Reset preserves cadence and positional-correction vectors.
    void reset() { state.reset(); }
    void place(const PlacementInput& input) { state.place(input); }
    GroundResult step_ground(const GroundJob& job) { return controller::step_ground(state, settings, job); }
};
} // namespace controller

// ================================================================ ground_entry.rs (+ math.rs)
// Numerical BipedGround Enter 82D30808 and local reset fields 82D30BD0.
namespace ground_entry {
namespace math {
inline constexpr float TAU = biped_detail::f32(0x40c90fdbu);
inline float dot(const Vector& a, const Vector& b) { return dot3(a, b); }
inline Vector scale(const Vector& v, float s) { return {v[0] * s, v[1] * s, v[2] * s, v[3] * s}; }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
            std::fma(-a[3], b[3], a[3] * b[3])};
}
inline float inverse_length(float q, int refinements) {
    float r = rsqrt_estimate(q);
    for (int i = 0; i < refinements; ++i) r = std::fma(r * 0.5f, std::fma(-q, r * r, 1.f), r);
    return r;
}
inline float length(const Vector& v) {
    const float q = dot(v, v);
    const float l = q * inverse_length(q, 2);
    return q == 0.f ? 0.f : l;
}
inline float wrap(float angle) {
    const float turns = angle * biped_detail::f32(0x3e22f983u);
    const float fraction = turns - std::floor(turns);
    return (fraction - (fraction > 0.5f ? 1.f : 0.f)) * TAU;
}
// 8296EC98 signed angle.
inline float signed_angle(const Vector& a_in, const Vector& b_in, const Vector& axis) {
    const float qa = dot(a_in, a_in);
    const float qb = dot(b_in, b_in);
    if (!(qa > biped_detail::f32(0x38d1b717u)) || !(qb > biped_detail::f32(0x38d1b717u))) return 0.f;
    const Vector a = scale(a_in, inverse_length(qa, 1));
    const Vector b = scale(b_in, inverse_length(qb, 1));
    const float cosine = std::fmin(std::fmax(dot(a, b), -1.f), 1.f);
    const float angle = biped_detail::acos(cosine);
    return dot(cross(a, b), axis) < 0.f ? TAU - angle : angle;
}
// 82C1E220 quaternion vector rotation.
inline Vector rotate(const Vector& v, const Vector& axis, float angle) {
    const auto [s, c] = biped_detail::sin_cos(angle * 0.5f);
    Vector q = scale(axis, s);
    q[3] = c;
    const Vector first = cross(q, v);
    Vector intermediate{};
    for (std::size_t i = 0; i < 4; ++i) intermediate[i] = std::fma(v[i], c, first[i]);
    const Vector second = cross(q, intermediate);
    Vector out{};
    for (std::size_t i = 0; i < 4; ++i) out[i] = std::fma(second[i], 2.f, v[i]);
    return out;
}
} // namespace math

struct Input {
    Frame animation_frame{}; // actual 82BE3650 animation-to-world frame, before changing skeleton mode
    Vector processed_velocity_608{};
    std::uint32_t processed_flags_2484{};
    std::uint32_t processed_flags_2476{};
    float requested_angle_2936{};
    float requested_duration_2896{};
    std::uint32_t previous_state_2504{};
    Vector previous_frame_up_208{};
    Vector body_position_15872{}; // actual skeleton 15872; feeds Biped initialization input 80
};
struct Placement {
    Frame frame{};
    Vector planar_velocity{};
    Vector body_position{};
};

// Ground physical-state fields, separate from the Biped controller.
struct State {
    Frame frame_80{IDENTITY};
    std::array<bool, 7> flags_144_to_150{};
    std::uint32_t counter_152{};
    std::uint32_t counter_156{};
    float elapsed_160{};
    float distance_164{biped_detail::f32(0x501502f9u)};
    float elapsed_168{};
    float angle_172{};
    float angular_velocity_176{};
    float duration_180{};
    bool operator==(const State&) const = default;

    // Call following toolkit/contact reset; pass the returned fields to 82D7B7A0.
    Placement enter(const Input& input);
};

inline Placement State::enter(const Input& input) {
    using namespace math;
    *this = State{};
    flags_144_to_150[4] = input.previous_state_2504 == 502;
    const Vector up = input.animation_frame[1];
    const Vector velocity = input.processed_velocity_608;
    const Vector planar = sub(velocity, scale(up, dot(up, velocity)));
    Frame frame = input.animation_frame;
    if ((input.processed_flags_2484 & 0x4000u) != 0) {
        flags_144_to_150[6] = true;
        duration_180 = input.requested_duration_2896;
        float angle = input.requested_angle_2936;
        if ((input.processed_flags_2476 & 4u) != 0) angle = -angle; // Rust `*= -1.0` (see biped_detail::times_minus_one)
        const Vector direction = length(planar) < biped_detail::f32(0x3dcccccdu) ? input.animation_frame[2] : planar;
        const Frame basis = controller::build_frame(up, direction);
        frame[0] = basis[0];
        frame[1] = basis[1];
        frame[2] = basis[2];
        const Vector rotated = rotate(input.animation_frame[2], up, angle);
        angle_172 = wrap(signed_angle(direction, rotated, up));
        float original = wrap(signed_angle(input.animation_frame[2], direction, up));
        if (!(std::fabs(angle) <= biped_detail::f32(0x3fc90fdbu)) && !(original * angle >= 0.f)) original += original > 0.f ? -TAU : TAU;
        angular_velocity_176 = (angle_172 + original) / duration_180;
    }
    frame_80 = frame;
    // Source sets 149 after board-manager entry and before skeleton mode 4.
    flags_144_to_150[5] = true;
    if (input.previous_state_2504 == 501) flags_144_to_150[1] = biped_detail::f32(0x3f35c28fu) > input.previous_frame_up_208[1];
    return Placement{frame, planar, input.body_position_15872};
}
} // namespace ground_entry

// ================================================================ ground_input.rs (+ math.rs)
// Original TU3 ground control input 82D310F8.
namespace ground_input {
namespace math {
using Vector = std::array<float, 3>;
inline constexpr float HALF_PI = biped_detail::f32(0x3fc90fdbu);
inline constexpr float PI = biped_detail::f32(0x40490fdbu);
inline float dot(const Vector& a, const Vector& b) { return (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2]; }
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1])};
}
inline float inverse_sqrt(float q) {
    float r = 1.f / std::sqrt(q);
    for (int i = 0; i < 2; ++i) {
        const float square = r * r;
        const float half = r * 0.5f;
        const float error = std::fma(-q, square, 1.f);
        r = std::fma(half, error, r);
    }
    return r;
}
inline Vector normalize(const Vector& v) {
    const float r = inverse_sqrt(dot(v, v));
    return {v[0] * r, v[1] * r, v[2] * r};
}
inline float length(const Vector& v) {
    const float q = dot(v, v);
    const float result = q * inverse_sqrt(q);
    return q == 0.f ? 0.f : result;
}
inline Vector inverse_frame(const Vector& right, const Vector& up, const Vector& forward, const Vector& v) {
    const Vector c0 = cross(up, forward);
    const Vector c1 = cross(forward, right);
    const Vector c2 = cross(right, up);
    const float determinant = dot(right, c0);
    float reciprocal = 1.f / determinant;
    for (int i = 0; i < 2; ++i) reciprocal = std::fma(reciprocal, std::fma(-determinant, reciprocal, 1.f), reciprocal);
    // Scale inverse columns before multiplying and accumulating input components.
    const std::array<Vector, 3> c{c0, c1, c2};
    Vector out{};
    for (std::size_t i = 0; i < 3; ++i) {
        const float x = c[i][0] * reciprocal;
        const float y = c[i][1] * reciprocal;
        const float z = c[i][2] * reciprocal;
        out[i] = std::fma(z, v[2], std::fma(y, v[1], x * v[0]));
    }
    return out;
}
// 82473B98 (rational_atan): anim::input::native_atan is the same operation tree.
inline float rational_atan(float original) { return anim::input::native_atan(original); }
inline float signed_angle(float x, float y) {
    const float seed = 1.f / y;
    const float reciprocal = std::fma(seed, std::fma(-y, seed, 1.f), seed);
    float angle = rational_atan(std::fma(x, reciprocal, 0.f));
    if (y < 0.f) angle += std::copysign(PI, x);
    if (y == 0.f) angle = std::copysign(HALF_PI, x);
    return angle;
}
} // namespace math

struct GroundInput {
    std::uint32_t processed_flags_2472{};
    float processed_direct_2684{};
    float processed_direct_2680{};
    float processed_stick_2692{};
    float processed_stick_2688{};
    float processed_scale_2912{};
    float processed_scale_2908{};
    std::array<float, 3> frame_forward_112{}; // forward row of the actual Biped frame, state 112
};
// Ground STATE offsets 708/712 become job-input 308/312 (job base 400).
struct GroundInputOutput {
    float state_708{};
    float state_712{};
    Vector state_656{}; // original untransformed input
    bool operator==(const GroundInputOutput&) const = default;
};
// 82D310F8. Curve A key DF759B46440F16E9; curve B key 2DD95B399BAE313E (TurnVsStickAngle).
inline GroundInputOutput calculate(const GroundInput& input, const PointGraph<8>& curve_a, const PointGraph<8>& turn_vs_stick_angle) {
    using namespace math;
    if ((input.processed_flags_2472 & 0x10000000u) != 0)
        return GroundInputOutput{input.processed_direct_2684, input.processed_direct_2680, ZERO};
    const math::Vector raw{input.processed_stick_2692, 0.f, input.processed_stick_2688};
    const math::Vector up{0.f, 1.f, 0.f};
    math::Vector right{1.f, 0.f, 0.f};
    math::Vector forward{0.f, 0.f, 1.f};
    // Signed comparison: negative vertical does not receive an identity fallback.
    if (dot(input.frame_forward_112, up) < biped_detail::f32(0x3f7fbe77u)) {
        right = normalize(cross(up, input.frame_forward_112));
        forward = normalize(cross(right, up));
    }
    const math::Vector local = inverse_frame(right, up, forward, raw);
    const float angle = signed_angle(local[0], -local[2]) * biped_detail::f32(0x3ea2f983u);
    // Scalar fsel accepts either signed zero; unordered input selects -1.
    const float sign = angle >= 0.f ? 1.f : -1.f;
    const float absolute_angle = angle * sign;
    const float magnitude = length(local);
    return GroundInputOutput{(curve_a.evaluate(absolute_angle) * magnitude) * input.processed_scale_2912,
                             ((turn_vs_stick_angle.evaluate(absolute_angle) * magnitude) * sign) * input.processed_scale_2908,
                             {raw[0], raw[1], raw[2], 0.f}};
}
} // namespace ground_input

// ================================================================ ground_query.rs (+ submodules)
// Original TU3 Biped ground geometry 82D32808, 82C20728, 82C20C08, 82D31620. Scene
// enumeration / collision is supplied by the canonical host (the submission side).
namespace ground_query {
struct Frame {
    Vector3 right{1.f, 0.f, 0.f};
    Vector3 up{0.f, 1.f, 0.f};
    Vector3 forward{0.f, 0.f, 1.f};
    Vector3 position{};
    bool operator==(const Frame&) const = default;
};
inline constexpr Frame IDENTITY{};
struct QueryContext {
    std::uint32_t selection_flags_2948{};
    std::int32_t matching_id_2952{};
};
struct Edge {
    Vector3 start{};
    Vector3 end{};
};
struct EdgeSearch {
    Vector3 min{};
    Vector3 max{};
    Frame frame{};
    QueryContext context{};
    bool narrow_forward{};
};
struct EdgeSelection {
    Edge edge{};
    Vector3 closest{};
};
struct Line {
    Vector3 start{};
    Vector3 end{};
    float radius{};
};
struct GroundQueryPacket {
    QueryContext context{};
    Vector3 center{};
    Vector3 up{};
    Vector3 tangent{};
    std::array<Line, 7> lines{};
    // 82764AB0: Ground pool, 21888 pool, and 21892 only on island.flags==3.
    static constexpr std::uint8_t SOURCE_POOL_MASK = 7;
    // 8276D510 adds no facing rejection; triangle winding rules still apply.
    static constexpr std::uint8_t FACING_FLAGS = 3;
    static constexpr std::uint32_t MESH_EXCLUSION_MASK = 0;
    static constexpr std::array<std::uint32_t, 4> MATERIAL_EXCLUSION_MASK{0, 0, 0, 0};
};
struct LineHit {
    Vector3 position{};
    Vector3 face_normal{};
    float fraction{};
    std::uint16_t packed_surface{};
};
// Complete fields read by 82D31620; not the unrelated general grind classifier.
struct GroundGeometry {
    Frame frame{};
    std::uint32_t kind{};
    bool flag26{};
    bool flag27{};
    bool flag28{};
};
struct ConsumeInput {
    Frame frame_80{};
    Vector3 contact_position_192{};
    std::uint32_t contact_flags_368{};
    float reach_364{};
    Vector3 previous_input_up_416{};
};
struct GroundAdjustment {
    bool state_752{};
    bool state_753{};
    bool state_754{};
    Frame frame_768{};
    Vector3 input_up_416{};
};
// GroundQueryScene (the Rust trait) is a caller-supplied type with
//   std::vector<Edge> edge_candidates(const EdgeSearch&);                       (errors throw)
//   std::array<std::optional<LineHit>, 7> query_lines(const GroundQueryPacket&); (errors throw)
// Provider ordering, cap 40, transforms and context filtering belong to the submission side.

namespace math {
inline Vector3 add(const Vector3& a, const Vector3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vector3 sub(const Vector3& a, const Vector3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vector3 scale(const Vector3& a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline Vector3 madd(const Vector3& a, float k, const Vector3& b) { return {std::fma(a.x, k, b.x), std::fma(a.y, k, b.y), std::fma(a.z, k, b.z)}; }
inline float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vector3 cross(const Vector3& a, const Vector3& b) {
    return {std::fma(-a.z, b.y, a.y * b.z), std::fma(-a.x, b.z, a.z * b.x), std::fma(-a.y, b.x, a.x * b.y)};
}
inline Vector3 horizontal(const Vector3& a) { return {a.x, 0.f, a.z}; }
inline Vector3 abs(const Vector3& a) { return {std::fabs(a.x), std::fabs(a.y), std::fabs(a.z)}; }
inline float inverse_root(float q) {
    float r = rsqrt_estimate(q);
    for (int i = 0; i < 2; ++i) r = std::fma(r * 0.5f, std::fma(-q, r * r, 1.f), r);
    return r;
}
inline float length(const Vector3& a) {
    const float q = dot(a, a);
    const float l = q * inverse_root(q);
    return q == 0.f ? 0.f : l;
}
inline float reciprocal(float x) {
    float r = reciprocal_estimate(x);
    for (int i = 0; i < 2; ++i) r = std::fma(r, std::fma(-x, r, 1.f), r);
    return r;
}
inline Vector3 safe_unit(const Vector3& a, const Vector3& fallback) {
    const float q = dot(a, a);
    const float r = inverse_root(q);
    const float l = q == 0.f ? 0.f : q * r;
    return l > biped_detail::f32(0x358637bdu) ? scale(a, r) : fallback;
}
} // namespace math

// ground_query/consume.rs: 82C20C08 fields directly consumed by 82D31620; calls 82C21558 / 82C1E170.
// rust_reference_line_4: the Rust reference's blocking test (centre line 4), kept only for the vs_rust replays.
inline GroundGeometry interpret_hits(const GroundQueryPacket& packet, const std::array<std::optional<LineHit>, 7>& hits,
                                     bool rust_reference_line_4 = false) {
    using namespace math;
    const auto h = [&](std::size_t i) { return hits[i].has_value(); };
    const Vector3 world_up{0.f, 1.f, 0.f};
    Vector3 side = scale(cross(world_up, packet.tangent),
                         inverse_root(dot(cross(world_up, packet.tangent), cross(world_up, packet.tangent))));
    std::uint32_t kind;
    // ==== drop-in ==== RECOVERED 82C20C08 (sp+0x1C0 = CollResults[5].mHit): the RAISED CROSS line 5 blocks, as the grind
    // classifier's resolve (82C20ED4) does; the Rust reference's consume.rs tests the centre line 4, which grazes every coping
    // whose grind spline sits on the deck corner and so made each drop-in edge "impossible" (kind 3, no DistToEdge).
    if ((h(0) && h(1)) || (rust_reference_line_4 ? h(4) : h(5))) {
        kind = 3;
    } else if (h(0)) {
        kind = (hits[2] && !(hits[2]->fraction >= 0.65f)) ? 2u : 1u;
    } else if (h(1)) {
        side = biped_detail::times_minus_one(side);
        kind = (hits[3] && !(hits[3]->fraction >= 0.65f)) ? 2u : 1u;
    } else {
        kind = 0;
    }
    const bool flag28 = (hits[0] && (hits[0]->packed_surface & 0x0f80u) == 0x0400u) || (hits[1] && (hits[1]->packed_surface & 0x0f80u) == 0x0400u);
    bool flag26 = true;
    bool flag27 = false;
    if (hits[6]) {
        const LineHit& hit = *hits[6];
        const Vector3 delta = sub(hit.position, packet.center);
        const float d = dot(hit.face_normal, safe_unit(packet.tangent, Vector3{}));
        const Vector3 rejected = d > 0.f ? sub(hit.face_normal, scale(packet.tangent, d)) : hit.face_normal;
        const Vector3 normal = safe_unit(rejected, Vector3{});
        flag26 = !(delta.y > -1.f);
        flag27 = 0.9f > normal.y && dot(horizontal(delta), normal) > 0.f;
    }
    return GroundGeometry{Frame{side, packet.up, packet.tangent, packet.center}, kind, flag26, flag27, flag28};
}

// 82D31620 including its PreUpdate resets 82D30EAC..82D30F0C. nullopt means the previous
// query was not pending; contact fallback still executes.
inline GroundAdjustment consume_geometry(const ConsumeInput& input, const std::optional<GroundGeometry>& geometry) {
    using namespace math;
    GroundAdjustment out{false, false, false, IDENTITY, input.previous_input_up_416};
    bool nearby = false;
    if (geometry) {
        const GroundGeometry& g = *geometry;
        const Vector3 delta = sub(g.frame.position, input.frame_80.position);
        const Vector3 dh = horizontal(delta);
        nearby = 0.3f > std::fabs(delta.y) && biped_detail::f32(0x3d23d70bu) > dot(dh, dh) &&
                 std::fabs(dot(g.frame.forward, input.frame_80.forward)) > 0.9f;
        if (!g.flag28 && input.reach_364 > length(dh) + 0.7f) {
            out.state_752 = g.kind == 2 && g.frame.up.y > 0.98f;
            out.state_754 = g.flag26 || g.flag27;
        }
        if (g.kind == 0 || g.kind == 1)
            out.state_753 = !(std::fabs(dot(delta, g.frame.right)) > 0.06f) &&
                            !((input.contact_flags_368 & 0x10u) != 0 && (input.contact_flags_368 & 0x20u) != 0);
        if (out.state_752 || out.state_753) out.frame_768 = g.frame;
    }
    if (!out.state_753 && (input.contact_flags_368 & 1u) != 0 && (input.contact_flags_368 & 0x38u) == 0) {
        const float h = dot(sub(input.frame_80.position, input.contact_position_192), input.frame_80.up);
        // Native bge/ble leave unordered values on the accepting path.
        if (!(h >= 0.06f) && !(h <= -0.02f)) {
            out.state_753 = true;
            out.frame_768 = input.frame_80;
            out.frame_768.position = input.contact_position_192;
        }
    }
    if (nearby || out.state_753) {
        const Vector3 x0 = horizontal(out.frame_768.right);
        const float x_length = length(x0);
        if (!(x_length <= 0.001f)) {
            const Vector3 x = scale(x0, reciprocal(x_length));
            const Vector3 z0 = sub(out.frame_768.forward, scale(x, dot(out.frame_768.forward, x)));
            const float z_length = length(z0);
            if (!(z_length <= 0.001f)) {
                const Vector3 z = scale(z0, reciprocal(z_length));
                out.frame_768.right = x;
                out.frame_768.forward = z;
                out.frame_768.up = cross(z, x);
            }
        }
        if (0.f > out.frame_768.up.y) {
            out.frame_768.up = biped_detail::times_minus_one(out.frame_768.up);
            out.frame_768.right = biped_detail::times_minus_one(out.frame_768.right);
        }
        out.input_up_416 = out.frame_768.up;
    }
    return out;
}

// ground_query/geometry.rs: 82D32168..321C0 and 82D32808. Inputs are the live Biped frame
// and state 1040.
inline EdgeSearch edge_search(const Frame& frame, const QueryContext& context, const Vector3& state_vector_1040, std::uint32_t processed_2488) {
    using namespace math;
    const bool narrow_forward = (processed_2488 & 0x08000000u) != 0 || !(dot(state_vector_1040, state_vector_1040) >= 1.f);
    const Vector3 center = narrow_forward ? madd(frame.forward, 0.75f, frame.position) : frame.position;
    const Vector3 extent = madd(abs(frame.forward), 0.75f, madd(abs(frame.up), 0.2f, scale(abs(frame.right), 0.5f)));
    return EdgeSearch{sub(center, extent), add(center, extent), frame, context, narrow_forward};
}
// 82E09D28: finite-segment closest point, including the tiny-edge retain branch.
inline Vector3 closest_point(const Vector3& point, const Edge& edge) {
    using namespace math;
    Vector3 d = sub(edge.end, edge.start);
    const float l = length(d);
    if (l > biped_detail::f32(0x37800000u)) d = scale(d, reciprocal(l));
    const float t = std::fmax(std::fmin(dot(d, sub(point, edge.start)), l), 0.f);
    return madd(d, t, edge.start);
}
// 82D32808: input candidates MUST retain provider order and its shared cap 40. Both
// distances must improve; this is not a nearest-distance sort.
inline std::optional<EdgeSelection> select_edge(const EdgeSearch& search, const std::vector<Edge>& candidates) {
    using namespace math;
    float best_vertical = 0.2f;
    float best_horizontal = 1.5f;
    std::optional<EdgeSelection> selected;
    const std::size_t count = std::min<std::size_t>(candidates.size(), 40);
    for (std::size_t n = 0; n < count; ++n) {
        const Edge& edge = candidates[n];
        const Vector3 closest = closest_point(search.frame.position, edge);
        const Vector3 delta = sub(closest, search.frame.position);
        if (search.narrow_forward && 0.f > dot(search.frame.forward, delta)) continue;
        const float vertical = dot(search.frame.up, delta);
        const float horizontal_distance = length(sub(delta, scale(search.frame.up, vertical)));
        // Native scalar bge rejects ordered >=; unordered does not take bge.
        if (!(std::fabs(vertical) >= best_vertical) && !(horizontal_distance >= best_horizontal)) {
            best_vertical = std::fabs(vertical);
            best_horizontal = horizontal_distance;
            selected = EdgeSelection{edge, closest};
        }
    }
    return selected;
}

// ground_query/packet.rs: 82D321D0..32320 then 82C20728: all seven Biped lines, in source order.
inline std::optional<GroundQueryPacket> prepare_packet(const Frame& frame, const QueryContext& context, const EdgeSelection& selected,
                                                       float deck_half_wheelbase) {
    using namespace math;
    const Edge& edge = selected.edge;
    const Vector3& closest = selected.closest;
    const Vector3 reverse = safe_unit(sub(edge.start, edge.end), frame.right);
    const Vector3 forward = safe_unit(sub(frame.forward, scale(reverse, dot(reverse, frame.forward))), frame.forward);
    const Vector3 seventh_start = madd(forward, 0.2f, closest);
    const Vector3 delta = sub(edge.end, edge.start);
    const Vector3 raw_up = cross(delta, cross(Vector3{0.f, 1.f, 0.f}, delta));
    const Vector3 up = safe_unit(raw_up, raw_up);
    const Vector3 tangent = safe_unit(delta, delta);
    if (biped_detail::f32(0x3727c5acu) > length(raw_up)) return std::nullopt;
    const Vector3 projection = madd(tangent, dot(sub(closest, edge.start), tangent), edge.start);
    const Vector3 center = sub(closest, sub(closest, projection));
    const Vector3 side = cross(up, tangent);
    const Vector3 short_up = scale(up, 0.04f);
    const Vector3 near_side = scale(side, 0.09f);
    const Vector3 far_side = scale(side, deck_half_wheelbase);
    const Vector3 far_up = scale(up, deck_half_wheelbase * biped_detail::f32(0x3f87ae14u));
    const auto line = [](const Vector3& c, const Vector3& d, float radius) { return Line{add(c, d), sub(c, d), radius}; };
    GroundQueryPacket packet;
    packet.context = context;
    packet.center = center;
    packet.up = up;
    packet.tangent = tangent;
    packet.lines = {line(add(center, near_side), short_up, 0.f),
                    line(sub(center, near_side), short_up, 0.f),
                    line(add(center, far_side), far_up, 0.f),
                    line(sub(center, far_side), far_up, 0.f),
                    line(center, short_up, 0.f),
                    line(add(center, scale(up, 0.09f)), near_side, 0.001f),
                    Line{seventh_start, add(seventh_start, Vector3{0.f, -6.f, 0.f}), 0.f}};
    return packet;
}
} // namespace ground_query

// ================================================================ ground_job.rs
// Ground-state PreUpdate 82D30D30, prefix copy 82D31040 and geometry 82D31620.
namespace ground_job {
inline constexpr float STEP = biped_detail::f32(0x3c888889u);

// The shared toolkit owner publishes BOTH fields, including its reset prefix when refresh
// completes without a submitted batch. Absence is not readiness.
struct ContactSnapshot {
    std::int32_t readiness{};
    ContactPrefix prefix{};
};
struct Input {
    ContactSnapshot contact{};
    Frame frame{};
    std::uint32_t previous_state{};
    // Only processed third-line 1056 with its actual valid byte 1092 nonzero.
    std::optional<Vector> third_line_position{};
    std::uint32_t frames_since_teleport{};
    Vector processed_position{};
    Vector processed_velocity{};
    ground_input::GroundInputOutput controls{};
    std::array<Vector, 2> collision_displacements{};
    Vector animation_motion{};
    Vector animation_velocity{};
    float requested_duration{};
    float requested_phase{};
    float override_duration{};
    std::uint32_t flags_2472{};
    std::uint32_t flags_2476{};
    std::uint32_t flags_2480{};
    std::uint32_t flags_2484{};
    std::uint32_t flags_2488{};
};
struct Prepared {
    controller::GroundJob job{};
    // Includes state 754, retained for the physical state's later consumers.
    ground_query::GroundAdjustment geometry{};
};

inline Vector3 xyz(const Vector& v) { return Vector3{v[0], v[1], v[2]}; }
inline ground_query::Frame query_frame(const Frame& f) { return ground_query::Frame{xyz(f[0]), xyz(f[1]), xyz(f[2]), xyz(f[3])}; }
inline Frame native_frame(const ground_query::Frame& f) {
    Frame out{};
    const std::array<Vector3, 4> v{f.right, f.up, f.forward, f.position};
    for (std::size_t i = 0; i < 4; ++i) out[i] = {v[i].x, v[i].y, v[i].z, 0.f};
    return out;
}

// Retained contact 192 and timer 164 belong to the EXISTING Ground state. The callback
// (ground_query::ConsumeInput -> ground_query::GroundAdjustment; errors throw) consumes the
// preceding geometry submission exactly once, after contact selection and before controller
// execution. Errors are never support.
template <class ConsumeGeometry>
Prepared prepare(ContactPrefix& retained, float& timer_164, const Input& input, ConsumeGeometry&& consume_geometry) {
    timer_164 += STEP;
    // r27 starts at 1 (82D30D54); only the ready branch recomputes both-feet.
    bool both_feet = true;
    if (input.contact.readiness > 0) {
        retained = input.contact.prefix;
        both_feet = (retained.flags_176 & 0x30u) == 0x30u;
    } else if (input.previous_state != 501) {
        if (input.third_line_position) {
            // 82D30DC8..DE4 changes ONLY these three fields.
            retained.flags_176 = 1;
            retained.position = *input.third_line_position;
            retained.normal = input.frame[1];
        }
    }
    // 82D30DF0..E04: carry/sign sequence is signed < 20, including high-bit words.
    const bool suppress_minimum = static_cast<std::int32_t>(input.frames_since_teleport) < 20;
    if (suppress_minimum) retained.flags_176 &= ~8u;
    // 82D30EA4 copies before geometry changes ONLY the job's normal at 416.
    const ContactPrefix copied = retained;
    const ground_query::GroundAdjustment geometry = consume_geometry(ground_query::ConsumeInput{
        query_frame(input.frame), xyz(retained.position), retained.flags_176, retained.distance_172, xyz(copied.normal)});
    if (!both_feet && !geometry.state_753 && (retained.flags_176 & 8u) == 0) timer_164 = 0.f;
    // VMX 82D30F48: position 592 + velocity 608 * float 1/60, not render/solver dt.
    Vector animation_position{};
    for (std::size_t i = 0; i < 4; ++i) animation_position[i] = std::fma(input.processed_velocity[i], STEP, input.processed_position[i]);
    controller::GroundJob job;
    job.contact_position = copied.position;
    job.contact_normal = {geometry.input_up_416.x, geometry.input_up_416.y, geometry.input_up_416.z, copied.normal[3]};
    job.support_frame = copied.support_frame;
    job.target_position = copied.target_position;
    job.target_normal = copied.target_normal;
    job.edge_position = copied.edge_position;
    job.edge_normal = copied.edge_normal;
    job.flags = copied.flags_176;
    job.support_id = copied.support_180;
    job.collision_displacements = input.collision_displacements;
    job.animation_motion = input.animation_motion;
    job.animation_velocity = input.animation_velocity;
    job.desired_direction = input.controls.state_656;
    job.animation_position = animation_position;
    job.requested_duration = input.requested_duration;
    job.mirrored = (input.flags_2476 & 4u) != 0;
    job.requested_phase = input.requested_phase;
    job.override_duration = input.override_duration;
    job.animation_directed = (input.flags_2488 & 0x08000000u) != 0;
    job.movement = input.controls.state_708;
    job.steering = input.controls.state_712;
    job.sprint_pressed = (input.flags_2484 & 0x00020000u) != 0;
    job.suppress_lean = (input.flags_2480 & 0x80u) != 0;
    job.suppress_minimum = suppress_minimum;
    job.target_frame_present = geometry.state_752;
    job.edge_active = geometry.state_753;
    job.target_frame = native_frame(geometry.frame_768);
    job.ignore_obstacle = (input.flags_2472 & 0x10000000u) != 0;
    return Prepared{job, geometry};
}

namespace detail {
inline Vector madd(const Vector& v, float s, const Vector& offset) {
    return {std::fma(v[0], s, offset[0]), std::fma(v[1], s, offset[1]), std::fma(v[2], s, offset[2]), std::fma(v[3], s, offset[3])};
}
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
            std::fma(-a[3], b[3], a[3] * b[3])};
}
inline Vector normalize(const Vector& v) {
    const float square = dot3(v, v);
    float inverse = rsqrt_estimate(square);
    for (int i = 0; i < 2; ++i) inverse = std::fma(inverse * 0.5f, std::fma(-square, inverse * inverse, 1.f), inverse);
    return {v[0] * inverse, v[1] * inverse, v[2] * inverse, v[3] * inverse};
}
} // namespace detail

// Frame-producing portion of Sync 82D31E64..82D32070. The same Ground state is updated in
// place; callers use this frame for Skeleton AND toolkit inputs.
inline Frame sync_frames(ground_entry::State& state, const ContactPrefix& contact, const controller::GroundResult& result) {
    using namespace detail;
    state.flags_144_to_150[3] = result.sliding;
    state.frame_80 = result.physical_frame;
    if ((contact.flags_176 & 1u) != 0) {
        Vector delta{};
        for (std::size_t i = 0; i < 4; ++i) delta[i] = contact.position[i] - state.frame_80[3][i];
        const float height = dot3(delta, state.frame_80[1]);
        // 82D31ECC ble skips the correction; unordered follows the arithmetic.
        if (!(height <= 0.f)) state.frame_80[3] = madd(state.frame_80[1], height, state.frame_80[3]);
    }
    Frame animation = result.animation_frame;
    if (state.flags_144_to_150[6]) {
        state.duration_180 -= STEP;
        if (!(state.duration_180 > 0.f)) {
            state.duration_180 = 0.f;
            state.flags_144_to_150[6] = false;
        }
        state.angle_172 *= biped_detail::f32(0x3f666666u);
        const float angle = std::fma(-state.angular_velocity_176, state.duration_180, state.angle_172);
        const auto [sin, cos] = biped_detail::sin_cos(angle);
        // Geometric host frame: do not publish Rodrigues permutation scratch W.
        const Vector base{cos * animation[2][0], 0.f * animation[2][0], -sin * animation[2][0], 0.f * animation[2][0]};
        const Vector forward = madd({sin, 0.f, cos, 0.f}, animation[2][2], madd({0.f, 1.f, 0.f, 0.f}, animation[2][1], base));
        // Original has no zero-length replacement on these two normalizations.
        const Vector right = normalize(cross(animation[1], forward));
        animation[0] = right;
        animation[1] = normalize(cross(forward, right));
        animation[2] = forward;
    }
    return animation;
}
} // namespace ground_job

// ================================================================ ground_sync.rs (+ math.rs)
// TU3 BipedGround Sync 82D31DC0, air decision 82D32338 and board update 82D324B0.
namespace ground_sync {
namespace math {
inline float dot(const Vector& a, const Vector& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline Vector scale(const Vector& v, float s) { return {v[0] * s, v[1] * s, v[2] * s, v[3] * s}; }
inline Vector sub(const Vector& a, const Vector& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline Vector madd(const Vector& a, float s, const Vector& b) {
    return {std::fma(a[0], s, b[0]), std::fma(a[1], s, b[1]), std::fma(a[2], s, b[2]), std::fma(a[3], s, b[3])};
}
inline Vector cross(const Vector& a, const Vector& b) {
    return {std::fma(-a[2], b[1], a[1] * b[2]), std::fma(-a[0], b[2], a[2] * b[0]), std::fma(-a[1], b[0], a[0] * b[1]),
            std::fma(-a[3], b[3], a[3] * b[3])};
}
inline float inverse(float sq) {
    float r = rsqrt_estimate(sq);
    for (int i = 0; i < 2; ++i) r = std::fma(r * 0.5f, std::fma(-sq, r * r, 1.f), r);
    return r;
}
inline Vector normalize_unchecked(const Vector& v) { return scale(v, inverse(dot(v, v))); }
inline Vector normalize_or(const Vector& v, const Vector& fallback) {
    const float sq = dot(v, v);
    const float r = inverse(sq);
    const float length = sq == 0.f ? 0.f : sq * r;
    return length > biped_detail::f32(0x358637bdu) ? scale(v, r) : fallback;
}
} // namespace math

struct CompletedMotion {
    Vector contact_position_192{};
    std::uint32_t contact_flags_368{};
    Frame physical_frame_848{};
    Frame animation_frame_912{};
    Vector vector_976{};
    Vector vector_992{};
    Vector vector_1008{};
    Vector vector_1040{};
    Vector vector_1056{};
    bool launch_1076{};
    bool flag_1077{};
};
struct Processed {
    Frame frame_192{};
    Vector position_592{};
    std::uint32_t flags_2476{};
    std::uint32_t flags_2480{};
    std::uint32_t flags_2484{};
    std::uint32_t flags_2488{};
    float elapsed_2664{};
    float value_2852{};
    ground_query::QueryContext query_context{};
};
// Actual state 40 settings. Values are loaded attributes, with no inferred defaults.
struct BoardSettings {
    Vector extent_0{};
    Vector extent_16{};
    Vector offset_32{};
    float angle_436{};
    float angle_440{};
    float margin_444{};
    float angle_452{};
    float angle_456{};
};
struct Bounds {
    Frame frame{};
    Vector extents{};
};
struct BoardLimits {
    float margin{};
    float angle_a{};
    float angle_b{};
};
// 82D2DCC0's seven vectors are all overwritten by Sync before 82D811C8.
struct ToolkitInput {
    std::array<Vector, 7> vectors{};
};

// Services (the Rust trait; a ground_query scene too): a caller type S with
//   Processed processed() const; auto prepare_biped_launch(); Vector skeleton_point_10960() const;
//   void launch_air(Launch, Vector); void update_skeleton(Frame, Vector);
//   BoardSettings board_settings() const; std::uint8_t board_flags_12836() const;
//   std::optional<Candidate> probe_board(Vector); std::array<std::uint32_t, 2> candidate_key_188(const Candidate&) const;
//   Vector bone_23_position(); bool classify_board(const Candidate&, Vector, Bounds, BoardLimits);
//   void query_board(Vector, Bounds, BoardLimits); void bind_board(std::array<std::uint32_t, 2>);
//   void commit_bound_board(); void commit_free_board(Frame); void reset_board();
//   void update_toolkit(ToolkitInput); float deck_half_wheelbase() const;
//   void submit_ground_query(ground_query::GroundQueryPacket);
//   std::vector<ground_query::Edge> edge_candidates(const ground_query::EdgeSearch&);  (errors throw)

// 82D32338: special contact/input flags suppress only the explicit jump request. Loss of
// contact and the controller's launch byte still trigger an air launch.
inline bool wants_air(const ground_entry::State& state, const CompletedMotion& motion, const Processed& p) {
    bool launch = (motion.contact_flags_368 & 1u) == 0 && p.elapsed_2664 > biped_detail::f32(0x3d4ccccdu);
    launch |= motion.launch_1076;
    if ((motion.contact_flags_368 & 8u) == 0 && (p.flags_2480 & 0x00020180u) == 0 && !state.flags_144_to_150[6])
        launch |= (p.flags_2476 & 0x00080000u) != 0;
    return launch;
}

// 82D2E250 with argument 7 = false: retain forward.w while flattening only y.
inline Bounds board_bounds(const Frame& frame, const Vector& offset, const Vector& extents) {
    using namespace math;
    Vector forward0 = frame[2];
    forward0[1] = 0.f;
    const Vector forward = normalize_or(forward0, {0.f, 0.f, 1.f, 0.f});
    const Vector up{0.f, 1.f, 0.f, 0.f};
    const Vector right = cross(up, forward);
    const Vector position = madd(up, offset[1], madd(forward, offset[2] + extents[2], frame[3]));
    return Bounds{{right, up, forward, position}, extents};
}

inline BoardLimits limits(float margin, float a, float b) {
    const float radians = biped_detail::f32(0x3c8efa35u);
    return BoardLimits{margin, a * radians, b * radians};
}

// 82D324B0. The caller clears 144; a failed probe deliberately preserves that byte.
template <class S>
void update_board(ground_entry::State& state, S& services) {
    using namespace math;
    const BoardSettings settings = services.board_settings();
    const Frame original_frame = services.processed().frame_192;
    const Bounds bounds = board_bounds(original_frame, settings.offset_32, settings.extent_16);
    const Vector position = services.processed().position_592;
    if ((services.board_flags_12836() & 0x40u) != 0) {
        if (auto candidate = services.probe_board(position)) {
            // The probe may change live processed/settings state.
            const BoardSettings probed = services.board_settings();
            const Frame frame = services.processed().frame_192;
            const Bounds inner = board_bounds(frame, probed.offset_32, scale(probed.extent_0, biped_detail::f32(0x3f733333u)));
            const BoardSettings again = services.board_settings();
            const BoardLimits limit = limits(again.margin_444, again.angle_452, again.angle_436);
            const Vector bone = services.bone_23_position();
            state.flags_144_to_150[0] = services.classify_board(*candidate, bone, inner, limit);
            if (state.flags_144_to_150[0]) {
                const auto key = services.candidate_key_188(*candidate);
                state.counter_152 = key[0];
                state.counter_156 = key[1];
            }
        }
    }
    const BoardSettings last = services.board_settings();
    services.query_board(position, bounds, limits(last.margin_444, last.angle_456, last.angle_440));
    if (state.flags_144_to_150[0]) {
        services.bind_board(std::array<std::uint32_t, 2>{state.counter_152, state.counter_156});
        services.commit_bound_board();
    } else {
        services.commit_free_board(original_frame);
    }
}

// Full Sync order; returns whether a new geometry packet was submitted. Scene failure
// (an exception from edge_candidates) propagates after the completed physical updates.
template <class S>
bool sync(ground_entry::State& state, const CompletedMotion& motion, S& services) {
    using namespace math;
    state.flags_144_to_150[2] = wants_air(state, motion, services.processed());
    if (state.flags_144_to_150[2]) {
        auto launch = services.prepare_biped_launch();
        const Vector point0 = services.skeleton_point_10960();
        const Frame& frame = motion.animation_frame_912;
        const Vector point = madd(frame[2], point0[2], madd(frame[1], point0[1], madd(frame[0], point0[0], frame[3])));
        services.launch_air(std::move(launch), point);
    }
    state.flags_144_to_150[0] = false;
    state.flags_144_to_150[3] = motion.flag_1077;
    state.frame_80 = motion.physical_frame_848;
    if ((motion.contact_flags_368 & 1u) != 0) {
        const Vector up = state.frame_80[1];
        const float distance = dot(sub(motion.contact_position_192, state.frame_80[3]), up);
        if (!(distance <= 0.f)) state.frame_80[3] = madd(up, distance, state.frame_80[3]);
    }
    Frame animation = motion.animation_frame_912;
    if (state.flags_144_to_150[6]) {
        state.duration_180 -= biped_detail::f32(0x3c888889u);
        if (!(state.duration_180 > 0.f)) {
            state.duration_180 = 0.f;
            state.flags_144_to_150[6] = false;
        }
        state.angle_172 *= biped_detail::f32(0x3f666666u);
        const float angle = std::fma(-state.angular_velocity_176, state.duration_180, state.angle_172);
        const auto [sin, cos] = biped_detail::sin_cos(angle);
        const Vector forward =
            madd({sin, 0.f, cos, sin}, animation[2][2], madd({0.f, 1.f, 0.f, 0.f}, animation[2][1], scale({cos, 0.f, -sin, cos}, animation[2][0])));
        // Native branch has no zero fallback on either cross normalization.
        const Vector right = normalize_unchecked(cross(animation[1], forward));
        animation[0] = right;
        animation[1] = normalize_unchecked(cross(forward, right));
        animation[2] = forward;
    }
    services.update_skeleton(animation, motion.vector_1056);
    {
        const Processed p = services.processed();
        if ((p.flags_2484 & 0x20000000u) == 0 && (p.flags_2480 & 0x00040000u) == 0 && !(p.value_2852 > 0.f)) {
            if ((p.flags_2476 & 0x00400000u) != 0) {
                if (!state.flags_144_to_150[4]) update_board(state, services);
                else if (!(p.elapsed_2664 <= 0.5f)) state.flags_144_to_150[4] = false;
            } else {
                services.reset_board();
            }
        }
    }
    services.update_toolkit(ToolkitInput{{state.frame_80[3], motion.vector_1008, motion.vector_992, motion.vector_976, motion.vector_1040,
                                          animation[1], animation[0]}});
    const Processed p = services.processed();
    const ground_query::Frame frame = ground_job::query_frame(state.frame_80);
    const ground_query::EdgeSearch search = ground_query::edge_search(frame, p.query_context, ground_job::xyz(motion.vector_1040), p.flags_2488);
    const std::vector<ground_query::Edge> candidates = services.edge_candidates(search);
    if (const auto edge = ground_query::select_edge(search, candidates)) {
        if (auto packet = ground_query::prepare_packet(frame, p.query_context, *edge, services.deck_half_wheelbase())) {
            services.submit_ground_query(*packet);
            return true;
        }
    }
    return false;
}
} // namespace ground_sync

// ================================================================ ground_reckoning.rs
// Original Reckoning::UpdateBiped 82D8E3E0, using the existing shared owners (the riding
// GroundOrientation / ReckoningFrames and the air BodySpin / AirState of the viewer).
// 82D8E458 explicitly clears velocity; riding acceleration/damping is absent.
namespace ground_reckoning {
struct Settings {
    Vector ground_normal_smoothing{};
    const PointGraph<8>& tilt_vs_rotation;
    const PointGraph<8>& tilt_vs_slope;
};
struct Input {
    Vector previous_up{}; // actual current reckoning 1152, all four original lanes
    Vector requested_up{};
    Vector requested_forward{};
    float blend{};
    bool reverse_stance{};
    bool enable_body_spin_input{};
    float physical_body_spin_2812{};
};
// Four-lane publications let the canonical owner retain every computed lane.
struct Output {
    Vector dynamic_up_1136{};
    Vector up_1152{};
    Vector target_1168{};
    Vector velocity_1184{};
    Vector ground_normal_1216{};
};
inline Output update(reference::GroundOrientation& orientation, reference::ReckoningFrames& frames, reference::BodySpinState& body_spin,
                     reference::AirState& air, const Settings& settings, const Input& input) {
    const auto xyz = [](const Vector& v) { return Vector{v[0], v[1], v[2], 0.f}; }; // Vector3 lanes
    orientation.dynamic_up = xyz(input.previous_up);
    frames.target_lean_angle = 0.f;
    air.secondary_lean_angle = 0.f;
    if (!::skate3::viewer::reference::rust_parity::keep_ground_blend_in_air) orientation.ground_blend = 0.f; // Reckoning+1580 (82D8E450): the same float as the ground update's blend accumulator
    orientation.up_velocity = ZERO;
    const Vector ground = orientation.ground_filter.update(settings.ground_normal_smoothing, input.requested_up);
    orientation.ground_normal = xyz(ground);
    frames.heading = input.requested_forward;
    const float retained = 1.f - input.blend;
    Vector candidate{};
    for (std::size_t i = 0; i < 4; ++i) candidate[i] = std::fma(input.previous_up[i], input.blend, input.requested_up[i] * retained);
    const float square = dot3(candidate, candidate);
    const float inverse = contact_correction::inverse_length(square);
    const float length = square == 0.f ? 0.f : square * inverse;
    Vector up = input.previous_up;
    if (length > biped_detail::f32(0x358637bdu)) up = {candidate[0] * inverse, candidate[1] * inverse, candidate[2] * inverse, candidate[3] * inverse};
    orientation.up = xyz(up);
    orientation.target = xyz(up);
    orientation.slow_filter.filter(up);
    orientation.fast_filter.filter(up);
    orientation.slow_filter.publish_current(up);
    orientation.fast_filter.publish_current(up);
    // reckoning_frames.rs calculate_transform 82D8D688 (complete: body-flip composition, inverse).
    reference::calculate_flipped_transform(frames, up, ground);
    frames.calculate_tilt(input.reverse_stance, settings.tilt_vs_rotation, settings.tilt_vs_slope);
    reference::body_spin_update_ground(body_spin, input.enable_body_spin_input ? input.physical_body_spin_2812 : 0.f);
    return Output{input.previous_up, up, up, ZERO, ground};
}
} // namespace ground_reckoning

// ================================================================ ground_lifecycle.rs (+ submodules)
// BipedGround Exit 82D30CC0, PostPhysics 82D32AA0 and FillPhysOut 82D32D38.
namespace ground_lifecycle {
namespace detail {
inline float dot(const Vector& a, const Vector& b) { return (a[0] * b[0] + a[1] * b[1]) + a[2] * b[2]; }
inline float length(const Vector& v) {
    const float q = dot(v, v);
    float r = rsqrt_estimate(q);
    for (int i = 0; i < 2; ++i) r = std::fma(r * 0.5f, std::fma(-q, r * r, 1.f), r);
    return q == 0.f ? 0.f : q * r;
}
} // namespace detail

// collision.rs: complete 82D90148, borrowing the existing shared wipeout request owner.
struct CollisionSettings {
    // physics_wipeout/default layout 96..120.
    float vehicle_scalar{};
    float vehicle_contact{};
    float maximum_displacement{};
    float maximum_arm_contact{};
    float maximum_body_contact{};
    float minimum_speed{};
    float maximum_squash{};
    float special_scalar{}; // actual attribute 472174920C68FBE3, required when processed 2480 bit 7
};
struct CollisionInput {
    const wipeout::Frame& shared;
    Vector skeleton_velocity_16336{};
    bool contact_flag_4072{};
    float contact_force_4056{};
};
inline void check_collision(wipeout::Requests& requests, const CollisionSettings& s, const CollisionInput& i) {
    using detail::dot;
    requests.mode = 4;
    if (dot(i.skeleton_velocity_16336, i.skeleton_velocity_16336) <= s.minimum_speed * s.minimum_speed) return;
    const float requested = (i.shared.flags_2480 & 0x80u) != 0 ? s.special_scalar : 1.f;
    // The source loads vehicle_scalar whenever the contact flag is present, even when the
    // vehicle_contact comparison does not emit reason 7.
    float vehicle = 1.f;
    if (i.contact_flag_4072) {
        if (i.contact_force_4056 > s.vehicle_contact) requests.request(7, 0.f);
        vehicle = s.vehicle_scalar;
    }
    const float scalar = requested - vehicle >= 0.f ? vehicle : requested;
    if (i.shared.maximum_pose_error > scalar * s.maximum_squash) {
        requests.request(18, 0.f);
    } else {
        const float limit = s.maximum_displacement * scalar;
        if (dot(i.shared.pose_error, i.shared.pose_error) > limit * limit) requests.request(1, 0.f);
        else if (wipeout::regional_force(i.shared, s.maximum_body_contact * scalar, s.maximum_arm_contact * vehicle)) requests.request(0, 0.f);
    }
}

// exit.rs: 82D30CC0 lifecycle ordering. ExitServices: refresh_toolkit_contacts(),
// clear_toolkit_exit_fields(), bool ground_geometry_active(), release_ground_geometry(),
// clear_ground_geometry_active().
template <class E>
void exit(E& services) {
    services.refresh_toolkit_contacts();
    services.clear_toolkit_exit_fields();
    if (services.ground_geometry_active()) {
        services.release_ground_geometry();
        services.clear_ground_geometry_active();
    }
}

// post.rs
struct PostInput {
    CollisionInput collision;
    std::uint32_t processed_flags_2484{};
    Vector processed_velocity_608{};
    Vector skeleton_displacement_16288{};
    Vector skeleton_displacement_16304{};
    std::uint32_t ground_kind_356{};
    // HOST (CE, user 2026-12-12: "if you dont flip out a darkcatch before landing alot of the time it just bails you even at low
    // speed, it should like make you stumble normally"): the run-out started from a dark landing (the board dark side up within
    // the last ticks, main.cpp). Its run-out clip (SS_RUNOUT_GROUND) asks for a 93 deg turn from the root, so a straight dark
    // landing already needs 1.63 rad, past the pi/2 below: any lean the other way made the run-out a wipeout (MEASURED, hidden
    // runs: straight 1.63 survives on the 0.9 decay only, a spun landing 2.97 -> WipeoutGround). Retail stumbles; no TU3
    // recording of a dark landing to check the cause against, so the turn (and the backward-motion check after it) do not
    // turn THIS run-out into a wipeout; the other reasons (airborne, steep ground, the body over) still do.
    bool dark_runout{};
};
inline void post_physics(ground_entry::State& state, wipeout::Requests& requests, const CollisionSettings& settings, const PostInput& input) {
    using namespace detail;
    check_collision(requests, settings, input.collision);
    if ((input.processed_flags_2484 & 0x400u) != 0) {
        if (state.flags_144_to_150[6] && state.flags_144_to_150[2]) requests.request(31, 0.f);
        state.elapsed_168 = 0.f;
        const bool turn = state.angle_172 > biped_detail::f32(0x3fc90fdbu);
        if (input.dark_runout && turn && !state.flags_144_to_150[2] && input.ground_kind_356 != 2 && input.ground_kind_356 != 4 &&
            !(0.5f > state.frame_80[1][1])) {
            // (HOST, dark_runout above) the stumble goes on
        } else if (state.flags_144_to_150[2] || turn || input.ground_kind_356 == 2 ||
            input.ground_kind_356 == 4 || 0.5f > state.frame_80[1][1]) {
            requests.request(31, 0.f);
        } else if (!(dot(input.processed_velocity_608, input.skeleton_displacement_16304) >=
                     length(input.processed_velocity_608) * biped_detail::f32(0xbca3d70au))) {
            requests.request(32, 0.f);
        }
    } else {
        const float a = std::fabs(dot(input.skeleton_displacement_16304, state.frame_80[1]));
        const float b = std::fabs(dot(input.skeleton_displacement_16288, state.frame_80[1]));
        if (a > biped_detail::f32(0x3eb33333u) || b > biped_detail::f32(0x3e19999au)) state.elapsed_168 += biped_detail::f32(0x3c888889u);
        else state.elapsed_168 = 0.f;
        if (!(state.elapsed_168 < biped_detail::f32(0x3d4cccceu))) requests.request(32, 0.f);
    }
    if (state.flags_144_to_150[1]) requests.request(28, 0.f);
}

// publication.rs
struct PublicationInput {
    std::array<bool, 3> ground_flags_752_to_754{};
    std::uint32_t contact_flags_368{};
    Vector contact_position_192{};
    Vector query_position_816{};
    std::uint32_t processed_flags_2476{};
    std::uint32_t ground_kind_356{};
    float ground_scalar_360{};
    Vector motion_vector_1040{};
    Vector motion_up_864{};
    std::array<std::array<bool, 3>, 2> hand_flags{}; // actual hand manager flags 105/106/107 and 217/218/219
};
// Only fields written by 82D32D38 / 82D785F8; the caller preserves all other output.
struct Publication {
    std::uint32_t physics_counter_36{};
    std::uint32_t physics_counter_40{};
    bool physics_flag_86{};
    bool offboard_flag_304{};
    std::uint32_t offboard_kind_88{};
    float offboard_scalar_112{};
    bool offboard_flag_329{};
    bool offboard_flag_330{};
    float offboard_distance_116{};
    bool offboard_flag_334{};
    float offboard_scalar_32{};
    bool offboard_flag_328{};
    Vector animation_vector_144{};
    bool animation_flag_164{};
    std::array<bool, 2> offboard_hand_flags_306_307{};
    bool operator==(const Publication&) const = default;
};
inline Publication publish(const ground_entry::State& state, const PublicationInput& i) {
    const bool near_ground = i.ground_flags_752_to_754[1] || !(state.distance_164 >= biped_detail::f32(0x3daaaaabu));
    const bool blocked = state.flags_144_to_150[3] || (i.contact_flags_368 & 8u) != 0;
    float distance = biped_detail::f32(0x501502f9u);
    if (i.ground_flags_752_to_754[0] && (i.contact_flags_368 & 1u) != 0) {
        Vector d{};
        for (std::size_t n = 0; n < 4; ++n) d[n] = i.contact_position_192[n] - i.query_position_816[n];
        distance = detail::length(d);
    }
    const float projection = detail::dot(i.motion_up_864, i.motion_vector_1040);
    Publication p;
    p.physics_counter_36 = state.counter_152;
    p.physics_counter_40 = state.counter_156;
    p.physics_flag_86 = (i.processed_flags_2476 & 0x00400000u) != 0 && !state.flags_144_to_150[0];
    p.offboard_flag_304 = state.flags_144_to_150[0];
    p.offboard_kind_88 = i.ground_kind_356;
    p.offboard_scalar_112 = i.ground_scalar_360;
    p.offboard_flag_329 = blocked;
    p.offboard_flag_330 = near_ground && !blocked;
    p.offboard_distance_116 = distance;
    p.offboard_flag_334 = i.ground_flags_752_to_754[2];
    p.offboard_scalar_32 = state.flags_144_to_150[2] ? 1.f : 0.f;
    p.offboard_flag_328 = state.flags_144_to_150[2];
    for (std::size_t n = 0; n < 4; ++n) p.animation_vector_144[n] = i.motion_vector_1040[n] - i.motion_up_864[n] * projection;
    p.animation_flag_164 = true;
    for (std::size_t n = 0; n < 2; ++n) {
        const auto& f = i.hand_flags[n];
        p.offboard_hand_flags_306_307[n] = (f[0] && !f[1]) || f[2];
    }
    return p;
}
} // namespace ground_lifecycle

// ================================================================ stock settings loaders
// skate-game physics/offboard/settings.rs (+ settings/{board,curves,metrics}.rs) and
// offboard/collision_settings.rs, plus the Biped reckoning callback's physics_reckoning
// fields (skate-game offboard/skeleton_ground/state.rs). Required stock fields fail loading
// (std::runtime_error with the reference's messages).
namespace settings {
namespace curves {
// PointNegGraphData has four bounds followed by N X values and N Y values.
template <std::size_t N>
std::pair<PointGraph<N>, std::array<float, 4>> parse(const std::array<std::uint32_t, 4 + 2 * N>& words) {
    std::array<float, 4 + 2 * N> values{};
    for (std::size_t i = 0; i < values.size(); ++i) values[i] = std::bit_cast<float>(words[i]);
    for (const float v : values)
        if (!std::isfinite(v)) throw std::runtime_error("Non-finite native graph value");
    PointGraph<N> graph;
    for (std::size_t i = 0; i < N; ++i) {
        graph.x[i] = values[4 + i];
        graph.y[i] = values[4 + N + i];
    }
    // Duplicate authored X knots are valid and retained in source order.
    for (std::size_t i = 0; i + 1 < N; ++i)
        if (graph.x[i] > graph.x[i + 1]) throw std::runtime_error("Native graph X values are not ordered");
    return {graph, {values[0], values[1], values[2], values[3]}};
}
template <std::size_t N>
std::pair<PointGraph<N>, std::array<float, 4>> load(const anim::StockCollections& data, const char* cls, const char* name) {
    const auto field = data.field(cls, "default", name);
    if (field.type != assets::attrib_hash64("Sk8::PointNegGraphData" + std::to_string(N)))
        throw std::runtime_error("Expected PointNegGraphData" + std::to_string(N) + " at " + cls + "/default/" + name);
    if (field.data.size() != (4 + 2 * N) * 4)
        throw std::runtime_error(std::string(cls) + "/default/" + name + ": Invalid native graph payload length");
    try {
        return parse<N>(data.words<4 + 2 * N>(cls, "default", name));
    } catch (const std::runtime_error& e) {
        throw std::runtime_error(std::string(cls) + "/default/" + name + ": " + e.what());
    }
}
} // namespace curves

namespace metrics {
inline constexpr std::array<const char*, 3> CLIPS{"NB_WALK_FWD_CYC", "NB_RUN_FWD_CYC", "NB_SPRINT_FWD_CYC"};
// 82D16680 uses the first matching record; 82D164F8 multiplies the authored end by the
// clip length (frames / fps), including end = -1.
inline std::optional<controller::ClipMetric> metric(const anim::ClipMetadata& clip) {
    const anim::ClipAttribute* attribute = nullptr;
    for (const auto& a : clip.attributes)
        if (a.name == "ANIMTRANSZ") {
            attribute = &a;
            break;
        }
    if (!attribute) return std::nullopt;
    // All three actual stock records are scalar; reject unsupported encodings.
    if (attribute->type_id != 0) throw std::runtime_error(clip.name + ": AnimTransZ expected scalar stock record");
    if (attribute->payload_words.empty()) throw std::runtime_error(clip.name + ": truncated AnimTransZ");
    const float translation_z = std::bit_cast<float>(attribute->payload_words.front());
    const float length = std::bit_cast<float>(clip.frames_bits) / std::bit_cast<float>(clip.fps_bits);
    const float end_time = std::bit_cast<float>(attribute->end_bits) * length;
    if (!std::isfinite(translation_z) || !std::isfinite(end_time) || end_time == 0.f)
        throw std::runtime_error(clip.name + ": invalid AnimTransZ metric");
    return controller::ClipMetric{translation_z, end_time};
}
inline std::array<std::optional<controller::ClipMetric>, 3> load(const anim::AnimationMetadata& metadata) {
    const auto one = [&](const char* name) {
        const anim::ClipMetadata& clip = metadata.clip(name);
        const anim::BankSource* source = metadata.source_for(name);
        if (!source) throw std::runtime_error(std::string("Missing bank identity for ") + name);
        std::string bank = source->source_bank;
        std::string expected = "OffBoard.abin";
        const auto lower = [](std::string s) {
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        };
        if (lower(bank) != lower(expected)) throw std::runtime_error(std::string(name) + ": expected actual OffBoard.abin source");
        return metric(clip);
    };
    return {one(CLIPS[0]), one(CLIPS[1]), one(CLIPS[2])};
}
} // namespace metrics

namespace board {
// Ground ctor 82D305D8 passes state36 to 82B97060 (physics_state_offboard/default); 82B6CC78
// stores the returned collection layout at wrapper4 = state40.
inline ground_sync::BoardSettings load(const anim::StockCollections& data) {
    const char* cls = "physics_state_offboard";
    const auto real = [&](const char* name) { return data.real(cls, "default", name); };
    const auto vector = [&](const char* name) {
        const auto field = data.field(cls, "default", name);
        if (field.type != assets::attrib_hash64("Math::Vector3")) throw std::runtime_error(std::string(name) + ": expected stock Vector3");
        const auto w = data.words<4>(cls, "default", name);
        Vector value{};
        for (std::size_t i = 0; i < 4; ++i) value[i] = std::bit_cast<float>(w[i]);
        for (const float v : value)
            if (!std::isfinite(v)) throw std::runtime_error(std::string(name) + ": non-finite vector");
        return value;
    };
    ground_sync::BoardSettings s;
    s.extent_0 = vector("GrabBoxSizeGrabbing");
    s.extent_16 = vector("GrabBoxSize");
    s.offset_32 = vector("GrabBoxOffset");
    s.angle_436 = real("GrabSplineMaxAngleToHorizontalGrabbing");
    s.angle_440 = real("GrabSplineMaxAngleToHorizontal");
    s.margin_444 = real("GrabSplineEndExclusion");
    s.angle_452 = real("GrabSplineAngleLimitGrabbing");
    s.angle_456 = real("GrabSplineAngleLimit");
    return s;
}
} // namespace board

// Stock Biped settings 82D7B630 and metric queries 82D7AFD8 / 82D16680.
struct Settings {
    controller::Settings controller;
    ground_sync::BoardSettings board;
    std::array<std::optional<controller::ClipMetric>, 3> metrics{};
    PointGraph<8> movement_vs_stick_angle; // 82D310F8 full key DF759B46440F16E9
    PointGraph<8> turn_vs_stick_angle;     // 82D310F8 full key 2DD95B399BAE313E
    air_launch::Settings air_launch;

    // Share the same native ABIN metadata loaded for the skater animation. Required stock
    // fields/banks/clips fail loading; an absent matching attribute is nullopt.
    static Settings load(const anim::StockCollections& data, const anim::AnimationMetadata& metadata) {
        const auto biped = [&](const char* name) { return curves::load<8>(data, "physics_biped", name); };
        const auto [sprint_blend, bounds] = biped("Hash_6B93C51256A30FB4");
        Settings s;
        s.controller.movement_intent.sprint_speed = curves::load<4>(data, "physics_biped", "Hash_7209DCFDF3015EBF").first;
        s.controller.movement_intent.normal_speed = curves::load<16>(data, "physics_biped", "SpeedVsInput").first;
        s.controller.movement_intent.sprint_blend = sprint_blend;
        s.controller.movement_intent.sprint_time_cap = bounds[2];
        s.controller.movement_intent.slide_steering = biped("AutoTurnVsAngle").first;
        s.controller.movement_velocity.slope_speed_scalar = biped("Hash_31309236050A8F09").first;
        s.controller.movement_velocity.slope_mode_speed = biped("Hash_CE45C724B30F9134").first;
        s.controller.movement_velocity.turn_vs_speed = biped("TurnVsSpeed").first;
        s.controller.movement_velocity.turn_delta_vs_speed = biped("TurnDeltaVsSpeed").first;
        s.controller.slide_vs_slope = biped("SlideVsSlope").first;
        s.controller.slide_vs_speed = biped("SlideVsSpeed").first;
        s.metrics = metrics::load(metadata);
        s.board = board::load(data);
        s.movement_vs_stick_angle = curves::load<8>(data, "physics_state_offboard", "Hash_DF759B46440F16E9").first;
        s.turn_vs_stick_angle = curves::load<8>(data, "physics_state_offboard", "TurnVsStickAngle").first;
        s.air_launch.jump_speed_scalar = data.real("physics_biped", "default", "JumpSpeedScalar");
        s.air_launch.jump_height = data.real("physics_biped", "default", "JumpHeight");
        return s;
    }
};

// skate-game offboard/skeleton_ground/state.rs: the Biped reckoning callback's stock fields
// (GroundNormalSmoothing, TiltVsRotGround, TiltVsSlopeGround; plain 16-word graphs).
struct ReckoningSettings {
    Vector ground_normal_smoothing{};
    PointGraph<8> tilt_vs_rotation;
    PointGraph<8> tilt_vs_slope;
    static ReckoningSettings load(const anim::StockCollections& data) {
        const auto graph = [&](const char* field) {
            const auto w = data.words<16>("physics_reckoning", "default", field);
            PointGraph<8> g;
            for (std::size_t i = 0; i < 8; ++i) {
                g.x[i] = std::bit_cast<float>(w[i]);
                g.y[i] = std::bit_cast<float>(w[8 + i]);
            }
            return g;
        };
        ReckoningSettings s;
        const auto w = data.words<4>("physics_reckoning", "default", "GroundNormalSmoothing");
        for (std::size_t i = 0; i < 4; ++i) s.ground_normal_smoothing[i] = std::bit_cast<float>(w[i]);
        s.tilt_vs_rotation = graph("TiltVsRotGround");
        s.tilt_vs_slope = graph("TiltVsSlopeGround");
        return s;
    }
    ground_reckoning::Settings view() const { return ground_reckoning::Settings{ground_normal_smoothing, tilt_vs_rotation, tilt_vs_slope}; }
};
} // namespace settings

// offboard/collision_settings.rs: stock physics_wipeout fields consumed by Biped collision
// check 82D90148 (also skate-game biped_ground/lifecycle.rs load_collision_settings).
namespace collision_settings {
inline ground_lifecycle::CollisionSettings load(const anim::StockCollections& data) {
    const auto value = [&](const char* name) { return data.real("physics_wipeout", "default", name); };
    ground_lifecycle::CollisionSettings s;
    s.vehicle_scalar = value("Wipeout_OB_VehicleScalar");
    s.vehicle_contact = value("Wipeout_OB_VehicleContact");
    s.maximum_displacement = value("Wipeout_OB_SkeletonMaxDisp");
    s.maximum_arm_contact = value("Wipeout_OB_SkeletonMaxContactArms");
    s.maximum_body_contact = value("Wipeout_OB_SkeletonMaxContact");
    s.minimum_speed = value("Wipeout_OB_MinSpeed");
    s.maximum_squash = value("Wipeout_OB_MaxSquash");
    s.special_scalar = value("Hash_472174920C68FBE3");
    return s;
}
} // namespace collision_settings

} // namespace skate3::viewer::reference::offboard
