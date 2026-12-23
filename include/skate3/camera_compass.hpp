// ==== camera ==== Exact native-arithmetic pieces of the normal camera subject the retail Low camera
// (camera_rig.cpp) needs for the off-board and hand plant shots, ported from the read-only Rust
// reference (skate 3 recomp 2e16697), lane for lane and in the reference's operation order:
//   orbit compass (heading 6)      skate-core camera/compass_orbit.rs   update_orbit, TU3 82DF4100
//   follow compass (heading 7)     skate-core camera/compass.rs         update_follow
//   camera-side compass (heading 8) skate-core camera/compass.rs         Compass::update tail
//   heading / wrap / wrap_floor    skate-core camera/compass.rs 82DF3888, rig_tracking.rs wrap_vmx
//   atan_ratio                     skate-core camera/manager_incline.rs
//   atan                           skate-core input/angle.rs (native SIMD atan 82473B98)
//   sin / cos                      skate-core trigonometry.rs (standalone 824531C8 / 82473930)
//   length / refined_reciprocal    skate-core camera/vector_tracker.rs, orientation_math.rs normalize
//   subject transform selection    skate-core camera/subject_pose.rs 82DF80D8
//   effective skeleton root        skate-game camera/publication.rs effective_skeleton_root (82BE3650)
// The rest of camera_rig.cpp keeps its plain float math (research/CAMERA.md); these functions are
// replayed word for word by CTest respawn_camera_vs_rust (tools/deck_viewer/respawn_camera_vs_rust.cpp).
#pragma once
#include <array>
#include "skate3/bit_cast.hpp"
#include <cmath>
#include <cstdint>
#include <utility>

namespace skate3::research::camera_native {
using V4 = std::array<float, 4>;
using M4 = std::array<V4, 4>; // columns Ri, Up, At, translation

inline float bits(std::uint32_t w) { return skate3::bit_cast<float>(w); }
inline constexpr std::uint32_t kPiBits = 0x40490fdbu, kTauBits = 0x40c90fdbu, kHalfPiBits = 0x3fc90fdbu;

// vector_tracker.rs refined_reciprocal (two Newton steps on the estimate).
inline float refined_reciprocal(float value) {
    float estimate = 1.f / value;
    for (int i = 0; i < 2; ++i) estimate = std::fmaf(estimate, std::fmaf(-estimate, value, 1.f), estimate);
    return estimate;
}
// vector_tracker.rs dot / length (dot3, refined reciprocal square root, 0 for 0).
inline float dot3(const V4& a, const V4& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline float length(const V4& v) {
    const float square = dot3(v, v);
    float estimate = 1.f / std::sqrtf(square);
    for (int i = 0; i < 2; ++i) {
        const float residual = std::fmaf(-square, estimate * estimate, 1.f);
        estimate = std::fmaf(estimate * 0.5f, residual, estimate);
    }
    return square == 0.f ? 0.f : square * estimate;
}
// orientation_math.rs normalize (every lane scaled).
inline V4 normalize(const V4& v) {
    const float square = dot3({v[0], v[1], v[2], 0.f}, {v[0], v[1], v[2], 0.f});
    float inverse = 1.f / std::sqrtf(square);
    for (int i = 0; i < 2; ++i) inverse = std::fmaf(inverse * 0.5f, std::fmaf(-square, inverse * inverse, 1.f), inverse);
    return {v[0] * inverse, v[1] * inverse, v[2] * inverse, v[3] * inverse};
}
inline V4 sub(const V4& a, const V4& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2], a[3] - b[3]}; }
inline V4 add(const V4& a, const V4& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2], a[3] + b[3]}; }
inline V4 horizontal(const V4& v) { return {v[0], 0.f, v[2], v[3]}; }
// compass_orbit.rs cross / rotate.
inline V4 cross(const V4& a, const V4& b) {
    return {std::fmaf(-a[2], b[1], a[1] * b[2]), std::fmaf(-a[0], b[2], a[2] * b[0]), std::fmaf(-a[1], b[0], a[0] * b[1]), 0.f};
}
inline V4 rotate(const V4& q, const V4& v) {
    const V4 first = cross(q, v);
    V4 intermediate{};
    for (int i = 0; i < 4; ++i) intermediate[i] = std::fmaf(q[3], v[i], first[i]);
    const V4 second = cross(q, intermediate);
    V4 out{};
    for (int i = 0; i < 4; ++i) out[i] = std::fmaf(2.f, second[i], v[i]);
    return out;
}
// manager_state.rs clamp.
inline float clamp(float value, float low, float high) {
    value = low - value >= 0.f ? low : value;
    return high - value >= 0.f ? value : high;
}
// input/angle.rs refined_reciprocal (NaN keeps the estimate) and atan.
inline float atan_refined_reciprocal(float value) {
    const float initial = 1.f / value;
    const float first = std::fmaf(initial, std::fmaf(-value, initial, 1.f), initial);
    const float second = std::fmaf(first, std::fmaf(-value, first, 1.f), first);
    return std::isnan(first) ? initial : second;
}
inline float atan(float value) {
    const float absolute = std::fabs(value);
    const bool invert = absolute > 1.f;
    const float reduced = invert ? atan_refined_reciprocal(absolute) : absolute;
    const bool transform = reduced > bits(0x3e8930a3u);
    const float offset = transform ? (invert ? bits(0x3f860a92u) : bits(0x3f060a92u)) : (invert ? bits(kHalfPiBits) : 0.f);
    const float transformed = (std::fmaf(reduced, bits(0x3f3b67afu), reduced) - 1.f) * atan_refined_reciprocal(reduced + bits(0x3fddb3d7u));
    const float t = transform ? transformed : reduced;
    const float square = t * t;
    float numerator = std::fmaf(square, bits(0xbf566bd7u), bits(0xc107e9fbu));
    numerator = std::fmaf(square, numerator, bits(0xc1a40bfeu));
    numerator = std::fmaf(square, numerator, bits(0xc15b0533u));
    float denominator = std::fmaf(square, square + bits(0x4170624fu), bits(0x426e5052u));
    denominator = std::fmaf(square, denominator, bits(0x42ac5090u));
    denominator = std::fmaf(square, denominator, bits(0x422443e6u));
    const float polynomial = std::fmaf(t, (numerator * square) * atan_refined_reciprocal(denominator), t);
    float result = bits(0x39800000u) > std::fabs(t) ? t : polynomial;
    result = (invert ? -result : result) + offset;
    result = value < 0.f ? -result : result;
    result = value > bits(0x7e800000u) ? bits(kHalfPiBits) : result;
    return -bits(0x7e800000u) > value ? -bits(kHalfPiBits) : result;
}
// manager_incline.rs atan_ratio.
inline float atan_ratio(float numerator, float denominator) {
    const float initial = 1.f / denominator;
    const float inverse = std::fmaf(initial, std::fmaf(-initial, denominator, 1.f), initial);
    float angle = atan(std::fmaf(numerator, inverse, 0.f));
    const std::uint32_t sign = skate3::bit_cast<std::uint32_t>(numerator) & 0x8000'0000u;
    if (0.f > denominator) angle = bits(kPiBits | sign) + angle;
    if (denominator == 0.f) angle = bits(kHalfPiBits | sign);
    return angle;
}
// trigonometry.rs standalone sin (824531C8) and cos (82473930).
inline float sin(float angle) {
    const float turns = std::nearbyintf(angle * bits(0x3E22F983u));
    const float x = std::fmaf(-bits(kTauBits), turns, angle);
    const float x2 = x * x;
    float power = x * x2, result = x;
    for (const std::uint32_t c : {0xBE2AAAABu, 0x3C088889u, 0xB9500D01u, 0x3638EF1Du, 0xB2D7322Bu, 0x2F309231u, 0xAB573F9Fu, 0x274A963Cu,
                                  0xA317A4DAu, 0x1EB8DC78u, 0x9A3B0DA1u}) {
        result = std::fmaf(bits(c), power, result);
        power *= x2;
    }
    return result;
}
inline float cos(float angle) {
    const float turns = std::nearbyintf(angle * bits(0x3e22f983u));
    const float x = std::fmaf(-bits(kTauBits), turns, angle);
    const float x2 = x * x, x4 = x2 * x2, x6 = x4 * x2, x8 = x4 * x4, x10 = x6 * x4, x12 = x6 * x6, x14 = x8 * x6, x16 = x8 * x8;
    const float x18 = x10 * x8, x22 = x12 * x10, x20 = x10 * x10;
    float value = std::fmaf(-0.5f, x2, 1.f);
    const std::array<std::pair<float, std::uint32_t>, 10> terms{{{x4, 0x3d2aaaabu}, {x6, 0xbab60b61u}, {x8, 0x37d00d01u}, {x10, 0xb493f27eu},
                                                                 {x12, 0x310f76c8u}, {x14, 0xad49cba5u}, {x16, 0x29573f9fu}, {x18, 0xa53413c3u},
                                                                 {x20, 0x20f2a15du}, {x22, 0x9c8671cbu}}};
    for (const auto& [power, coefficient] : terms) value = std::fmaf(bits(coefficient), power, value);
    return value;
}
// rig_tracking.rs wrap_vmx and compass.rs wrap_floor.
inline float wrap(float angle) {
    const float tau = bits(kTauBits), pi = bits(kPiBits);
    const float turns = std::trunc(refined_reciprocal(tau) * angle);
    const float reduced = std::fmaf(-turns, tau, angle);
    const float lower = reduced + pi >= 0.f ? reduced : reduced + tau;
    return reduced - pi >= 0.f ? reduced - tau : lower;
}
inline float wrap_floor(float v) {
    const float turns = std::floorf(std::fmaf(v, bits(0x3e22f983u), 0.5f));
    return -std::fmaf(turns, bits(kTauBits), -v);
}
// compass.rs heading (82DF3888): positive Y only, XZ not normalized.
inline float heading(const V4& v) { return v[1] > bits(0x3f7ff2e5u) ? 0.f : atan_ratio(-v[0], v[2]); }

// The compass state these headings own (Compass 240.. / 320 / 384).
struct Compass {
    std::array<float, 9> headings{};
    float orbit_delta{};
    V4 orbit_position{};
};
// compass_orbit.rs update_orbit 82DF4100 (heading 6): the free-look orbit about the subject. Checked against the TU3
// listing itself (2026-10-30, research/CAMERA.md "Look stick"): look_x is the compass input's look stick (+208, the
// subject's Subject+576 from 82DF7B90); stick = -look_x (82DF4178); dead zone 0.3 (820D06C0) with fsel(stick, 0.3,
// -0.3 at 822F862C); step = ((stick - dead zone) * dt) * 4.48799 (822F9170 = pi / 0.7, so a full stick turns the
// orbit 180 deg/s); the delta keeps 0.95 (82072818) idle and 0.9 (820997B8) while turning; CameraAngle::Normalize
// 82DF3500 = wrap; the 30 deg limit (dot 0.866 at 822F9174, half angle -0.5236 * 0.5 at 822F916C); 2 m (82060C50).
// TU3 rotates with XMVectorSinCos 82473A08; sin / cos below (824531C8 / 82473930) give the same bits for every
// angle this function passes (|angle| <= 0.2 rad, 405 checked in exact binary32 fma arithmetic).
inline void update_orbit(Compass& c, float dt, const V4& position, const V4& camera_position, float look_x, std::uint32_t selected,
                         float host_rate = 1.f) { // (==== Realistic Mod ==== host_rate: x the turn rate, Krinsher's "OffBoard Horizontal Speed")
    if (selected != 6u || dt == 0.f) {
        c.orbit_position = camera_position;
        c.headings[6] = heading(horizontal(sub(position, c.orbit_position)));
        c.orbit_delta = 0.f;
        return;
    }
    const float stick = -look_x;
    float step = 0.f, retained = 0.95f;
    if (std::fabs(stick) > 0.3f) {
        retained = 0.9f;
        step = ((stick - (stick >= 0.f ? 0.3f : -0.3f)) * dt) * bits(0x408f9d9cu);
        if (host_rate != 1.f) step *= host_rate;
    }
    c.orbit_delta = wrap(std::fmaf(1.f - retained, step, c.orbit_delta * retained));
    const float half = c.orbit_delta * 0.5f;
    const V4 axis{0.f, sin(half), 0.f, cos(half)};
    c.orbit_position = add(position, rotate(axis, sub(c.orbit_position, position)));
    const V4 from = horizontal(sub(c.orbit_position, position));
    const V4 previous = horizontal(sub(camera_position, position));
    const auto normalize_safe = [](const V4& v) { return length(v) > bits(0x358637bdu) ? normalize(v) : V4{}; };
    const V4 from_direction = normalize_safe(from), previous_direction = normalize_safe(previous);
    const V4 normal = cross(from_direction, previous_direction);
    if (dot3(from_direction, previous_direction) < bits(0x3f5db22du)) {
        const float magnitude = length(normal);
        if (magnitude >= 0.001f) {
            const float inverse = refined_reciprocal(magnitude);
            const float limit = -bits(0x3f060a92u) * 0.5f;
            const float sine = sin(limit);
            const V4 limited{normal[0] * inverse * sine, normal[1] * inverse * sine, normal[2] * inverse * sine, cos(limit)};
            c.orbit_position = add(position, rotate(limited, previous));
        } else {
            c.orbit_position = camera_position;
        }
    }
    const V4 relative = sub(position, c.orbit_position);
    const float distance = length(relative);
    if (distance > 0.001f) {
        const float scale = 2.f / distance;
        c.orbit_position = sub(position, {relative[0] * scale, relative[1] * scale, relative[2] * scale, relative[3] * scale});
    }
    c.headings[6] = heading(horizontal(sub(position, c.orbit_position)));
}
// FreeCamManager (CameraMan+588; allocation tag "FreeCamManager" 8206D1F8; ctor 82DFDD34..DD64 zeroes both) Update
// 82E084A0, from the TU3 listing (no reference port): CameraMan::Update 82DFEC90 passes the subject's look stick
// (Subject+576) when the shot's OptionUseFreeCamStick (Shot+153) is set, else zero (82DFED2C..ED80). Fixed 1/60 step
// (820849C8), not the frame dt. Only the pitch is read back: 82DFF30C loads +4 and 82DFF73C adds it to the rig's
// elevation offset (Rig+360 = drop elevation + pitch); nothing reads the yaw (+8). The four settings are
// GameCameraParameters 936 / 944 / 948 / 956 = CameraAttribManager 952 / 960 / 964 / 972 (the parameters start at +16,
// 8252FBF0), which ReadAttribs 8252F6E4..F728 fills from the camera "freecam" collection (CameraAttribManager+1296,
// key 42C5FF847BC2C700): FreeCamElevationOffset 30, FreeCamElevationSpeed 2, FreeCamHeadingOffset 0, FreeCamHeadingSpeed 1.
struct FreeCamSettings {
    float elevation_offset_936{}, elevation_speed_944{}, heading_offset_948{}, heading_speed_956{};
};
struct FreeCam {
    float pitch_4{}, yaw_8{};
};
inline void update_free_cam(FreeCam& f, const FreeCamSettings& p, float look_x, float look_y) {
    const float degrees = bits(0x3c8efa35u);                       // 8206D110
    const float step = bits(0x3c888889u);                          // 820849C8 (1/60)
    const float five_degrees = bits(0x40a00000u) * degrees;        // 821F1790 x 8206D110
    const float limit = bits(kHalfPiBits) - five_degrees;          // 822538BC: the target stays within +-85 deg
    const float yaw_rate = p.heading_speed_956 * step, pitch_rate = p.elevation_speed_944 * step;
    const float yaw_target = clamp((look_x * p.heading_offset_948) * degrees, -limit, limit);
    f.yaw_8 = std::fmaf(yaw_target - f.yaw_8, yaw_rate, f.yaw_8);
    const float pitch_target = clamp((look_y * p.elevation_offset_936) * degrees, -limit, limit);
    f.pitch_4 = std::fmaf(pitch_target - f.pitch_4, pitch_rate, f.pitch_4);
}
// compass.rs update_follow (heading 7); `velocity` is the movement compass's velocity (Compass336).
inline void update_follow(Compass& c, const V4& position, const V4& camera_position, std::uint32_t selected, bool air_flag_452,
                          const V4& look_target, const V4& velocity) {
    const V4 relative = sub(position, camera_position);
    if (selected != 7u) {
        c.headings[7] = heading(horizontal(relative));
    } else if (air_flag_452) {
        c.headings[7] = heading(horizontal(sub(look_target, position)));
    } else {
        const V4 flat = horizontal(velocity);
        const float speed = length(flat);
        if (speed > 0.7f) {
            const float maximum = clamp((speed - 0.7f) * bits(0x3ede9bd3u), 0.f, 1.f) * 0.6f;
            const float target = heading(flat);
            const float previous = heading(relative);
            c.headings[7] = clamp(wrap_floor(target - previous) * 0.25f, -maximum, maximum) + previous;
        }
    }
}
// compass.rs Compass::update tail (heading 8): the camera's own heading, kept 70 deg off the subject forward.
inline float camera_heading_8(const V4& position, const V4& forward, const V4& camera_position) {
    const V4 direction = horizontal(sub(position, camera_position));
    const float subject = heading(forward);
    const float camera = heading(direction);
    const float delta = wrap_floor(camera - subject);
    const float minimum = bits(0x3f9c61aau);
    if (std::fabs(delta) <= minimum) return delta >= 0.f ? subject + minimum : subject - minimum;
    return camera;
}
// subject_pose.rs 82DF80D8: the skeleton root while wiping out or off-board (State 59 / 75), else the
// one-frame-delayed physical transform.
inline const M4& subject_transform(const M4& previous_physical, const M4& skeleton_root, bool wiping_out, bool use_skeleton_root_75) {
    return wiping_out || use_skeleton_root_75 ? skeleton_root : previous_physical;
}
// publication.rs effective_skeleton_root (82BE3650 with Processed2476 bit 2).
inline M4 effective_skeleton_root(M4 root, std::uint32_t flags_2476) {
    if ((flags_2476 & 4u) != 0u)
        for (const int column : {0, 2})
            for (float& lane : root[column]) lane = -lane;
    return root;
}
} // namespace skate3::research::camera_native
