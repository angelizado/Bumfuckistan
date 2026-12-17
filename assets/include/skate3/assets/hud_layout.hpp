// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== Movable HUD ==== (the Movable HUD mod, modding/src/builtin_mods.cpp; research/modding/MOVABLE_HUD.md)
// User, 2026-12-07: "movable ui elements / you should have a everthing that shows up when a normal gameplay so score could display trick
// anylyser basically anything thats on screen when in normal gameplay in any gamemode". The elements below are the ones the user picked
// from the photo board (ce-new-mods notes): the trick display as one block; not the KILLED IT / OWNED crests, the photo viewfinder or the
// Spot Battle banner (they stay where the game puts them).
//
// Each element is moved and sized as a whole: the vertices it draws (a retail HUD movie, AptPlayer::render; or the game's own drawing:
// the FPS counter, the save icon, the controller cam) are moved in screen space after they are made, so the movies' own layout (their
// edge offsets, scripted slides) is kept and only the result moves. Positions are UI units: a 720-line screen, as wide as the image
// (1280 at 16:9). Off / every element at its retail place: nothing changes.
#include "skate3/render/ui.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

enum class HudElement : std::uint8_t {
    trick_display,   // hud2/trickdisplay2: trick names, score + multiplier ring, the stance tag (one block, user)
    trick_analyser,  // hud2/trickanalyser (On Screen Help)
    manual_meter,    // hud2/manualmeter (On Screen Help)
    timer,           // hud2/hudtimer (challenges, Party Play, online; not the demo recording marker)
    score_to_beat,   // hud2/dpo
    leaderboard,     // hud2/leaderboardhud (standings, 1-Up / S.K.A.T.E. letters)
    countdown,       // hud2/hudcountdown (3-2-1-GO)
    centre_messages, // hud2/hudcentral
    skate_column,    // hud2/hudabd (S.K.A.T.E.'s trick column)
    hom_score,       // hud2/homscoring (Hall of Meat's bail score)
    event_log,       // hud2/hud_online_eventlog2 (online: joins, leaves, chat)
    voting,          // hud2/hudonlinevoting (online: the vote on a run)
    fps_counter,     // the game's FPS counter (pause_menu_host.hpp render_fps_counter)
    save_icon,       // controls/autosave in its corner (not the centred one over Edit Skater)
    controller_cam,  // the controller cam (replays and videos)
    music_display,   // main/chyron: the now-playing card (a new song; user, 2026-12-07: "you missed the music display for movability")
};
inline constexpr std::size_t kHudElements = 16;

struct HudElementInfo {
    HudElement id;
    std::string_view key, name;
    // Where the retail game draws it at 16:9 (x, y, width, height in UI units), measured on the photo board's captures; the editor's box
    // for an element that has not been drawn yet this session (a drawn element uses what it drew).
    std::array<float, 4> box;
    // How it sits on a screen that is not 16:9: 0 = on the stage, centred; -1 / +1 = a movie that keeps it at the left / right edge
    // (apt_hud_edge_offset); -2 / +2 = the game's own drawing, a fixed distance from the left / right screen edge.
    int side;
    // The box was measured on a capture: the editor's box is at least it (an element shows only part of itself at times: the trick
    // display with only its stance tag). Not measured (INFERRED): the editor's box is what it drew, once it has.
    bool measured;
};
std::span<const HudElementInfo> hud_elements();
const HudElementInfo& hud_element_info(HudElement);
std::optional<HudElement> hud_element_by_key(std::string_view key);
// A retail HUD movie's element, by its .apt path (AptPlayer::render); nullopt for every other movie.
std::optional<HudElement> hud_element_for_movie(std::string_view source);

struct HudPlacement {
    float x = 0.f, y = 0.f; // moved by, UI units
    float scale = 1.f;      // about the centre of its retail box
    bool operator==(const HudPlacement&) const = default;
};
struct HudLayout {
    std::array<HudPlacement, kHudElements> at{};
    HudPlacement& operator[](HudElement e) { return at[static_cast<std::size_t>(e)]; }
    const HudPlacement& operator[](HudElement e) const { return at[static_cast<std::size_t>(e)]; }
    bool operator==(const HudLayout&) const = default;
};
inline constexpr float kHudMinScale = 0.4f, kHudMaxScale = 2.5f;
HudLayout hud_layout();
void set_hud_layout(const HudLayout&); // the mod's (all at retail: the mod off)

float hud_view_width(); // the UI's width at a height of 720 (apt_screen's aspect): 1280 at 16:9
// ==== 16:9 HUD Area ==== the part of the screen the HUD is laid out in, UI units {left, width}: the whole screen, or with the 16:9 HUD
// Area on (apt_hud_16_9) and a screen wider than 16:9 the centred 16:9 frame. The game's own drawing that keeps to a screen edge (the
// FPS counter, the controller cam: side -2 / +2) keeps to the area's edge instead (place_hud_vertices moves it there).
std::array<float, 2> hud_area();
std::array<float, 4> hud_retail_box(HudElement);                          // its 16:9 box on this screen
std::array<float, 4> hud_place_box(HudElement, const std::array<float, 4>& box, const HudPlacement&); // a box as the placement moves it

// Moves vertices [first, end) (clip space) by the element's placement, and notes the box they cover (before placement) for the editor.
void place_hud_vertices(HudElement, std::vector<render::UiVertex>& vertices, std::size_t first);
// ==== TAS HUD ==== (user, 2026-12-16: "i still dont got the skate 3 party play UI when i change inputs") the TAS editor covers the
// screen from `band` down (UI units, 720 high; 0: nothing covered): until set again, a placed element whose centre is below it is drawn
// the same height higher (all of them alike, so the lower HUD keeps its own layout above the editor). The screen-edge drawing (the FPS
// counter, the controller cam) is not moved.
void set_hud_lift(float band);
// The host, once a frame before it draws the HUD: a new frame of drawn boxes.
void hud_layout_frame();
struct HudDrawn {
    std::array<float, 4> box; // UI units, before placement
    bool now = false;         // drawn in the last frame
};
std::optional<HudDrawn> hud_drawn(HudElement); // nullopt: not drawn since the game started

// ==== the layout editor ==== (the mod's Edit Layout): what the host draws over the held game, and the game holds itself while it is open
struct HudEditorBox {
    std::array<float, 4> box; // UI units, as placed
    std::string name;
    bool selected = false, drawn = false; // drawn: the element is on screen now
};
struct HudEditorView {
    bool open = false;
    std::vector<HudEditorBox> boxes;
    std::string title, detail, help;
    std::optional<float> guide_x, guide_y; // a snap line in use: a vertical line at x, a horizontal one at y (UI units)
    std::optional<std::array<float, 2>> area; // ==== 16:9 HUD Area ==== {left, right}: the HUD's area, when it is not the whole screen
};
const HudEditorView& hud_editor_view();
void set_hud_editor_view(HudEditorView);
// The editor has the pad: open, or closed less than 12 frames ago (the A / B that closed it, still held, does not reach the skater or
// open the pause menu).
bool hud_editor_has_pad();

} // namespace skate3::assets
