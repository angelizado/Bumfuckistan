// HOST check: the APT recolour behind the HUD Colours mod (game.hud.set_colours); its menu rows are skate3_mods_check.
// Run with SETUP.cmd's "skate 3 files" set up (SKATE3_FILES or a parent folder); needs no window or GPU.
#include "../../viewer/examples/pause_menu_host.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace skate3;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << '\n'; }
static void texts(const assets::AptInstance& at, std::vector<std::u16string>& out) {
    if (!at.visible()) return;
    if (at.is_text() && !at.text().empty()) out.push_back(at.text());
    at.for_each_child([&](const assets::AptInstance& c) { texts(c, out); });
}
static std::string narrow(const std::u16string& s) { std::string o; for (auto c : s) o += c < 128 ? static_cast<char>(c) : '?'; return o; }
int main() {
    try {
        assets::set_apt_hud_palette({});
        viewer::host::PauseMenuOptions o;
        o.crossbar_mode = "FreePlay";
        // the game files from SETUP.cmd\'s "skate 3 files" (your ISO + TU3): db.big and the crossbar image mapped from default.xex + TU3
        o.game_big_dir = assets::find_cas_game_file("big/db.big").parent_path();
        o.mute_audio = true;
        o.boot_screens = true;
        auto host = viewer::host::PauseMenuHost::load(o);
        check(bool(host), "front end loaded");
        auto* options = host->options_screen();
        check(options != nullptr, "Game Settings screen exists");
        options->free_play = true;
        check(host->open_screen("GameSettings") || options->is_open(), "Game Settings opened");
        auto tick = [&](int n = 45) { for (int i = 0; i < n; ++i) host->update_for_test(1. / 60.); };
        auto press = [&](assets::FeInput in) { host->input(in); tick(20); };
        auto shown = [&] { std::vector<std::u16string> t; texts(options->player()->root(), t); return t; };
        auto has = [&](std::u16string_view w) { for (const auto& t : shown()) if (t.find(w) != std::u16string::npos) return true; return false; };
        tick(120);
        // Audio Settings (the second entry, with its volume sliders): the screen the recolour is checked on. The HUD Colours mod's
        // menu rows are skate3_mods_check; here the palette is set directly.
        press(assets::FeInput::down); press(assets::FeInput::select);
        tick(90);
        std::cout << "visible texts:";
        for (const auto& t : shown()) std::cout << " [" << narrow(t) << ']';
        std::cout << std::endl;
        check(has(u"Audio Settings"), "Audio Settings is open");

        // Recolour: retail render vs Red text / Cyan glow.
        std::vector<render::UiVertex> retail, tinted; std::vector<render::UiBatch> b1, b2;
        assets::set_apt_hud_palette({});
        options->render(retail, b1);
        const auto flagged = [](const std::vector<render::UiVertex>& v) { return std::count_if(v.begin(), v.end(), [](const auto& x) { return x.texture != 0xffffffffu && (x.texture & render::ui_recolour); }); };
        check(flagged(retail) == 0, "Retail draws exactly as before (no recolour flags)");
        assets::set_apt_hud_palette({0xFF2D2D, 0x2EF2FF, 10}); // Red text, Cyan glow (the HUD Colours mod's swatches)
        options->render(tinted, b2);
        check(retail.size() == tinted.size(), "recolouring keeps the geometry");
        // ui.frag on a white texel (font atlases): the vertex colour hue-swapped by the flags; untextured is done on the CPU.
        const auto shown_colour = [](const render::UiVertex& v) {
            std::array<float, 3> c{v.colour[0], v.colour[1], v.colour[2]};
            if (v.texture != 0xffffffffu && (v.texture & render::ui_recolour)) render::recolour_ui_colour(c.data(), v.texture & render::ui_recolour_mask);
            return c;
        };
        const auto hex = [](const float* c) { char t[8]; std::snprintf(t, sizeof t, "%02X%02X%02X", int(c[0] * 255 + .5f), int(c[1] * 255 + .5f), int(c[2] * 255 + .5f)); return std::string(t); };
        std::map<std::string, std::set<std::string>> mapping; // retail colour -> what it is drawn as now
        for (std::size_t i = 0; i < tinted.size(); ++i) { const auto c = shown_colour(tinted[i]); mapping[hex(retail[i].colour)].insert(hex(c.data())); }
        std::cout << "retail -> Red text / Cyan glow (white texel):\n";
        for (const auto& [from, to] : mapping) { std::cout << "  " << from << " ->"; for (const auto& t : to) std::cout << ' ' << t; std::cout << '\n'; }
        const auto all_to = [&](const char* from, auto&& ok) { auto it = mapping.find(from); if (it == mapping.end()) return false; for (const auto& t : it->second) { const auto v = std::stoul(t, nullptr, 16); if (!ok((v >> 16) & 255u, (v >> 8) & 255u, v & 255u)) return false; } return true; };
        // red hue, keeping retail's light / dark and muted / vivid structure (unselected 385570 is a muted blue -> muted red)
        const auto reddish = [](unsigned r, unsigned g, unsigned b) { return r > g + 40 && r > b + 40 && (g > b ? g - b : b - g) < 12; };
        check(all_to("385570", reddish), "unselected item text (retail 385570) turns red");
        check(all_to("70BBFF", [](unsigned r, unsigned g, unsigned b) { return r > g + 60 && r > b + 60; }), "the selected item (retail 70BBFF) turns light red");
        check(all_to("0F4670", reddish) && all_to("37A5FF", reddish), "values (retail 0F4670 / 37A5FF) turn red");
        // the slider's segments (mNotchHolder: Audio Settings, Edit Skater's Trucks / Wheels) take the glow swatch (user, 2026-11-30: "this
        // needs its color changing"): the filled blue (retail 22435C) turns a dark cyan, keeping its light / dark
        check(all_to("22435C", [](unsigned r, unsigned g, unsigned b) { return g > r + 40 && b > r + 40 && g < 0x80 && b < 0x80; }),
              "slider segments (retail 22435C) turn a dark cyan");
        check(all_to("00CBFF", [](unsigned r, unsigned g, unsigned b) { return b > 200 && g > 200 && r < 80; }), "the outer glow (retail 00CBFF) turns cyan");
        check(all_to("C0B69E", reddish), "the cream title text turns red");
        check(all_to("212121", [](unsigned r, unsigned g, unsigned b) { return r == 0x21 && g == 0x21 && b == 0x21; }), "dark button-help text keeps its colour");
        check(!mapping.contains("555555") || all_to("555555", [](unsigned r, unsigned g, unsigned b) { return r == 0x55 && g == 0x55 && b == 0x55; }), "disabled grey text keeps its grey");
        check(all_to("FEEAC0", [](unsigned r, unsigned g, unsigned b) { return r == 0xFE && g == 0xEA && b == 0xC0; }), "the cream panel keeps its colour");

        // Video Settings (rows with options): the arrows either side of a value (mArrowleft / mArrowright) are authored bitmaps, not
        // font text, so they take the glow swatch like the glow around them.
        press(assets::FeInput::back);
        tick(60);
        press(assets::FeInput::down);
        press(assets::FeInput::select);
        tick(90);
        std::set<std::uint32_t> arrow_slots;
        assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& drawn) {
            if (drawn.text || drawn.glow || drawn.texture == 0xffffffffu) return;
            for (const auto* at = drawn.instance; at; at = at->parent())
                if (at->name() == "mArrowleft" || at->name() == "mArrowright") { arrow_slots.insert(drawn.texture); break; }
        });
        std::vector<render::UiVertex> arrows_retail, arrows_tinted; std::vector<render::UiBatch> ab1, ab2;
        assets::set_apt_hud_palette({});
        options->render(arrows_retail, ab1);
        assets::set_apt_draw_trace({});
        check(!arrow_slots.empty(), "Video Settings draws the option arrows");
        assets::set_apt_hud_palette({0xFFFFFF, 0xFF2D2D, 0}); // glow strength 0: the arrows are art, not the halo, so they stay visible
        options->render(arrows_tinted, ab2);
        check(arrows_retail.size() == arrows_tinted.size(), "the arrows' palette keeps the draw geometry");
        {
            const auto glow_flags = render::ui_recolour | render::ui_recolour_glow | render::ui_recolour_always;
            bool arrow_tinted = false, arrow_opacity_kept = true, arrow_retail_flagged = false;
            for (std::size_t i = 0; i < arrows_retail.size(); ++i) {
                if (!arrow_slots.contains(arrows_retail[i].texture)) continue;
                arrow_retail_flagged |= (arrows_retail[i].texture & render::ui_recolour) != 0;
                arrow_tinted |= (arrows_tinted[i].texture & render::ui_recolour_mask) == glow_flags;
                arrow_opacity_kept &= arrows_tinted[i].colour[3] == arrows_retail[i].colour[3];
            }
            check(!arrow_retail_flagged, "Retail leaves the option arrows as authored");
            check(arrow_tinted && arrow_opacity_kept, "the option arrows use the glow swatch at authored opacity");
        }
        assets::set_apt_hud_palette({});
        auto* title = host->boot_screen(true);
        check(title != nullptr, "Press Start movie loaded");
        title->open();
        for (int i = 0; i < 300 && !title->ready(); ++i) title->update(1. / 60.);
        title->send_state(1);
        for (int i = 0; i < 90; ++i) title->update(1. / 60.);
        retail.clear();
        tinted.clear();
        b1.clear();
        b2.clear();
        assets::set_apt_hud_palette({});
        title->render(retail, b1);
        assets::set_apt_hud_palette({0xFFFFFF, 0xFF2D2D, 3});
        title->render(tinted, b2);
        check(!retail.empty() && retail.size() == tinted.size(), "Press Start draws with both palettes");
        check(std::equal(retail.begin(), retail.end(), tinted.begin(), [](const auto& a, const auto& b) {
            return a.texture == b.texture && std::equal(std::begin(a.colour), std::end(a.colour), std::begin(b.colour));
        }), "Press Start artwork and text keep the same colours with red glow and reduced strength");
        auto* hud = host->trick_display_screen();
        check(hud != nullptr, "Trick Display movie loaded");
        assets::TrickDisplayInput input;
        input.available = true;
        input.sequence_score = 3925;
        input.sequence_timer = 8;
        input.line_score = 3925;
        input.line_time = 1.f;
        input.line_capacity = 6.f;
        input.multiplier = 3.f;
        input.clean = true;
        input.localized_trick_name = "360 Flip";
        input.stance = {false, true, false, false}; // FAKIE (UpdateStance: A=0 B=1 C=0)
        input.context_tricks = {assets::AptValue::of(1), assets::AptValue::of(true),
                                 assets::AptValue::of("#Manual Distance 124.9 ft")};
        hud->publish(input, {.new_trick = true, .context_changed = true});
        for (int i = 0; i < 180; ++i) {
            input.line_time = 1.f + i / 60.f;
            input.line_score = 3925 + i;
            hud->publish(input);
            hud->update(1. / 60.);
        }

        std::set<std::uint32_t> badge_face, badge_timer, badge_halo, metric_backing, stance_word;
        assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& drawn) {
            if (drawn.text || drawn.texture == 0xffffffffu) return;
            for (const auto* at = drawn.instance; at; at = at->parent()) {
                if (at->name() == "mcSwitch" && !drawn.glow) stance_word.insert(drawn.texture);
                if (at->character_id() == 82 && at->parent() && at->parent()->name() == "dmo1_mc")
                    metric_backing.insert(drawn.texture);
                if (at->name() == "multiBG_mc") badge_face.insert(drawn.texture);
                if (at->name() == "multiTimer_mc") badge_timer.insert(drawn.texture);
                if (at->name() == "mGlow" && at->parent() && at->parent()->name() == "multiplier_mc")
                    badge_halo.insert(drawn.texture);
            }
        });
        retail.clear();
        tinted.clear();
        b1.clear();
        b2.clear();
        assets::set_apt_hud_palette({});
        hud->render(retail, b1);
        assets::set_apt_draw_trace({});
        check(!badge_face.empty() && !badge_timer.empty() && !badge_halo.empty(), "x3 face, timer and halo all draw");
        assets::set_apt_hud_palette({0xFFFFFF, 0xFF2D2D, 0});
        hud->render(tinted, b2);
        check(retail.size() == tinted.size(), "x3 palette preserves the draw geometry");
        bool face_tinted = false, timer_tinted = false, halo_hidden = false, badge_opacity_preserved = true;
        bool metric_tinted = false, metric_opacity_preserved = true;
        bool stance_tinted = false, stance_opacity_preserved = true;
        const auto glow_flags = render::ui_recolour | render::ui_recolour_glow | render::ui_recolour_always;
        for (std::size_t i = 0; i < retail.size(); ++i) {
            const auto slot = retail[i].texture;
            if (slot == 0xffffffffu) continue;
            if (stance_word.contains(slot) && !badge_face.contains(slot) && !badge_timer.contains(slot) && !badge_halo.contains(slot)) {
                stance_tinted |= (tinted[i].texture & render::ui_recolour_mask) == glow_flags;
                stance_opacity_preserved &= tinted[i].colour[3] == retail[i].colour[3];
            }
            const bool uses_glow = (tinted[i].texture & render::ui_recolour_mask) == glow_flags;
            if ((badge_face.contains(slot) || badge_timer.contains(slot)) && !badge_halo.contains(slot)) {
                badge_opacity_preserved &= uses_glow && tinted[i].colour[3] == retail[i].colour[3];
                face_tinted |= badge_face.contains(slot);
                timer_tinted |= badge_timer.contains(slot);
            }
            if (badge_halo.contains(slot) && !badge_face.contains(slot) && !badge_timer.contains(slot))
                halo_hidden |= uses_glow && retail[i].colour[3] > 0.f && tinted[i].colour[3] == 0.f;
            if (metric_backing.contains(slot)) {
                metric_tinted |= uses_glow;
                metric_opacity_preserved &= tinted[i].colour[3] == retail[i].colour[3];
            }
        }
        check(face_tinted && timer_tinted && badge_opacity_preserved, "x3 face and timer use glow colour at authored opacity");
        check(halo_hidden, "zero glow strength hides the x3 halo");
        check(metric_tinted && metric_opacity_preserved, "Manual Distance backing takes the glow swatch at authored opacity");
        check(!stance_word.empty(), "FAKIE draws its word");
        check(stance_tinted && stance_opacity_preserved, "the SWITCH / FAKIE word takes the glow swatch at authored opacity");
        // The movie's own UpdateStance, fed what the score feed publishes (tools/deck_viewer/score_feed.hpp: {switch, fakie, -, -}):
        // (1,0) is SWITCH, (0,1) is FAKIE, and (1,1) / (0,0) show nothing. Each word is its own art.
        const auto stance_art = [&](std::array<bool, 4> stance) {
            input.stance = stance;
            hud->publish(input);
            for (int i = 0; i < 40; ++i) hud->update(1. / 60.);
            std::set<std::uint32_t> slots;
            assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& drawn) {
                if (drawn.text || drawn.texture == 0xffffffffu) return;
                for (const auto* at = drawn.instance; at; at = at->parent())
                    if (at->name() == "mcSwitch") { slots.insert(drawn.texture); break; }
            });
            std::vector<render::UiVertex> v; std::vector<render::UiBatch> b;
            hud->render(v, b);
            assets::set_apt_draw_trace({});
            return slots;
        };
        const auto switch_art = stance_art({true, false, false, false});
        const auto fakie_art = stance_art({false, true, false, false});
        check(!switch_art.empty() && !fakie_art.empty() && switch_art != fakie_art, "riding switch shows SWITCH and riding fakie shows FAKIE, each its own art");
        check(stance_art({true, true, false, false}).empty() && stance_art({false, false, false, false}).empty(),
              "both flags (or none) show no stance word");

        // ==== theme movies ==== (2026-12-06, the Party Play leaderboard with the glow on Red: "some ui elements missing from recolor,
        // mostly the online shi"): the leaderboard's blue frame and panel (mHolder / mBacker bitmaps) take the glow swatch as a blue-only
        // swap (no `always`: the yellow turn marker and the rows' team tint keep theirs); its text keeps the text swatch's rule.
        if (auto* board = host->hud_leaderboard_screen()) {
            assets::HudLeaderboardScreen::Data data;
            data.count = 1; data.title = "#Fun Track"; data.variant = "Session Spot";
            assets::HudLeaderboardScreen::Row me; me.name = "#S4M"; me.rank = 1; me.highlight = true; me.turn = true;
            data.rows = {me};
            board->set(data); board->show(true);
            for (int i = 0; i < 120; ++i) board->update(1. / 60.);
            std::set<std::uint32_t> frame_art, turn_art;
            assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& drawn) {
                if (drawn.text || drawn.texture == 0xffffffffu) return;
                for (const auto* at = drawn.instance; at; at = at->parent()) {
                    if (at->name() == "mHolder" || at->name() == "mBacker") { frame_art.insert(drawn.texture); break; }
                    if (at->name() == "mTurn") { turn_art.insert(drawn.texture); break; }
                }
            });
            std::vector<render::UiVertex> board_retail, board_red, board_text_only; std::vector<render::UiBatch> bb;
            assets::set_apt_hud_palette({});
            board->render(board_retail, bb);
            assets::set_apt_draw_trace({});
            assets::set_apt_hud_palette({0xFFFFFF, 0xFF2D2D, 10}); // White text, Red glow (the user's screenshot)
            board->render(board_red, bb);
            assets::set_apt_hud_palette({0xFF2D2D, -1, 10});       // the text alone: the frame stays retail
            board->render(board_text_only, bb);
            check(!frame_art.empty() && board_retail.size() == board_red.size() && board_retail.size() == board_text_only.size(),
                  "the party leaderboard draws its frame, the same geometry in every palette");
            const auto theme_flags = render::ui_recolour | render::ui_recolour_glow;
            const auto text_flags = render::ui_recolour | render::ui_recolour_text;
            bool frame_themed = true, frame_retail = true, turn_kept = true, text_kept = false;
            for (std::size_t i = 0; i < board_retail.size(); ++i) {
                const auto slot = board_retail[i].texture;
                if (slot == 0xffffffffu) continue;
                if (frame_art.contains(slot)) {
                    frame_themed &= (board_red[i].texture & render::ui_recolour_mask) == theme_flags;
                    frame_retail &= (board_text_only[i].texture & render::ui_recolour_mask) == 0u;
                }
                if (turn_art.contains(slot) && !frame_art.contains(slot)) {
                    std::array<float, 3> c{board_red[i].colour[0], board_red[i].colour[1], board_red[i].colour[2]};
                    render::recolour_ui_colour(c.data(), board_red[i].texture & render::ui_recolour_mask);
                    turn_kept &= c[0] == board_red[i].colour[0] && c[1] == board_red[i].colour[1] && c[2] == board_red[i].colour[2];
                }
                if (!frame_art.contains(slot) && (board_red[i].texture & render::ui_recolour_mask) == text_flags) text_kept = true;
            }
            check(frame_themed, "the leaderboard's blue frame and panel take the glow swatch (blue-only swap)");
            check(frame_retail, "with the glow at Retail the frame keeps its retail blue");
            check(turn_kept, "the yellow turn marker keeps its colour");
            check(text_kept, "the leaderboard's text keeps the text swatch's rule");
            // a blue texel through the theme flags turns red; a yellow one stays yellow
            assets::set_apt_hud_palette({0xFFFFFF, 0xFF2D2D, 10});
            std::array<float, 3> blue{0x13 / 255.f, 0x2D / 255.f, 0x4A / 255.f}, yellow{0xF3 / 255.f, 0xD9 / 255.f, 0x5C / 255.f};
            render::recolour_ui_colour(blue.data(), theme_flags);
            const auto yellow_before = yellow;
            render::recolour_ui_colour(yellow.data(), theme_flags);
            check(blue[0] > blue[1] + .1f && blue[0] > blue[2] + .1f && yellow == yellow_before, "theme swap: the panel blue 132D4A turns red, yellow stays");
            board->show(false);

            // ==== theme movies ==== the now-playing card (main/chyron; user, 2026-12-08: "make the music player recolor too properly"):
            // its navy panel and light-blue rim take the glow swatch as the same blue-only swap (the tan EA logo keeps its colour by
            // the swap's own rule); with the glow at Retail nothing changes
            {
                host->show_now_playing(u"#Song", u"#Artist", u"#Album");
                std::vector<render::UiVertex> cv; std::vector<render::UiBatch> cb;
                for (int i = 0; i < 90; ++i) { cv.clear(); cb.clear(); host->now_playing_frame_for_test(1. / 60., cv, cb); }
                std::set<std::uint32_t> card_art;
                const auto card_with = [&](const assets::AptHudPalette& p, bool trace) {
                    assets::set_apt_hud_palette(p);
                    if (trace) assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& drawn) { if (!drawn.text && drawn.texture != 0xffffffffu) card_art.insert(drawn.texture); });
                    cv.clear(); cb.clear(); host->now_playing_frame_for_test(0., cv, cb);
                    assets::set_apt_draw_trace({});
                    return cv;
                };
                const auto card_retail = card_with({}, true);
                const auto card_red = card_with({0xFFFFFF, 0xFF2D2D, 10}, false);
                bool themed = !card_art.empty() && card_retail.size() == card_red.size(), retail_kept = true;
                for (std::size_t i = 0; themed && i < card_retail.size(); ++i) {
                    if (!card_art.contains(card_retail[i].texture)) continue;
                    themed = (card_red[i].texture & render::ui_recolour_mask) == theme_flags;
                    retail_kept &= (card_retail[i].texture & render::ui_recolour_mask) == 0u;
                }
                check(themed, "the now-playing card's artwork takes the glow swatch (blue-only swap)");
                check(retail_kept, "with the glow at Retail the card keeps its retail colours");
                assets::set_apt_hud_palette({});
            }

            // ==== online name colour boxes ==== (HUD Colours > Online Name Colour Boxes) online, each slot's colour box beside its name:
            // Player 2 (slot 1) green, Player 3 (slot 2) transparent, Player 1 the game's colour; Party Play keeps the game's colours
            assets::HudLeaderboardScreen::Data online;
            online.layout = 11; online.party_play = false; online.online = true; online.title = "ID_FREESKATE_LOBBY";
            for (int i = 0; i < 3; ++i) {
                assets::HudLeaderboardScreen::Row r;
                r.name = "#Player " + std::to_string(i + 1); r.rank = i + 1; r.value = 1; r.index = i; r.highlight = i == 0;
                online.rows.push_back(r);
            }
            online.count = 3;
            board->set(online); board->show(true);
            for (int i = 0; i < 120; ++i) board->update(1. / 60.);
            const auto boxes = [&] { // each row's box (player_N.tintBox): N -> its colour as drawn, alpha 0 rows left out
                std::map<std::string, std::array<float, 4>> out;
                assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& drawn) {
                    if (drawn.text) return;
                    for (const auto* at = drawn.instance; at; at = at->parent())
                        if (at->name() == "tintBox" && at->parent()) { out[at->parent()->name()] = {drawn.rgba[0], drawn.rgba[1], drawn.rgba[2], drawn.rgba[3]}; break; }
                });
                std::vector<render::UiVertex> v; std::vector<render::UiBatch> b;
                board->render(v, b);
                assets::set_apt_draw_trace({});
                return out;
            };
            assets::set_apt_hud_palette({});
            const auto retail_boxes = boxes();
            assets::AptHudPalette picked;
            picked.name_boxes[1] = 0x00FF00;
            picked.name_boxes[2] = assets::AptHudPalette::box_transparent;
            assets::set_apt_hud_palette(picked);
            const auto picked_boxes = boxes();
            const auto green = [](const std::array<float, 4>& c) { return c[0] < .01f && c[1] > .99f && c[2] < .01f; };
            check(retail_boxes.size() == 3 && retail_boxes.contains("player_1") && !green(retail_boxes.at("player_1")),
                  "the online leaderboard draws a colour box for each of its three players");
            check(picked_boxes.contains("player_1") && green(picked_boxes.at("player_1")), "Player 2's box takes the green picked for slot 2");
            check(!picked_boxes.contains("player_2"), "Player 3's box is transparent: not drawn");
            check(picked_boxes.contains("player_0") && picked_boxes.at("player_0") == retail_boxes.at("player_0"), "Player 1 (Retail) keeps the game's colour");
            online.party_play = true;
            board->set(online);
            for (int i = 0; i < 30; ++i) board->update(1. / 60.);
            const auto party_boxes = boxes();
            check(party_boxes.contains("player_1") && !green(party_boxes.at("player_1")) && party_boxes.contains("player_2"),
                  "Party Play keeps the game's colours");
            // ==== Death Race ==== TU3's race board (RankNameTime 4) of eight, the last racer first: a finisher its time, a racing leader
            // "--", the others their gap with its sign, a level racer the "leader" words; a row for every racer
            assets::HudLeaderboardScreen::Data race;
            race.layout = 4; race.online = true; race.title = "#Race"; race.count = 8;
            for (int i = 0; i < 8; ++i) {
                assets::HudLeaderboardScreen::Row r;
                r.name = "#Racer " + std::to_string(i); r.index = i; r.rank = 8 - i; r.fvalue2 = i == 7 || i == 6 ? 0. : 3.5 * (7 - i);
                race.rows.push_back(r);
            }
            const auto texts = [&] { // the drawn texts by row clip
                board->set(race);
                for (int i = 0; i < 60; ++i) board->update(1. / 60.);
                std::map<std::string, std::set<std::u16string>> out;
                assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& drawn) {
                    if (!drawn.text) return;
                    for (const auto* at = drawn.instance; at; at = at->parent())
                        if (at->name().starts_with("player_")) { out[at->name()].insert(drawn.instance->text()); break; }
                });
                std::vector<render::UiVertex> v; std::vector<render::UiBatch> b;
                board->render(v, b);
                assets::set_apt_draw_trace({});
                return out;
            };
            auto race_shown = texts();
            for (const auto& [row, drawn] : race_shown) {
                std::cout << row << ':';
                for (const auto& text : drawn) { std::cout << " ["; for (const auto ch : text) std::cout << static_cast<char>(ch); std::cout << ']'; }
                std::cout << '\n';
            }
            check(race_shown.size() == 8, "the race board draws a row for each of eight racers");
            check(race_shown["player_0"].contains(u"Racer 7") && race_shown["player_0"].contains(u"--"), "the racing leader's row shows --");
            check(race_shown["player_2"].contains(u"+07.00") && race_shown["player_7"].contains(u"+24.50"), "the others show their gap to the leader");
            race.rows[7].flag = true; race.rows[7].fvalue2 = 68.25; // the leader finished
            race_shown = texts();
            check(race_shown["player_0"].contains(u"1:08.25"), "a finished racer's row shows the race time");
            board->show(false);
        }
        assets::set_apt_hud_palette({});
        std::cout << "PASS hud colour check\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        assets::set_apt_hud_palette({});
        return 1;
    }
}
