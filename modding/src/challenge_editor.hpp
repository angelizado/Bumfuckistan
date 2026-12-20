// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== challenge editor ==== (user, 2026-12-20: "were gonna make this a proper gui, firstly hide the player character completly and put
// the user in freecam with WASD controls, have a side bar on the right that shows like the items needed for that specific thing ... have
// a keybind set in the top left ... right at the very bottom left add a button that says test") The Challenge Maker's editor (Game
// Settings > Mods > Custom Challenges > Challenge Maker > Open Editor; builtin_mods.cpp CustomChallenges runs it):
//  - the skater hidden; the debug camera flown by the editor: hold Look (right mouse) to look, WASD / Q E to fly, Shift faster, the wheel
//    dollies; the key set's orbit / pan / zoom drags;
//  - left: the challenge's type (switching keeps everything placed, so a slip costs nothing; Reset Options clears it) and the key set
//    (Blender, Substance, Maya or Custom: click an action's row, click the box, press the new key or mouse button);
//  - right: what the type needs (its start, a waiting spot for each of the four seats, the scoring boundary but for a 1 Up), click one to
//    pick it (one not placed yet goes where the world is clicked); under it the name, the turn time (< > or typed), Save and Exit;
//  - the picked one carries a gizmo: move arrows, squares between them (two axes at once) and a ball (snaps to the world), a rotate ring
//    (its heading), scale handles, squares and a circle (the boundary only), its lines about 3 px wide;
//  - Test at the bottom left (CustomChallenges saves it and starts Party Play; tick_test draws Return to Edit there, Esc does the same).
// Drawn through the Lamp Editor panel (assets::LampEditorPanel free_layout, lines, camera, hide_player), read from ModPad's keys and
// mouse. HOST: the retail game has no challenge editor.
#include "skate3/assets/host_graphics.hpp"
#include "skate3/modding/mod_manager.hpp"
#include "skate3/render/camera.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace skate3::modding {
using render::operator+;
using render::operator-;
using render::operator*;

// The editor's line colours (render::debug_rgba's packing).
namespace editor_colour {
constexpr std::uint32_t rgba(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    return std::uint32_t{r} | std::uint32_t{g} << 8 | std::uint32_t{b} << 16 | std::uint32_t{a} << 24;
}
inline constexpr std::uint32_t green = rgba(60, 255, 60), blue = rgba(70, 120, 255), yellow = rgba(255, 220, 0), white = rgba(255, 255, 255),
                               red = rgba(255, 60, 60), orange = rgba(255, 150, 30), dim_yellow = rgba(255, 220, 0, 90), grey = rgba(200, 200, 200);
} // namespace editor_colour

// The types the maker makes (tools/deck_viewer/challenge_packs.hpp type_of) in the comp players' words; boundary: it has a scoring spot.
struct ChallengeKind { const char* type; const char* name; bool boundary; };
inline constexpr std::array<ChallengeKind, 6> kChallengeKinds{{{"1up", "1 Up", false}, {"session_spot", "Session Spot", true},
                                                              {"manual_spot", "Many (Manual Map)", true}, {"spot_battle", "Revert Map", true},
                                                              {"skate", "S.K.A.T.E.", true}, {"hall_of_meat", "Hall of Meat", true}}};
inline constexpr std::array<int, 16> kChallengeTimes{0, 10, 15, 20, 25, 30, 40, 45, 60, 75, 90, 120, 180, 240, 300, 600}; // seconds, 0: the game's own
inline std::string challenge_time_text(int seconds) { return seconds ? std::to_string(seconds) + " s" : std::string("The game's own"); }

class ChallengeEditor {
public:
    using Spot = std::array<float, 4>; // x, y, z, heading in degrees
    enum Act { look, fly_forward, fly_back, fly_left, fly_right, fly_up, fly_down, faster, orbit, pan, zoom, move_tool, rotate_tool,
               scale_tool, frame_selected, place_at_mouse, clear_item, save_key, kActs };
    struct Bind { std::uint8_t key = 0, mods = 0; }; // a Windows virtual-key code (the mouse: 1 left, 2 right, 4 middle); mods 1 Shift, 2 Ctrl, 4 Alt
    using Keymap = std::array<Bind, kActs>;
    static constexpr std::array<const char*, 4> kPresets{"Blender", "Substance", "Maya", "Custom"};
    struct Result { bool close = false, save = false, test = false, keys_changed = false; };

    bool active = false;
    int preset = 0;                 // kPresets: 3 = `custom`
    Keymap custom = keymap_of(0);   // the player's own (made from the set in use at the first change)
    std::optional<Spot> skater;     // where the skater was when the editor opened (a test's Return to Edit puts him back there)
    std::vector<std::string> log;   // lines for the mod's log (it takes them)

    // The sets: Look on the right mouse and WASD / Q E / Shift flying in all three (the keys fly only while Look is held, so the
    // tools' letters never clash with them). Blender: middle mouse orbits (Shift pans, Ctrl zooms), G R S, Numpad . frames, X clears.
    // Substance and Maya: Alt + left / middle / right orbit, pan, zoom, F frames, Delete clears; Maya's tools on W E R, Substance's on its
    // tool number keys 1 2 3. T drops the picked item at the mouse, Ctrl + S saves.
    static Keymap keymap_of(int set) {
        Keymap k{};
        k[look] = {kRmb, 0}; k[fly_forward] = {'W', 0}; k[fly_back] = {'S', 0}; k[fly_left] = {'A', 0}; k[fly_right] = {'D', 0};
        k[fly_up] = {'E', 0}; k[fly_down] = {'Q', 0}; k[faster] = {kShift, 0}; k[place_at_mouse] = {'T', 0}; k[save_key] = {'S', 2};
        if (set == 0) {
            k[orbit] = {kMmb, 0}; k[pan] = {kMmb, 1}; k[zoom] = {kMmb, 2};
            k[move_tool] = {'G', 0}; k[rotate_tool] = {'R', 0}; k[scale_tool] = {'S', 0}; k[frame_selected] = {kNumDot, 0}; k[clear_item] = {'X', 0};
        } else {
            k[orbit] = {kLmb, 4}; k[pan] = {kMmb, 4}; k[zoom] = {kRmb, 4};
            k[move_tool] = {set == 1 ? std::uint8_t('1') : std::uint8_t('W'), 0};
            k[rotate_tool] = {set == 1 ? std::uint8_t('2') : std::uint8_t('E'), 0};
            k[scale_tool] = {set == 1 ? std::uint8_t('3') : std::uint8_t('R'), 0};
            k[frame_selected] = {'F', 0}; k[clear_item] = {kDelete, 0};
        }
        return k;
    }
    static std::string key_name(std::uint8_t k) {
        switch (k) {
        case 0: return "None";
        case kLmb: return "Left Mouse"; case kRmb: return "Right Mouse"; case kMmb: return "Middle Mouse"; case 5: return "Mouse 4"; case 6: return "Mouse 5";
        case kBackspace: return "Backspace"; case 0x09: return "Tab"; case kEnter: return "Enter"; case kShift: return "Shift"; case kCtrl: return "Ctrl";
        case kAlt: return "Alt"; case 0x14: return "Caps Lock"; case 0x20: return "Space"; case 0x21: return "Page Up"; case 0x22: return "Page Down";
        case 0x23: return "End"; case 0x24: return "Home"; case 0x25: return "Left"; case 0x26: return "Up"; case 0x27: return "Right"; case 0x28: return "Down";
        case 0x2D: return "Insert"; case kDelete: return "Delete"; case 0x6A: return "Num *"; case 0x6B: return "Num +"; case 0x6D: return "Num -";
        case kNumDot: return "Num ."; case 0x6F: return "Num /"; case 0xBA: return ";"; case 0xBB: return "="; case 0xBC: return ","; case 0xBD: return "-";
        case 0xBE: return "."; case 0xBF: return "/"; case 0xC0: return "`"; case 0xDB: return "["; case 0xDC: return "\\"; case 0xDD: return "]"; case 0xDE: return "'";
        default: break;
        }
        if ((k >= '0' && k <= '9') || (k >= 'A' && k <= 'Z')) return std::string(1, static_cast<char>(k));
        if (k >= 0x60 && k <= 0x69) return "Num " + std::to_string(k - 0x60);
        if (k >= 0x70 && k <= 0x87) return "F" + std::to_string(k - 0x6F);
        char t[16];
        std::snprintf(t, sizeof t, "Key %02X", k);
        return t;
    }
    static std::string bind_name(Bind b) {
        return std::string(b.mods & 2 ? "Ctrl + " : "") + (b.mods & 1 ? "Shift + " : "") + (b.mods & 4 ? "Alt + " : "") + key_name(b.key);
    }
    // The custom set as storage keeps it: "key.mods" per action, in Act order.
    std::string keys_text() const {
        std::string out;
        for (const auto& b : custom) out += (out.empty() ? "" : ",") + std::to_string(b.key) + "." + std::to_string(b.mods);
        return out;
    }
    void read_keys(const std::string& saved) {
        const char* p = saved.c_str();
        for (auto& b : custom) {
            char* end = nullptr;
            const unsigned long key = std::strtoul(p, &end, 10);
            if (end == p || *end != '.' || key > 255) break;
            p = end + 1;
            const unsigned long mods = std::strtoul(p, &end, 10);
            if (end == p) break;
            b = {static_cast<std::uint8_t>(key), static_cast<std::uint8_t>(mods & 7u)};
            p = *end == ',' ? end + 1 : end;
        }
    }

    // fresh: a new session (the camera starts where the game's is, the skater's spot is taken); false: back from a test (the camera
    // comes back where it was)
    void open(const ModHost& host, bool fresh) {
        active = true;
        camera_seen_ = false;
        waited_ = 0;
        drag_.reset();
        camera_drag_ = -1;
        typing_ = typing_time_ = capture_ = reset_armed_ = false;
        popup_ = -1;
        if (fresh || !camera_set_) {
            camera_set_ = false;
            skater = host.maker_here ? host.maker_here() : std::nullopt;
        }
        owns_camera_ = !assets::debug_camera_active();
        assets::request_debug_camera_state(true); // (it closes the pause menu: main.cpp)
        log.push_back(fresh ? "editor open" : "editor back from the test");
    }
    void close() {
        if (!active) return;
        active = false;
        assets::set_lamp_editor_panel({});
        if (owns_camera_) assets::request_debug_camera_state(false);
        log.push_back("editor closed");
    }

    // One frame of editing `c`; `status`: the line under the details (the Challenge Maker page shows it too).
    Result tick(const ModPad& pad, const ModPad& previous, const ModHost& host, ModChallenge& c, std::string& status, float dt) {
        Result r;
        if (!assets::debug_camera_active()) { // (the camera opens a frame late; closed by someone else: the editor closes)
            if (camera_seen_ || ++waited_ > 120) { status = camera_seen_ ? status : "The free camera could not open"; r.close = true; }
            return r;
        }
        camera_seen_ = true;
        pad_ = &pad;
        prev_ = &previous;
        w_ = pad.view_width;
        ui_.clear();
        labels_.clear();
        lines_.clear();
        panels_.clear();
        const auto view = view_of(host);
        if (!view) return r;
        if (!camera_set_) {
            pos_ = view->origin;
            look_along(view->forward);
            camera_set_ = true;
        }
        click_ = pressed(kLmb);
        const bool lmb_clicked = click_;
        if (capture_) capture_frame(r, status);
        else if (pressed(kEsc)) {
            if (popup_ >= 0) popup_ = -1;
            else if (typing_) typing_ = false;
            else if (typing_time_) typing_time_ = false; // (the time stays as it was)
            else if (drag_) { item(c, selected_) = drag_->spot0; c.area_half = drag_->half0; drag_.reset(); }
            else r.close = true;
        }
        if (click_) typing_ = false; // a click anywhere ends typing (the name field's own click starts it again below)
        if (click_ && typing_time_) end_time(c);
        if (typing_) type_frame(c, dt);
        if (typing_time_) time_frame(c);

        // the panels (they take the click first; nothing under them reaches the world)
        draw_left(c, status, r);
        draw_right(c, status, r);
        draw_popup();
        const bool over_ui = pad.pointer && std::any_of(panels_.begin(), panels_.end(), [&](const Rect& p) { return p.contains((*pad.pointer)[0], (*pad.pointer)[1]); });
        if (over_ui) click_ = false;
        if (lmb_clicked && !reset_clicked_) reset_armed_ = false;
        reset_clicked_ = false;

        // the camera: a running drag (look flies too), the wheel
        if (camera_drag_ >= 0 && !down(keys()[static_cast<std::size_t>(camera_drag_)].key)) camera_drag_ = -1;
        camera_frame(*view, pivot_of(c), dt, over_ui);

        if (!capture_ && !typing_ && !typing_time_) {
            if (camera_drag_ < 0 && !drag_) camera_drag_ = drag_started(over_ui);
            if (camera_drag_ >= 0) { click_ = false; popup_ = -1; }
            if (camera_drag_ != look) keys_frame(c, *view, host, status, r);
        }
        world_frame(c, *view, host, status, over_ui);
        draw_help(c);
        if ((r.save || r.test) && c.title.empty()) typing_ = true; // (it cannot be saved without one: the name field waits)

        assets::LampEditorPanel out;
        out.title = "Challenge Editor";
        out.free_layout = true;
        out.hide_player = true;
        out.lock_cursor = camera_drag_ >= 0;
        const Vec3 f = forward();
        out.camera = std::array<float, 6>{pos_.x, pos_.y, pos_.z, f.x, f.y, f.z};
        out.lines = std::move(lines_);
        out.shapes = std::move(labels_); // the world's labels under the panels
        out.shapes.insert(out.shapes.end(), ui_.begin(), ui_.end());
        assets::set_lamp_editor_panel(std::move(out));
        return r;
    }

    // While the test game runs: Return to Edit at the bottom left (Esc too). True when it is pressed.
    bool tick_test(const ModPad& pad, const ModPad& previous) {
        pad_ = &pad;
        prev_ = &previous;
        ui_.clear();
        panels_.clear();
        click_ = pressed(kLmb);
        const bool back = button({16.f, 662.f, 230.f, 42.f}, "Return to Edit (Esc)") || pressed(kEsc);
        assets::LampEditorPanel out;
        out.title = "Challenge Editor";
        out.free_layout = true;
        out.shapes = ui_;
        assets::set_lamp_editor_panel(std::move(out));
        return back;
    }

private:
    using Rect = assets::LampEditorRect;
    using Colour = std::array<float, 4>;
    using Shape = assets::LampEditorPanel::Shape;
    struct View { Vec3 origin, forward, right, up; float upp; }; // upp: world units a UI pixel at distance 1
    enum class Tool { move, rotate, scale };
    // a gizmo drag: handle 0-2 the move arrows (x, y, z), 3 the ring, 4-6 the boundary's scale handles (its right, up, forward), 7-9 the
    // move squares (the plane across world axis 0-2), 10 the ball (onto the world under the mouse), 11-13 the scale squares (the box's
    // two axes that are not 0-2), 14 the scale circle (all three); normal / hit0: a move square's plane and where the mouse met it at the
    // start; from: an axis drag's start, a scale square's / the circle's mouse distance from the centre on screen
    struct Drag { int handle = -1; Spot spot0{}; std::array<float, 3> half0{}; float from = 0.f; Vec3 normal{}, hit0{}; };
    static constexpr Colour kInk{.025f, .033f, .045f, .96f}, kCard{.067f, .086f, .11f, .98f}, kHover{.11f, .16f, .2f, 1.f},
                            kFocus{.15f, .27f, .33f, 1.f}, kEdge{.31f, .77f, .84f, 1.f}, kFaded{.21f, .27f, .31f, .95f};
    static constexpr std::uint8_t kLmb = 1, kRmb = 2, kMmb = 4, kBackspace = 0x08, kEnter = 0x0D, kShift = 0x10, kCtrl = 0x11, kAlt = 0x12,
                                  kEsc = 0x1B, kDelete = 0x2E, kNumDot = 0x6E;
    static constexpr std::array<const char*, kActs> kActNames{"Look / fly (hold)", "Fly forward", "Fly back", "Fly left", "Fly right", "Fly up",
                                                              "Fly down", "Fly faster", "Orbit (drag)", "Pan (drag)", "Zoom (drag)", "Move tool",
                                                              "Rotate tool", "Scale tool", "Frame selected", "Place at mouse", "Clear selected", "Save"};
    static constexpr int kItems = 6; // 0 the start, 1-4 the waiting spots, 5 the scoring boundary
    static constexpr std::uint32_t kGreen = editor_colour::green, kBlue = editor_colour::blue, kYellow = editor_colour::yellow,
                                   kWhite = editor_colour::white, kRed = editor_colour::red, kOrange = editor_colour::orange, kDim = editor_colour::dim_yellow,
                                   kGrey = editor_colour::grey;
    static constexpr float kSquareFrom = .22f, kSquareTo = .42f, kBall = .08f, kCircle = .16f; // the squares' span, the ball's and the scale circle's radii, of the gizmo's size

    // this frame
    const ModPad* pad_ = nullptr;
    const ModPad* prev_ = nullptr;
    float w_ = 1280.f;
    bool click_ = false, reset_clicked_ = false; // click_: the left button went down and nothing has taken it yet
    std::vector<Shape> ui_, labels_;
    std::vector<assets::LampEditorPanel::Line> lines_;
    std::vector<Rect> panels_;
    // kept
    Vec3 pos_{};
    float yaw_ = 0.f, pitch_ = 0.f; // radians: forward = (sin yaw cos pitch, sin pitch, cos yaw cos pitch), heading = yaw
    bool camera_set_ = false, camera_seen_ = false, owns_camera_ = false;
    int waited_ = 0;
    int selected_ = 0, camera_drag_ = -1, popup_ = -1; // camera_drag_: the Act (look, orbit, pan, zoom) held now
    Tool tool_ = Tool::move;
    std::optional<Drag> drag_;
    bool typing_ = false, capture_ = false, capture_ready_ = false, reset_armed_ = false;
    bool typing_time_ = false; // (user, 2026-12-20: "for the time limit in the editor, have it so i can type the in there alongside the arrows")
    std::string time_text_;   // typed: seconds ("90") or minutes:seconds ("1:30")
    std::uint8_t capture_mod_ = 0;
    float backspace_held_ = 0.f;

    // ---- input
    bool down(std::uint8_t k) const { return pad_->keys[k]; }
    bool pressed(std::uint8_t k) const { return pad_->keys[k] && !prev_->keys[k]; }
    bool released(std::uint8_t k) const { return !pad_->keys[k] && prev_->keys[k]; }
    static std::uint8_t mod_of(std::uint8_t k) { return k == kShift ? 1 : k == kCtrl ? 2 : k == kAlt ? 4 : 0; }
    std::uint8_t mods_held() const { return static_cast<std::uint8_t>((down(kShift) ? 1 : 0) | (down(kCtrl) ? 2 : 0) | (down(kAlt) ? 4 : 0)); }
    const Keymap& keys() const {
        static const std::array<Keymap, 3> sets{keymap_of(0), keymap_of(1), keymap_of(2)};
        return preset == 3 ? custom : sets[static_cast<std::size_t>(std::clamp(preset, 0, 2))];
    }
    // a key action: its key went down with exactly its modifiers held (a modifier key's own bit aside)
    bool act(Act a) const {
        const auto b = keys()[a];
        return b.key && pressed(b.key) && (mods_held() & ~mod_of(b.key)) == b.mods;
    }
    float held(Act a) const { return keys()[a].key && down(keys()[a].key) ? 1.f : 0.f; }
    // the camera drag a press starts: the one whose key went down with its modifiers held, the most modifiers winning (Alt + right mouse
    // zooms where right mouse alone looks); a mouse button not over the panels
    int drag_started(bool over_ui) const {
        int best = -1, best_mods = -1;
        for (const Act a : {look, orbit, pan, zoom}) {
            const auto b = keys()[a];
            if (!b.key || !pressed(b.key) || (b.mods & ~mods_held()) != 0 || (over_ui && b.key <= kMmb)) continue;
            if (const int n = std::popcount(static_cast<unsigned>(b.mods)); n > best_mods) { best = a; best_mods = n; }
        }
        return best;
    }
    // binding: the next key or mouse button (with the modifiers held) is the action's; a modifier alone binds when it is let go; Esc cancels
    void capture_frame(Result& r, std::string& status) {
        click_ = false;
        if (!capture_ready_) { capture_ready_ = !down(kLmb); return; } // (the click on the box is not the new key)
        if (pressed(kEsc)) { capture_ = false; return; }
        std::optional<Bind> got;
        for (int k = 1; k < 256 && !got; ++k) {
            const auto key = static_cast<std::uint8_t>(k);
            if (key == kEsc || mod_of(key) || (k >= 0xA0 && k <= 0xA5)) continue; // (the left / right modifier codes: the plain ones stand for them)
            if (pressed(key)) got = Bind{key, mods_held()};
        }
        for (const std::uint8_t m : {kShift, kCtrl, kAlt}) {
            if (pressed(m)) capture_mod_ = m;
            if (!got && released(m) && capture_mod_ == m) got = Bind{m, 0};
        }
        if (!got || popup_ < 0) return;
        if (preset != 3) custom = keys();
        preset = 3;
        custom[static_cast<std::size_t>(popup_)] = *got;
        status = std::string(kActNames[static_cast<std::size_t>(popup_)]) + ": " + bind_name(*got);
        log.push_back("editor key " + status);
        capture_ = false;
        capture_mod_ = 0;
        popup_ = -1;
        r.keys_changed = true;
    }
    void type_frame(ModChallenge& c, float dt) {
        for (const char ch : pad_->typed) if (c.title.size() < 40) c.title += ch;
        if (down(kBackspace)) { // (held: repeats after 0.4 s)
            const float before = backspace_held_;
            backspace_held_ += dt;
            if ((before == 0.f || (backspace_held_ > .4f && std::floor(backspace_held_ / .05f) != std::floor(before / .05f))) && !c.title.empty()) c.title.pop_back();
        } else backspace_held_ = 0.f;
        if (pressed(kEnter)) typing_ = false;
    }
    void time_frame(ModChallenge& c) {
        for (const char ch : pad_->typed) if (((ch >= '0' && ch <= '9') || ch == ':') && time_text_.size() < 5) time_text_ += ch;
        if (pressed(kBackspace) && !time_text_.empty()) time_text_.pop_back();
        if (pressed(kEnter)) end_time(c);
    }
    // the typed time taken (nothing typed: the time stays): 0 the game's own, at most an hour
    void end_time(ModChallenge& c) {
        typing_time_ = false;
        if (time_text_.empty()) return;
        const auto colon = time_text_.find(':');
        const int a = std::atoi(time_text_.substr(0, colon).c_str()), b = colon == std::string::npos ? 0 : std::atoi(time_text_.substr(colon + 1).c_str());
        c.time_limit = std::clamp(colon == std::string::npos ? a : a * 60 + b, 0, 3600);
        log.push_back("editor time " + std::to_string(static_cast<int>(c.time_limit)));
    }

    // ---- the camera
    Vec3 forward() const { return {std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_), std::cos(yaw_) * std::cos(pitch_)}; }
    void look_along(Vec3 f) {
        f = render::normalize(f);
        yaw_ = std::atan2(f.x, f.z);
        pitch_ = std::clamp(std::asin(std::clamp(f.y, -1.f, 1.f)), -1.5f, 1.5f);
    }
    Vec3 pivot_of(ModChallenge& c) {
        if (selected_ >= 0 && item_shown(c, selected_))
            if (const auto& s = item(c, selected_)) return {(*s)[0], (*s)[1], (*s)[2]};
        return pos_ + forward() * 10.f;
    }
    void camera_frame(const View& v, Vec3 pivot, float dt, bool over_ui) {
        const float dx = pad_->mouse_dx, dy = pad_->mouse_dy;
        const float d = std::max(.5f, render::length(pos_ - pivot));
        if (camera_drag_ == look) { // the mouse turns the view toward its move (the view's own right / up: no handedness to get wrong)
            look_along(forward() + v.right * (dx * .0025f) - v.up * (dy * .0025f));
            const float speed = (held(faster) ? 40.f : 10.f) * dt;
            pos_ = pos_ + forward() * ((held(fly_forward) - held(fly_back)) * speed) + v.right * ((held(fly_right) - held(fly_left)) * speed) +
                   Vec3{0.f, 1.f, 0.f} * ((held(fly_up) - held(fly_down)) * speed);
        } else if (camera_drag_ == orbit) {
            const Vec3 offset = pos_ - pivot;
            Vec3 dir = render::normalize(offset - v.right * (dx * .005f * d) + v.up * (dy * .005f * d));
            if (std::abs(dir.y) > .97f) dir = render::normalize(offset - v.right * (dx * .005f * d)); // (never over the top)
            pos_ = pivot + dir * d;
            look_along(pivot - pos_);
        } else if (camera_drag_ == pan) {
            pos_ = pos_ - v.right * (dx * .0015f * d) + v.up * (dy * .0015f * d);
        } else if (camera_drag_ == zoom) {
            pos_ = pos_ + forward() * ((dx - dy) * .01f * std::max(1.f, d * .2f));
        }
        if (pad_->wheel != 0.f && !over_ui) pos_ = pos_ + forward() * (pad_->wheel * std::max(1.f, d * .15f) * (held(faster) ? 3.f : 1.f));
    }
    std::optional<View> view_of(const ModHost& host) const {
        const auto at = host.camera_view ? host.camera_view() : std::nullopt;
        const auto lens = host.camera_lens ? host.camera_lens() : std::nullopt;
        if (!at || !lens) return std::nullopt;
        const auto& a = *at;
        const auto& l = *lens;
        return View{{a[0], a[1], a[2]}, render::normalize({a[3], a[4], a[5]}), {l[0], l[1], l[2]}, {l[3], l[4], l[5]}, l[6] / 360.f};
    }
    std::optional<std::array<float, 2>> project(const View& v, Vec3 p) const {
        const Vec3 d = p - v.origin;
        const float z = render::dot(d, v.forward);
        if (z < .05f) return std::nullopt;
        return std::array<float, 2>{w_ / 2.f + render::dot(d, v.right) / (z * v.upp), 360.f - render::dot(d, v.up) / (z * v.upp)};
    }
    Vec3 ray(const View& v, const std::array<float, 2>& p) const {
        return render::normalize(v.forward + v.right * ((p[0] - w_ / 2.f) * v.upp) + v.up * ((360.f - p[1]) * v.upp));
    }
    // where the mouse points in the world (the first collision within 500 m, else 10 m out)
    std::optional<Vec3> mouse_point(const View& v, const ModHost& host) const {
        if (!pad_->pointer) return std::nullopt;
        const Vec3 d = ray(v, *pad_->pointer);
        if (host.raycast)
            if (const auto hit = host.raycast({v.origin.x, v.origin.y, v.origin.z}, {d.x, d.y, d.z}, 500.f)) return Vec3{(*hit)[0], (*hit)[1], (*hit)[2]};
        return v.origin + d * 10.f;
    }

    // ---- the items
    static std::optional<Spot>& item(ModChallenge& c, int i) { return i == 0 ? c.start : i == 5 ? c.spot : c.waits[static_cast<std::size_t>(i - 1)]; }
    static const ChallengeKind& kind_of(const ModChallenge& c) {
        for (const auto& k : kChallengeKinds) if (c.type == k.type) return k;
        return kChallengeKinds[0];
    }
    static bool item_shown(const ModChallenge& c, int i) { return i >= 0 && i < kItems && (i < 5 || kind_of(c).boundary); }
    static std::string item_name(int i) { return i == 0 ? "Start" : i == 5 ? "Scoring Boundary" : "Waiting Spot " + std::to_string(i); }
    static Vec3 at(const Spot& s) { return {s[0], s[1], s[2]}; }
    static Vec3 heading_axis(float degrees, int axis) { // the spot's right (0), up (1), forward (2): challenge_packs.hpp rows_of
        const float h = degrees * .017453292f;
        return axis == 0 ? Vec3{std::cos(h), 0.f, -std::sin(h)} : axis == 1 ? Vec3{0.f, 1.f, 0.f} : Vec3{std::sin(h), 0.f, std::cos(h)};
    }
    static Vec3 world_axis(int k) { return k == 0 ? Vec3{1.f, 0.f, 0.f} : k == 1 ? Vec3{0.f, 1.f, 0.f} : Vec3{0.f, 0.f, 1.f}; }
    void place(ModChallenge& c, int i, Vec3 p, const ModHost& host, std::string& status) {
        Spot s{p.x, p.y, p.z, yaw_ * 57.29578f}; // facing where the camera faces
        if (i == 5) { s[1] += c.area_half[1] - 1.f; c.anywhere = false; } // the box stands on the ground (1 m under it: a skater on it is inside)
        if (i == 0 && host.maker_world) c.world = host.maker_world();
        item(c, i) = s;
        status = item_name(i) + " placed";
        char t[64];
        std::snprintf(t, sizeof t, " at %.1f, %.1f, %.1f", s[0], s[1], s[2]);
        log.push_back("editor " + status + t);
    }
    void reset(ModChallenge& c, std::string& status) {
        c.start.reset();
        c.spot.reset();
        for (auto& w : c.waits) w.reset();
        c.area_half = {8.f, 6.f, 8.f};
        c.anywhere = false;
        c.time_limit = 0.0;
        selected_ = 0;
        status = "Options reset";
        log.push_back("editor reset");
    }
    void keys_frame(ModChallenge& c, const View& v, const ModHost& host, std::string& status, Result& r) {
        if (act(move_tool)) tool_ = Tool::move;
        if (act(rotate_tool)) tool_ = Tool::rotate;
        if (act(scale_tool)) { tool_ = Tool::scale; if (selected_ != 5) status = "Scale: the Scoring Boundary only"; }
        if (act(save_key)) r.save = true;
        if (selected_ < 0 || !item_shown(c, selected_)) return;
        auto& s = item(c, selected_);
        if (act(frame_selected) && s) {
            const float d = selected_ == 5 ? std::max({c.area_half[0], c.area_half[1], c.area_half[2]}) * 3.f : 8.f;
            pos_ = at(*s) - forward() * d;
        }
        if (act(place_at_mouse))
            if (const auto p = mouse_point(v, host)) place(c, selected_, *p, host, status);
        if (act(clear_item) && s) { s.reset(); drag_.reset(); status = item_name(selected_) + " cleared"; }
    }

    // ---- the world: markers, labels, the gizmo and its drags, clicks
    float gizmo_size(const View& v, Vec3 p) const { return std::max(.3f, .12f * render::length(p - v.origin)); }
    Tool tool_for(int i) const { return tool_ == Tool::scale && i != 5 ? Tool::move : tool_; }
    static Vec3 ring_point(Vec3 c, float radius, int k) {
        const float a = static_cast<float>(k) * 6.2831853f / 48.f;
        return c + Vec3{std::sin(a) * radius, 0.f, std::cos(a) * radius};
    }
    static float segment_distance(const std::array<float, 2>& p, const std::array<float, 2>& a, const std::array<float, 2>& b) {
        const float vx = b[0] - a[0], vy = b[1] - a[1], len = vx * vx + vy * vy;
        const float t = len > 0.f ? std::clamp(((p[0] - a[0]) * vx + (p[1] - a[1]) * vy) / len, 0.f, 1.f) : 0.f;
        return std::hypot(p[0] - a[0] - vx * t, p[1] - a[1] - vy * t);
    }
    // the closest point of the line o + s * a to the mouse ray: its s (nullopt: the two nearly parallel)
    static std::optional<float> along(Vec3 o, Vec3 a, Vec3 ro, Vec3 rd) {
        const Vec3 w = o - ro;
        const float b = render::dot(a, rd), e = render::dot(a, w), f = render::dot(rd, w), den = 1.f - b * b;
        if (std::abs(den) < 1e-4f) return std::nullopt;
        return (b * f - e) / den;
    }
    // the heading (degrees) of where the mouse ray meets the level plane through c
    static std::optional<float> ring_angle(Vec3 c, Vec3 ro, Vec3 rd) {
        if (std::abs(rd.y) < 1e-4f) return std::nullopt;
        const float t = (c.y - ro.y) / rd.y;
        if (t <= 0.f) return std::nullopt;
        const Vec3 h = ro + rd * t;
        return std::atan2(h.x - c.x, h.z - c.z) * 57.29578f;
    }
    Vec3 scale_tip(const Spot& s, const std::array<float, 3>& half, int k) const { return at(s) + heading_axis(s[3], k) * half[static_cast<std::size_t>(k)]; }
    // a square's corners: across the two axes that are not k (move: the world's; scale: the box's own), near the centre
    static std::array<Vec3, 4> square(const Spot& s, float size, int k, bool own) {
        const auto axis = [&](int i) { return own ? heading_axis(s[3], i) : world_axis(i); };
        const Vec3 ce = at(s), a = axis((k + 1) % 3) * size, b = axis((k + 2) % 3) * size;
        return {ce + a * kSquareFrom + b * kSquareFrom, ce + a * kSquareTo + b * kSquareFrom, ce + a * kSquareTo + b * kSquareTo, ce + a * kSquareFrom + b * kSquareTo};
    }
    bool over_square(const View& v, const std::array<Vec3, 4>& corners) const {
        std::array<std::array<float, 2>, 4> q{};
        for (std::size_t i = 0; i < 4; ++i) {
            const auto pt = project(v, corners[i]);
            if (!pt) return false;
            q[i] = *pt;
        }
        return inside(*pad_->pointer, q);
    }
    // the mouse's distance from ce on screen (UI units): the ball's and the circle's hit tests, the scale squares' and circle's measure
    std::optional<float> screen_distance(const View& v, Vec3 ce) const {
        const auto pc = project(v, ce);
        if (!pc || !pad_->pointer) return std::nullopt;
        return std::hypot((*pad_->pointer)[0] - (*pc)[0], (*pad_->pointer)[1] - (*pc)[1]);
    }
    float screen_radius(const View& v, Vec3 ce, float r) const { return r / (std::max(.05f, render::dot(ce - v.origin, v.forward)) * v.upp); }
    // where the mouse ray meets the plane through c across n (nullopt: behind the camera or edge-on)
    static std::optional<Vec3> plane_hit(Vec3 c, Vec3 n, Vec3 ro, Vec3 rd) {
        const float den = render::dot(n, rd);
        if (std::abs(den) < 1e-3f) return std::nullopt;
        const float t = render::dot(c - ro, n) / den;
        if (t <= 0.f) return std::nullopt;
        return ro + rd * t;
    }
    static bool inside(const std::array<float, 2>& p, const std::array<std::array<float, 2>, 4>& q) { // a convex quad, either winding
        int left = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            const auto& a = q[i];
            const auto& b = q[(i + 1) % 4];
            left += (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]) >= 0.f ? 1 : 0;
        }
        return left == 0 || left == 4;
    }
    int handle_under_mouse(const View& v, const ModChallenge& c, const Spot& s) const {
        if (!pad_->pointer) return -1;
        const auto p = *pad_->pointer;
        const Vec3 ce = at(s);
        const float size = gizmo_size(v, ce);
        int best = -1;
        float best_d = 9.f;
        const auto seg = [&](Vec3 a, Vec3 b, int id) {
            const auto pa = project(v, a), pb = project(v, b);
            if (!pa || !pb) return;
            if (const float d = segment_distance(p, *pa, *pb); d < best_d) { best_d = d; best = id; }
        };
        switch (tool_for(selected_)) {
        case Tool::move: // the ball first, then a square, then an arrow
            if (const auto d = screen_distance(v, ce); d && *d < screen_radius(v, ce, size * kBall) + 3.f) return 10;
            for (int k = 0; k < 3; ++k) if (over_square(v, square(s, size, k, false))) return 7 + k;
            for (int k = 0; k < 3; ++k) seg(ce, ce + world_axis(k) * size, k);
            break;
        case Tool::rotate: for (int k = 0; k < 48; ++k) seg(ring_point(ce, size, k), ring_point(ce, size, k + 1), 3); break;
        case Tool::scale: // the circle's ring first, then a square, then an end handle
            if (const auto d = screen_distance(v, ce); d && std::abs(*d - screen_radius(v, ce, size * kCircle)) < 6.f) return 14;
            for (int k = 0; k < 3; ++k) if (over_square(v, square(s, size, k, true))) return 11 + k;
            for (int k = 0; k < 3; ++k)
                if (const auto pt = project(v, scale_tip(s, c.area_half, k))) {
                    if (const float d = std::hypot(p[0] - (*pt)[0], p[1] - (*pt)[1]); d < 12.f && d < best_d) { best_d = d; best = 4 + k; }
                }
            break;
        }
        return best;
    }
    int marker_under_mouse(const View& v, ModChallenge& c) const {
        if (!pad_->pointer) return -1;
        int best = -1;
        float best_d = 18.f;
        for (int i = 0; i < kItems; ++i) {
            const auto& s = item(c, i);
            if (!item_shown(c, i) || !s) continue;
            if (const auto pt = project(v, at(*s))) {
                if (const float d = std::hypot((*pad_->pointer)[0] - (*pt)[0], (*pad_->pointer)[1] - (*pt)[1]); d < best_d) { best_d = d; best = i; }
            }
        }
        return best;
    }
    // where the drag's handle has taken the item (the mouse ray against its axis or the ring's plane)
    float drag_measure(const Drag& g, Vec3 ro, Vec3 rd, bool& ok) const {
        const Vec3 ce = at(g.spot0);
        std::optional<float> m;
        if (g.handle < 3) m = along(ce, world_axis(g.handle), ro, rd);
        else if (g.handle == 3) m = ring_angle(ce, ro, rd);
        else m = along(ce, heading_axis(g.spot0[3], g.handle - 4), ro, rd);
        ok = m.has_value();
        return m.value_or(0.f);
    }
    void drag_frame(ModChallenge& c, const View& v, const ModHost& host) {
        if (!drag_ || !pad_->pointer || selected_ < 0) return;
        const Vec3 rd = ray(v, *pad_->pointer);
        if (drag_->handle >= 11) { // a scale square (two of the box's axes) or the circle (all three): by the mouse's distance from the centre
            // on screen against the grab's, as Blender scales; the bottom stays where it was
            auto& s = item(c, selected_);
            const auto d = screen_distance(v, at(drag_->spot0));
            if (!s || !d) return;
            auto half = drag_->half0;
            for (int a = 0; a < 3; ++a)
                if (drag_->handle == 14 || a != drag_->handle - 11)
                    half[static_cast<std::size_t>(a)] = std::clamp(drag_->half0[static_cast<std::size_t>(a)] * *d / drag_->from, .5f, 200.f);
            Spot next = drag_->spot0;
            next[1] = drag_->spot0[1] + (half[1] - drag_->half0[1]);
            c.area_half = half;
            c.anywhere = false;
            s = next;
            return;
        }
        if (drag_->handle >= 7) { // a square: the item follows the mouse across its plane; the ball: onto the world under the mouse
            auto& s = item(c, selected_);
            if (!s) { drag_.reset(); return; }
            if (drag_->handle == 10) { // (user, 2026-12-20: "make it so the dot to move shi in the gimble is to the plane kinda how blender has the
                // snap base thing to faces other wise its extremely hared to tell where they are cause the gimble has no depth cues") Blender's
                // Snap to Face: the collision hit under the mouse (the boundary stands on it as placed); nothing hit (the sky): it stays
                std::optional<std::array<float, 6>> hit;
                if (host.raycast) hit = host.raycast({v.origin.x, v.origin.y, v.origin.z}, {rd.x, rd.y, rd.z}, 500.f);
                if (hit) s = Spot{(*hit)[0], (*hit)[1] + (selected_ == 5 ? c.area_half[1] - 1.f : 0.f), (*hit)[2], drag_->spot0[3]};
            } else if (const auto h = plane_hit(at(drag_->spot0), drag_->normal, v.origin, rd)) {
                const Vec3 p = at(drag_->spot0) + (*h - drag_->hit0);
                s = Spot{p.x, p.y, p.z, drag_->spot0[3]};
            }
            return;
        }
        bool ok = false;
        const float now = drag_measure(*drag_, v.origin, rd, ok);
        if (!ok) return;
        const float delta = now - drag_->from;
        auto& s = item(c, selected_);
        if (!s) { drag_.reset(); return; }
        Spot next = drag_->spot0;
        if (drag_->handle < 3) { const Vec3 p = at(next) + world_axis(drag_->handle) * delta; next = {p.x, p.y, p.z, next[3]}; }
        else if (drag_->handle == 3) next[3] = std::remainder(next[3] + delta, 360.f);
        else {
            const int k = drag_->handle - 4;
            auto half = drag_->half0;
            if (k == 1) { // the height: the bottom stays where it was
                half[1] = std::clamp(half[1] + delta * .5f, .5f, 200.f);
                next[1] = drag_->spot0[1] + (half[1] - drag_->half0[1]);
            } else half[static_cast<std::size_t>(k)] = std::clamp(half[static_cast<std::size_t>(k)] + delta, .5f, 200.f);
            c.area_half = half;
            c.anywhere = false;
        }
        s = next;
    }
    void world_frame(ModChallenge& c, const View& v, const ModHost& host, std::string& status, bool over_ui) {
        if (selected_ >= 0 && !item_shown(c, selected_)) { selected_ = -1; drag_.reset(); } // (the boundary of a type switched to a 1 Up)
        auto* picked = selected_ >= 0 ? &item(c, selected_) : nullptr;
        if (drag_ && !down(kLmb)) {
            drag_.reset();
            if (picked && *picked) {
                char t[80];
                std::snprintf(t, sizeof t, " moved to %.1f, %.1f, %.1f heading %.0f", (**picked)[0], (**picked)[1], (**picked)[2], (**picked)[3]);
                log.push_back("editor " + item_name(selected_) + t);
            }
        }
        drag_frame(c, v, host);
        const int hovered = picked && *picked && !drag_ && camera_drag_ < 0 && !over_ui ? handle_under_mouse(v, c, **picked) : -1;
        if (click_) {
            click_ = false;
            if (hovered >= 0) {
                Drag g{hovered, **picked, c.area_half, 0.f};
                bool ok = false;
                const Vec3 rd = ray(v, *pad_->pointer);
                if (hovered >= 11) { // a scale square or the circle: the grab's distance from the centre (at least a few units: no jump)
                    const auto d = screen_distance(v, at(g.spot0));
                    ok = d.has_value();
                    g.from = std::max(4.f, d.value_or(0.f));
                } else if (hovered == 10) ok = true; // (the ball snaps: no plane)
                else if (hovered >= 7) {
                    g.normal = world_axis(hovered - 7);
                    const auto h = plane_hit(at(g.spot0), g.normal, v.origin, rd);
                    ok = h.has_value();
                    g.hit0 = h.value_or(Vec3{});
                } else g.from = drag_measure(g, v.origin, rd, ok);
                if (ok) drag_ = g;
            } else if (const int m = marker_under_mouse(v, c); m >= 0) {
                selected_ = m;
            } else if (picked && !*picked) {
                if (const auto p = mouse_point(v, host)) place(c, selected_, *p, host, status);
            } else selected_ = -1;
            picked = selected_ >= 0 ? &item(c, selected_) : nullptr;
        }
        // the markers: start green, waiting spots blue, the boundary yellow (round the start, dim, until it is placed); the picked one over all
        for (int i = 0; i < kItems; ++i) {
            const auto& s = item(c, i);
            if (!item_shown(c, i) || !s) continue;
            const bool top = i == selected_;
            if (i == 5) box(*s, c.area_half, kYellow, top);
            else marker(*s, i == 0 ? kGreen : kBlue, top);
            world_label(v, at(*s) + Vec3{0.f, i == 5 ? c.area_half[1] + .4f : 2.4f, 0.f}, i == 0 ? "Start" : i == 5 ? "Boundary" : std::to_string(i), top);
        }
        if (kind_of(c).boundary && !c.spot && c.start && !c.anywhere) box(*c.start, c.area_half, kDim, false);
        // the picked one not placed yet: a white ghost where a click puts it
        if (picked && !*picked && !over_ui && camera_drag_ < 0)
            if (const auto p = mouse_point(v, host)) {
                Spot g{p->x, p->y, p->z, yaw_ * 57.29578f};
                if (selected_ == 5) { g[1] += c.area_half[1] - 1.f; box(g, c.area_half, kWhite, true); }
                else marker(g, kWhite, true);
            }
        if (picked && *picked) gizmo(v, c, **picked, drag_ ? drag_->handle : hovered);
    }
    void gizmo(const View& v, const ModChallenge& c, const Spot& s, int lit) {
        const Vec3 ce = at(s);
        const float size = gizmo_size(v, ce);
        const std::uint32_t axis_colour[3]{kRed, kGreen, kBlue};
        switch (tool_for(selected_)) {
        // (user, 2026-12-20: "inbetween the arrows in the gimble render a square where you can move it along those directions and a ball in
        // the centre that moves around all, make the gimble lines thicker maybe like 3px wide")
        case Tool::move:
            for (int k = 0; k < 3; ++k) arrow(ce, ce + world_axis(k) * size, lit == k ? kWhite : axis_colour[k], true, &v);
            for (int k = 0; k < 3; ++k) filled_square(v, square(s, size, k, false), lit == 7 + k ? kWhite : axis_colour[k]);
            for (int ring = 1; ring <= 4; ++ring) facing_ring(v, ce, size * kBall * static_cast<float>(ring) / 4.f, lit == 10 ? kWhite : kGrey); // the ball
            break;
        case Tool::rotate:
            for (int k = 0; k < 48; ++k) line(ring_point(ce, size, k), ring_point(ce, size, k + 1), lit == 3 ? kWhite : kOrange, true, &v);
            line(ce, ce + heading_axis(s[3], 2) * size, lit == 3 ? kWhite : kOrange, true, &v);
            break;
        case Tool::scale:
            for (int k = 0; k < 3; ++k) {
                const Vec3 tip = scale_tip(s, c.area_half, k);
                const float cube = size * .08f;
                line(ce, tip, lit == 4 + k ? kWhite : axis_colour[k], true, &v);
                box({tip.x, tip.y, tip.z, s[3]}, {cube, cube, cube}, lit == 4 + k ? kWhite : axis_colour[k], true, &v);
            }
            // (user, 2026-12-20: "also the scale gimble is missing the squares and centre circle too")
            for (int k = 0; k < 3; ++k) filled_square(v, square(s, size, k, true), lit == 11 + k ? kWhite : axis_colour[k]);
            facing_ring(v, ce, size * kCircle, lit == 14 ? kWhite : kGrey);
            break;
        }
    }
    void filled_square(const View& v, const std::array<Vec3, 4>& q, std::uint32_t colour) { // lines across it, in the colour of the axis it is not on
        for (int i = 0; i <= 8; ++i) {
            const float t = static_cast<float>(i) / 8.f;
            line(q[0] + (q[3] - q[0]) * t, q[1] + (q[2] - q[1]) * t, colour, true, &v);
        }
    }
    void facing_ring(const View& v, Vec3 ce, float radius, std::uint32_t colour) { // a circle facing the camera
        for (int k = 0; k < 24; ++k) {
            const float a0 = static_cast<float>(k) * .2617994f, a1 = static_cast<float>(k + 1) * .2617994f;
            line(ce + (v.right * std::cos(a0) + v.up * std::sin(a0)) * radius, ce + (v.right * std::cos(a1) + v.up * std::sin(a1)) * radius, colour, true, &v);
        }
    }
    // wide (the gizmo's): three lines side by side across the screen, .6 UI units apart (about 3 px wide at 1080 / 1440 p)
    void line(Vec3 a, Vec3 b, std::uint32_t colour, bool top, const View* wide = nullptr) {
        Vec3 side = wide ? render::cross(b - a, wide->forward) : Vec3{};
        const float len = render::length(side);
        if (!wide || len < 1e-6f) { lines_.push_back({{a.x, a.y, a.z}, {b.x, b.y, b.z}, colour, top}); return; }
        side = side * (1.f / len);
        const float za = std::max(.05f, render::dot(a - wide->origin, wide->forward)) * wide->upp, zb = std::max(.05f, render::dot(b - wide->origin, wide->forward)) * wide->upp;
        for (const float o : {-.6f, 0.f, .6f}) {
            const Vec3 pa = a + side * (o * za), pb = b + side * (o * zb);
            lines_.push_back({{pa.x, pa.y, pa.z}, {pb.x, pb.y, pb.z}, colour, top});
        }
    }
    void arrow(Vec3 a, Vec3 b, std::uint32_t colour, bool top, const View* wide = nullptr) {
        line(a, b, colour, top, wide);
        const Vec3 d = b - a;
        const float len = render::length(d);
        if (len < 1e-4f) return;
        const Vec3 dir = d * (1.f / len);
        const Vec3 side = render::normalize(render::cross(dir, std::abs(dir.y) < .9f ? Vec3{0.f, 1.f, 0.f} : Vec3{1.f, 0.f, 0.f}));
        line(b, b - dir * (len * .22f) + side * (len * .1f), colour, top, wide);
        line(b, b - dir * (len * .22f) - side * (len * .1f), colour, top, wide);
    }
    void marker(const Spot& s, std::uint32_t colour, bool top) { // a ring on the ground, a post and the way it faces
        const Vec3 p = at(s), up{0.f, .1f, 0.f};
        line(p, p + Vec3{0.f, 2.f, 0.f}, colour, top);
        for (int k = 0; k < 24; ++k) {
            const float a0 = static_cast<float>(k) * .2617994f, a1 = static_cast<float>(k + 1) * .2617994f;
            line(p + Vec3{std::sin(a0) * .6f, 0.f, std::cos(a0) * .6f}, p + Vec3{std::sin(a1) * .6f, 0.f, std::cos(a1) * .6f}, colour, top);
        }
        arrow(p + up, p + up + heading_axis(s[3], 2) * 2.f, colour, top);
    }
    void box(const Spot& s, const std::array<float, 3>& half, std::uint32_t colour, bool top, const View* wide = nullptr) {
        const Vec3 c = at(s), r = heading_axis(s[3], 0) * half[0], u = Vec3{0.f, half[1], 0.f}, f = heading_axis(s[3], 2) * half[2];
        const auto corner = [&](int i) { return c + r * ((i & 1) ? 1.f : -1.f) + u * ((i & 2) ? 1.f : -1.f) + f * ((i & 4) ? 1.f : -1.f); };
        for (int i = 0; i < 8; ++i)
            for (const int bit : {1, 2, 4})
                if (!(i & bit)) line(corner(i), corner(i | bit), colour, top, wide);
        if (half[0] > .5f) arrow(c, c + heading_axis(s[3], 2) * std::max(1.5f, half[2]), colour, top, wide);
    }
    void world_label(const View& v, Vec3 p, const std::string& words, bool lit) {
        if (const auto pt = project(v, p)) labels_.push_back({{(*pt)[0] - 80.f, (*pt)[1] - 11.f, 160.f, 22.f}, {1.f, 1.f, 1.f, lit ? 1.f : .7f}, words, 17.f, 1});
    }

    // ---- the panels
    void fill(Rect r, Colour c) { ui_.push_back({r, c, {}, 0.f, 0}); }
    void text(Rect r, std::string t, float size, int align = 0, float opacity = 1.f) {
        if (!t.empty()) ui_.push_back({r, {1.f, 1.f, 1.f, opacity}, std::move(t), size, align});
    }
    void frame_box(Rect r, const std::string& title) {
        panels_.push_back(r);
        fill(r, kInk);
        fill({r.x, r.y, r.width, 3.f}, kEdge);
        text({r.x + 12.f, r.y + 8.f, r.width - 24.f, 22.f}, title, 20.f);
    }
    bool over(Rect r) const { return pad_->pointer && r.contains((*pad_->pointer)[0], (*pad_->pointer)[1]); }
    bool clicked(Rect r) {
        if (!click_ || !over(r)) return false;
        click_ = false;
        return true;
    }
    bool button(Rect r, const std::string& caption, bool lit = false, bool enabled = true) {
        panels_.push_back(r);
        const bool hot = enabled && over(r);
        fill(r, lit ? kFocus : hot ? kHover : kCard);
        fill({r.x, r.y, r.width, 2.f}, lit || hot ? kEdge : kFaded);
        text(r, caption, 16.f, 1, enabled ? 1.f : .4f);
        return enabled && clicked(r);
    }
    bool row(Rect r, const std::string& left, const std::string& right, bool lit, float size) {
        const bool hot = over(r);
        if (lit || hot) fill(r, lit ? kFocus : kHover);
        if (lit) fill({r.x, r.y, 3.f, r.height}, kEdge);
        text({r.x + 10.f, r.y, r.width - 20.f, r.height}, left, size);
        text({r.x + 10.f, r.y, r.width - 20.f, r.height}, right, size * .9f, 2, .75f);
        return clicked(r);
    }
    // the left column: the type, Reset Options, the key set
    void draw_left(ModChallenge& c, std::string& status, Result& r) {
        const float x = 16.f, width = 260.f;
        float y = 16.f;
        const float type_height = 40.f + 26.f * static_cast<float>(kChallengeKinds.size());
        frame_box({x, y, width, type_height}, "Challenge Type");
        for (std::size_t i = 0; i < kChallengeKinds.size(); ++i)
            if (row({x + 4.f, y + 34.f + 26.f * static_cast<float>(i), width - 8.f, 26.f}, kChallengeKinds[i].name, {}, c.type == kChallengeKinds[i].type, 17.f) &&
                c.type != kChallengeKinds[i].type) {
                c.type = kChallengeKinds[i].type; // what is placed stays (a switch back finds it all)
                status = std::string("Type: ") + kChallengeKinds[i].name;
                log.push_back("editor type " + c.type);
            }
        y += type_height + 6.f;
        if (button({x, y, width, 30.f}, reset_armed_ ? "Click again to reset" : "Reset Options", reset_armed_)) {
            reset_clicked_ = true;
            if (reset_armed_) { reset(c, status); reset_armed_ = false; }
            else reset_armed_ = true;
        }
        y += 36.f;
        const float keys_height = 70.f + 18.f * static_cast<float>(kActs);
        frame_box({x, y, width, keys_height}, "Keys");
        const float preset_width = (width - 8.f - 9.f) / 4.f;
        for (int p = 0; p < 4; ++p)
            if (button({x + 4.f + (preset_width + 3.f) * static_cast<float>(p), y + 34.f, preset_width, 24.f}, kPresets[static_cast<std::size_t>(p)], preset == p) &&
                preset != p) {
                preset = p;
                r.keys_changed = true;
                status = std::string("Keys: ") + kPresets[static_cast<std::size_t>(p)];
            }
        for (int a = 0; a < kActs; ++a) {
            const Rect rr{x + 4.f, y + 64.f + 18.f * static_cast<float>(a), width - 8.f, 18.f};
            if (row(rr, kActNames[static_cast<std::size_t>(a)], bind_name(keys()[static_cast<std::size_t>(a)]), popup_ == a, 14.f)) {
                popup_ = a;
                capture_ = false;
            }
        }
        if (button({x, 662.f, 180.f, 42.f}, "Test")) r.test = true;
    }
    // the popup beside a key's row: its box, clicked, waits for the new key
    void draw_popup() {
        if (popup_ < 0) return;
        const float y = 16.f + 40.f + 26.f * static_cast<float>(kChallengeKinds.size()) + 6.f + 36.f + 64.f + 18.f * static_cast<float>(popup_) - 6.f;
        const Rect r{282.f, std::min(y, 600.f), 250.f, 96.f};
        frame_box(r, kActNames[static_cast<std::size_t>(popup_)]);
        text({r.x + 12.f, r.y + 32.f, r.width - 24.f, 18.f}, capture_ ? "Esc: keep the old one" : "Click the box, then press the new key", 14.f, 0, .75f);
        const Rect field{r.x + 12.f, r.y + 54.f, r.width - 24.f, 30.f};
        const bool hot = over(field) || capture_;
        fill(field, hot ? kFocus : kCard);
        fill({field.x, field.y + field.height - 2.f, field.width, 2.f}, hot ? kEdge : kFaded);
        text(field, capture_ ? "Press a key or mouse button" : bind_name(keys()[static_cast<std::size_t>(popup_)]), 16.f, 1);
        if (clicked(field)) { capture_ = true; capture_ready_ = false; capture_mod_ = 0; }
        else if (click_ && !over(r)) popup_ = -1; // a click anywhere else closes it
    }
    // the right column: what the type needs, then (a gap under it) the name, the turn time, Save and Exit
    void draw_right(ModChallenge& c, std::string& status, Result& r) {
        const float width = 290.f, x = w_ - 16.f - width;
        float y = 16.f;
        const auto& kind = kind_of(c);
        const int shown = kind.boundary ? 6 : 5;
        const float items_height = 42.f + 28.f * static_cast<float>(shown);
        frame_box({x, y, width, items_height}, std::string(kind.name) + " needs");
        for (int i = 0; i < shown; ++i) {
            const auto& s = item(c, i);
            std::string state = s ? "placed" : i == 0 ? "needed" : i == 5 ? (c.anywhere ? "anywhere" : "round the start") : "optional";
            if (i == 5 && s) {
                char t[48];
                std::snprintf(t, sizeof t, "%.0f x %.0f x %.0f m", c.area_half[0] * 2.f, c.area_half[1] * 2.f, c.area_half[2] * 2.f);
                state = t;
            }
            if (row({x + 4.f, y + 34.f + 28.f * static_cast<float>(i), width - 8.f, 28.f}, item_name(i), state, selected_ == i, 17.f)) {
                selected_ = i;
                status = s ? item_name(i) + ": drag its gizmo" : "Click in the world to place the " + item_name(i);
            }
        }
        y += items_height + 8.f;
        frame_box({x, y, width, 196.f}, "Details");
        const Rect name{x + 100.f, y + 36.f, width - 112.f, 28.f};
        text({x + 12.f, y + 36.f, 90.f, 28.f}, "Name", 16.f);
        fill(name, typing_ ? kFocus : over(name) ? kHover : kCard);
        fill({name.x, name.y + name.height - 2.f, name.width, 2.f}, typing_ ? kEdge : kFaded);
        const bool blink = (++blink_ / 30) % 2 == 0, caret = typing_ && blink;
        text({name.x + 8.f, name.y, name.width - 16.f, name.height}, c.title.empty() && !typing_ ? "click to name it" : c.title + (caret ? "|" : ""), 16.f, 0,
             c.title.empty() && !typing_ ? .5f : 1.f);
        if (clicked(name)) typing_ = true;
        text({x + 12.f, y + 70.f, 90.f, 28.f}, "Time Limit", 16.f);
        // < > the listed time under / over it (a typed one too), round to the game's own; the box between them: click and type
        const int now = static_cast<int>(c.time_limit);
        if (button({name.x, y + 70.f, 28.f, 28.f}, "<")) {
            int to = kChallengeTimes.back();
            for (const int k : kChallengeTimes) if (k < now) to = k;
            c.time_limit = to;
        }
        if (button({name.x + name.width - 28.f, y + 70.f, 28.f, 28.f}, ">")) {
            int to = 0;
            for (const int k : kChallengeTimes) if (k > now) { to = k; break; }
            c.time_limit = to;
        }
        const Rect time{name.x + 30.f, y + 70.f, name.width - 60.f, 28.f};
        fill(time, typing_time_ ? kFocus : over(time) ? kHover : kCard);
        fill({time.x, time.y + time.height - 2.f, time.width, 2.f}, typing_time_ ? kEdge : kFaded);
        if (!typing_time_) text(time, challenge_time_text(now), 16.f, 1);
        else if (time_text_.empty()) text(time, blink ? "type s or m:ss|" : "type s or m:ss", 15.f, 1, .5f);
        else text(time, time_text_ + (blink ? "|" : ""), 16.f, 1);
        if (clicked(time)) {
            typing_time_ = true;
            time_text_.clear();
            status = "Time Limit: seconds (90) or m:ss (1:30), Enter";
        }
        const float half = (width - 30.f) / 2.f;
        if (button({x + 12.f, y + 108.f, half, 34.f}, "Save")) r.save = true;
        if (button({x + 18.f + half, y + 108.f, half, 34.f}, "Exit")) r.close = true;
        // the status, in two lines when it is long
        std::string first = status, second;
        if (first.size() > 40) {
            const auto cut = first.rfind(' ', 40);
            second = first.substr(cut == std::string::npos ? 40 : cut + 1);
            first.resize(cut == std::string::npos ? 40 : cut);
        }
        text({x + 12.f, y + 150.f, width - 24.f, 18.f}, first, 14.f, 0, .85f);
        text({x + 12.f, y + 170.f, width - 24.f, 18.f}, second, 14.f, 0, .85f);
    }
    void draw_help(const ModChallenge& c) {
        const auto k = [&](Act a) { return bind_name(keys()[a]); };
        const char* tool = tool_for(selected_) == Tool::move ? "Move" : tool_for(selected_) == Tool::rotate ? "Rotate" : "Scale";
        const std::string picked = selected_ >= 0 && item_shown(c, selected_) ? item_name(selected_) : std::string("nothing picked");
        const Rect r{210.f, 660.f, w_ - 210.f - 322.f, 22.f};
        fill({r.x - 8.f, r.y - 4.f, r.width + 16.f, 52.f}, {kInk[0], kInk[1], kInk[2], .75f}); // (readable over a bright ground; clicks pass)
        text(r, std::string(tool) + " tool, " + picked + "   " + k(move_tool) + " move  " + k(rotate_tool) + " rotate  " + k(scale_tool) + " scale  " +
                    k(frame_selected) + " frame  " + k(place_at_mouse) + " drop at mouse", 14.f, 0, .8f);
        text({r.x, r.y + 22.f, r.width, 22.f}, "Hold " + k(look) + ": look, " + k(fly_forward) + k(fly_left) + k(fly_back) + k(fly_right) + " fly, " + k(fly_down) +
                    " / " + k(fly_up) + " down / up, wheel: closer   Esc: back to the menu", 14.f, 0, .8f);
    }
    int blink_ = 0; // frames, for the typing fields' caret
};

} // namespace skate3::modding
