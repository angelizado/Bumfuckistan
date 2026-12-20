// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== replay ==== The Replay Editor in a running game (research/REPLAY_EDITOR.md): the recording (replay/capture: one sample of
// the presentation per sim tick, TU3 DataSysMan's 5400 frames), the editor's screens (editor_screen.hpp) and each rendered frame
// with the editor open: the pad, then the take (replay/take) at the playhead drawn through the editor's camera. The game's host
// (viewer/examples/pause_menu_host.hpp) loads the movies, owns its pause stack and decides when Back opens the editor; this is the
// rest of what it did for the editor.
#include "skate3/replay/capture.hpp"
#include "skate3/replay/editor_screen.hpp"
#include "skate3/replay/studio/studio_screen.hpp" // ==== replay studio ==== the Advanced Editor
#include "skate3/replay/studio_play.hpp"           // ==== replay studio ==== its camera, look and the skater's path in the game
#include "skate3/replay/video_writer.hpp"            // ==== replay studio ==== Export Video

#include "skate3/assets/create_skater.hpp" // ConfirmPopup
#include "skate3/camera_sweep.hpp"
#include "skate3/viewer/debug_viewer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace skate3::replay {

// The ICE camera of the editor for one rendered frame: the take's eye / look / lens, the shake of the clip, as the
// FreeFlyCamera the renderer draws (User_ICELITECamera::SetCameraMatrix 0x82682170 -> CameraPresentation::SetICEMatrix).
inline render::FreeFlyCamera editor_camera(const CameraPose& pose, V3 eye_ice, const Take& take,
                                           const std::vector<ShakeTake>& shakes) {
    using namespace math;
    const float fov_deg = lens_fov_degrees(pose.lens);
    // CreateWorldCameraMatrix 0x82C8C210: forward = look - eye, up reference = world up, side = forward x up, dutch about forward.
    Vec3 eye = skate(eye_ice);
    const Vec3 look = skate(pose.look);
    Vec3 fwd = unit({look.x - eye.x, look.y - eye.y, look.z - eye.z});
    if (dot3(fwd, fwd) < 1e-8f) fwd = {0.f, 0.f, 1.f};
    Vec3 side = unit(cross3(fwd, {0.f, 1.f, 0.f}));
    if (dot3(side, side) < 1e-8f) side = {1.f, 0.f, 0.f};
    Vec3 up = cross3(side, fwd);
    if (pose.dutch != 0.f) {
        const float r = pose.dutch * 6.2831853f, c = std::cos(r), s = std::sin(r);
        const Vec3 u2{up.x * c + side.x * s, up.y * c + side.y * s, up.z * c + side.z * s};
        side = unit(cross3(fwd, u2));
        up = u2;
    }
    // UpdateShake 0x82C8AF50: the clip's recorded shake take (type 1..13), frames at 30 per second of take time x frequency,
    // scaled by amplitude * sin(fov / 2) / sin(30 deg), applied in camera axes (ICE x forward, y side, z up).
    const auto sh = take.shake.value(take.param);
    const int type = static_cast<int>(sh.type);
    if (type > 0 && type < static_cast<int>(shakes.size()) && !shakes[static_cast<std::size_t>(type)].frames.empty() && sh.amplitude > 0.f) {
        const auto& frames = shakes[static_cast<std::size_t>(type)].frames;
        const double x = take.param * take.length * sh.frequency * 30.0;
        const auto idx = static_cast<long long>(std::floor(x));
        const float frac = static_cast<float>(x - static_cast<double>(idx));
        const auto n = static_cast<long long>(frames.size());
        const auto& f0 = frames[static_cast<std::size_t>(((idx % n) + n) % n)];
        const auto& f1 = frames[static_cast<std::size_t>((((idx + 1) % n) + n) % n)];
        std::array<float, 6> v{};
        for (std::size_t k = 0; k < 6; ++k) v[k] = f0[k] + (f1[k] - f0[k]) * frac;
        const float scale = sh.amplitude * std::sin(fov_deg * 0.5f * 0.017453292f) / 0.5f;
        const float qx = v[0] * scale, qy = v[1] * scale, qz = v[2] * scale, qw = std::sqrt(std::max(0.f, 1.f - qx * qx - qy * qy - qz * qz));
        // rotated local axes (ICE camera frame): columns of R(q)
        const auto rot = [&](float lx, float ly, float lz) {
            const float rx = (1 - 2 * (qy * qy + qz * qz)) * lx + (2 * (qx * qy - qz * qw)) * ly + (2 * (qx * qz + qy * qw)) * lz;
            const float ry = (2 * (qx * qy + qz * qw)) * lx + (1 - 2 * (qx * qx + qz * qz)) * ly + (2 * (qy * qz - qx * qw)) * lz;
            const float rz = (2 * (qx * qz - qy * qw)) * lx + (2 * (qy * qz + qx * qw)) * ly + (1 - 2 * (qx * qx + qy * qy)) * lz;
            return Vec3{fwd.x * rx + side.x * ry + up.x * rz, fwd.y * rx + side.y * ry + up.y * rz, fwd.z * rx + side.z * ry + up.z * rz};
        };
        const Vec3 nf = rot(1.f, 0.f, 0.f), nu = rot(0.f, 0.f, 1.f);
        const float tx = v[3] * scale, ty = v[4] * scale, tz = v[5] * scale;
        eye = {eye.x + fwd.x * tx + side.x * ty + up.x * tz, eye.y + fwd.y * tx + side.y * ty + up.y * tz, eye.z + fwd.z * tx + side.z * ty + up.z * tz};
        fwd = unit(nf);
        up = unit(nu);
    }
    render::FreeFlyCamera cam;
    cam.position = eye;
    cam.yaw = std::atan2(fwd.x, fwd.z);
    cam.pitch = std::asin(std::clamp(fwd.y, -1.f, 1.f));
    const Vec3 world_up{0.f, 1.f, 0.f};
    const Vec3 u0 = unit({world_up.x - fwd.x * fwd.y, world_up.y - fwd.y * fwd.y, world_up.z - fwd.z * fwd.y});
    cam.roll = std::atan2(dot3(up, cross3(fwd, u0)), dot3(up, u0));
    if (std::abs(cam.roll) < 1e-6f) cam.roll = 0.f;
    cam.fov_y = fov_deg * 0.017453292f;
    cam.near_plane = 0.1f; // CLIPPING_NEAR 0.1 (UpdateCameraZoom 0x82C80B48)
    return cam;
}


// HOST (Community Edition, user 2026-11-30: "good fishey (no limit on zoom basically) bottom limit 10"): the normal editor's lens
// goes 10..500 mm, and under 24 mm it turns into a fisheye (all of it at 10 mm): the frame is rendered wider and bent back by the
// replay_fx pass as the Advanced Editor's Fisheye (studio camera_rig.hpp lens_render_fov), the vertical field kept.
// HOST (user 2026-12-18: "make it so the black area around this is togglable"): with `border` off (the menu's Fisheye Border row)
// the lens is a full-frame fisheye (studio camera_rig.hpp full_frame_half): no black shows.
// HOST (user 2026-12-20: "add back the original 10mm camera in replay ... have the one in the game now be a toggle called other
// fisheye"): all of that only with `other` on (the menu's Other Fisheye row, default off). Off, the lens is retail's: TU3's
// ICELITEUserChannelLens::UpdateFrameEnd 0x82684C68 clamps LENS_LENGTH to 10..500 mm and gives only the vertical FOV,
// 2 atan(15.960001 / lens) (take.cpp lens_fov_degrees; 10 mm = 115.8 deg), drawn as a plain perspective with no lens pass
// (research/REPLAY_EDITOR.md, "Community Edition: lens").
inline float lens_fisheye(float lens) { return std::clamp((24.f - lens) / 14.f, 0.f, 1.f); }
inline void apply_lens_fisheye(viewer::DebugViewer& viewer, render::FreeFlyCamera& cam, float lens, bool other, bool border = true) {
    const float a = other ? lens_fisheye(lens) : 0.f;
    if (a <= 0.f) return;
    const float aspect = studio_play::image_aspect();
    const float half = border ? cam.fov_y * .5f : studio::full_frame_half(cam.fov_y * .5f, a, aspect); // half the vertical field as seen
    cam.fov_y = studio::lens_render_fov(half * 114.59156f, a, aspect, 0.f) * 0.017453292f;
    render::FrameParams::ReplayFx fx;
    fx.fisheye = a;
    fx.lens_tan = std::tan(cam.fov_y * .5f);
    fx.lens_half = half;
    viewer.set_replay_fx(fx);
}

class EditorHost {
public:
    Recorder recorder;                           // the game's recording (DataSysMan)
    // HOST (Community Edition): the joint table the recording's skater poses are in, when it is not the loaded skater's (Load Demo of
    // a demo recorded with another skater: DebugViewer::set_character_joint_poses_named); empty = the loaded skater's own order.
    std::vector<std::string> joint_names;
    EditorModel model;                           // what the editor screen asks of the game (wire())
    EditorScreen* screen = nullptr;              // the editor movie (the host's screen list owns it)
    std::unique_ptr<HelpScreen> help;            // replay2/replay_help (FE state 13)
    std::unique_ptr<assets::ConfirmPopup> popup; // popup/sk8popup
    // ==== replay studio ==== (Community Edition, research/REPLAY_STUDIO.md) the Advanced Editor (user, 2026-11-30: "a complete
    // implementation of the normal skate 3 replay editor and then have this as the advanced editor"): the normal editor (`screen`, the
    // retail movie) is the FE screen; its menu's "Advanced Editor" row opens this one over it on the same recording (the movie hidden
    // meanwhile), and its "Normal Editor" button goes back. config.ini `replay_editor = advanced` opens it straight away.
    std::unique_ptr<studio::StudioScreen> studio;
    bool advanced_first = false; // open the Advanced Editor as the editor opens
    bool covered = false;        // the host has a screen over the editor (Render Video's settings): no input, no panels
    bool other_fisheye = false;  // HOST: the menu's Other Fisheye row (apply_lens_fisheye); off: retail's plain 10..24 mm lens
    bool fisheye_border = true;  // HOST: the menu's Fisheye Border row (apply_lens_fisheye); off: a full-frame fisheye
    // The host draws the other recorded presentation systems for the editor's frame: the sample at the playhead and its camera.
    std::function<void(viewer::DebugViewer&, const Sample&, const render::FreeFlyCamera&)> extras;

    bool active() const { return screen && screen->is_open(); }
    bool studio_active() const { return active() && studio && studio->is_open(); }
    // HOST (the controller cam): the history tick of the frame the editor showed last (Recorder::stamp; 0 when never stamped).
    std::uint64_t shown_tick() const { return shown_tick_; }
    // The same with the blend between the two frames around the playhead (Recorder::tick_at): the weather's clock.
    double shown_at() const { return shown_at_; }
    // One sample of the presentation (Recorder::capture); the take's length follows the recording.
    void capture(double time, bool cut, const render::TransformSnapshot& snapshot, const std::vector<render::Mat4>& joints,
                 const std::optional<render::FreeFlyCamera>& camera, Vec3 hips, const viewer::DebugViewer* actors_from,
                 const std::function<ExtraPtr(bool)>& extra) {
        recorder.capture(time, cut, snapshot, joints, camera, hips, actors_from, extra);
        model.seconds = recorder.seconds();
    }
    // After the screens are made: the editor's view of the recording (the avatars at a take parameter), the world collision of
    // its cameras (User_ICELITEWorldManager: HandleCollision 0x82682D80 line tests, the TU3 camera fat-line query) and Flow
    // message 145 (leave the editor).
    void wire() {
        model.avatars = [this](double param) { return recorder.avatars(recorder.sample(recorder.first() + param * recorder.seconds())); };
        model.sweep = [this](V3 from, V3 to, float radius) -> std::optional<SweepHit> {
            if (!viewer_) return std::nullopt;
            const auto hit = research::fat_line_query(viewer_->collision(), math::skate(from), math::skate(to), radius);
            if (!hit) return std::nullopt;
            return SweepHit{hit->fraction, math::ice(hit->normal)};
        };
        model.exit_editor = [this] { exit_ = true; };
        model.other_fisheye = [this] { return other_fisheye; };
        model.set_other_fisheye = [this](bool on) { other_fisheye = on; std::cout << "REPLAY_EDITOR other fisheye " << (on ? "on" : "off") << '\n'; };
        model.fisheye_border = [this] { return fisheye_border; };
        model.set_fisheye_border = [this](bool on) { fisheye_border = on; std::cout << "REPLAY_EDITOR fisheye border " << (on ? "on" : "off") << '\n'; };
        if (studio) model.open_advanced = [this] { to_advanced_ = true; };
        if (studio) {
            char* script = nullptr;
            std::size_t script_n = 0;
            if (_dupenv_s(&script, &script_n, "SKATE3_STUDIO_INPUT") == 0 && script) studio->set_script(script); // test hook
            std::free(script);
            studio->links.subject = [this](double t, float smoothing) { return subjects_.subject(t, smoothing); };
            studio->links.exit = [this] { exit_ = true; };
            studio->links.normal_editor = [this] { to_normal_ = true; };
            studio->links.host_message = [this]() -> std::string { return model.take_message ? model.take_message() : std::string(); };
            studio->links.game_overhaul = [this] { return studio_play::overhaul_settings_of(graphics_.game()); };
        }
    }
    // ==== replay studio ==== the Advanced Editor on this recording even while it is closed (Save Replay from the normal editor saves
    // its edit of this ride, not the one of a recording before).
    void sync_studio() { if (studio && !recorder.empty()) studio->set_recording(recording_id(), recorder.seconds()); }
    // While the editor is closed: the next opening hands it the pad it opened with.
    void closed() {
        pad_seeded_ = false;
        if (studio && studio->is_open()) { studio->close(); if (screen) screen->set_suppressed(false); }
        graphics_.restore(); // ==== replay studio ==== the game's own graphics again
    }
    // One rendered frame with the editor open: the pad (FE ReceiveInput + OnUpdate, BE updates) then the take at the playhead,
    // presented at display rate between the two recorded samples around it, through the editor's ICE camera. True when the
    // editor left (Flow 145; HOST: the recording is kept, Recorder::restore; the host closes its pause stack).
    // `trace` (--replay-trace): one line per presented editor frame.
    bool frame(viewer::DebugViewer& viewer, const Pad& pad, double seconds, bool trace) {
        if (!active()) return false;
        // ==== replay studio ==== the editor just opened (configured to start advanced), or a switch asked last frame
        if (!pad_seeded_ && advanced_first && studio && !studio->is_open()) to_advanced_ = true;
        if (std::exchange(to_advanced_, false) && studio && !studio->is_open() && !recorder.empty()) {
            studio->open();
            screen->set_suppressed(true);
            studio->hold_pad({pad.buttons, pad.left_trigger, pad.right_trigger, pad.lx, pad.ly, pad.rx, pad.ry}); // the A that picked the row
            mouse_prev_ = viewer.mouse_input();
            pad_seeded_ = true;
            std::cout << "REPLAY_EDITOR Advanced Editor\n";
        }
        if (std::exchange(to_normal_, false) && studio && studio->is_open()) {
            studio->close();
            screen->set_suppressed(false);
            screen->hold_buttons(pad); // (the button that switched is still down)
            viewer.set_replay_fx(std::nullopt);
            graphics_.restore();
            std::cout << "REPLAY_EDITOR Normal Editor\n";
        }
        if (studio_active()) return studio_frame(viewer, pad, seconds, trace);
        viewer_ = &viewer;
        if (!pad_seeded_) { screen->hold_buttons(pad); pad_seeded_ = true; } // the button that opened it (Back / A) is still down
        screen->pad(pad, seconds);
        if (exit_) { exit_ = false; recorder.restore(); model.seconds = recorder.seconds(); return true; }
        if (recorder.empty()) return false;
        const auto& take = screen->take();
        const auto s = recorder.sample(recorder.first() + take.param * take.length);
        shown_tick_ = s.tick;
        shown_at_ = recorder.tick_at(recorder.first() + take.param * take.length);
        viewer.publish(s.snapshot);
        if (joint_names.empty()) viewer.set_character_joint_poses(s.joints);
        else viewer.set_character_joint_poses_named(s.joints, joint_names);
        Recorder::apply_actors(viewer, s.actors); // ==== living world in replays ==== the recorded pedestrians / traffic / AI skaters
        const auto av = recorder.avatars(s);
        const auto pose = screen->camera_pose(av);
        const auto eye = screen->resolve_collision(pose, av);
        auto c = editor_camera(pose, eye, take, screen->shake_takes);
        apply_lens_fisheye(viewer, c, pose.lens, other_fisheye, fisheye_border); // HOST: under 24 mm a fisheye
        viewer.set_gameplay_camera(c);
        viewer.set_replay_stream_focus(std::array<Vec3, 2>{c.position, s.hips}); // stream around the camera and the recorded skater
        if (extras) extras(viewer, s, c); // the living world from its recording (UpdateLivingWorldPresentationEntities 827BADD8)
        { // ==== replay-camera-menu ==== the editor's look: the ICELITE user channels' UpdateFrameEnd at the playhead (a value counts only
          // while its interval's *_OVERRIDE is on: 0x82686DF0 / 0x82687FD8 / 0x826888B8 / 0x82688E78) and the Replay Mode flags
            viewer::DebugViewer::ReplayLook look;
            const double p = take.param;
            const auto on = [&](const auto& ch) { return ch.intervals[static_cast<std::size_t>(ch.at(p))].selectors.on != 0; };
            if (on(take.brightness)) { const auto k = take.brightness.value(p); look.brightness_near = k.near_value; look.brightness_far = k.far_value; }
            if (on(take.contrast)) { const auto k = take.contrast.value(p); look.contrast_near = k.near_value; look.contrast_far = k.far_value; }
            if (on(take.saturation)) look.saturate = take.saturation.value(p).near_value;
            if (on(take.tint)) { const auto k = take.tint.value(p); look.tint = std::array<float, 4>{k.near_x, k.near_y, k.far_y, k.far_x}; } // 65 66 69 68
            const auto& mode = screen->replay_mode_flags();
            look.green_screen = mode[0]; look.player_visible = mode[1]; // [2] skaters visible: the recorded AI skaters are drawn whatever it says (MISSING: not wired)
            viewer.set_replay_look(look);
        }
        ++frames_;
        if (trace && frames_ == 1)
            std::cout << "REPLAY_RECORDING " << recorder.size() << " frames, " << recorder.seconds() << " s, actors " << (recorder.actor_bytes() >> 10)
                      << " KB, in time order " << (recorder.ordered() ? "yes" : "NO") << '\n';
        if (trace) {
            std::cout << "REPLAY_FRAME " << frames_ << " dt " << seconds << " param " << take.param << " t " << (s.time - recorder.first()) << " actors "
                      << s.actors.shown.size() << " mode " << screen->mode() << " clips " << take.camera.count() << " cam "
                      << static_cast<int>(camera_type(take.camera.intervals[static_cast<std::size_t>(take.camera.at(take.param))].selectors))
                      << " scale " << take.time.value(take.param).scale << " shake " << take.shake.value(take.param).type << " heads " << take.start_head << ','
                      << take.end_head << " popup " << (popup && popup->is_open()) << " help " << (help && help->is_open()) << " edit "
                      << screen->camera_edit_active() << " eye " << c.position.x << ',' << c.position.y << ',' << c.position.z << " yaw " << c.yaw
                      << " pitch " << c.pitch << " roll " << c.roll << " fov " << c.fov_y << " hips " << s.hips.x << ',' << s.hips.y << ',' << s.hips.z;
            const auto still = editor_camera(pose, eye, take, {}); // the same frame without the clip's shake
            const Vec3 fa = c.forward(), fb = still.forward();
            std::cout << " shake_deg " << std::acos(std::clamp(fa.x * fb.x + fa.y * fb.y + fa.z * fb.z, -1.f, 1.f)) * 57.29578f << " shake_m "
                      << std::sqrt((c.position.x - still.position.x) * (c.position.x - still.position.x) + (c.position.y - still.position.y) * (c.position.y - still.position.y)
                                   + (c.position.z - still.position.z) * (c.position.z - still.position.z)) << '\n';
        }
        take_shots(viewer);
        return false;
    }

    // ==== replay studio ==== one rendered frame of the reworked editor: the mouse / keyboard / pad, then the recording at its playhead
    // through its camera and look. True when it left (the recording kept, Recorder::restore; the host closes its pause stack).
    bool studio_frame(viewer::DebugViewer& viewer, const Pad& pad, double seconds, bool trace) {
        viewer_ = &viewer;
        auto& st = *studio;
        if (recorder.empty()) return false;
        const std::uint64_t id = recording_id();
        if (id != subject_id_) { subjects_ = studio_play::subject_track(recorder.frames()); subject_id_ = id; }
        st.set_recording(id, recorder.seconds());
        st.set_covered(covered);
        // this frame's input: the viewer's mouse and keys (UI units), the pad
        const auto mouse = viewer.mouse_input();
        studio::ui::Input in;
        in.pointer = mouse.pointer;
        in.left = mouse.left;
        in.middle = mouse.middle;
        in.right = mouse.right;
        in.left_pressed = mouse.left && !mouse_prev_.left;
        in.left_released = !mouse.left && mouse_prev_.left;
        in.right_pressed = mouse.right && !mouse_prev_.right;
        in.right_released = !mouse.right && mouse_prev_.right;
        in.middle_pressed = mouse.middle && !mouse_prev_.middle;
        in.middle_released = !mouse.middle && mouse_prev_.middle;
        in.wheel = mouse.wheel;
        in.look_dx = mouse.look_dx;
        in.look_dy = mouse.look_dy;
        if (mouse.focused && !covered)
            for (int vk = 0; vk < 256; ++vk) {
                in.down[static_cast<std::size_t>(vk)] = viewer.key_down(vk);
                in.pressed[static_cast<std::size_t>(vk)] = viewer.key_pressed(vk);
            }
        in.shift = in.key(0x10); // VK_SHIFT
        in.ctrl = in.key(0x11);  // VK_CONTROL
        in.alt = in.key(0x12);   // VK_MENU
        const studio::PadState p{pad.buttons, pad.left_trigger, pad.right_trigger, pad.lx, pad.ly, pad.rx, pad.ry};
        if (!pad_seeded_) { st.hold_pad(p); pad_seeded_ = true; in.left_pressed = in.right_pressed = in.middle_pressed = false; in.pressed.fill(false); }
        mouse_prev_ = mouse;
        st.frame(in, p, seconds);
        studio_export(viewer);
        if (exit_) { exit_ = false; recorder.restore(); model.seconds = recorder.seconds(); viewer.set_replay_fx(std::nullopt); graphics_.restore(); st.close(); screen->set_suppressed(false); return true; }
        const double t = st.time();
        const auto s = recorder.sample(recorder.first() + t);
        shown_tick_ = s.tick;
        shown_at_ = recorder.tick_at(recorder.first() + t);
        viewer.publish(s.snapshot);
        if (joint_names.empty()) viewer.set_character_joint_poses(s.joints);
        else viewer.set_character_joint_poses_named(s.joints, joint_names);
        Recorder::apply_actors(viewer, s.actors);
        // the camera (kept out of walls when its key asks) and the look
        const auto c = studio_play::camera(viewer, st.camera(), s.hips, st.avoid_walls(), st.look());
        viewer.set_gameplay_camera(c);
        viewer.set_replay_stream_focus(std::array<Vec3, 2>{c.position, s.hips});
        if (extras) extras(viewer, s, c);
        studio_play::apply_look(viewer, st.look(), t, st.packs(), pictures_, st.camera().fov);
        if (graphics_.show(st.project().graphics)) // the edit's Graphics Overhaul (the Graphics tab) while the editor shows it
            std::cout << "STUDIO graphics: the Graphics Overhaul " << studio::overhaul_mode_name(st.project().graphics.overhaul) << '\n';
        ++frames_;
        if (trace) std::cout << "REPLAY_FRAME " << frames_ << " dt " << seconds << ' ' << st.trace_line() << " eye_after_walls " << c.position.x << ','
                             << c.position.y << ',' << c.position.z << '\n';
        take_shots(viewer);
        return false;
    }

private:
    // ==== replay studio ==== the skater's path through the recording (read once per recording), the look's pictures, switches asked
    studio::SubjectTrack subjects_;
    std::uint64_t subject_id_ = 0;
    viewer::DebugViewer::MouseInput mouse_prev_{};
    studio_play::LookPictures pictures_;
    studio_play::GraphicsOverride graphics_; // ==== replay studio ==== the edit's Graphics Overhaul over the game's while the editor is open
    // ==== replay studio ==== Quick Export: the scene of each drawn frame (no UI) at the export's rate into the writer
    std::unique_ptr<video::Writer> export_writer_;
    std::optional<studio::ExportSettings> export_now_;
    std::string export_error_;
    std::uint64_t export_written_ = 0;
    void studio_export(viewer::DebugViewer& viewer) {
        auto& st = *studio;
        if (auto start = st.take_export_start()) {
            export_now_ = *start;
            export_writer_.reset();
            export_error_.clear();
            export_written_ = 0;
            viewer.set_offline_render(1.0 / std::max(start->fps, 1), [this](const render::Capture& c) {
                if (!export_now_ || !export_error_.empty()) return;
                try {
                    if (!export_writer_) {
                        video::Settings vs;
                        vs.file = export_now_->file;
                        vs.width = c.width;
                        vs.height = c.height;
                        vs.fps = static_cast<std::uint32_t>(std::max(export_now_->fps, 1));
                        vs.quality = export_now_->quality;
                        vs.sound = false; // the recording has no sound (Render Video re-runs the demo with it)
                        export_writer_ = std::make_unique<video::Writer>(vs);
                        std::cout << "STUDIO export: " << export_writer_->width() << 'x' << export_writer_->height() << ", " << export_writer_->encoder() << '\n';
                    }
                    export_writer_->frame(c.rgba.data(), c.width, c.height);
                    ++export_written_;
                } catch (const std::exception& e) { export_error_ = e.what(); }
            }, true);
            return;
        }
        if (!export_now_) return;
        if (st.export_cancelled() || st.export_complete() || !export_error_.empty()) {
            viewer.set_offline_render(0.0, {});
            std::string line;
            try {
                if (!export_error_.empty()) { if (export_writer_) export_writer_->abandon(); line = "The video could not be written: " + export_error_; }
                else if (st.export_cancelled()) { if (export_writer_) export_writer_->abandon(); line = "Export cancelled"; }
                else if (export_writer_) { export_writer_->close(); line = "Saved " + export_now_->file.string() + " (" + std::to_string(export_written_) + " frames)"; }
                else line = "No frame was drawn: nothing exported";
            } catch (const std::exception& e) { line = std::string("The video could not be finished: ") + e.what(); }
            std::cout << "STUDIO export done: " << line << '\n';
            export_writer_.reset();
            export_now_.reset();
            st.export_done(line);
        }
    }
    bool to_advanced_ = false, to_normal_ = false;
    std::uint64_t recording_id() const {
        if (recorder.empty()) return 0;
        const auto& f = recorder.frames();
        std::uint64_t h = 1469598103934665603ull;
        const auto mix = [&](std::uint64_t v) { h ^= v; h *= 1099511628211ull; };
        mix(f.size());
        mix(recorder.loads()); // a loaded recording (a demo, a project) is a new one even with the same ticks
        mix(f.front().tick);
        mix(static_cast<std::uint64_t>(std::llround(f.front().time * 1000.0)));
        mix(static_cast<std::uint64_t>(std::llround(f.back().time * 1000.0)));
        return h | 1u;
    }
    // Test hook (scripted runs): SKATE3_REPLAY_SHOTS="DIR|N,N,..." saves a screenshot at those editor frames (counted from 1 per run).
    void take_shots(viewer::DebugViewer& viewer) {
        if (frames_ == 1) {
            shots_.clear();
            char* e = nullptr;
            std::size_t n = 0;
            if (_dupenv_s(&e, &n, "SKATE3_REPLAY_SHOTS") == 0 && e) {
                const std::string v = e;
                const auto bar = v.find('|');
                if (bar != std::string::npos) {
                    shot_dir_ = v.substr(0, bar);
                    std::istringstream in(v.substr(bar + 1));
                    std::string f;
                    while (std::getline(in, f, ',')) if (!f.empty()) shots_.push_back(std::stoull(f));
                }
            }
            std::free(e);
        }
        if (std::find(shots_.begin(), shots_.end(), frames_) != shots_.end()) {
            char name[48];
            std::snprintf(name, sizeof name, "replay_%05llu.png", static_cast<unsigned long long>(frames_));
            viewer.request_screenshot(std::filesystem::path(shot_dir_) / name);
            std::cout << "REPLAY_SHOT " << name << '\n';
        }
    }
    viewer::DebugViewer* viewer_ = nullptr; // the viewer of the last editor frame (the cameras' collision)
    bool exit_ = false;                     // Flow message 145 asked
    bool pad_seeded_ = false;               // frame() has handed the editor the pad it opened with
    std::uint64_t frames_ = 0;
    std::uint64_t shown_tick_ = 0;
    double shown_at_ = 0.0;
    std::vector<std::uint64_t> shots_;
    std::string shot_dir_;
};

} // namespace skate3::replay
