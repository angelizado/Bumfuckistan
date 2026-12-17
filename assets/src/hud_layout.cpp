// SPDX-License-Identifier: GPL-3.0-only
// ==== Movable HUD ==== the layout registry (assets/hud_layout.hpp): what the mod set, how each element's vertices move, and the boxes the
// layout editor draws.
#include "skate3/assets/hud_layout.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace skate3::assets {
namespace {

// The 16:9 boxes were measured on the photo board (Party Play 1-Up / S.K.A.T.E., free skate with On Screen Help, 2026-12-07); the
// Hall of Meat score, the online event log / vote, the save icon and the controller cam are where their code puts them (INFERRED: no
// capture). The music display's is main/chyron's resting card drawn headless (mods_check: 82, 523 .. 464, 651; mcChyron at 82, 523).
// A drawn element's editor box is what it drew.
constexpr HudElementInfo kElements[kHudElements] = {
    {HudElement::trick_display, "trick_display", "Trick Display", {92.f, 466.f, 200.f, 188.f}, -1, true},
    {HudElement::trick_analyser, "trick_analyser", "Trick Analyser", {586.f, 520.f, 108.f, 104.f}, 0, true},
    {HudElement::manual_meter, "manual_meter", "Manual Meter", {644.f, 434.f, 50.f, 180.f}, 0, true},
    {HudElement::timer, "timer", "Timer", {606.f, 606.f, 70.f, 56.f}, 0, true},
    {HudElement::score_to_beat, "score_to_beat", "Score To Beat", {1036.f, 428.f, 160.f, 64.f}, 1, true},
    {HudElement::leaderboard, "leaderboard", "Leaderboard", {930.f, 572.f, 264.f, 110.f}, 1, true},
    {HudElement::countdown, "countdown", "3-2-1 Countdown", {596.f, 172.f, 88.f, 120.f}, 0, true},
    {HudElement::centre_messages, "centre_messages", "Centre Messages", {440.f, 300.f, 400.f, 52.f}, 0, true},
    {HudElement::skate_column, "skate_column", "S.K.A.T.E. Trick Column", {96.f, 470.f, 250.f, 60.f}, -1, true},
    {HudElement::hom_score, "hom_score", "Hall of Meat Score", {860.f, 60.f, 380.f, 200.f}, 1, false},
    {HudElement::event_log, "event_log", "Online Event Log", {40.f, 40.f, 460.f, 150.f}, -1, false},
    {HudElement::voting, "voting", "Online Voting", {440.f, 240.f, 400.f, 200.f}, 0, false},
    {HudElement::fps_counter, "fps_counter", "FPS Counter", {18.f, 14.f, 120.f, 34.f}, -2, true},
    {HudElement::save_icon, "save_icon", "Save Icon", {1110.f, 592.f, 80.f, 80.f}, 1, false},
    {HudElement::controller_cam, "controller_cam", "Controller Cam", {1018.f, 540.f, 240.f, 158.f}, 2, false},
    {HudElement::music_display, "music_display", "Music Display", {82.f, 523.f, 382.f, 128.f}, -1, false},
};

// The retail HUD movies, by their .apt path (the demo recording marker's hudtimer copies are kept out by AptPlayer::hud_layout).
struct Movie { std::string_view path; HudElement element; };
constexpr Movie kMovies[] = {
    {"hud2/trickdisplay2.apt", HudElement::trick_display}, {"hud2/trickanalyser.apt", HudElement::trick_analyser},
    {"hud2/manualmeter.apt", HudElement::manual_meter},    {"hud2/hudtimer.apt", HudElement::timer},
    {"hud2/dpo.apt", HudElement::score_to_beat},           {"hud2/leaderboardhud.apt", HudElement::leaderboard},
    {"hud2/hudcountdown.apt", HudElement::countdown},      {"hud2/hudcentral.apt", HudElement::centre_messages},
    {"hud2/hudabd.apt", HudElement::skate_column},         {"hud2/homscoring.apt", HudElement::hom_score},
    {"hud2/hud_online_eventlog2.apt", HudElement::event_log}, {"hud2/hudonlinevoting.apt", HudElement::voting},
    {"main/chyron.apt", HudElement::music_display},
    {"hudcomponents/trickdisplay.apt", HudElement::trick_display}, // ==== HUD Style ==== Skate 1's trick display and timer
    {"hudcomponents/timerhud.apt", HudElement::timer},
};

struct State {
    HudLayout layout;
    bool moved = false; // any element off its retail place
    std::uint64_t frame = 1;
    std::array<std::optional<std::array<float, 4>>, kHudElements> drawn{};
    std::array<std::uint64_t, kHudElements> drawn_frame{};
    HudEditorView editor;
    std::uint64_t closed_frame = 0; // the frame the editor closed
    float lift_band = 0.f; // ==== TAS HUD ==== set_hud_lift
};
State& state() { static State s; return s; }
std::size_t index(HudElement e) { return static_cast<std::size_t>(e); }

bool lower_ends_with(std::string_view text, std::string_view tail) {
    if (text.size() < tail.size()) return false;
    for (std::size_t i = 0; i < tail.size(); ++i) {
        char c = text[text.size() - tail.size() + i];
        if (c == '\\') c = '/';
        if (std::tolower(static_cast<unsigned char>(c)) != tail[i]) return false;
    }
    return true;
}

} // namespace

std::span<const HudElementInfo> hud_elements() { return kElements; }
const HudElementInfo& hud_element_info(HudElement e) { return kElements[index(e)]; }
std::optional<HudElement> hud_element_by_key(std::string_view key) {
    for (const auto& e : kElements)
        if (e.key == key) return e.id;
    return std::nullopt;
}
std::optional<HudElement> hud_element_for_movie(std::string_view source) {
    for (const auto& m : kMovies)
        if (lower_ends_with(source, m.path)) return m.element;
    return std::nullopt;
}

HudLayout hud_layout() { return state().layout; }
void set_hud_layout(const HudLayout& layout) {
    auto& s = state();
    s.layout = layout;
    for (auto& p : s.layout.at) {
        if (!std::isfinite(p.x)) p.x = 0.f;
        if (!std::isfinite(p.y)) p.y = 0.f;
        p.scale = std::isfinite(p.scale) ? std::clamp(p.scale, kHudMinScale, kHudMaxScale) : 1.f;
    }
    s.moved = s.layout != HudLayout{};
}

float hud_view_width() {
    const auto screen = apt_screen();
    return screen.width && screen.height ? 720.f * static_cast<float>(screen.width) / static_cast<float>(screen.height) : 1280.f;
}

std::array<float, 2> hud_area() {
    const float w = hud_view_width();
    if (!apt_hud_16_9() || w <= 1280.f) return {0.f, w};
    return {(w - 1280.f) * .5f, 1280.f};
}

std::array<float, 4> hud_retail_box(HudElement e) {
    const auto& info = hud_element_info(e);
    auto box = info.box;
    const float w = hud_view_width();
    const float edge = static_cast<float>(apt_hud_edge_offset());
    const auto area = hud_area();
    switch (info.side) {
    case -2: box[0] += area[0]; break;                                // a fixed distance from the left edge (of the HUD's area)
    case 2: box[0] += area[0] + area[1] - 1280.f; break;              // ... from the right edge
    case -1: box[0] += (w - 1280.f) * .5f + edge; break;              // the stage, centred; the movie adds the edge offset
    case 1: box[0] += (w - 1280.f) * .5f - edge; break;              // ... or takes it away
    default: box[0] += (w - 1280.f) * .5f; break;
    }
    return box;
}

std::array<float, 4> hud_place_box(HudElement e, const std::array<float, 4>& box, const HudPlacement& p) {
    const auto retail = hud_retail_box(e);
    const float cx = retail[0] + retail[2] * .5f, cy = retail[1] + retail[3] * .5f;
    return {cx + p.scale * (box[0] - cx) + p.x, cy + p.scale * (box[1] - cy) + p.y, box[2] * p.scale, box[3] * p.scale};
}

void place_hud_vertices(HudElement e, std::vector<render::UiVertex>& vertices, std::size_t first) {
    if (first >= vertices.size()) return;
    auto& s = state();
    const float w = hud_view_width();
    // ==== 16:9 HUD Area ==== the game's own drawing at a screen edge (the FPS counter, the controller cam) goes to the area's edge: that
    // is its retail place now (the box noted below and the placement start from it)
    if (const int side = hud_element_info(e).side; side == -2 || side == 2)
        if (const auto area = hud_area(); area[0] > 0.f) {
            const float dx = (side < 0 ? area[0] : -area[0]) * 2.f / w; // clip units
            for (std::size_t i = first; i < vertices.size(); ++i) vertices[i].position[0] += dx;
        }
    // the box it covers (what shows: alpha above 2 %); a whole-screen shape (a dimmer, a movie's empty backing) is not its box
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (std::size_t i = first; i < vertices.size(); ++i) {
        const auto& v = vertices[i];
        if (v.colour[3] <= .02f) continue;
        const float ux = (v.position[0] + 1.f) * w * .5f, uy = (v.position[1] + 1.f) * 360.f;
        x0 = std::min(x0, ux); y0 = std::min(y0, uy); x1 = std::max(x1, ux); y1 = std::max(y1, uy);
    }
    if (x1 > x0 && y1 > y0 && x1 - x0 < w * .9f && y1 - y0 < 720.f * .9f) {
        const auto i = index(e);
        if (s.drawn_frame[i] == s.frame && s.drawn[i]) { // a second movie of the element this frame (the contest and Party Play copies)
            auto& b = *s.drawn[i];
            const float bx1 = std::max(b[0] + b[2], x1), by1 = std::max(b[1] + b[3], y1);
            b[0] = std::min(b[0], x0); b[1] = std::min(b[1], y0); b[2] = bx1 - b[0]; b[3] = by1 - b[1];
        } else s.drawn[i] = std::array<float, 4>{x0, y0, x1 - x0, y1 - y0};
        s.drawn_frame[i] = s.frame;
    }
    if (const auto& p = s.layout[e]; s.moved && p != HudPlacement{}) {
        const auto retail = hud_retail_box(e);
        const float cx = retail[0] + retail[2] * .5f, cy = retail[1] + retail[3] * .5f;
        for (std::size_t i = first; i < vertices.size(); ++i) {
            auto& v = vertices[i];
            const float ux = (v.position[0] + 1.f) * w * .5f, uy = (v.position[1] + 1.f) * 360.f;
            const float px = cx + p.scale * (ux - cx) + p.x, py = cy + p.scale * (uy - cy) + p.y;
            v.position[0] = 2.f * px / w - 1.f;
            v.position[1] = py / 360.f - 1.f;
        }
        y0 = cy + p.scale * (y0 - cy) + p.y; y1 = cy + p.scale * (y1 - cy) + p.y;
    }
    // ==== TAS HUD ==== above the TAS editor: the lowest retail box (the leaderboard's, to 682) ends just over it
    if (const int side = hud_element_info(e).side; s.lift_band > 0.f && side != -2 && side != 2 && y1 > y0 && (y0 + y1) * .5f > s.lift_band) {
        const float dy = (682.f - s.lift_band + 6.f) / 360.f; // clip units
        for (std::size_t i = first; i < vertices.size(); ++i) vertices[i].position[1] -= dy;
    }
}

void set_hud_lift(float band) { state().lift_band = band; }

void hud_layout_frame() { ++state().frame; }

std::optional<HudDrawn> hud_drawn(HudElement e) {
    const auto& s = state();
    const auto i = index(e);
    if (!s.drawn[i]) return std::nullopt;
    return HudDrawn{*s.drawn[i], s.drawn_frame[i] + 1 >= s.frame};
}

const HudEditorView& hud_editor_view() { return state().editor; }
void set_hud_editor_view(HudEditorView view) {
    auto& s = state();
    if (s.editor.open && !view.open) s.closed_frame = s.frame;
    s.editor = std::move(view);
}
bool hud_editor_has_pad() {
    const auto& s = state();
    return s.editor.open || (s.closed_frame && s.frame < s.closed_frame + 12);
}

} // namespace skate3::assets
