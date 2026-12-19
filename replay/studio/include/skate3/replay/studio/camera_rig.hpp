// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== The cameras of the reworked Replay Editor (HOST, Community Edition): a camera key says where the camera is
// and what it looks at in one of six ways (free in the world, orbiting the skater, following behind them, on a tripod, the game's own
// recorded camera, the skater's head), and the camera between two keys passes through both on a smooth path even when they are
// different kinds: each key is first placed in the world at the playhead's time (so an orbit / follow key moves with the skater),
// then the eye and the point looked at are blended (Catmull-Rom through the keys around, or the key's own ease) and the camera
// aims from one to the other. A key marked `cut` starts a new shot: no blend into it.
#pragma once

#include "skate3/replay/studio/keys.hpp"

#include <array>
#include <functional>
#include <optional>
#include <string_view>

namespace skate3::replay::studio {

enum class CamMode : std::uint8_t {
    free = 0,   // eye and direction in the world
    orbit = 1,  // eye at an offset from the skater in world axes, looking at them
    follow = 2, // eye at an offset behind / beside the skater's direction of travel, turning with it (a filmer on a board)
    tripod = 3, // eye fixed in the world, turning to keep the skater in frame
    game = 4,   // the game's own camera as it was recorded
    head = 5,   // the skater's eyes (POV), looking along their direction of travel turned by the key's yaw / pitch
};
// The field of view a camera can have (vertical degrees). User, 2026-11-30: "good fishey (no limit on zoom basically) bottom limit
// 10": 170 is about as wide as one rendered picture goes (the look's Fisheye bends it into a fisheye lens).
constexpr float kFovMin = 10.f, kFovMax = 170.f;

// The fisheye (the look's `fisheye` 0..1): the picture keeps the camera's vertical field of view `fov`, and towards the edges a point
// at angle theta off the middle lands at a radius between a plain lens's (tan theta, at 0) and a fisheye's (in proportion to theta,
// at 1), so the corners see further and straight lines bend. Past kFisheyeEdge off the middle the picture is black (a fisheye's
// image circle: one rendered picture shows no further sharply enough). The frame is rendered rectilinear at the field this returns
// (wide enough for the frame's corners) and bent by the replay_fx pass. `aspect` the image's width / height, `frame_aspect` the
// look's frame shape (0 = the image's).
constexpr float kFisheyeEdge = 1.43f; // radians (82 degrees)
inline float lens_render_fov(float fov, float fisheye, float aspect, float frame_aspect) {
    fov = std::clamp(fov, kFovMin, kFovMax);
    const float a = std::clamp(fisheye, 0.f, 1.f);
    if (a <= 0.f) return fov;
    aspect = std::max(aspect, .1f);
    float fw = aspect, fh = 1.f; // the frame's shape in the image (image heights)
    if (frame_aspect > 0.f) { if (frame_aspect > aspect) fh = aspect / frame_aspect; else fw = frame_aspect; }
    const float rc = .5f * std::sqrt(fw * fw + fh * fh), h = fov * kDeg * .5f;
    const float corner = std::min(lerp(std::atan(2.f * rc * std::tan(h)), 2.f * rc * h, a), kFisheyeEdge);
    const float t = std::max(std::tan(h), std::tan(corner) / (2.f * rc));
    return std::min(2.f * std::atan(t) / kDeg, kFovMax);
}
// A full-frame fisheye (HOST, user 2026-12-18: the Replay Editor's "Fisheye Border" off): `half` (half the vertical field, radians)
// narrowed until the frame's corner, at fisheye `a` (its angle off the middle as lens_render_fov has it), is kFullFrameEdge off the
// middle, so no black shows; and the one wide picture it is bent from stays narrow enough to keep the middle sharp. Unchanged when
// the corner is already inside.
constexpr float kFullFrameEdge = 1.22f; // radians (70 degrees)
inline float full_frame_half(float half, float a, float aspect) {
    const float diagonal = std::sqrt(aspect * aspect + 1.f);
    const auto corner = [&](float h) { return lerp(std::atan(diagonal * std::tan(h)), diagonal * h, a); };
    if (corner(half) <= kFullFrameEdge) return half;
    float lo = 0.f, hi = half; // the corner's angle grows with the field: halve down to the edge
    for (int i = 0; i < 24; ++i) (corner(.5f * (lo + hi)) > kFullFrameEdge ? hi : lo) = .5f * (lo + hi);
    return lo;
}
constexpr std::array<std::string_view, 6> kCamModeNames{"Free", "Orbit", "Follow", "Tripod", "Game", "Head"};
constexpr std::array<std::string_view, 6> kCamModeIds{"free", "orbit", "follow", "tripod", "game", "head"};
inline std::string_view cam_mode_name(CamMode m) { return kCamModeNames[static_cast<std::size_t>(m)]; }

// One camera key. What `offset` / `yaw` / `pitch` mean depends on the mode:
//  free:   offset = the eye (world); yaw / pitch = the direction (world).
//  orbit:  offset = eye - aim point (world axes); the camera looks at the aim point turned by yaw / pitch (0 = straight at it).
//  follow: offset = eye - aim point in the skater's travel frame (x right, y up, z forward: behind is -z); the camera looks at the
//          aim point turned by yaw / pitch (radians, 0 = straight at it).
//  tripod: offset = the eye (world); looks at the aim point turned by yaw / pitch.
//  game:   nothing (the recorded game camera turned by yaw / pitch; fov from the key all the same, so a lens change still blends in).
//  head:   offset = from the head joint in the travel frame; yaw / pitch turn the view from the direction of travel.
// The aim point is the skater's hips + `aim` (world axes).
struct CameraValue {
    CamMode mode = CamMode::orbit;
    V3 offset{0.f, 1.2f, -3.5f};
    float yaw = 0.f, pitch = 0.f;
    V3 aim{0.f, 0.2f, 0.f};
    float roll = 0.f;              // radians (a dutch angle), + = clockwise as seen
    float fov = 60.f;              // vertical degrees
    float smoothing = 0.f;         // follow / orbit / tripod / head: seconds of lag on the skater (0 = locked on)
    bool cut = false;              // a new shot starts at this key (no blend from the key before)
    bool avoid_walls = true;       // keep the eye out of the world's collision
};

// The recording at one time, as the cameras need it (the host builds it from the recorder: replay/capture).
struct Subject {
    V3 hips{};                  // the skater's hips (world)
    V3 head{};                  // the skater's head (world; the hips + 0.6 m when the host has no head joint)
    float heading = 0.f;        // the direction of travel (yaw, radians), held while the skater stands still
    V3 game_eye{};              // the recorded game camera
    V3 game_forward{0.f, 0.f, 1.f};
    float game_fov = 60.f;      // its vertical FOV (degrees)
    float game_roll = 0.f;
};

// A placed camera: what the renderer draws.
struct CameraPose {
    V3 eye{};
    V3 forward{0.f, 0.f, 1.f};
    float roll = 0.f; // radians
    float fov = 60.f; // vertical degrees
    float look_distance = 4.f; // how far along `forward` the camera aims (the focus distance when the look has autofocus)
};

// The skater's travel frame (x right, y up, z forward) at a heading.
inline V3 travel_to_world(V3 local, float heading) {
    const float c = std::cos(heading), s = std::sin(heading);
    // forward = (sin h, 0, cos h), right = forward x up = (cos h, 0, -sin h) (the renderer's FreeFlyCamera::right)
    return {local.x * c + local.z * s, local.y, -local.x * s + local.z * c};
}
inline V3 world_to_travel(V3 world, float heading) {
    const float c = std::cos(heading), s = std::sin(heading);
    return {world.x * c - world.z * s, world.y, world.x * s + world.z * c};
}

// A key placed in the world for the recording at that time: the eye and the point it aims at (so two keys of different modes blend
// by their eyes and aim points).
struct Placed {
    V3 eye{}, look{};
    float roll = 0.f, fov = 60.f;
};
Placed place(const CameraValue&, const Subject&);
// The camera a key would give on its own.
CameraPose pose_of(const Placed&);

// The camera of a track at time t. `subject(t, smoothing)` gives the recording at a time (the host smooths the skater's place over
// the last `smoothing` seconds). With no keys: the game camera.
using SubjectSource = std::function<Subject(double t, float smoothing)>;
using CameraTrack = Track<CameraValue>;
CameraPose evaluate_camera(const CameraTrack&, double t, const SubjectSource&);

// The key that holds the camera `pose` at time t in `mode` (what "add key" stores: the camera on screen, written the way that mode
// keeps it). The aim point / fov / roll / smoothing of `like` are kept.
CameraValue key_from_pose(const CameraPose& pose, CamMode mode, const Subject& subject, const CameraValue& like);

// Shake (handheld): a smooth noise on the camera's angles and place, `amount` 0..1 (1 = a shaky handheld), `speed` its rate.
struct ShakeValue {
    float amount = 0.f;
    float speed = 1.f;
};
using ShakeTrack = Track<ShakeValue>;
ShakeValue evaluate_shake(const ShakeTrack&, double t);
// The pose with the shake of `s` at the recording time t added (deterministic: the same t always shakes the same way).
CameraPose apply_shake(CameraPose, const ShakeValue& s, double t);

} // namespace skate3::replay::studio
