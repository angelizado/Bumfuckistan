// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== the reworked Replay Editor's panels: the top bar, the inspector (Camera / Look / FX / Cameras), the timeline
// (tracks of keys, FX clips, the trim, the playhead) and the popups, drawn and clicked in one pass. HOST (Community Edition).
#include "skate3/replay/studio/studio_screen.hpp"

#include "skate3/io/long_path.hpp"

#include "theme.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <map>
#include <optional>
#include <tuple>

namespace skate3::replay::studio {

namespace {
constexpr double kFrame = 1.0 / 60.0;
// speed lane: percent <-> 0..1 up the lane (log scale, 12.5 % at the bottom, 400 % at the top, 100 % at 60 %)
float speed_to_unit(float percent) { return std::clamp((std::log2(std::max(percent, 1.f) / 100.f) + 3.f) / 5.f, 0.f, 1.f); }
float unit_to_speed(float u) { return std::clamp(100.f * std::exp2(u * 5.f - 3.f), kSpeedMin, kSpeedMax); }
std::string utf8_of(const std::filesystem::path& p) {
    const auto u = p.u8string();
    return std::string(u.begin(), u.end());
}
std::filesystem::path path_of_utf8(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }
} // namespace

std::uint32_t StudioScreen::wid(std::string_view id) const {
    std::uint32_t h = 2166136261u;
    for (const char c : id) { h ^= static_cast<unsigned char>(c); h *= 16777619u; }
    return h | 1u; // never 0 (0 = nothing held)
}

// ------------------------------------------------------------------ layout and widgets
void StudioScreen::layout() {
    const float W = w_;
    top_ = {0.f, 0.f, W, 32.f};
    timeline_ = {0.f, 720.f - 236.f, W, 236.f};
    inspector_ = {W - 318.f, 38.f, 312.f, timeline_.y - 44.f};
    ui::Rect t = timeline_.inset(8.f, 6.f);
    transport_ = t.take_top(28.f);
    t.take_top(4.f);
    headers_ = {t.x, t.y + 22.f, 128.f, t.h - 22.f - 14.f};
    ui::Rect area{t.x + 134.f, t.y, t.w - 134.f, t.h};
    ruler_ = area.take_top(20.f);
    area.take_top(2.f);
    lanes_ = {area.x, area.y, area.w, area.h - 14.f};
    lane_rects_.clear();
    float y = lanes_.y;
    for (const auto& [kind, fx_lane, h] : {std::tuple{0, 0, 24.f}, std::tuple{1, 0, 20.f}, std::tuple{2, 0, 36.f}, std::tuple{3, 0, 20.f},
                                           std::tuple{4, 0, 21.f}, std::tuple{4, 1, 21.f}}) {
        lane_rects_.push_back({{lanes_.x, y, lanes_.w, h}, kind, fx_lane});
        y += h + 2.f;
    }
    viewport_ = {0.f, top_.bottom(), inspector_.x, timeline_.y - top_.bottom()};
    pointer_over_ui_ = !ui_hidden_ && (top_.contains(in_.pointer) || inspector_.contains(in_.pointer) || timeline_.contains(in_.pointer));
    if (!in_.left && !in_.left_released && drag_ == Drag::none) active_ = 0; // (a button sees its release first)
}

bool StudioScreen::button(std::string_view id, const ui::Rect& r, std::string_view label, bool on, bool enabled) {
    const auto i = wid(id);
    const bool hot = enabled && hovered(r);
    if (hot && in_.left_pressed && drag_ == Drag::none) active_ = i;
    bool clicked = false;
    if (active_ == i && in_.left_released) { clicked = hot; active_ = 0; }
    ui::Colour bg = on ? theme::accent : (active_ == i && hot ? theme::button_down : hot ? theme::button_hot : theme::button);
    if (!enabled) bg = ui::with_alpha(bg, .45f);
    canvas_.rect(r, bg);
    const ui::Colour fg = on ? theme::accent_text : (enabled ? theme::text : theme::text_faint);
    canvas_.text_fit(label, r.x + r.w * .5f, r.y + (r.h - theme::text_size) * .5f, theme::text_size, r.w - 8.f, fg, ui::Align::centre);
    return clicked;
}

bool StudioScreen::slider(std::string_view id, const ui::Rect& r, std::string_view label, float& value, float min, float max, float step,
                          float neutral, std::string_view format) {
    const auto i = wid(id);
    const float label_w = std::min(118.f, r.w * .42f);
    const ui::Rect track{r.x + label_w, r.y + 3.f, r.w - label_w, r.h - 6.f};
    const bool hot = hovered(r);
    bool changed = false;
    if (hot && in_.left_pressed && drag_ == Drag::none && track.contains(in_.pointer)) {
        if (in_.double_click) { value = neutral; changed = true; } // double-click: back to neutral
        else { active_ = i; slider_pushed_ = false; }
    }
    if (active_ == i && in_.left) {
        const float u = std::clamp((in_.x() - track.x) / std::max(track.w, 1.f), 0.f, 1.f);
        float v = min + u * (max - min);
        if (step > 0.f && !in_.shift) v = std::round(v / step) * step;
        v = std::clamp(v, min, max);
        if (v != value) { value = v; changed = true; }
    }
    if (hot && !in_.left && in_.wheel != 0.f && in_.ctrl) { // Ctrl+wheel: fine steps (the wheel alone scrolls the panel)
        value = std::clamp(value + in_.wheel * step * (in_.shift ? 10.f : 1.f), min, max);
        changed = true;
        slider_pushed_ = false;
        wheel_used_ = true;
    }
    canvas_.text_fit(label, r.x, r.y + (r.h - theme::small_text) * .5f, theme::small_text, label_w - 6.f, hot ? theme::text : theme::text_dim);
    canvas_.rect(track, active_ == i ? theme::button_down : hot ? theme::button_hot : theme::button);
    const float u = std::clamp((value - min) / std::max(max - min, 1e-6f), 0.f, 1.f);
    const float zero = std::clamp((neutral - min) / std::max(max - min, 1e-6f), 0.f, 1.f);
    const float a = std::min(u, zero), b = std::max(u, zero);
    canvas_.rect({track.x + track.w * a, track.y, track.w * (b - a), track.h}, ui::with_alpha(theme::accent, value == neutral ? .25f : .7f));
    canvas_.rect({track.x + track.w * u - 1.f, track.y, 2.f, track.h}, theme::text);
    char text[48];
    std::snprintf(text, sizeof text, std::string(format).c_str(), static_cast<double>(value));
    canvas_.text(text, track.x + track.w * .5f, track.y + (track.h - theme::small_text) * .5f, theme::small_text, theme::text, ui::Align::centre);
    return changed;
}

void StudioScreen::section(ui::Rect& r, std::string_view title) {
    const auto row = r.take_top(22.f);
    canvas_.text(title, row.x, row.y + 6.f, theme::small_text, theme::accent);
    canvas_.rect({row.x, row.bottom() - 2.f, row.w, 1.f}, theme::edge);
    r.take_top(4.f);
}

// ------------------------------------------------------------------ top bar
void StudioScreen::draw_top_bar() {
    canvas_.rect(top_, theme::panel_dark);
    canvas_.rect({0.f, top_.bottom() - 1.f, top_.w, 1.f}, theme::edge);
    ui::Rect r = top_.inset(8.f, 4.f);
    canvas_.text("ADVANCED EDITOR", r.x, r.y + 3.f, theme::title_text, theme::accent);
    r.take_left(178.f);
    const auto b = [&](std::string_view id, std::string_view label, float w, bool enabled = true) { const auto rr = r.take_left(w); r.take_left(4.f); return button(id, rr, label, false, enabled); };
    if (links.normal_editor && b("normal", "Normal Editor", 108.f)) links.normal_editor();
    r.take_left(8.f);
    if (b("undo", "Undo", 58.f, history_.can_undo())) { if (history_.undo(project_)) { live_dirty_ = false; message("Undo"); } }
    if (b("redo", "Redo", 58.f, history_.can_redo())) { if (history_.redo(project_)) { live_dirty_ = false; message("Redo"); } }
    r.take_left(8.f);
    if (b("new", "New", 52.f)) {
        edit();
        const double length = project_.length;
        project_ = Project{};
        project_.length = length;
        selected_.clear();
        live_dirty_ = false;
        message("New edit (Undo brings the old one back)");
    }
    if (b("save", "Save", 54.f)) save_project();
    if (b("load", "Open", 54.f)) open_load_list();
    if (last_project_ && b("restore", "Last Edit", 76.f)) {
        edit();
        const double length = project_.length;
        project_ = *last_project_;
        project_.length = length;
        selected_.clear();
        message("The edit of the recording before is back (its world cameras may not fit this one)");
    }
    r.take_left(8.f);
    if (b("render", "Render Video", 110.f)) render_video();
    if (b("export", "Quick Export", 106.f)) popup_ = Popup::export_settings;
    ui::Rect right = top_.inset(8.f, 4.f);
    if (button("exit", right.take_right(60.f), "Exit")) popup_ = Popup::exit;
    right.take_right(4.f);
    if (button("help", right.take_right(56.f), "Help")) popup_ = Popup::help;
    right.take_right(14.f);
    char clock[96];
    std::snprintf(clock, sizeof clock, "%s / %s   %d%%", at(t_).c_str(), theme::clock(last_shown() - first_shown()).c_str(),
                  static_cast<int>(std::lround(speed_at(project_, t_))));
    canvas_.text(clock, right.right(), right.y + 4.f, theme::text_size, theme::text, ui::Align::right);
}

// ------------------------------------------------------------------ inspector
void StudioScreen::draw_inspector() {
    canvas_.rect(inspector_, theme::panel);
    ui::Rect r = inspector_.inset(theme::pad, 8.f);
    // tabs
    {
        ui::Rect tabs = r.take_top(26.f);
        const float w = (tabs.w - 12.f) / 5.f;
        constexpr std::array<std::string_view, 5> names{"Camera", "Look", "FX", "Cameras", "Graphics"};
        for (int i = 0; i < 5; ++i) {
            const ui::Rect tr = tabs.take_left(w);
            tabs.take_left(3.f);
            if (button(std::string("tab") + std::to_string(i), tr, names[static_cast<std::size_t>(i)], tab_ == i)) tab_ = i;
        }
        r.take_top(8.f);
    }
    // the tab's rows scroll under the tabs
    const ui::Rect body = r;
    float& scroll = scroll_[static_cast<std::size_t>(tab_)];
    canvas_.push_clip(body);
    ui::Rect rows{body.x, body.y - scroll, body.w, 4000.f};
    const float top = rows.y;
    switch (tab_) {
    case 0: inspector_camera(rows); break;
    case 1: inspector_look(rows); break;
    case 2: inspector_fx(rows); break;
    case 4: inspector_graphics(rows); break;
    default: inspector_presets(rows); break;
    }
    canvas_.pop_clip();
    const float content = rows.y - top;
    const float max_scroll = std::max(0.f, content - body.h);
    if (hovered(body) && in_.wheel != 0.f && active_ == 0 && !wheel_used_) scroll = std::clamp(scroll - in_.wheel * 40.f, 0.f, max_scroll);
    scroll = std::clamp(scroll, 0.f, max_scroll);
    if (max_scroll > 0.f) {
        const float bar_h = body.h * body.h / content;
        canvas_.rect({body.right() + 3.f, body.y + (body.h - bar_h) * (scroll / max_scroll), 3.f, bar_h}, theme::edge);
    }
}

void StudioScreen::inspector_camera(ui::Rect& r) {
    auto* key_const = single_camera_key();
    if (key_const && std::abs(key_const->time - t_) > kFrame * .5) key_const = nullptr; // a key is edited with the playhead on it
    Key<CameraValue>* key = key_const ? project_.camera.find(key_const->id) : nullptr;
    CameraValue& v = key ? key->value : live_;
    {
        const auto head = r.take_top(20.f);
        std::string title, state;
        if (key) { title = "KEY AT " + at(key->time); state = std::string(cam_mode_name(v.mode)) + ", " + std::string(ease_name(key->ease)); }
        else {
            title = "CAMERA AT " + at(t_);
            state = live_dirty_ ? "moved: K keys it" : project_.camera.key_near(t_, kFrame * .5) ? "on a key" : project_.camera.empty() ? "no keys: the game camera" : "between keys";
        }
        canvas_.text(title, head.x, head.y + 2.f, theme::text_size, theme::text);
        canvas_.text(state, head.right(), head.y + 4.f, theme::small_text, live_dirty_ && !key ? theme::accent : theme::text_dim, ui::Align::right);
        r.take_top(6.f);
    }
    // the kind of camera (1..6)
    for (int row_i = 0; row_i < 2; ++row_i) {
        ui::Rect row = r.take_top(theme::row);
        r.take_top(4.f);
        const float w = (row.w - 8.f) / 3.f;
        for (int c = 0; c < 3; ++c) {
            const int m = row_i * 3 + c;
            const ui::Rect br = row.take_left(w);
            row.take_left(4.f);
            const auto mode = static_cast<CamMode>(m);
            const std::string label = std::to_string(m + 1) + "  " + std::string(cam_mode_name(mode));
            if (button("mode" + std::to_string(m), br, label, v.mode == mode)) set_mode(mode);
        }
    }
    r.take_top(6.f);
    const auto changed = [&] {
        if (key) { if (!slider_pushed_ || active_ == 0) { edit(); slider_pushed_ = active_ != 0; } }
        else live_dirty_ = true;
    };
    // undo for a key edit: the project before the first change of a drag (edit() copies it as it is now, so re-apply the value)
    const auto set_value = [&](auto apply) {
        if (key) {
            CameraValue copy = key->value;
            apply(copy);
            const auto id = key->id;
            changed();
            key = project_.camera.find(id);
            if (key) key->value = copy;
        } else { apply(live_); changed(); }
    };
    // the lens and the angle (user, 2026-11-30: "good fishey (no limit on zoom basically) bottom limit 10", "pitch and roll")
    float fov = v.fov, roll = std::remainder(v.roll / kDeg, 360.f), pitch = v.pitch / kDeg, smoothing = v.smoothing, aim_y = v.aim.y;
    if (slider("cam-fov", r.take_top(theme::row), "Field of View", fov, kFovMin, kFovMax, 1.f, 60.f, "%.0f deg")) set_value([&](CameraValue& c) { c.fov = fov; });
    r.take_top(4.f);
    {
        const Look here = evaluate_look(project_.look, t_);
        float fish = here.fisheye;
        if (slider("cam-fisheye", r.take_top(theme::row), "Fisheye (Look)", fish, 0.f, 1.f, .02f, 0.f, "%.2f")) {
            if (!slider_pushed_ || active_ == 0) { edit(); slider_pushed_ = active_ != 0; }
            Look l = here;
            l.fisheye = fish;
            if (auto* k = project_.look.key_near(t_, kFrame * .5)) k->value = l;
            else project_.look.set(t_, l, project_.next_id);
        }
    }
    r.take_top(4.f);
    const bool turned = v.mode != CamMode::free && v.mode != CamMode::head; // a tilt off the skater / the game's camera
    if (slider("cam-pitch", r.take_top(theme::row), turned ? "Pitch (Tilt)" : "Pitch", pitch, -89.f, 89.f, .5f, 0.f, "%.1f deg"))
        set_value([&](CameraValue& c) { c.pitch = pitch * kDeg; });
    r.take_top(4.f);
    if (slider("cam-roll", r.take_top(theme::row), "Roll (Z / X)", roll, -180.f, 180.f, .5f, 0.f, "%.1f deg")) set_value([&](CameraValue& c) { c.roll = roll * kDeg; });
    r.take_top(4.f);
    if (slider("cam-smooth", r.take_top(theme::row), "Lag", smoothing, 0.f, 1.5f, .05f, 0.f, "%.2f s")) set_value([&](CameraValue& c) { c.smoothing = smoothing; });
    r.take_top(4.f);
    if (slider("cam-aim", r.take_top(theme::row), "Aim Height", aim_y, -1.f, 2.f, .05f, .2f, "%.2f m")) set_value([&](CameraValue& c) { c.aim.y = aim_y; });
    r.take_top(6.f);
    {
        ui::Rect row = r.take_top(theme::row);
        const float w = (row.w - 4.f) / 2.f;
        if (button("cam-cut", row.take_left(w), "Cut (C)", v.cut, key != nullptr)) { if (key) toggle_cut_of_selection(); }
        row.take_left(4.f);
        if (button("cam-walls", row, "Avoid Walls", v.avoid_walls)) set_value([&](CameraValue& c) { c.avoid_walls = !c.avoid_walls; });
        r.take_top(4.f);
    }
    if (key) {
        canvas_.text("Into the next key (T):", r.x, r.y + 3.f, theme::small_text, theme::text_dim);
        r.take_top(18.f);
        for (int row_i = 0; row_i < 2; ++row_i) {
            ui::Rect row = r.take_top(24.f);
            r.take_top(4.f);
            const float w = (row.w - 8.f) / 3.f;
            for (int c = 0; c < 3; ++c) {
                const auto e = static_cast<Ease>(row_i * 3 + c);
                const ui::Rect br = row.take_left(w);
                row.take_left(4.f);
                if (button("ease" + std::to_string(row_i * 3 + c), br, ease_name(e), key->ease == e)) set_ease_of_selection(e, 0);
            }
        }
    }
    r.take_top(4.f);
    {
        ui::Rect row = r.take_top(30.f);
        const float w = (row.w - 4.f) / 2.f;
        if (button("cam-key", row.take_left(w), key ? "Re-key Here (K)" : "Key Camera (K)", false)) key_camera(false);
        row.take_left(4.f);
        if (key) { if (button("cam-del", row, "Delete Key (Del)")) delete_selection(); }
        else if (button("cam-back", row, "Back to Edit (Esc)", false, live_dirty_)) live_dirty_ = false;
        r.take_top(10.f);
    }
    // shake and speed at the playhead (each a track of its own)
    section(r, "HANDHELD SHAKE");
    {
        auto s = evaluate_shake(project_.shake, t_);
        float amount = s.amount, rate = s.speed;
        const bool a = slider("shake-amount", r.take_top(theme::row), "Amount", amount, 0.f, 1.5f, .05f, 0.f, "%.2f");
        r.take_top(4.f);
        const bool b = slider("shake-speed", r.take_top(theme::row), "Speed", rate, .1f, 4.f, .05f, 1.f, "%.2f x");
        r.take_top(8.f);
        if (a || b) {
            if (!slider_pushed_ || active_ == 0) { edit(); slider_pushed_ = active_ != 0; }
            project_.shake.set(t_, ShakeValue{amount, rate}, project_.next_id);
        }
    }
    section(r, "PLAYBACK SPEED");
    {
        float percent = speed_at(project_, t_);
        if (slider("speed", r.take_top(theme::row), "Speed", percent, kSpeedMin, kSpeedMax, 5.f, 100.f, "%.0f %%")) {
            if (!slider_pushed_ || active_ == 0) { edit(); slider_pushed_ = active_ != 0; }
            project_.speed.set(t_, percent, project_.next_id);
        }
        r.take_top(4.f);
        const auto row = r.take_top(18.f);
        canvas_.text("The edit plays for " + theme::clock(play_length(project_)), row.x, row.y + 2.f, theme::small_text, theme::text_dim);
        r.take_top(6.f);
    }
}

void StudioScreen::inspector_look(ui::Rect& r) {
    const Look here = evaluate_look(project_.look, t_);
    const auto* key = project_.look.key_near(t_, kFrame * .5);
    {
        const auto head = r.take_top(20.f);
        canvas_.text("LOOK AT " + at(t_), head.x, head.y + 2.f, theme::text_size, theme::text);
        canvas_.text(key ? "on a key" : project_.look.empty() ? "no keys" : "between keys", head.right(), head.y + 4.f, theme::small_text,
                     theme::text_dim, ui::Align::right);
        r.take_top(4.f);
        canvas_.text("A change keys the look here. FX clips add on top.", r.x, r.y, theme::small_text, theme::text_faint);
        r.take_top(20.f);
    }
    for (const auto& f : kLookFields) {
        if (f.member == &Look::lut_strength && here.lut.empty()) continue;
        if (f.member == &Look::overlay_opacity && here.overlay.empty()) continue;
        float value = here.*f.member;
        const char* format = f.member == &Look::letterbox ? (value <= 0.f ? "screen" : "%.2f : 1") : f.member == &Look::exposure ? "%+.2f EV" : "%.2f";
        if (slider(std::string("look-") + std::string(f.id), r.take_top(theme::row), f.name, value, f.min, f.max, f.step, f.neutral, format)) {
            if (!slider_pushed_ || active_ == 0) { edit(); slider_pushed_ = active_ != 0; }
            Look next = here;
            next.*f.member = value;
            if (auto* k = project_.look.key_near(t_, kFrame * .5)) k->value = next;
            else project_.look.set(t_, next, project_.next_id);
        }
        r.take_top(4.f);
    }
    if (!here.lut.empty()) { canvas_.text_fit("LUT: " + here.lut, r.x, r.y, theme::small_text, r.w, theme::text_dim); r.take_top(18.f); }
    if (!here.overlay.empty()) { canvas_.text_fit("Overlay: " + here.overlay, r.x, r.y, theme::small_text, r.w, theme::text_dim); r.take_top(18.f); }
    r.take_top(6.f);
    ui::Rect row = r.take_top(28.f);
    const float w = (row.w - 4.f) / 2.f;
    if (button("look-del", row.take_left(w), "Delete Look Key", false, key != nullptr)) {
        edit();
        project_.look.remove(key->id);
    }
    row.take_left(4.f);
    if (button("look-clear", row, "Clear All Looks", false, !project_.look.empty())) {
        edit();
        project_.look.keys.clear();
        message("Every look key removed");
    }
    r.take_top(8.f);
}

// ---- the Graphics tab (user, 2026-11-30: "allow toggle of graphics overhaul in this and have all the graphics overhaul settings even
// add stuff in that realistically tanks frame rate but is fine for rendering if we want it to look better"). Not keyed: one setting for
// the whole edit, shown here (the host sets the engine's graphics while the editor is open) and used by Render Video.
void StudioScreen::inspector_graphics(ui::Rect& r) {
    auto& g = project_.graphics;
    const auto note = [&](std::string_view line, ui::Colour colour) {
        canvas_.text_fit(line, r.x, r.y, theme::small_text, r.w, colour);
        r.take_top(16.f);
    };
    const auto slid = [&] { if (!slider_pushed_ || active_ == 0) { edit(); slider_pushed_ = active_ != 0; } };
    // a row of choices: the label at the left (or a line of its own over more than three), the picked index or -1
    const auto choices = [&](std::string_view id, std::string_view label, std::initializer_list<std::string_view> names, int current) -> int {
        ui::Rect row = r.take_top(theme::row);
        const bool above = names.size() > 3;
        if (above) {
            canvas_.text(label, row.x, row.y + 4.f, theme::small_text, theme::text_dim);
            row = r.take_top(theme::row);
        } else {
            canvas_.text_fit(label, row.x, row.y + (row.h - theme::small_text) * .5f, theme::small_text, 112.f, theme::text_dim);
            row.take_left(std::min(118.f, row.w * .42f));
        }
        r.take_top(4.f);
        const auto n = static_cast<float>(names.size());
        const float w = (row.w - 3.f * (n - 1.f)) / n;
        int picked = -1, i = 0;
        for (const auto name : names) {
            const ui::Rect br = row.take_left(w);
            row.take_left(3.f);
            if (button(std::string(id) + std::to_string(i), br, name, current == i)) picked = i;
            ++i;
        }
        return picked;
    };
    const auto toggles = [&](std::string_view id, std::string_view a, bool& on_a, std::string_view b, bool* on_b) {
        ui::Rect row = r.take_top(theme::row);
        r.take_top(4.f);
        const float w = (row.w - 4.f) / 2.f;
        if (button(std::string(id) + "a", row.take_left(w), a, on_a)) { edit(); on_a = !on_a; }
        row.take_left(4.f);
        if (on_b && button(std::string(id) + "b", row, b, *on_b)) { edit(); *on_b = !*on_b; }
    };
    // a colour temperature: 0 = the light's own colour (the slider's left end)
    const auto kelvin = [&](std::string_view id, std::string_view label, int& k) {
        float v = k <= 0 ? 1500.f : static_cast<float>(k);
        if (slider(id, r.take_top(theme::row), label, v, 1500.f, 12000.f, 250.f, 1500.f, v <= 1500.f ? "Default" : "%.0f K")) {
            slid();
            k = v <= 1500.f ? 0 : static_cast<int>(std::lround(v));
        }
        r.take_top(4.f);
    };

    section(r, "GRAPHICS OVERHAUL");
    note("This edit's lighting, sky and effects: here and in its video.", theme::text_faint);
    const int mode = choices("gfx-mode", "Overhaul", {"Game's", "Off", "On"}, static_cast<int>(g.overhaul));
    if (mode >= 0 && mode != static_cast<int>(g.overhaul)) {
        edit();
        if (mode == static_cast<int>(OverhaulMode::on) && g.settings == OverhaulSettings{} && links.game_overhaul) g.settings = links.game_overhaul();
        g.overhaul = static_cast<OverhaulMode>(mode);
        message(std::string("Graphics Overhaul: ") + overhaul_mode_name(g.overhaul) + " for this edit");
    }
    if (g.overhaul == OverhaulMode::game) note("The game's own (Game Settings > Mods > Graphics Overhaul).", theme::text_dim);
    else if (g.overhaul == OverhaulMode::off) note("The retail look: no overhaul in this edit.", theme::text_dim);
    else {
        auto& s = g.settings;
        r.take_top(4.f);
        section(r, "LIGHTING");
        toggles("gfx-light", "Dynamic Lighting", s.dynamic_lighting, "Dynamic Shadows", &s.dynamic_shadows);
        toggles("gfx-refl", "Live Reflections", s.live_reflections, "Ambient Occlusion", &s.ambient_occlusion);
        kelvin("gfx-sunk", "Sun Colour", s.sun_kelvin);
        section(r, "SKY");
        if (clock_ - skies_scanned_ > 3.0) { // the mod's skies folder (a sky dropped on the window lands there)
            skies_scanned_ = clock_;
            skies_.clear();
            std::error_code ec;
            if (!links.skies_dir.empty())
                for (skate3::io::directory_iterator it(links.skies_dir, ec), end; !ec && it != end; it.increment(ec)) {
                    auto ext = it->path().extension().string();
                    std::transform(ext.begin(), ext.end(), ext.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
                    if (ext == ".hdr" || ext == ".exr") skies_.push_back(skate3::io::plain_path(it->path()));
                }
            std::sort(skies_.begin(), skies_.end());
        }
        std::vector<std::string> list{""};
        for (const auto& f : skies_) list.push_back(utf8_of(f));
        if (!s.sky.empty() && std::find(list.begin(), list.end(), s.sky) == list.end()) list.push_back(s.sky); // (an opened project's)
        const auto at = static_cast<int>(std::find(list.begin(), list.end(), s.sky) - list.begin());
        {
            ui::Rect row = r.take_top(theme::row);
            r.take_top(4.f);
            const auto count = static_cast<int>(list.size());
            const auto step_sky = [&](int by) {
                edit();
                s.sky = list[static_cast<std::size_t>(((at + by) % count + count) % count)];
            };
            if (button("gfx-sky-prev", row.take_left(28.f), "<", false, count > 1)) step_sky(-1);
            const ui::Rect next = row.take_right(28.f);
            if (button("gfx-sky-next", next, ">", false, count > 1)) step_sky(1);
            const std::string name = s.sky.empty() ? std::string("The game's sky") : utf8_of(path_of_utf8(s.sky).stem());
            canvas_.text_fit(name, row.x + row.w * .5f, row.y + (row.h - theme::text_size) * .5f, theme::text_size, row.w - 8.f,
                             s.sky.empty() ? theme::text_dim : theme::text, ui::Align::centre);
        }
        if (skies_.empty()) note("Drop an .hdr or .exr panorama on the game window to add skies.", theme::text_faint);
        toggles("gfx-skyl", "Sky Lighting", s.sky_lighting, "", nullptr);
        float rot = static_cast<float>(s.sky_rotation), bright = static_cast<float>(s.sky_brightness);
        if (slider("gfx-skyrot", r.take_top(theme::row), "Sky Rotation", rot, 0.f, 355.f, 5.f, 0.f, "%.0f deg")) { slid(); s.sky_rotation = static_cast<int>(std::lround(rot)); }
        r.take_top(4.f);
        if (slider("gfx-skyev", r.take_top(theme::row), "Sky Brightness", bright, -10.f, 4.f, 1.f, 0.f, bright == 0.f ? "Auto" : "%+.0f EV")) { slid(); s.sky_brightness = static_cast<int>(std::lround(bright)); }
        r.take_top(4.f);
        section(r, "STREET LAMPS");
        // street_lamps: 0 off, 1 auto, 2 on; shown Auto / On / Off as the mod does
        const int lamp_index = s.street_lamps == 1 ? 0 : s.street_lamps == 2 ? 1 : 2;
        if (const int pick = choices("gfx-lamps", "Lamps", {"Auto", "On", "Off"}, lamp_index); pick >= 0 && pick != lamp_index) {
            edit();
            s.street_lamps = pick == 0 ? 1 : pick == 1 ? 2 : 0;
        }
        float lamp = s.lamp_brightness, bloom = s.light_bloom;
        if (slider("gfx-lampb", r.take_top(theme::row), "Lamp Brightness", lamp, 0.f, 4.f, .1f, 1.f, "%.1f x")) { slid(); s.lamp_brightness = lamp; }
        r.take_top(4.f);
        kelvin("gfx-lampk", "Lamp Colour", s.lamp_kelvin);
        if (slider("gfx-bloom", r.take_top(theme::row), "Light Bloom", bloom, 0.f, 2.f, .1f, 1.f, "%.1f")) { slid(); s.light_bloom = bloom; }
        r.take_top(4.f);
        section(r, "ATMOSPHERE");
        if (const int pick = choices("gfx-fog", "Fog", {"Off", "Light", "Medium", "Heavy"}, s.fog); pick >= 0 && pick != s.fog) { edit(); s.fog = pick; }
        if (const int pick = choices("gfx-season", "Foliage Season", {"Original", "Spring", "Summer", "Autumn", "Winter", "Cherry Blossom"}, s.foliage_season);
            pick >= 0 && pick != s.foliage_season) { edit(); s.foliage_season = pick; }
        section(r, "DETAIL");
        toggles("gfx-skin", "Subsurface Skin", s.subsurface_skin, "Surface Detail", &s.surface_detail);
        toggles("gfx-neon", "Neon Indicators", s.neon_indicators, "Scene Refinements", &s.scene_refinements);
        {
            ui::Rect row = r.take_top(theme::row);
            r.take_top(4.f);
            const float w = (row.w - 4.f) / 2.f;
            if (button("gfx-fromgame", row.take_left(w), "From the Game", false, static_cast<bool>(links.game_overhaul))) {
                edit();
                s = links.game_overhaul();
                message("The game's Graphics Overhaul settings copied into this edit");
            }
            row.take_left(4.f);
            if (button("gfx-defaults", row, "Mod Defaults", false, !(s == OverhaulSettings{}))) { edit(); s = OverhaulSettings{}; }
        }
    }

    r.take_top(8.f);
    section(r, "RENDER VIDEO QUALITY");
    note("Render Video only: slower to draw, sharper and smoother.", theme::text_faint);
    note("The editor's picture stays as it is.", theme::text_faint);
    auto& q = g.quality;
    const int ss_index = std::clamp(q.supersample, 1, 4) - 1;
    if (const int pick = choices("gfx-ss", "Supersampling", {"Off", "2x", "3x", "4x"}, ss_index); pick >= 0 && pick != ss_index) { edit(); q.supersample = pick + 1; }
    constexpr std::array<int, 5> kMsaa{0, 1, 2, 4, 8};
    const int msaa_index = static_cast<int>(std::find(kMsaa.begin(), kMsaa.end(), q.msaa) - kMsaa.begin());
    if (const int pick = choices("gfx-msaa", "Anti-aliasing (MSAA)", {"Game's", "Off", "2x", "4x", "8x"}, msaa_index); pick >= 0 && pick != msaa_index) {
        edit();
        q.msaa = kMsaa[static_cast<std::size_t>(pick)];
    }
    const int aniso_index = q.anisotropy >= 16 ? 1 : 0;
    if (const int pick = choices("gfx-aniso", "Texture Filter", {"8x", "16x"}, aniso_index); pick >= 0 && pick != aniso_index) { edit(); q.anisotropy = pick ? 16 : 0; }
    constexpr std::array<int, 5> kBlur{0, 4, 8, 16, 32};
    const auto blur_at = std::find(kBlur.begin(), kBlur.end(), q.blur_samples);
    const int blur_index = blur_at == kBlur.end() ? -1 : static_cast<int>(blur_at - kBlur.begin());
    if (const int pick = choices("gfx-blur", "Motion Blur (exposures a frame)", {"Off", "4", "8", "16", "32"}, blur_index); pick >= 0 && pick != blur_index) {
        edit();
        q.blur_samples = kBlur[static_cast<std::size_t>(pick)];
    }
    if (q.blur_samples >= 2) {
        float shutter = q.shutter;
        if (slider("gfx-shutter", r.take_top(theme::row), "Shutter", shutter, 10.f, 360.f, 5.f, 180.f, "%.0f deg")) { slid(); q.shutter = shutter; }
        r.take_top(4.f);
    }
    {
        const auto plan = blur_plan(q);
        const int ss = std::clamp(q.supersample, 1, 4);
        const int work = plan.renders * ss * ss;
        char line[128];
        if (work <= 1) std::snprintf(line, sizeof line, "Each frame drawn once, as the game draws it.");
        else std::snprintf(line, sizeof line, "Each frame: %d render%s of %dx the pixels (about %dx the work).", plan.renders, plan.renders == 1 ? "" : "s",
                           ss * ss, work);
        note(line, work >= 32 ? theme::accent : theme::text_dim);
    }
    {
        ui::Rect row = r.take_top(theme::row);
        r.take_top(4.f);
        const float w = (row.w - 4.f) / 2.f;
        if (button("gfx-best", row.take_left(w), "Best Quality")) {
            edit();
            q = RenderQuality{2, 8, 16, 16, 180.f};
            message("Render quality: 2x supersampling, 8x MSAA, 16x textures, motion blur 16 exposures at 180 degrees", 5.0);
        }
        row.take_left(4.f);
        if (button("gfx-qreset", row, "Reset", false, !(q == RenderQuality{}))) { edit(); q = RenderQuality{}; }
    }
    r.take_top(8.f);
}

void StudioScreen::inspector_fx(ui::Rect& r) {
    // the clips at the playhead, each with its switch (a camera preset's shot look is one too)
    section(r, "EFFECTS AT " + at(t_));
    {
        std::vector<const FxClip*> here;
        for (const auto& c : project_.fx) if (t_ >= c.start && t_ <= c.end) here.push_back(&c);
        std::stable_sort(here.begin(), here.end(), [](const FxClip* a, const FxClip* b) { return a->lane < b->lane; });
        if (here.empty()) {
            canvas_.text_fit("None here. Click an effect below to add it.", r.x, r.y, theme::small_text, r.w, theme::text_faint);
            r.take_top(20.f);
        }
        std::uint32_t flip = 0, pick = 0, drop = 0; // (acted on after the list: they change the clips)
        for (const auto* c : here) {
            ui::Rect row = r.take_top(24.f);
            r.take_top(3.f);
            const auto* p = preset(c->preset);
            const std::string sid = std::to_string(c->id);
            if (button("fxh-on" + sid, row.take_left(46.f), c->enabled ? "On" : "Off", c->enabled)) flip = c->id;
            row.take_left(4.f);
            const ui::Rect del = row.take_right(26.f);
            row.take_right(4.f);
            if (button("fxh-pick" + sid, row, (p ? p->name : c->preset) + (c->shot ? "  (shot)" : ""))) pick = c->id;
            if (button("fxh-del" + sid, del, "X")) drop = c->id;
        }
        if (flip) switch_fx({flip});
        if (pick) selected_ = {pick};
        if (drop) { selected_ = {drop}; delete_selection(); }
        r.take_top(6.f);
    }
    // the selected clip
    FxClip* clip = nullptr;
    for (auto& c : project_.fx) if (selected_.count(c.id)) { clip = &c; break; }
    if (clip) {
        section(r, "SELECTED CLIP");
        const auto* p = preset(clip->preset);
        canvas_.text_fit(p ? p->name : clip->preset + " (pack missing)", r.x, r.y, theme::text_size, r.w, p ? theme::text : theme::warning);
        r.take_top(20.f);
        canvas_.text(theme::clock(clip->start) + " to " + theme::clock(clip->end) + "  (" + theme::clock(clip->end - clip->start) + ")", r.x, r.y,
                     theme::small_text, theme::text_dim);
        r.take_top(20.f);
        const auto id = clip->id;
        {
            ui::Rect row = r.take_top(26.f);
            if (button("fx-onoff", row, clip->enabled ? "Effect On  (M: off)" : "Effect Off  (M: on)", clip->enabled)) switch_fx({id});
            r.take_top(4.f);
            row = r.take_top(26.f);
            const float half = (row.w - 4.f) * .5f;
            if (button("fx-start-here", row.take_left(half), "Start Here  [", false, t_ < clip->end - .1)) trim_to_playhead(false);
            row.take_left(4.f);
            if (button("fx-end-here", row, "End Here  ]", false, t_ > clip->start + .1)) trim_to_playhead(true);
            r.take_top(6.f);
        }
        float intensity = clip->intensity, fade_in = clip->fade_in, fade_out = clip->fade_out;
        const auto commit = [&](auto apply) {
            if (!slider_pushed_ || active_ == 0) { edit(); slider_pushed_ = active_ != 0; }
            if (auto* c = project_.clip(id)) apply(*c);
        };
        if (slider("fx-int", r.take_top(theme::row), "Intensity", intensity, 0.f, 1.f, .02f, 1.f, "%.2f")) commit([&](FxClip& c) { c.intensity = intensity; });
        r.take_top(4.f);
        const float len = static_cast<float>(clip->end - clip->start);
        if (slider("fx-in", r.take_top(theme::row), "Fade In", fade_in, 0.f, len, .05f, 0.f, "%.2f s")) commit([&](FxClip& c) { c.fade_in = fade_in; });
        r.take_top(4.f);
        if (slider("fx-out", r.take_top(theme::row), "Fade Out", fade_out, 0.f, len, .05f, 0.f, "%.2f s")) commit([&](FxClip& c) { c.fade_out = fade_out; });
        r.take_top(6.f);
        if (button("fx-del", r.take_top(26.f), "Delete Clip (Del)")) delete_selection();
        r.take_top(12.f);
    }
    // every preset, by pack and category: a click lays it over the playhead
    section(r, "EFFECTS");
    canvas_.text_fit("Click: add it here. Click a lit one: switch it off.", r.x, r.y, theme::small_text, r.w, theme::text_faint);
    r.take_top(18.f);
    for (const auto& pack : packs_) {
        if (pack.presets.empty()) continue;
        canvas_.text_fit(pack.name + (pack.author.empty() || pack.id == "builtin" ? std::string() : "  by " + pack.author), r.x, r.y + 2.f,
                         theme::small_text, r.w, theme::text_dim);
        r.take_top(18.f);
        std::map<std::string, std::vector<const FxPreset*>> groups;
        for (const auto& p : pack.presets) groups[p.category].push_back(&p);
        for (const auto& [category, list] : groups) {
            canvas_.text(category, r.x + 4.f, r.y + 2.f, theme::small_text, theme::text_faint);
            r.take_top(16.f);
            for (const auto* p : list) {
                const ui::Rect row = r.take_top(24.f);
                r.take_top(3.f);
                if (button("fxp-" + p->id, row, p->name, preset_on_here(p->id))) toggle_preset(*p);
            }
        }
        r.take_top(6.f);
    }
    if (!pack_problems_.empty()) {
        section(r, "PACKS NOT LOADED");
        for (const auto& problem : pack_problems_) {
            canvas_.text_fit(problem, r.x, r.y, theme::small_text, r.w, theme::warning);
            r.take_top(16.f);
        }
    }
    r.take_top(4.f);
    if (button("fx-reload", r.take_top(26.f), "Reload FX Packs")) {
        reload_packs();
        message(std::to_string(packs_.size() - 1) + " FX pack" + (packs_.size() == 2 ? "" : "s") + " loaded");
    }
    r.take_top(8.f);
}

void StudioScreen::inspector_presets(ui::Rect& r) {
    canvas_.text("A click keys that camera at the playhead.", r.x, r.y, theme::small_text, theme::text_faint);
    r.take_top(20.f);
    for (const auto& pack : packs_) {
        if (pack.cameras.empty()) continue;
        section(r, pack.name);
        for (const auto& cam : pack.cameras) {
            const ui::Rect row = r.take_top(38.f);
            r.take_top(4.f);
            const auto i = wid("camp-" + cam.id);
            const bool hot = hovered(row);
            if (hot && in_.left_pressed) active_ = i;
            if (active_ == i && in_.left_released) { active_ = 0; if (hot) apply_camera_preset(cam); }
            canvas_.rect(row, hot ? theme::button_hot : theme::button);
            canvas_.rect({row.x, row.y, 4.f, row.h}, theme::mode_colour(cam.camera.mode));
            canvas_.text_fit(cam.name, row.x + 10.f, row.y + 3.f, theme::text_size, row.w - 70.f, theme::text);
            canvas_.text(cam_mode_name(cam.camera.mode), row.right() - 6.f, row.y + 4.f, theme::small_text, theme::text_dim, ui::Align::right);
            canvas_.text_fit(cam.description, row.x + 10.f, row.y + 20.f, theme::small_text, row.w - 16.f, theme::text_faint);
        }
        r.take_top(6.f);
    }
}

// ------------------------------------------------------------------ timeline
float StudioScreen::x_of(double t) const { return lanes_.x + static_cast<float>((t - view_start_) / std::max(view_len_, 1e-3)) * lanes_.w; }
double StudioScreen::t_of(float x) const { return view_start_ + static_cast<double>((x - lanes_.x) / std::max(lanes_.w, 1.f)) * view_len_; }
double StudioScreen::snap(double t, bool force) const {
    if ((!snap_on_ && !force) || in_.ctrl) return t;
    if (std::abs(x_of(t) - x_of(t_)) < 6.f && drag_ != Drag::scrub) return t_; // the playhead
    return std::round(t / kFrame) * kFrame;                                     // whole frames
}
void StudioScreen::zoom_at(double t, float factor) {
    const double len = std::clamp(view_len_ * factor, .25, std::max(project_.length, 1.0) * 1.2);
    const double u = (t - view_start_) / view_len_;
    view_start_ = t - u * len;
    view_len_ = len;
}

std::string StudioScreen::at(double t) const { return theme::clock(t - zero()); }

void StudioScreen::fit_view() {
    const double a = rippled() || project_.in > 0.0 || project_.out > 0.0 ? project_.in_point() : 0.0;
    const double b = std::max(rippled() || project_.in > 0.0 || project_.out > 0.0 ? project_.out_point() : project_.length, a + .1);
    const double room = std::clamp(18.0 / std::max(static_cast<double>(lanes_.w), 100.0), 0.0, .2); // of the view, at each end
    view_len_ = std::max((b - a) / (1.0 - 2.0 * room), .25);
    view_start_ = a - view_len_ * room;
}

void StudioScreen::keep_view() {
    if (!rippled() || drag_ == Drag::in_head || drag_ == Drag::out_head) return; // (a trim end being dragged: the view holds still)
    const double a = project_.in_point(), b = std::max(project_.out_point(), a + .1);
    const double room = std::clamp(18.0 / std::max(static_cast<double>(lanes_.w), 100.0), 0.0, .2);
    const double len = std::min(view_len_, std::max((b - a) / (1.0 - 2.0 * room), .25));
    const double lead = len * room;
    const double start = std::clamp(view_start_, a - lead, std::max(a - lead, b + lead - len));
    if (drag_ == Drag::pan) { view_start_ = start; view_len_ = len; return; }
    const double k = std::min(1.0, std::max(dt_, 0.0) * 14.0); // the shift: eased over a few frames
    view_start_ += (start - view_start_) * k;
    view_len_ += (len - view_len_) * k;
    if (std::abs(view_start_ - start) < 1e-4 && std::abs(view_len_ - len) < 1e-4) { view_start_ = start; view_len_ = len; }
}

void StudioScreen::draw_timeline() {
    if (std::exchange(fit_pending_, false)) {
        if (rippled()) fit_view();
        else { view_start_ = 0.0; view_len_ = std::max(project_.length, 1.0); }
    }
    keep_view();
    canvas_.rect(timeline_, theme::panel);
    canvas_.rect({0.f, timeline_.y, timeline_.w, 1.f}, theme::edge);
    // ---- transport
    {
        ui::Rect r = transport_;
        const auto b = [&](std::string_view id, std::string_view label, float w, bool on = false) { const auto rr = r.take_left(w); r.take_left(4.f); return button(id, rr, label, on); };
        const auto jump = [&](int d) {
            double best = d > 0 ? 1e30 : -1e30;
            for (const auto& [t, id] : all_keys()) {
                if (d > 0 && t > t_ + 1e-4 && t < best) best = t;
                if (d < 0 && t < t_ - 1e-4 && t > best) best = t;
            }
            if (std::abs(best) < 1e29) { t_ = best; playing_ = false; }
        };
        if (b("to-in", "|<", 34.f)) { t_ = project_.in_point(); playing_ = false; }
        if (b("prev-key", "<<", 34.f)) jump(-1);
        if (b("play", playing_ ? "Pause" : "Play", 64.f, playing_)) { if (!playing_ && t_ >= project_.out_point() - 1e-3) t_ = project_.in_point(); playing_ = !playing_; if (playing_) live_dirty_ = false; }
        if (b("next-key", ">>", 34.f)) jump(1);
        if (b("to-out", ">|", 34.f)) { t_ = project_.out_point(); playing_ = false; }
        r.take_left(8.f);
        if (b("loop", "Loop (L)", 70.f, loop_)) loop_ = !loop_;
        if (b("snap", "Snap (G)", 70.f, snap_on_)) snap_on_ = !snap_on_;
        if (b("ripple", "Ripple (R)", 80.f, ripple_)) {
            ripple_ = !ripple_;
            if (ripple_) fit_view();
            else { view_start_ = 0.0; view_len_ = std::max(project_.length, 1.0); }
            message(ripple_ ? "Ripple on: the timeline is the trimmed clip and shifts when you trim" : "Ripple off: the whole recording (the cut parts darkened)", 4.0);
        }
        r.take_left(10.f);
        if (b("set-in", "Set In (I)", 76.f)) set_trim_point(false, false);
        if (b("set-out", "Set Out (O)", 84.f)) set_trim_point(true, false);
        {
            const auto rr = r.take_left(82.f);
            r.take_left(10.f);
            if (button("clear-trim", rr, "Clear Trim", false, project_.in > 0.0 || project_.out > 0.0)) {
                edit();
                project_.in = project_.out = 0.0;
                fit_pending_ = true;
                message("Trim cleared: the whole recording plays");
            }
        }
        const std::string trim = "In " + theme::clock(project_.in_point()) + "   Out " + theme::clock(project_.out_point()) + "   Plays " +
                                 theme::clock(play_length(project_));
        canvas_.text_fit(trim, r.x, r.y + 6.f, theme::small_text, std::max(0.f, transport_.right() - 124.f - r.x), theme::text_dim);
        ui::Rect right = transport_;
        if (button("fit", right.take_right(44.f), "Fit")) fit_view();
        right.take_right(4.f);
        if (button("zoom-in", right.take_right(30.f), "+")) zoom_at(t_, 1.f / 1.5f);
        right.take_right(4.f);
        if (button("zoom-out", right.take_right(30.f), "-")) zoom_at(t_, 1.5f);
    }
    // ---- lane headers (a "+" keys that track at the playhead)
    constexpr std::array<std::string_view, 5> names{"Camera", "Shake", "Speed", "Look", "FX"};
    constexpr std::array<ui::Colour, 5> colours{theme::camera_key, theme::shake_key, theme::speed_key, theme::look_key, theme::fx_clip};
    for (const auto& lane : lane_rects_) {
        const ui::Rect h{headers_.x, lane.r.y, headers_.w, lane.r.h};
        canvas_.rect(h, theme::lane_alt);
        canvas_.rect({h.x, h.y, 3.f, h.h}, colours[static_cast<std::size_t>(lane.kind)]);
        const std::string name = lane.kind == 4 ? "FX " + std::to_string(lane.fx_lane + 1) : std::string(names[static_cast<std::size_t>(lane.kind)]);
        canvas_.text(name, h.x + 9.f, h.y + (h.h - theme::small_text) * .5f, theme::small_text, theme::text);
        const ui::Rect plus{h.right() - 24.f, h.y + 2.f, 22.f, h.h - 4.f};
        if (button("add-lane" + std::to_string(lane.kind) + std::to_string(lane.fx_lane), plus, "+")) {
            switch (lane.kind) {
            case 0: key_camera(false); break;
            case 1: edit(); project_.shake.set(t_, evaluate_shake(project_.shake, t_), project_.next_id); message("Shake key at " + at(t_)); break;
            case 2: edit(); project_.speed.set(t_, speed_at(project_, t_), project_.next_id); message("Speed key at " + at(t_)); break;
            case 3: edit(); project_.look.set(t_, evaluate_look(project_.look, t_), project_.next_id); message("Look key at " + at(t_)); break;
            default: if (const auto* p = preset(last_preset_)) add_fx_clip(*p); break;
            }
        }
    }
    // ---- ruler
    canvas_.rect(ruler_, theme::panel_dark);
    {
        const float px_per_s = lanes_.w / static_cast<float>(view_len_);
        double step = 60.0;
        for (const double s : {1.0 / 30.0, .1, .25, .5, 1.0, 2.0, 5.0, 10.0, 30.0, 60.0}) if (s * px_per_s >= 64.f) { step = s; break; }
        canvas_.push_clip(ruler_);
        const double z = zero(), last = rippled() ? project_.out_point() : 1e30;
        const double first = z + std::floor((view_start_ - z) / step) * step;
        for (double t = first; t <= view_start_ + view_len_ + step; t += step) {
            if (t < z - 1e-6 || t > last + 1e-6) continue;
            const float x = x_of(t);
            canvas_.rect({x, ruler_.y + 8.f, 1.f, 12.f}, theme::text_faint);
            if (t + step * .5 <= last) canvas_.rect({x_of(t + step * .5), ruler_.y + 14.f, 1.f, 6.f}, theme::edge);
            const std::string c = theme::clock(t - z);
            canvas_.text(step < 1.0 ? c : c.substr(0, c.size() - 3), x + 3.f, ruler_.y + 1.f, 11.f, theme::text_dim);
        }
        if (rippled()) { // the parts cut away, off the clip's ends
            const float a = x_of(project_.in_point()), b = x_of(project_.out_point());
            canvas_.rect({ruler_.x, ruler_.y, std::max(0.f, a - ruler_.x), ruler_.h}, {0.f, 0.f, 0.f, .45f});
            canvas_.rect({b, ruler_.y, std::max(0.f, ruler_.right() - b), ruler_.h}, {0.f, 0.f, 0.f, .45f});
        }
        canvas_.pop_clip();
    }
    // ---- lanes
    canvas_.push_clip(lanes_);
    for (std::size_t i = 0; i < lane_rects_.size(); ++i) canvas_.rect(lane_rects_[i].r, i % 2 ? theme::lane_alt : theme::lane);
    // the length of the recording and the trim (dark outside)
    const float end_x = x_of(project_.length);
    canvas_.rect({end_x, lanes_.y, std::max(0.f, lanes_.right() - end_x), lanes_.h}, {0.f, 0.f, 0.f, .45f});
    const float in_x = x_of(project_.in_point()), out_x = x_of(project_.out_point());
    const float cut_alpha = rippled() ? .6f : .35f; // rippled: the parts cut away are off the clip's ends
    canvas_.rect({lanes_.x, lanes_.y, std::max(0.f, in_x - lanes_.x), lanes_.h}, {0.f, 0.f, 0.f, cut_alpha});
    canvas_.rect({out_x, lanes_.y, std::max(0.f, end_x - out_x), lanes_.h}, {0.f, 0.f, 0.f, cut_alpha});
    const auto key_mark = [&](float x, float cy, ui::Colour c, Ease ease, bool selected, float r = 6.f) {
        if (selected) {
            if (ease == Ease::hold) canvas_.rect({x - r - 2.f, cy - r - 2.f, 2.f * r + 4.f, 2.f * r + 4.f}, theme::select);
            else canvas_.diamond(x, cy, r + 2.5f, theme::select);
        }
        if (ease == Ease::hold) canvas_.rect({x - r + 1.f, cy - r + 1.f, 2.f * r - 2.f, 2.f * r - 2.f}, c);
        else canvas_.diamond(x, cy, r, c);
    };
    for (const auto& lane : lane_rects_) {
        const auto& L = lane.r;
        const float cy = L.y + L.h * .5f;
        switch (lane.kind) {
        case 0: { // camera: a band per shot, coloured by the camera's kind; a cut is a white bar
            const auto& k = project_.camera.keys;
            for (std::size_t i = 0; i < k.size(); ++i) {
                const float x0 = x_of(k[i].time), x1 = i + 1 < k.size() ? x_of(k[i + 1].time) : x_of(project_.length);
                canvas_.rect({x0, L.y + 4.f, x1 - x0, L.h - 8.f}, ui::with_alpha(theme::mode_colour(k[i].value.mode), .28f));
                if (k[i].value.cut) canvas_.rect({x0 - 1.f, L.y + 1.f, 2.f, L.h - 2.f}, theme::text);
            }
            for (const auto& key : k) key_mark(x_of(key.time), cy, theme::mode_colour(key.value.mode), key.ease, selected_.count(key.id) > 0, 7.f);
            break;
        }
        case 1: { // shake: its amount as a filled shape
            if (!project_.shake.empty())
                for (float x = L.x; x < L.right(); x += 3.f) {
                    const float a = std::clamp(evaluate_shake(project_.shake, t_of(x)).amount / 1.5f, 0.f, 1.f);
                    canvas_.rect({x, L.bottom() - 2.f - a * (L.h - 4.f), 3.f, a * (L.h - 4.f)}, ui::with_alpha(theme::shake_key, .3f));
                }
            for (const auto& key : project_.shake.keys) key_mark(x_of(key.time), cy, theme::shake_key, key.ease, selected_.count(key.id) > 0);
            break;
        }
        case 2: { // speed: the curve (100 % marked), keys at their value
            const float y100 = L.bottom() - 3.f - speed_to_unit(100.f) * (L.h - 6.f);
            canvas_.rect({L.x, y100, L.w, 1.f}, ui::with_alpha(theme::text_faint, .6f));
            float px = L.x, py = L.bottom() - 3.f - speed_to_unit(speed_at(project_, t_of(L.x))) * (L.h - 6.f);
            for (float x = L.x + 3.f; x <= L.right(); x += 3.f) {
                const float y = L.bottom() - 3.f - speed_to_unit(speed_at(project_, t_of(x))) * (L.h - 6.f);
                canvas_.line(px, py, x, y, theme::speed_key, 1.5f);
                px = x;
                py = y;
            }
            for (const auto& key : project_.speed.keys)
                key_mark(x_of(key.time), L.bottom() - 3.f - speed_to_unit(key.value) * (L.h - 6.f), theme::speed_key, key.ease, selected_.count(key.id) > 0, 5.f);
            break;
        }
        case 3:
            for (const auto& key : project_.look.keys) key_mark(x_of(key.time), cy, theme::look_key, key.ease, selected_.count(key.id) > 0);
            break;
        default: // FX clips of this lane
            for (const auto& c : project_.fx) {
                if (c.lane != lane.fx_lane) continue;
                const float x0 = x_of(c.start), x1 = x_of(c.end);
                const bool sel = selected_.count(c.id) > 0;
                const ui::Rect cr{x0, L.y + 2.f, std::max(x1 - x0, 2.f), L.h - 4.f};
                canvas_.rect(cr, c.enabled ? ui::with_alpha(theme::fx_clip, .55f + .3f * c.intensity) : ui::with_alpha(theme::button, .9f));
                const float fi = static_cast<float>(c.fade_in) * lanes_.w / static_cast<float>(view_len_);
                const float fo = static_cast<float>(c.fade_out) * lanes_.w / static_cast<float>(view_len_);
                if (fi > 1.f) canvas_.triangle(cr.x, cr.y, cr.x + fi, cr.y, cr.x, cr.bottom(), {0.f, 0.f, 0.f, .35f});
                if (fo > 1.f) canvas_.triangle(cr.right(), cr.y, cr.right(), cr.bottom(), cr.right() - fo, cr.y, {0.f, 0.f, 0.f, .35f});
                if (sel) canvas_.frame(cr, theme::select, 1.5f);
                const auto* p = preset(c.preset);
                canvas_.push_clip(cr);
                canvas_.text((p ? p->name : c.preset) + (c.enabled ? "" : " (off)"), cr.x + 5.f, cr.y + (cr.h - theme::small_text) * .5f,
                             theme::small_text, c.enabled ? theme::text : theme::text_faint);
                canvas_.pop_clip();
            }
            break;
        }
    }
    canvas_.pop_clip();

    // ---- mouse on the timeline
    const bool over_ruler = hovered(ruler_), over_lanes = hovered(lanes_);
    const auto lane_at = [&](float y) -> const Lane* {
        for (const auto& l : lane_rects_) if (y >= l.r.y && y < l.r.bottom() + 2.f) return &l;
        return nullptr;
    };
    // the key (id) under the cursor in a lane, or 0
    const auto key_at = [&](const Lane& l, float x, float y) -> std::uint32_t {
        std::uint32_t best = 0;
        float d = 8.f;
        const auto test = [&](const auto& track, auto y_of) {
            for (const auto& k : track.keys) {
                const float dx = std::abs(x_of(k.time) - x), dy = std::abs(y_of(k) - y);
                if (dx < d && dy < 12.f) { d = dx; best = k.id; }
            }
        };
        const float cy = l.r.y + l.r.h * .5f;
        switch (l.kind) {
        case 0: test(project_.camera, [&](const auto&) { return cy; }); break;
        case 1: test(project_.shake, [&](const auto&) { return cy; }); break;
        case 2: test(project_.speed, [&](const auto& k) { return l.r.bottom() - 3.f - speed_to_unit(k.value) * (l.r.h - 6.f); }); break;
        case 3: test(project_.look, [&](const auto&) { return cy; }); break;
        default: break;
        }
        return best;
    };
    const auto clip_at = [&](const Lane& l, float x) -> FxClip* {
        if (l.kind != 4) return nullptr;
        for (auto& c : project_.fx) if (c.lane == l.fx_lane && x >= x_of(c.start) - 4.f && x <= x_of(c.end) + 4.f) return &c;
        return nullptr;
    };
    // the trim's ends on the ruler, always there to drag (user, 2026-11-30: "need to be able to trim a clip"): 1 the in, 2 the out
    int trim_hot = drag_ == Drag::in_head ? 1 : drag_ == Drag::out_head ? 2 : 0;
    if (!trim_hot && drag_ == Drag::none && over_ruler) {
        const float mx = in_.x();
        const bool near_in = mx >= in_x - 5.f && mx <= in_x + 12.f, near_out = mx >= out_x - 12.f && mx <= out_x + 5.f;
        if (near_in && (!near_out || std::abs(mx - in_x) <= std::abs(mx - out_x))) trim_hot = 1;
        else if (near_out) trim_hot = 2;
    }
    if (modal_blocked()) return;
    if ((over_ruler || over_lanes) && in_.wheel != 0.f) {
        if (in_.shift) view_start_ -= in_.wheel * view_len_ * .1;
        else zoom_at(t_of(in_.x()), std::pow(.85f, in_.wheel));
    }
    if ((over_ruler || over_lanes) && in_.middle_pressed) { drag_ = Drag::pan; press_x_ = in_.x(); press_t_ = view_start_; }
    // right-click on a key or clip: its menu
    if (over_lanes && in_.right_pressed) {
        if (const auto* l = lane_at(in_.y())) {
            std::uint32_t id = key_at(*l, in_.x(), in_.y());
            if (!id) if (auto* c = clip_at(*l, in_.x())) id = c->id;
            if (id) {
                if (!selected_.count(id)) selected_ = {id};
                context_key_ = id;
                context_at_ = {in_.x(), in_.y()};
                context_opened_at_ = clock_;
                popup_ = Popup::context;
            }
        }
    }
    if (in_.left_pressed && drag_ == Drag::none && active_ == 0 && (over_ruler || over_lanes)) {
        press_x_ = in_.x();
        press_y_ = in_.y();
        press_t_ = t_of(in_.x());
        dragged_ = false;
        slider_pushed_ = false;
        if (over_ruler) {
            if (trim_hot == 1) drag_ = Drag::in_head;
            else if (trim_hot == 2) drag_ = Drag::out_head;
            else { drag_ = Drag::scrub; playing_ = false; t_ = std::clamp(snap(press_t_), first_shown(), last_shown()); }
        } else if (const auto* l = lane_at(in_.y())) {
            const auto id = key_at(*l, in_.x(), in_.y());
            if (id) {
                if (in_.double_click) { t_ = key_time(id); playing_ = false; live_dirty_ = false; }
                if (in_.shift) { if (!selected_.erase(id)) selected_.insert(id); }
                else if (!selected_.count(id)) selected_ = {id};
                drag_ = Drag::keys;
                context_key_ = id; // the key pressed (a click without a drag selects only it)
                drag_from_.clear();
                for (const auto sid : selected_) if (const double kt = key_time(sid); kt >= 0.0) drag_from_.emplace_back(sid, kt);
                if (l->kind == 2) if (const auto* k = project_.speed.find(id)) { drag_value_ = k->value; drag_ = selected_.size() == 1 ? Drag::speed_value : Drag::keys; }
            } else if (auto* c = clip_at(*l, in_.x())) {
                if (in_.shift) { if (!selected_.erase(c->id)) selected_.insert(c->id); }
                else selected_ = {c->id};
                drag_clip_ = *c;
                context_key_ = c->id;
                const float cx0 = x_of(c->start), cx1 = x_of(c->end);
                drag_ = std::abs(in_.x() - cx0) < 6.f ? Drag::clip_start : std::abs(in_.x() - cx1) < 6.f ? Drag::clip_end : Drag::clip_move;
                if (in_.double_click) { t_ = c->start; playing_ = false; }
            } else if (in_.double_click) { // double-click on an empty lane: a key there
                const double t = std::clamp(snap(press_t_), 0.0, project_.length);
                t_ = t;
                playing_ = false;
                switch (l->kind) {
                case 0: key_camera(false); break;
                case 1: edit(); selected_ = {project_.shake.set(t, evaluate_shake(project_.shake, t), project_.next_id)}; break;
                case 2: {
                    edit();
                    const float v = unit_to_speed((l->r.bottom() - 3.f - in_.y()) / (l->r.h - 6.f));
                    selected_ = {project_.speed.set(t, std::round(v / 5.f) * 5.f, project_.next_id)};
                    break;
                }
                case 3: edit(); selected_ = {project_.look.set(t, evaluate_look(project_.look, t), project_.next_id)}; break;
                default: if (const auto* p = preset(last_preset_)) add_fx_clip(*p); break;
                }
            } else {
                drag_ = Drag::box;
                if (!in_.shift) selected_.clear();
            }
        }
    }
    // the drag in progress
    if (drag_ != Drag::none && (in_.left || in_.middle)) {
        if (std::abs(in_.x() - press_x_) > 3.f || std::abs(in_.y() - press_y_) > 3.f) dragged_ = true;
        const auto first_change = [&] { if (!slider_pushed_) { edit(); slider_pushed_ = true; } };
        switch (drag_) {
        case Drag::pan: view_start_ = press_t_ - static_cast<double>((in_.x() - press_x_) / lanes_.w) * view_len_; break;
        case Drag::scrub: t_ = std::clamp(snap(t_of(in_.x())), first_shown(), last_shown()); break;
        case Drag::in_head:
        case Drag::out_head:
            if (dragged_) { // whole frames (not the playhead: it follows the end being dragged, to show its frame)
                first_change();
                // past the lanes' ends the view scrolls on (the further past, the faster), so a trim can grow beyond what is shown
                const float past = in_.x() < lanes_.x ? in_.x() - lanes_.x : in_.x() > lanes_.right() ? in_.x() - lanes_.right() : 0.f;
                if (past != 0.f) {
                    view_start_ += static_cast<double>(std::clamp(past, -160.f, 160.f)) / 120.0 * view_len_ * std::max(dt_, 0.0);
                    view_start_ = std::clamp(view_start_, -view_len_ * .05, std::max(project_.length - view_len_ * .95, 0.0));
                }
                double t = t_of(std::clamp(in_.x(), lanes_.x, lanes_.right()));
                if (snap_on_ && !in_.ctrl) t = std::round(t / kFrame) * kFrame;
                if (drag_ == Drag::in_head) {
                    project_.in = std::clamp(t, 0.0, project_.out_point() - .1);
                    if (project_.in < 1e-6) project_.in = 0.0;
                    t_ = project_.in_point();
                } else {
                    project_.out = std::clamp(t, project_.in_point() + .1, project_.length);
                    if (project_.out > project_.length - 1e-6) project_.out = 0.0; // at the end: no out point
                    t_ = project_.out_point();
                }
                playing_ = false;
            }
            break;
        case Drag::keys:
        case Drag::speed_value:
            if (dragged_ && !drag_from_.empty()) {
                first_change();
                const double anchor = drag_from_.front().second;
                double delta = snap(anchor + (t_of(in_.x()) - press_t_)) - anchor;
                if (drag_ == Drag::speed_value && std::abs(in_.y() - press_y_) > std::abs(in_.x() - press_x_)) delta = 0.0; // up / down: the value only
                for (const auto& [id, from] : drag_from_) move_key(id, from + delta);
                if (drag_ == Drag::speed_value) {
                    const auto* l = lane_at(press_y_);
                    if (l && std::abs(in_.y() - press_y_) > 2.f) {
                        float v = unit_to_speed(speed_to_unit(drag_value_) - (in_.y() - press_y_) / (l->r.h - 6.f));
                        if (!in_.shift) v = std::round(v / 5.f) * 5.f;
                        if (auto* k = project_.speed.find(drag_from_.front().first)) k->value = std::clamp(v, kSpeedMin, kSpeedMax);
                    }
                }
            }
            break;
        case Drag::clip_move:
        case Drag::clip_start:
        case Drag::clip_end:
            if (dragged_) {
                first_change();
                auto* c = project_.clip(drag_clip_.id);
                if (!c) break;
                const double d = t_of(in_.x()) - press_t_;
                if (drag_ == Drag::clip_move) {
                    const double len = drag_clip_.end - drag_clip_.start;
                    c->start = std::clamp(snap(drag_clip_.start + d), 0.0, std::max(0.0, project_.length - len));
                    c->end = c->start + len;
                    if (const auto* l = lane_at(in_.y()); l && l->kind == 4) c->lane = l->fx_lane;
                } else if (drag_ == Drag::clip_start) c->start = std::clamp(snap(drag_clip_.start + d), 0.0, c->end - .1);
                else c->end = std::clamp(snap(drag_clip_.end + d), c->start + .1, project_.length);
                c->fade_in = std::min(c->fade_in, static_cast<float>(c->end - c->start));
                c->fade_out = std::min(c->fade_out, static_cast<float>(c->end - c->start));
            }
            break;
        case Drag::box: {
            const float x0 = std::min(press_x_, in_.x()), x1 = std::max(press_x_, in_.x()), y0 = std::min(press_y_, in_.y()), y1 = std::max(press_y_, in_.y());
            if (dragged_) {
                canvas_.rect({x0, y0, x1 - x0, y1 - y0}, {1.f, 1.f, 1.f, .08f});
                canvas_.frame({x0, y0, x1 - x0, y1 - y0}, {1.f, 1.f, 1.f, .5f});
            }
            break;
        }
        default: break;
        }
    }
    if (drag_ != Drag::none && !in_.left && !in_.middle) { // let go
        if (drag_ == Drag::box) {
            if (dragged_) {
                const float x0 = std::min(press_x_, in_.x()), x1 = std::max(press_x_, in_.x()), y0 = std::min(press_y_, in_.y()), y1 = std::max(press_y_, in_.y());
                for (const auto& l : lane_rects_) {
                    if (l.r.bottom() < y0 || l.r.y > y1) continue;
                    const auto pick = [&](const auto& track) { for (const auto& k : track.keys) { const float kx = x_of(k.time); if (kx >= x0 && kx <= x1) selected_.insert(k.id); } };
                    switch (l.kind) {
                    case 0: pick(project_.camera); break;
                    case 1: pick(project_.shake); break;
                    case 2: pick(project_.speed); break;
                    case 3: pick(project_.look); break;
                    default: for (const auto& c : project_.fx) if (c.lane == l.fx_lane && x_of(c.end) >= x0 && x_of(c.start) <= x1) selected_.insert(c.id); break;
                    }
                }
            } else { t_ = std::clamp(snap(press_t_), first_shown(), last_shown()); playing_ = false; } // a click on an empty lane: the playhead there
        }
        if ((drag_ == Drag::keys || drag_ == Drag::speed_value || drag_ == Drag::clip_move) && !dragged_ && !in_.shift && context_key_) {
            selected_ = {context_key_}; // a click on a key: that key alone, and the playhead on it (its view, its values to edit)
            if (const double kt = key_time(context_key_); kt >= 0.0) { t_ = kt; playing_ = false; live_dirty_ = false; }
        }
        if ((drag_ == Drag::keys || drag_ == Drag::speed_value) && dragged_) live_dirty_ = false;
        if (drag_ == Drag::in_head || drag_ == Drag::out_head) {
            if (dragged_) {
                message("Trim: " + theme::clock(project_.in_point()) + " to " + theme::clock(project_.out_point()) + " of the recording" +
                        (rippled() ? " (the timeline shifts to it; R: the whole recording)" : ""), 4.0);
                // dragged back to no trim (or scrolled off the recording): the whole recording again
                if (!rippled() && (view_start_ < 0.0 || view_start_ + view_len_ > project_.length + 1e-6)) fit_pending_ = true;
            }
            else { t_ = drag_ == Drag::in_head ? project_.in_point() : project_.out_point(); playing_ = false; } // a click: the playhead there
        }
        drag_ = Drag::none;
        slider_pushed_ = false;
    }
    // ---- playhead and trim heads (over everything)
    const float px = x_of(t_);
    if (px >= lanes_.x - 1.f && px <= lanes_.right() + 1.f) {
        canvas_.rect({px - 1.f, ruler_.y, 2.f, lanes_.bottom() - ruler_.y}, theme::playhead);
        canvas_.triangle(px - 6.f, ruler_.y, px + 6.f, ruler_.y, px, ruler_.y + 9.f, theme::playhead);
    }
    { // the trim's ends: brackets on the ruler, white while the pointer is on one
        const float a = x_of(project_.in_point()), b = x_of(project_.out_point());
        const ui::Colour ca = trim_hot == 1 ? theme::select : theme::good, cb = trim_hot == 2 ? theme::select : theme::good;
        canvas_.push_clip(ruler_);
        canvas_.rect({a, ruler_.y + 1.f, 3.f, ruler_.h - 2.f}, ca);
        canvas_.rect({a, ruler_.y + 1.f, 10.f, 3.f}, ca);
        canvas_.rect({a, ruler_.bottom() - 4.f, 10.f, 3.f}, ca);
        canvas_.rect({b - 3.f, ruler_.y + 1.f, 3.f, ruler_.h - 2.f}, cb);
        canvas_.rect({b - 10.f, ruler_.y + 1.f, 10.f, 3.f}, cb);
        canvas_.rect({b - 10.f, ruler_.bottom() - 4.f, 10.f, 3.f}, cb);
        canvas_.pop_clip();
    }
    // ---- the view's scroll bar
    {
        const ui::Rect bar{lanes_.x, lanes_.bottom() + 4.f, lanes_.w, 6.f};
        canvas_.rect(bar, theme::panel_dark);
        // (rippled: the bar is the clip, the view within it)
        const double lo = std::min(first_shown(), view_start_), hi = std::max(rippled() ? project_.out_point() : project_.length, view_start_ + view_len_);
        const double total = std::max(hi - lo, 1e-3);
        const float a = static_cast<float>((view_start_ - lo) / total), b = static_cast<float>(view_len_ / total);
        canvas_.rect({bar.x + bar.w * a, bar.y, std::max(bar.w * b, 8.f), bar.h}, theme::edge);
    }
    // ---- the line under the viewport: what just happened, or what to do next
    const ui::Rect status{12.f, timeline_.y - 24.f, inspector_.x - 24.f, 20.f};
    std::string line;
    ui::Colour colour = theme::text;
    if (clock_ < message_until_) line = message_;
    else if (trim_hot) line = trim_hot == 1 ? "The trim's start: drag it, or I sets it at the playhead (Shift+I clears it)"
                                            : "The trim's end: drag it, or O sets it at the playhead (Shift+O clears it)";
    else if (live_dirty_) { line = "Your camera (" + std::string(cam_mode_name(live_.mode)) + "): K keys it here, Esc goes back to the edit"; colour = theme::accent; }
    else if (project_.camera.empty()) line = "Right-drag to look, WASD / Q / E to fly, wheel for the lens, then K to key the camera";
    if (!line.empty()) {
        const float w = canvas_.measure(line, theme::text_size) + 16.f;
        canvas_.rect({status.x - 6.f, status.y - 2.f, std::min(w, status.w), status.h + 2.f}, {0.f, 0.f, 0.f, .55f});
        canvas_.text_fit(line, status.x + 2.f, status.y + 1.f, theme::text_size, status.w - 10.f, colour);
    }
}

// ------------------------------------------------------------------ popups
void StudioScreen::draw_popup() {
    if (popup_ == Popup::none) return;
    in_popup_ = true;
    const float W = w_;
    if (popup_ != Popup::context) canvas_.rect({0.f, 0.f, W, 720.f}, {0.f, 0.f, 0.f, .5f});
    const auto box = [&](float w, float h) {
        const ui::Rect r{(W - w) * .5f, (720.f - h) * .5f, w, h};
        canvas_.rect(r, theme::panel_dark);
        canvas_.frame(r, theme::edge);
        return r.inset(16.f, 14.f);
    };
    switch (popup_) {
    case Popup::exit: {
        ui::Rect r = box(460.f, 170.f);
        canvas_.text("Leave the Replay Editor?", r.x, r.y, theme::title_text, theme::text);
        r.take_top(30.f);
        canvas_.text("The recording is cleared when you leave.", r.x, r.y, theme::text_size, theme::text_dim);
        r.take_top(20.f);
        canvas_.text("Save the edit first (Ctrl+S) to keep its keys.", r.x, r.y, theme::text_size, theme::text_dim);
        ui::Rect row = r.take_bottom(32.f);
        if (button("pop-stay", row.take_right(120.f), "Stay (Esc)")) popup_ = Popup::none;
        row.take_right(8.f);
        if (button("pop-leave", row.take_right(140.f), "Leave (Enter)", true)) { popup_ = Popup::none; if (links.exit) links.exit(); }
        break;
    }
    case Popup::export_settings: {
        ui::Rect r = box(480.f, 250.f);
        canvas_.text("Quick Export (no sound; Render Video has it)", r.x, r.y, theme::title_text, theme::text);
        r.take_top(30.f);
        canvas_.text("The trim (" + theme::clock(project_.in_point()) + " to " + theme::clock(project_.out_point()) + ", plays " +
                         theme::clock(play_length(project_)) + ") as an .mp4, without sound.",
                     r.x, r.y, theme::small_text, theme::text_dim);
        r.take_top(26.f);
        {
            ui::Rect row = r.take_top(28.f);
            canvas_.text("Frames a second", row.x, row.y + 6.f, theme::text_size, theme::text);
            row.take_left(150.f);
            for (const int fps : {24, 30, 60}) {
                if (button("exp-fps" + std::to_string(fps), row.take_left(60.f), std::to_string(fps), export_settings_.fps == fps)) export_settings_.fps = fps;
                row.take_left(4.f);
            }
            r.take_top(8.f);
        }
        {
            ui::Rect row = r.take_top(28.f);
            canvas_.text("Quality", row.x, row.y + 6.f, theme::text_size, theme::text);
            row.take_left(150.f);
            if (button("exp-q-normal", row.take_left(92.f), "Normal", export_settings_.quality == 0)) export_settings_.quality = 0;
            row.take_left(4.f);
            if (button("exp-q-high", row.take_left(92.f), "High", export_settings_.quality == 85)) export_settings_.quality = 85;
            r.take_top(8.f);
        }
        canvas_.text_fit("Into " + (links.videos_dir.empty() ? std::string("videos") : links.videos_dir.string()), r.x, r.y, theme::small_text, r.w,
                         theme::text_faint);
        ui::Rect row = r.take_bottom(32.f);
        if (button("exp-cancel", row.take_right(110.f), "Cancel")) popup_ = Popup::none;
        row.take_right(8.f);
        if (button("exp-go", row.take_right(150.f), "Export (Enter)", true)) begin_export();
        break;
    }
    case Popup::exporting: {
        ui::Rect r = box(460.f, 130.f);
        canvas_.text("Exporting video...", r.x, r.y, theme::title_text, theme::text);
        r.take_top(30.f);
        const double a = project_.in_point(), b = project_.out_point();
        const float u = static_cast<float>(std::clamp((t_ - a) / std::max(b - a, 1e-6), 0.0, 1.0));
        const ui::Rect bar = r.take_top(14.f);
        canvas_.rect(bar, theme::button);
        canvas_.rect({bar.x, bar.y, bar.w * u, bar.h}, theme::accent);
        r.take_top(8.f);
        canvas_.text(theme::clock(t_ - a) + " of " + theme::clock(b - a) + "   (Esc cancels)", r.x, r.y, theme::small_text, theme::text_dim);
        break;
    }
    case Popup::load: {
        ui::Rect r = box(520.f, 460.f);
        canvas_.text("Open a Project", r.x, r.y, theme::title_text, theme::text);
        r.take_top(30.f);
        ui::Rect bottom = r.take_bottom(32.f);
        if (button("pop-cancel", bottom.take_right(110.f), "Cancel")) popup_ = Popup::none;
        r.take_bottom(8.f);
        if (load_list_.empty()) canvas_.text("No saved projects yet (Ctrl+S saves one).", r.x, r.y, theme::text_size, theme::text_dim);
        canvas_.push_clip(r);
        float& scroll = scroll_[3];
        if (r.contains(in_.pointer) && in_.wheel != 0.f) scroll = std::max(0.f, scroll - in_.wheel * 40.f);
        ui::Rect rows{r.x, r.y - scroll, r.w, 4000.f};
        for (const auto& file : load_list_) {
            const ui::Rect row = rows.take_top(28.f);
            rows.take_top(4.f);
            const bool project = file.extension() == kProjectSuffix;
            if (button("load-" + file.filename().string(), row, file.stem().string() + (project ? "" : "  (edit only)"))) {
                popup_ = Popup::none;
                if (project) open_project(file);
                else load_edit(file);
            }
        }
        canvas_.pop_clip();
        break;
    }
    case Popup::help: {
        ui::Rect r = box(std::min(W - 40.f, 900.f), 600.f);
        canvas_.text("Replay Editor controls", r.x, r.y, theme::title_text, theme::text);
        r.take_top(32.f);
        static constexpr std::array<std::pair<const char*, const char*>, 35> rows{{
            {"Space", "play / pause (the speed track sets the rate)"},
            {"Left / Right", "one frame (Shift: one second, Ctrl: previous / next key)"},
            {"Home / End", "in / out point (Shift: start / end of the recording)"},
            {"I / O", "the trim's in / out at the playhead (Shift: clear); or drag its green ends"},
            {"K", "key the camera at the playhead (Shift+K: every track)"},
            {"Right-drag", "look around (free / head), circle the skater (orbit / follow)"},
            {"W A S D  Q E", "fly (Shift faster, Alt slower; right-drag + wheel: fly speed)"},
            {"Mouse wheel", "field of view (10 - 170 deg) over the picture; zoom over the timeline"},
            {"Middle-drag", "slide the camera; over the timeline: scroll it"},
            {"Alt+left-drag", "circle the skater, looking at them"},
            {"Z / X", "roll the camera (Camera tab: Pitch, Roll, Field of View, Fisheye)"},
            {"F", "turn the camera to the skater"},
            {"1 - 6", "camera kind: Free, Orbit, Follow, Tripod, Game, Head"},
            {"Esc", "back to the edit's camera / clear the selection / leave"},
            {"Click a key", "select (Shift+click: add); drag to move it"},
            {"Drag on a lane", "box-select keys; click an empty lane: move the playhead"},
            {"Double-click", "a lane: add a key there; a key: go to it"},
            {"Right-click", "a key or clip: ease, cut, delete"},
            {"Delete / M", "delete the selection / switch FX clips off and on"},
            {"T / Shift+T", "next / previous ease of the selected keys"},
            {"C", "a selected camera key starts a new shot (a cut)"},
            {"Ctrl+Z / Ctrl+Y", "undo / redo"},
            {"Ctrl+C / V / D", "copy / paste at the playhead / duplicate"},
            {"Ctrl+A", "select everything"},
            {"Ctrl+S / O", "save / open a project (the ride and the edit)"},
            {"Ctrl+R / E / N", "render video (with sound) / quick export / new edit"},
            {"L / G / P", "loop / snapping (Ctrl: none) / the camera path"},
            {"- / = / 0", "zoom the timeline out / in / fit the trim"},
            {"R", "ripple: the timeline is the trimmed clip, shifting as you trim (off: the whole recording)"},
            {"Tab", "hide / show the editor (a clean view)"},
            {"H or ?", "this list"},
            {"Pad", "sticks fly, triggers scrub, RB play, A key, B back, X camera kind"},
            {"", "Y hide the editor, D-pad left / right keys, up / down lens, Back leave"},
            {"Speed lane", "drag a key up / down for its speed, sideways for its time"},
            {"FX clips", "drag to move or an end to trim; [ / ] start / end at the playhead"},
        }};
        const float col = r.w * .5f;
        constexpr int per_column = static_cast<int>((rows.size() + 1) / 2);
        const float line = std::min(28.f, (r.h - 40.f) / static_cast<float>(per_column));
        int i = 0;
        for (const auto& [key, what] : rows) {
            const float x = r.x + (i < per_column ? 0.f : col), y = r.y + static_cast<float>(i % per_column) * line;
            canvas_.text(key, x, y, theme::small_text, theme::accent);
            canvas_.text_fit(what, x + 118.f, y, theme::small_text, col - 128.f, theme::text);
            ++i;
        }
        if (button("pop-close", r.take_bottom(30.f).take_right(110.f), "Close")) popup_ = Popup::none;
        break;
    }
    case Popup::context: {
        const bool is_clip = project_.clip(context_key_) != nullptr;
        const bool is_camera = project_.camera.find(context_key_) != nullptr;
        std::vector<std::string> items;
        if (!is_clip) for (const auto& n : kEaseNames) items.push_back("Ease: " + std::string(n));
        if (is_camera) items.push_back(project_.camera.find(context_key_)->value.cut ? "No Cut" : "Make a Cut");
        items.push_back(is_clip ? "Go to the Clip" : "Go to the Key");
        if (is_clip) {
            items.push_back(project_.clip(context_key_)->enabled ? "Switch Off (M)" : "Switch On (M)");
            items.push_back("Start at the Playhead ([)");
            items.push_back("End at the Playhead (])");
            items.push_back("Fade In and Out 0.5 s");
            items.push_back("No Fades");
        }
        items.push_back("Delete");
        const float w = 200.f, h = static_cast<float>(items.size()) * 26.f + 8.f;
        ui::Rect r{std::min(context_at_[0], W - w - 4.f), std::min(context_at_[1], 720.f - h - 4.f), w, h};
        canvas_.rect(r, theme::panel_dark);
        canvas_.frame(r, theme::edge);
        r = r.inset(4.f);
        std::string chosen;
        for (const auto& item : items) {
            const ui::Rect row = r.take_top(26.f);
            if (button("ctx-" + item, row, item)) chosen = item;
        }
        const ui::Rect whole{std::min(context_at_[0], W - w - 4.f), std::min(context_at_[1], 720.f - h - 4.f), w, h};
        if (clock_ != context_opened_at_ && (in_.left_pressed || in_.right_pressed) && !whole.contains(in_.pointer)) popup_ = Popup::none;
        if (!chosen.empty()) {
            popup_ = Popup::none;
            selected_ = {context_key_};
            if (chosen.rfind("Ease: ", 0) == 0) {
                for (std::size_t e = 0; e < kEaseNames.size(); ++e) if (chosen.substr(6) == kEaseNames[e]) set_ease_of_selection(static_cast<Ease>(e), 0);
            } else if (chosen == "Make a Cut" || chosen == "No Cut") toggle_cut_of_selection();
            else if (chosen == "Go to the Key") { t_ = key_time(context_key_); playing_ = false; live_dirty_ = false; }
            else if (chosen == "Go to the Clip") { if (const auto* c = project_.clip(context_key_)) t_ = c->start; playing_ = false; }
            else if (chosen == "Switch Off (M)" || chosen == "Switch On (M)") switch_fx({context_key_});
            else if (chosen == "Start at the Playhead ([)") trim_to_playhead(false);
            else if (chosen == "End at the Playhead (])") trim_to_playhead(true);
            else if (chosen == "Fade In and Out 0.5 s" || chosen == "No Fades") {
                edit();
                if (auto* c = project_.clip(context_key_)) {
                    const float f = chosen == "No Fades" ? 0.f : std::min(.5f, static_cast<float>((c->end - c->start) * .5));
                    c->fade_in = c->fade_out = f;
                }
            } else if (chosen == "Delete") delete_selection();
        }
        break;
    }
    default: break;
    }
    in_popup_ = false;
}

void StudioScreen::draw_camera_path() {
    if (project_.camera.empty() || path_mode_ == 2 || (path_mode_ == 0 && !live_dirty_)) return;
    // the view of this frame's camera (the one drawn last frame): world point -> UI units
    const V3 f = normalized(camera_.forward);
    V3 r = normalized(cross(f, {0.f, 1.f, 0.f}), {1.f, 0.f, 0.f});
    V3 u = cross(r, f);
    if (camera_.roll != 0.f) {
        const float c = std::cos(camera_.roll), s = std::sin(camera_.roll);
        const V3 r2 = r * c + u * s, u2 = u * c - r * s;
        r = r2;
        u = u2;
    }
    const float th = std::tan(std::clamp(camera_.fov, kFovMin, kFovMax) * kDeg * .5f), aspect = w_ / 720.f;
    const auto project = [&](V3 p) -> std::optional<std::array<float, 2>> {
        const V3 d = p - camera_.eye;
        const float z = dot(d, f);
        if (z < .2f) return std::nullopt;
        const float x = dot(d, r) / (z * th * aspect), y = dot(d, u) / (z * th);
        if (std::abs(x) > 4.f || std::abs(y) > 4.f) return std::nullopt;
        return std::array<float, 2>{(x * .5f + .5f) * w_, (.5f - y * .5f) * 720.f};
    };
    const SubjectSource source = [this](double t, float smoothing) { return subject(t, smoothing); };
    const double a = std::max(0.0, project_.camera.keys.front().time - .5), b = std::min(project_.length, project_.camera.keys.back().time + .5);
    std::optional<std::array<float, 2>> prev;
    for (double t = a; t <= b + 1e-6; t += 1.0 / 30.0) {
        const auto p = project(evaluate_camera(project_.camera, t, source).eye);
        if (p && prev) canvas_.line((*prev)[0], (*prev)[1], (*p)[0], (*p)[1], ui::with_alpha(theme::accent, .75f), 2.f);
        prev = p;
    }
    for (const auto& k : project_.camera.keys) {
        if (const auto p = project(pose_of(place(k.value, subject(k.time, k.value.smoothing))).eye)) {
            canvas_.diamond((*p)[0], (*p)[1], 7.f, selected_.count(k.id) ? theme::select : theme::mode_colour(k.value.mode));
            canvas_.text(theme::clock(k.time), (*p)[0] + 9.f, (*p)[1] - 7.f, theme::small_text, {1.f, 1.f, 1.f, .8f});
        }
    }
}

void StudioScreen::draw_hidden_hint() {
    const std::string line = at(t_) + (playing_ ? "" : "  (paused)") + "   Tab shows the editor";
    canvas_.text(line, 14.f, 720.f - 26.f, theme::small_text, {1.f, 1.f, 1.f, .55f});
}

} // namespace skate3::replay::studio
