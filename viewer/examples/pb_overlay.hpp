#pragma once
// ==== PB Leaderboard ==== (HOST, Community Edition; user, 2026-12-11: "want a PB leaderboard, so basically it shows a list of all the
// scores youve got on that session, design the UI so its kinda like a transparent overaly that pops up when you press tab, if someone
// saves a demo run while on this map it will show the demo file and allow you to click it to view the run ... when your in the
// leaderboard lock the player controls and have up and down both dpad and analog stick control the selection have the selection be a
// colored outline like the mods page and press b or esc to exit")
//
// A see-through panel over the game in the Mods list's dress (pause_menu_host.hpp render_mod_list: the Futura menu font, the lit row's
// blue halo, the thin lit frame with breaks round the highlighted card, Edit Skater's inset cards with the UI grain, the game's button
// pictures). Two lists:
//   runs      one session's runs (a challenge on a map, pb_book.hpp), the best first: the place, the score, who skated it and when, and
//             a Demo tag on a run a demo was saved of. A on such a run plays the demo (main.cpp: in the Replay Editor over this game
//             when it is this map's and has its recorded frames, else by loading it, after a question).
//   sessions  every session with a run, the one played last first: its title, game, map, PB, runs and demos. A opens its runs.
// Y switches between the two (the runs of the session being played, else of the highlighted one). B / Esc closes (the runs of a
// session opened from the sessions list go back to it first). Up / down: the D-pad and the left stick (the front end's repeat), the
// arrow keys, the mouse wheel; the mouse highlights and clicks. The host (PauseMenuHost) feeds the pad; main.cpp keeps the pad from
// the skater while it is open.

#include "pb_book.hpp"

#include "skate3/assets/apt_renderer.hpp"
#include "skate3/render/ui.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::viewer::host {

// ---- the Mods list's drawing as a kit (pause_menu_host.hpp render_mod_list's helpers, the same numbers): 720-high UI units, `width`
// wide; HUD Colours: text the text swatch, the halo / frame / arrows the glow swatch (strength scales them).
struct CeListKit {
    using Rgba = std::array<float, 4>;
    static constexpr std::uint32_t none = std::numeric_limits<std::uint32_t>::max();
    std::vector<render::UiVertex>& v;
    std::vector<render::UiBatch>& b;
    const assets::AptFontBinding& font;
    float width = 1280.f;
    std::optional<assets::AptTextureBinding> grain_texture; // the cards' grain (mod_icons.hpp mod_grain_texture), one texel a UI unit
    float grain_tile = 128.f;
    std::uint32_t text_flags = 0, glow_flags = 0, face_flags = 0;
    float glow_strength = 1.f;

    CeListKit(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches, const assets::AptFontBinding& f, float w)
        : v(vertices), b(batches), font(f), width(w) {
        const auto palette = assets::apt_hud_palette();
        text_flags = palette.text >= 0 ? (render::ui_recolour | render::ui_recolour_text) : 0u;
        glow_flags = palette.glow >= 0 ? (render::ui_recolour | render::ui_recolour_glow | render::ui_recolour_always) : 0u;
        glow_strength = static_cast<float>(palette.glow_strength) / 10.f;
        face_flags = text_flags;
    }
    Rgba glow_tint(Rgba c) const {
        if (glow_flags) render::recolour_ui_colour(c.data(), glow_flags);
        return c;
    }
    void to_clip(float px, float py, render::UiVertex& o) const {
        o.position[0] = 2.f * px / width - 1.f;
        o.position[1] = 2.f * py / 720.f - 1.f;
    }
    void vertex(float px, float py, const Rgba& c, std::uint32_t texture = none, float u = 0.f, float t = 0.f) {
        render::UiVertex o;
        to_clip(px, py, o);
        o.uv[0] = u;
        o.uv[1] = t;
        for (int i = 0; i < 4; ++i) o.colour[i] = c[static_cast<std::size_t>(i)];
        o.texture = texture;
        v.push_back(o);
    }
    std::uint32_t mark() const { return static_cast<std::uint32_t>(v.size()); }
    void batch(std::uint32_t first, bool wrapped = false) {
        const auto n = static_cast<std::uint32_t>(v.size()) - first;
        if (n) b.push_back({first, n, wrapped});
    }
    void quad(float x0, float y0, float x1, float y1, const Rgba& c, std::uint32_t texture = none, std::array<float, 4> uv = {0.f, 0.f, 1.f, 1.f}) {
        const auto first = mark();
        constexpr int corners[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        for (const auto& k : corners) vertex(k[0] ? x1 : x0, k[1] ? y1 : y0, c, texture, k[0] ? uv[2] : uv[0], k[1] ? uv[3] : uv[1]);
        batch(first);
    }
    void triangle(float x0, float y0, float x1, float y1, float x2, float y2, const Rgba& c) {
        const auto first = mark();
        vertex(x0, y0, c);
        vertex(x1, y1, c);
        vertex(x2, y2, c);
        batch(first);
    }
    // a rounded box's outline (clockwise from the top left corner's end), `steps` points a corner
    static std::vector<std::array<float, 2>> rounded_outline(float x0, float y0, float x1, float y1, float radius, int steps) {
        std::vector<std::array<float, 2>> outline;
        const std::array<std::array<float, 3>, 4> arcs{
            {{x1 - radius, y0 + radius, -.5f}, {x1 - radius, y1 - radius, 0.f}, {x0 + radius, y1 - radius, .5f}, {x0 + radius, y0 + radius, 1.f}}};
        for (const auto& a : arcs)
            for (int k = 0; k <= steps; ++k) {
                const float t = 3.14159265f * (a[2] + .5f * static_cast<float>(k) / static_cast<float>(steps));
                outline.push_back({a[0] + radius * std::cos(t), a[1] + radius * std::sin(t)});
            }
        return outline;
    }
    void round_box(float x0, float y0, float x1, float y1, float radius, const Rgba& c) {
        const auto outline = rounded_outline(x0, y0, x1, y1, radius, 6);
        const auto first = mark();
        const float cx = .5f * (x0 + x1), cy = .5f * (y0 + y1);
        for (std::size_t k = 0; k < outline.size(); ++k) {
            const auto& a = outline[k];
            const auto& q = outline[(k + 1) % outline.size()];
            vertex(cx, cy, c);
            vertex(a[0], a[1], c);
            vertex(q[0], q[1], c);
        }
        batch(first);
    }
    // a rounded box's outline split finely (about every 2 units), each point with its outward normal
    struct Ring { std::vector<std::array<float, 2>> points, normals; };
    static Ring ring(float x0, float y0, float x1, float y1, float radius) {
        Ring r;
        const auto outline = rounded_outline(x0, y0, x1, y1, radius, 8);
        const float cx = .5f * (x0 + x1), cy = .5f * (y0 + y1);
        for (std::size_t k = 0; k < outline.size(); ++k) {
            const auto& a = outline[k];
            const auto& q = outline[(k + 1) % outline.size()];
            const float len = std::hypot(q[0] - a[0], q[1] - a[1]);
            const int n = std::max(1, static_cast<int>(len / 2.f));
            for (int i = 0; i < n; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(n);
                r.points.push_back({a[0] + (q[0] - a[0]) * t, a[1] + (q[1] - a[1]) * t});
            }
        }
        for (const auto& p : r.points) {
            const float ix = std::clamp(p[0], x0 + radius, x1 - radius), iy = std::clamp(p[1], y0 + radius, y1 - radius);
            float nx = p[0] - ix, ny = p[1] - iy;
            const float l = std::hypot(nx, ny);
            if (l < 1e-3f) {
                nx = p[0] - cx;
                ny = p[1] - cy;
                const float l2 = std::max(std::hypot(nx, ny), 1e-3f);
                nx /= l2;
                ny /= l2;
            } else {
                nx /= l;
                ny /= l;
            }
            r.normals.push_back({nx, ny});
        }
        return r;
    }
    // The highlight frame (the Mods list's): a thin lit line round the box with breaks in it, a soft glow either side fading out.
    void highlight_frame(float x0, float y0, float x1, float y1, float radius) {
        const float w = x1 - x0, h = y1 - y0;
        const auto in_break = [&](float px, float py) {
            constexpr float half = 5.f;
            const float top_x = x0 + .62f * w, bottom_x = x0 + .22f * w, left_y = y0 + .2f * h, right_y = y0 + .68f * h;
            if (py <= y0 + .5f && std::abs(px - top_x) < half) return true;
            if (py >= y1 - .5f && std::abs(px - bottom_x) < half) return true;
            if (px <= x0 + .5f && std::abs(py - left_y) < half) return true;
            if (px >= x1 - .5f && std::abs(py - right_y) < half) return true;
            return false;
        };
        const auto r = ring(x0, y0, x1, y1, radius);
        const Rgba line = glow_tint({.44f, .74f, 1.f, 1.f}), glow = glow_tint({.12f, .55f, 1.f, 1.f});
        const auto band = [&](float from, float to, float alpha_from, float alpha_to, const Rgba& c, bool broken) {
            const auto first = mark();
            for (std::size_t k = 0; k < r.points.size(); ++k) {
                const std::size_t m = (k + 1) % r.points.size();
                const auto& p = r.points[k];
                const auto& q = r.points[m];
                if (broken && in_break(.5f * (p[0] + q[0]), .5f * (p[1] + q[1]))) continue;
                const auto& np = r.normals[k];
                const auto& nq = r.normals[m];
                const Rgba a{c[0], c[1], c[2], c[3] * alpha_from}, z{c[0], c[1], c[2], c[3] * alpha_to};
                vertex(p[0] + np[0] * from, p[1] + np[1] * from, a);
                vertex(q[0] + nq[0] * from, q[1] + nq[1] * from, a);
                vertex(q[0] + nq[0] * to, q[1] + nq[1] * to, z);
                vertex(p[0] + np[0] * from, p[1] + np[1] * from, a);
                vertex(q[0] + nq[0] * to, q[1] + nq[1] * to, z);
                vertex(p[0] + np[0] * to, p[1] + np[1] * to, z);
            }
            batch(first);
        };
        const float g = std::max(.15f, glow_strength);
        band(1.f, 9.f, .42f * g, 0.f, glow, false);
        band(-1.f, -6.f, .22f * g, 0.f, glow, false);
        band(-.9f, .9f, 1.f, 1.f, line, true);
    }
    // the UI grain over a rounded box (tiled at one texel a 720p pixel; the user's 15 % for the cards)
    void grain(float x0, float y0, float x1, float y1, float radius, float alpha) {
        if (!grain_texture) return;
        const auto outline = rounded_outline(x0, y0, x1, y1, radius, 6);
        const float cx = .5f * (x0 + x1), cy = .5f * (y0 + y1);
        const Rgba c{1.f, 1.f, 1.f, alpha};
        const auto first = mark();
        const auto put = [&](float px, float py) { vertex(px, py, c, grain_texture->slot, px / grain_tile, py / grain_tile); };
        for (std::size_t k = 0; k < outline.size(); ++k) {
            const auto& a = outline[k];
            const auto& q = outline[(k + 1) % outline.size()];
            put(cx, cy);
            put(a[0], a[1]);
            put(q[0], q[1]);
        }
        batch(first, true);
    }
    // A card as Edit Skater draws its item cards: a box set into the panel, darker towards its edges (most under the top), the grain.
    void card(float x0, float y0, float x1, float y1, float radius, const Rgba& fill) {
        round_box(x0, y0, x1, y1, radius, fill);
        const auto r = ring(x0, y0, x1, y1, radius);
        constexpr float depth = 8.f;
        const auto shade = [](const std::array<float, 2>& n) { return Rgba{0.f, 0.f, 0.f, .42f * std::clamp(1.f - .45f * n[1], .55f, 1.45f)}; };
        constexpr Rgba clear{0.f, 0.f, 0.f, 0.f};
        const auto first = mark();
        for (std::size_t k = 0; k < r.points.size(); ++k) {
            const std::size_t m = (k + 1) % r.points.size();
            const auto& p = r.points[k];
            const auto& q = r.points[m];
            const auto& np = r.normals[k];
            const auto& nq = r.normals[m];
            const Rgba sp = shade(np), sq = shade(nq);
            vertex(p[0], p[1], sp);
            vertex(q[0], q[1], sq);
            vertex(q[0] - nq[0] * depth, q[1] - nq[1] * depth, clear);
            vertex(p[0], p[1], sp);
            vertex(q[0] - nq[0] * depth, q[1] - nq[1] * depth, clear);
            vertex(p[0] - np[0] * depth, p[1] - np[1] * depth, clear);
        }
        batch(first);
        grain(x0, y0, x1, y1, radius, .15f);
    }

    // ---- text: UTF-8 in the menu font (a character the font lacks takes no room)
    static std::vector<std::uint16_t> codes(std::string_view s) {
        std::vector<std::uint16_t> out;
        for (std::size_t i = 0; i < s.size();) {
            const auto c = static_cast<unsigned char>(s[i]);
            std::uint32_t cp = c;
            std::size_t n = 1;
            if (c >= 0xF0 && i + 3 < s.size() + 0) { cp = ((c & 7u) << 18) | ((s[i + 1] & 0x3Fu) << 12) | ((s[i + 2] & 0x3Fu) << 6) | (s[i + 3] & 0x3Fu); n = 4; }
            else if (c >= 0xE0 && i + 2 < s.size()) { cp = ((c & 15u) << 12) | ((s[i + 1] & 0x3Fu) << 6) | (s[i + 2] & 0x3Fu); n = 3; }
            else if (c >= 0xC0 && i + 1 < s.size()) { cp = ((c & 31u) << 6) | (s[i + 1] & 0x3Fu); n = 2; }
            out.push_back(cp > 0xFFFF ? static_cast<std::uint16_t>('?') : static_cast<std::uint16_t>(cp));
            i += n;
        }
        return out;
    }
    float advance(std::string_view s, float size) const {
        const float sc = size / std::max(1.f, font.metrics.line_height);
        float w = 0.f;
        for (const auto ch : codes(s))
            if (const auto* g = font.metrics.mapped_glyph(ch)) w += g->advance * sc;
        return w;
    }
    void text(std::string_view s, float pen, float top, float size, const Rgba& c, bool shadow) {
        const auto& metrics = font.metrics;
        const auto& atlas = font.atlas;
        if (!atlas.width || !atlas.height) return;
        const float sc = size / std::max(1.f, metrics.line_height);
        const float baseline = top + metrics.ascent * sc;
        const auto first = mark();
        const auto chars = codes(s);
        for (int pass = shadow ? 0 : 1; pass < 2; ++pass) {
            const bool back = pass == 0;
            const float offset = back ? 1.5f : 0.f;
            float at = pen + offset;
            for (const auto ch : chars) {
                const auto* g = metrics.mapped_glyph(ch);
                if (!g) continue;
                if (g->width > 0.f && g->height > 0.f) {
                    constexpr int corners[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
                    for (const auto& k : corners) {
                        render::UiVertex o;
                        to_clip(at + g->x_offset * sc + k[0] * g->width * sc, baseline + g->y_offset * sc + offset + k[1] * g->height * sc, o);
                        o.uv[0] = (g->u + k[0] * g->width) / static_cast<float>(atlas.width);
                        o.uv[1] = (g->v + k[1] * g->height) / static_cast<float>(atlas.height);
                        o.texture = atlas.slot | (back ? 0u : face_flags);
                        if (back) { o.colour[0] = o.colour[1] = o.colour[2] = 0.f; o.colour[3] = .7f * c[3]; }
                        else for (int i = 0; i < 4; ++i) o.colour[i] = c[static_cast<std::size_t>(i)];
                        v.push_back(o);
                    }
                }
                at += g->advance * sc;
            }
        }
        batch(first);
    }
    // the game's highlighted text: its letters drawn again faint and spread wide round it (the Mods list's lit row)
    void glow_text(std::string_view s, float pen, float top, float size, const Rgba& c) {
        face_flags = glow_flags;
        constexpr float rings[4][2]{{1.5f, .13f}, {3.5f, .08f}, {6.f, .05f}, {9.f, .03f}};
        for (const auto& r : rings)
            for (int k = 0; k < 8; ++k) {
                const float a = .785398163f * static_cast<float>(k);
                text(s, pen + r[0] * std::cos(a), top + r[0] * std::sin(a), size, Rgba{c[0], c[1], c[2], r[1] * glow_strength}, false);
            }
        face_flags = text_flags;
    }
    std::string fitted(const std::string& value, float size, float room) const { // cut with "..." to the room
        if (advance(value, size) <= room) return value;
        std::string cut = value;
        while (!cut.empty() && advance(cut + "...", size) > room) {
            cut.pop_back();
            while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0) == 0x80) cut.pop_back(); // a whole UTF-8 character
            if (!cut.empty() && static_cast<unsigned char>(cut.back()) >= 0xC0) cut.pop_back();
        }
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();
        return cut + "...";
    }
    // words to `lines` lines of `room` (the last one cut with "..." when the rest does not fit)
    std::vector<std::string> wrapped(const std::string& value, float size, float room, int lines) const {
        std::vector<std::string> out;
        std::string line;
        std::size_t i = 0;
        while (i < value.size()) {
            std::size_t j = value.find(' ', i);
            if (j == std::string::npos) j = value.size();
            const std::string word = value.substr(i, j - i);
            const std::string longer = line.empty() ? word : line + " " + word;
            if (!line.empty() && advance(longer, size) > room) {
                if (static_cast<int>(out.size()) + 1 == lines) {
                    out.push_back(fitted(line + " " + value.substr(i), size, room));
                    return out;
                }
                out.push_back(line);
                line = word;
            } else line = longer;
            i = j + 1;
        }
        if (!line.empty() && static_cast<int>(out.size()) < lines) out.push_back(fitted(line, size, room));
        return out;
    }
};

// ---- the overlay
class PbOverlay {
public:
    enum class Action { up, down, accept, back, switch_view, remove };
    struct Links {
        std::function<std::string()> session; // the session being played now ("" = none)
        // ==== delete ==== the demos of runs just deleted (the book is saved): the host deletes an auto-saved PB demo nothing uses now
        std::function<void(const std::vector<std::string>& demos)> demos_removed;
        // A run's demo to watch. "" = done (the editor opens on it, or the game loads it); "?text" = ask first (A again with `confirmed`
        // plays it); "!text" = a message (it cannot be played here).
        std::function<std::string(const std::filesystem::path&, bool confirmed)> view_demo;
        std::function<void(const char* cue)> sound; // an FE sound cue ("FE_SOUND_CORE_NAV_UP" ...)
    };
    // A button picture for a letter ("A", "B", "Y"): the binding and its drawn pixels' uv box; nullopt: a flat disc is drawn.
    using ButtonPicture = std::function<std::optional<std::pair<assets::AptTextureBinding, std::array<float, 4>>>(std::string_view letter)>;

    Links links;
    bool trace = false; // PB_OVERLAY lines in the log

    bool is_open() const { return open_; }
    // The runs of the session being played (or of `key`); none: every session.
    void open(std::string key = {}) {
        if (key.empty() && links.session) key = links.session();
        open_ = true;
        question_.clear();
        asking_delete_ = false;
        message_.clear();
        if (!key.empty()) show_runs(key, false);
        else show_sessions();
        if (links.sound) links.sound("FE_SOUND_CORE_A_BUTTON");
        log("open " + std::string(sessions_view_ ? "sessions" : "runs of " + key));
    }
    void open_sessions() {
        open_ = true;
        question_.clear();
        asking_delete_ = false;
        message_.clear();
        show_sessions();
        if (links.sound) links.sound("FE_SOUND_CORE_A_BUTTON");
        log("open sessions");
    }
    void close() {
        if (!open_) return;
        open_ = false;
        question_.clear();
        asking_delete_ = false;
        layout_ = {};
        if (links.sound) links.sound("FE_SOUND_CORE_B_BUTTON");
        log("closed");
    }
    void toggle() { if (open_) close(); else open(); }

    void input(Action a) {
        if (!open_) return;
        if (!question_.empty()) { // the question: A plays it (or deletes), B leaves it
            if (a == Action::accept) {
                question_.clear();
                if (asking_delete_) { asking_delete_ = false; remove_now(); return; }
                const auto file = question_file_;
                play(file, true);
            } else if (a == Action::back) {
                asking_delete_ = false;
                question_.clear();
                if (links.sound) links.sound("FE_SOUND_CORE_B_BUTTON");
            }
            return;
        }
        const int count = static_cast<int>(sessions_view_ ? summaries_.size() : ranked_.size());
        switch (a) {
        case Action::up:
        case Action::down: {
            if (count == 0) return;
            const int next = std::clamp(selected_ + (a == Action::up ? -1 : 1), 0, count - 1);
            if (next != selected_) {
                selected_ = next;
                scroll_by_mouse_ = false;
                if (links.sound) links.sound(a == Action::up ? "FE_SOUND_CORE_NAV_UP" : "FE_SOUND_CORE_NAV_DOWN");
            }
            return;
        }
        case Action::accept:
            if (count == 0) return;
            if (sessions_view_) {
                if (links.sound) links.sound("FE_SOUND_CORE_A_BUTTON");
                show_runs(summaries_[static_cast<std::size_t>(selected_)].session->key, true);
                return;
            }
            {
                const auto& run = pb::book().run(ranked_[static_cast<std::size_t>(selected_)]);
                if (run.demo.empty()) { say("No demo of this run: F10 right after a run saves it"); return; }
                play(pb::text_path(run.demo), false);
            }
            return;
        case Action::back:
            if (!sessions_view_ && from_sessions_) {
                if (links.sound) links.sound("FE_SOUND_CORE_B_BUTTON");
                const auto key = key_;
                show_sessions();
                for (std::size_t i = 0; i < summaries_.size(); ++i)
                    if (summaries_[i].session->key == key) selected_ = static_cast<int>(i);
                return;
            }
            close();
            return;
        case Action::remove: // ==== delete ==== (user 2026-12-12: "allow a user to delete pbs in the menu") asked first: A deletes, B keeps
            if (count == 0) return;
            if (sessions_view_) {
                const auto& m = summaries_[static_cast<std::size_t>(selected_)];
                remove_key_ = m.session->key;
                remove_run_.reset();
                const std::string title = m.session->title.empty() ? m.session->key : m.session->title;
                question_ = "Delete all " + std::to_string(m.count) + (m.count == 1 ? " run" : " runs") + " of " + title + "? Its PB demos are deleted too.";
            } else {
                const auto run = ranked_[static_cast<std::size_t>(selected_)];
                const auto* session = pb::book().session(key_);
                remove_key_.clear();
                remove_run_ = run;
                question_ = std::string(selected_ == 0 ? "Delete your PB (" : "Delete this run (") +
                            pb::score_text(session ? session->kind : pb::Kind::points, pb::book().run(run)) + ")? Its PB demo is deleted too.";
            }
            asking_delete_ = true;
            if (links.sound) links.sound("FE_SOUND_CORE_A_BUTTON");
            log("asking: " + question_);
            return;
        case Action::switch_view:
            if (links.sound) links.sound("FE_SOUND_CORE_A_BUTTON");
            if (sessions_view_) {
                std::string key = links.session ? links.session() : std::string();
                if (key.empty() && !summaries_.empty()) key = summaries_[static_cast<std::size_t>(selected_)].session->key;
                if (!key.empty()) show_runs(key, false);
            } else {
                const auto key = key_;
                show_sessions();
                for (std::size_t i = 0; i < summaries_.size(); ++i)
                    if (summaries_[i].session->key == key) selected_ = static_cast<int>(i);
            }
            return;
        }
    }

    // The mouse (UI units, 720 high; last frame's boxes): over a row highlights it once the cursor moves, a click picks it, the wheel
    // scrolls, the button hints click.
    void mouse(std::optional<std::array<float, 2>> at, bool down, float wheel) {
        const bool pressed = down && !mouse_down_;
        mouse_down_ = down;
        bool moved = at && (!mouse_at_ || std::abs((*at)[0] - (*mouse_at_)[0]) + std::abs((*at)[1] - (*mouse_at_)[1]) > .5f);
        mouse_at_ = at;
        if (!open_ || !layout_.shown) return;
        if (wheel != 0.f && question_.empty()) {
            scroll_ -= wheel > 0.f ? std::max(1, static_cast<int>(std::lround(wheel))) : -std::max(1, static_cast<int>(std::lround(-wheel)));
            scroll_by_mouse_ = true;
            moved = false;
        }
        if (!at) return;
        const auto inside = [&](const std::array<float, 4>& r) { return (*at)[0] >= r[0] && (*at)[0] <= r[2] && (*at)[1] >= r[1] && (*at)[1] <= r[3]; };
        if (pressed)
            for (const auto& [what, box] : layout_.buttons)
                if (inside(box)) {
                    if (what == "A") input(Action::accept);
                    else if (what == "B") input(Action::back);
                    else if (what == "Y") input(Action::switch_view);
                    else if (what == "X") input(Action::remove);
                    else if (what == "up") { --scroll_; scroll_by_mouse_ = true; }
                    else if (what == "down") { ++scroll_; scroll_by_mouse_ = true; }
                    return;
                }
        if (!question_.empty()) return;
        for (const auto& [index, box] : layout_.rows)
            if (inside(box)) {
                if ((moved || pressed) && index != selected_) {
                    selected_ = index;
                    if (links.sound) links.sound("FE_SOUND_CORE_NAV_DOWN");
                }
                if (pressed) input(Action::accept);
                return;
            }
    }

    void update(double dt) {
        clock_ += dt;
        if (!message_.empty() && clock_ >= message_until_) message_.clear();
        if (open_) refresh();
    }

    // Test aid: what the overlay shows (PB_OVERLAY lines): the view, the session, the rows, the highlighted one.
    std::string describe() const {
        std::string out = sessions_view_ ? "sessions" : "runs " + key_;
        out += " rows " + std::to_string(sessions_view_ ? summaries_.size() : ranked_.size()) + " selected " + std::to_string(selected_);
        if (!question_.empty()) out += " asking \"" + question_ + "\"";
        return out;
    }
    bool sessions_view() const { return sessions_view_; }
    const std::string& session_key() const { return key_; }
    int selected() const { return selected_; }

    void render(CeListKit& k, const ButtonPicture& button) {
        if (!open_) { layout_ = {}; return; }
        using Rgba = CeListKit::Rgba;
        const float width = k.width;
        // the game's list colours (render/ui.hpp): item text 385570 / 70BBFF, values 0F4670 / 37A5FF; the panel's own cream title
        constexpr Rgba ink{.22f, .333f, .44f, 1.f}, lit{.439f, .733f, 1.f, 1.f}, lit_value{.216f, .647f, 1.f, 1.f};
        constexpr Rgba soft{.55f, .66f, .76f, 1.f}, title_ink{.86f, .83f, .74f, 1.f}, cream_dim{.86f, .83f, .74f, .7f};
        constexpr Rgba panel_fill{.035f, .05f, .07f, .78f}, edge{.44f, .74f, 1.f, .22f};
        constexpr Rgba box{.06f, .075f, .09f, .55f}, box_lit{.07f, .11f, .15f, .8f};
        constexpr float panel_w = 680.f, pad = 20.f, header_h = 86.f, strip_h = 62.f, footer_h = 44.f, row_h = 58.f, row_gap = 7.f;
        const auto* session = sessions_view_ ? nullptr : pb::book().session(key_);
        const int count = static_cast<int>(sessions_view_ ? summaries_.size() : ranked_.size());
        const bool strip = !sessions_view_ && count > 0;
        // the panel: as tall as the rows need, at most the screen less the margins
        const float fixed = header_h + (strip ? strip_h + 10.f : 0.f) + footer_h + 2.f * pad;
        const int fit = std::max(1, static_cast<int>((720.f - 80.f - fixed + row_gap) / (row_h + row_gap)));
        const int shown = std::clamp(count, 1, fit);
        const float list_h = static_cast<float>(shown) * (row_h + row_gap) - row_gap;
        const float panel_h = fixed + list_h;
        const float left = std::round(.5f * (width - panel_w)), top = std::round(.5f * (720.f - panel_h));
        const float right = left + panel_w;
        Layout layout;
        layout.shown = true;

        k.round_box(left - 1.f, top - 1.f, right + 1.f, top + panel_h + 1.f, 13.f, edge); // a hairline round the glass
        k.round_box(left, top, right, top + panel_h, 12.f, panel_fill);
        k.grain(left, top, right, top + panel_h, 12.f, .1f);

        // ---- the header: the title, the view, the session's name and its game and map
        float y = top + pad;
        k.text("PERSONAL BESTS", left + pad + 4.f, y - 2.f, 30.f, title_ink, true);
        const std::string view = sessions_view_ ? "ALL SESSIONS" : "THIS SESSION";
        k.text(view, right - pad - 4.f - k.advance(view, 17.f), y + 6.f, 17.f, lit_value, false);
        y += 36.f;
        if (sessions_view_) k.text("Every session you have a score in", left + pad + 4.f, y, 19.f, soft, false);
        else if (session) {
            const std::string title = session->title.empty() ? session->key : session->title;
            const std::string what = join({session->type, map_name(session->map), session->mode == "online" ? "Online" : "Party Play"});
            const float title_w = std::min(k.advance(title, 22.f), panel_w * .55f);
            k.text(k.fitted(title, 22.f, panel_w * .55f), left + pad + 4.f, y - 2.f, 22.f, lit, false);
            k.text(k.fitted(what, 17.f, panel_w - 2.f * pad - title_w - 24.f), left + pad + 4.f + title_w + 14.f, y + 2.f, 17.f, soft, false);
        } else k.text(key_.empty() ? std::string("No session") : key_, left + pad + 4.f, y, 19.f, soft, false);
        y = top + pad + header_h - 8.f;
        k.quad(left + pad, y, right - pad, y + 1.f, Rgba{.44f, .74f, 1.f, .18f});
        y += 10.f;

        // ---- the PB strip: the best run's score, big and lit, and the session's count of runs and demos
        if (strip) {
            const auto& best = pb::book().run(ranked_.front());
            k.card(left + pad, y, right - pad, y + strip_h, 8.f, box_lit);
            k.text("PB", left + pad + 16.f, y + 16.f, 26.f, cream_dim, false);
            const std::string score = pb::score_text(session ? session->kind : pb::Kind::points, best);
            k.glow_text(score, left + pad + 66.f, y + 9.f, 40.f, Rgba{.0f, .8f, 1.f, .95f});
            k.text(score, left + pad + 66.f, y + 9.f, 40.f, lit, false);
            std::size_t demos = 0;
            for (const auto i : ranked_) if (!pb::book().run(i).demo.empty()) ++demos;
            const std::string counts = std::to_string(ranked_.size()) + (ranked_.size() == 1 ? " run" : " runs") +
                                       (demos ? "  " + std::to_string(demos) + (demos == 1 ? " demo" : " demos") : std::string());
            const std::string by = best.player.empty() ? std::string() : best.player + ", " + when_text(best.when);
            k.text(counts, right - pad - 16.f - k.advance(counts, 18.f), y + 10.f, 18.f, soft, false);
            if (!by.empty()) k.text(k.fitted(by, 16.f, 260.f), right - pad - 16.f - k.advance(k.fitted(by, 16.f, 260.f), 16.f), y + 33.f, 16.f, ink, false);
            y += strip_h + 10.f;
        }

        // ---- the rows
        const float list_top = y;
        if (!scroll_by_mouse_) {
            if (selected_ < scroll_) scroll_ = selected_;
            if (selected_ >= scroll_ + shown) scroll_ = selected_ - shown + 1;
        }
        scroll_ = std::clamp(scroll_, 0, std::max(0, count - shown));
        if (count == 0) {
            const std::string a = sessions_view_ ? "No scores yet" : "No scores in this session yet";
            const std::string b = "Finish a run in Party Play or online and its score shows here.";
            k.text(a, .5f * (left + right) - .5f * k.advance(a, 24.f), list_top + .5f * list_h - 26.f, 24.f, lit, false);
            k.text(b, .5f * (left + right) - .5f * k.advance(b, 17.f), list_top + .5f * list_h + 4.f, 17.f, soft, false);
        }
        const float x0 = left + pad, x1 = right - pad;
        for (int line = 0; line < shown; ++line) {
            const int i = scroll_ + line;
            if (i >= count) break;
            const bool sel = i == selected_ && question_.empty();
            const float ry0 = list_top + static_cast<float>(line) * (row_h + row_gap), ry1 = ry0 + row_h;
            k.card(x0, ry0, x1, ry1, 7.f, sel ? box_lit : box);
            if (sessions_view_) draw_session_row(k, summaries_[static_cast<std::size_t>(i)], x0, ry0, x1, sel);
            else draw_run_row(k, i, session ? session->kind : pb::Kind::points, x0, ry0, x1, sel);
            if (sel) k.highlight_frame(x0 - 2.f, ry0 - 2.f, x1 + 2.f, ry1 + 2.f, 9.f);
            layout.rows.push_back({i, {x0, ry0, x1, ry1}});
        }
        // the scroll arrows: more above / below
        const auto arrow = [&](float cx, float cy, bool up) {
            const Rgba c = k.glow_tint({.22f, .65f, 1.f, 1.f});
            const float d = up ? -1.f : 1.f;
            k.triangle(cx - 9.f, cy - 4.f * d, cx + 9.f, cy - 4.f * d, cx, cy + 5.f * d, c);
        };
        if (scroll_ > 0) {
            arrow(.5f * (left + right), list_top - 5.f, true);
            layout.buttons.push_back({"up", {.5f * (left + right) - 14.f, list_top - 15.f, .5f * (left + right) + 14.f, list_top + 5.f}});
        }
        if (scroll_ + shown < count) {
            const float yb = list_top + list_h + 5.f;
            arrow(.5f * (left + right), yb, false);
            layout.buttons.push_back({"down", {.5f * (left + right) - 14.f, yb - 10.f, .5f * (left + right) + 14.f, yb + 10.f}});
        }

        // ---- the footer: a message on the left, the buttons on the right (the game's button pictures)
        const float fy = top + panel_h - pad - footer_h + 14.f;
        k.quad(left + pad, fy - 8.f, right - pad, fy - 7.f, Rgba{.44f, .74f, 1.f, .18f});
        struct Hint { std::string letter, label; };
        std::vector<Hint> hints;
        if (count > 0) {
            if (sessions_view_) hints.push_back({"A", "Open"});
            else if (!pb::book().run(ranked_[static_cast<std::size_t>(selected_)]).demo.empty()) hints.push_back({"A", "Watch Run"});
            hints.push_back({"X", "Delete"}); // ==== delete ====
        }
        hints.push_back({"Y", sessions_view_ ? "This Session" : "All Sessions"});
        hints.push_back({"B", !sessions_view_ && from_sessions_ ? "Back" : "Close"});
        // (user, 2026-12-11: "Why are buttons so large": the Mods list's 30-unit pictures and 22-unit labels suit its cream card, not this
        // panel; here they match the rows' small text)
        constexpr float disc = 20.f, gap = 16.f, label_size = 17.f;
        float total = 0.f;
        for (const auto& h : hints) total += disc + 6.f + k.advance(h.label, label_size) + gap;
        float x = right - pad - 4.f - (total - gap);
        if (!message_.empty()) k.text(k.fitted(message_, 15.f, x - left - pad - 16.f), left + pad + 4.f, fy + 2.f, 15.f, lit_value, false);
        else if (!sessions_view_ && count > 0) k.text("Tab or B to close", left + pad + 4.f, fy + 2.f, 15.f, ink, false);
        for (const auto& h : hints) {
            const float x_start = x;
            const float drawn = draw_button(k, button, h.letter, x, fy, disc);
            x += drawn + 6.f;
            k.text(h.label, x, fy + 1.f, label_size, title_ink, true);
            x += k.advance(h.label, label_size) + gap;
            layout.buttons.push_back({h.letter, {x_start - 4.f, fy - 4.f, x - gap + 4.f, fy + disc + 4.f}});
        }

        // ---- a question over the list (a demo of another map, or one without recorded frames): A plays it, B leaves it
        if (!question_.empty()) {
            const float qw = 520.f;
            const auto lines = k.wrapped(question_, 20.f, qw - 48.f, 3);
            const float qh = 44.f + static_cast<float>(lines.size()) * 24.f + 38.f;
            const float qx = std::round(.5f * (width - qw)), qy = std::round(.5f * (720.f - qh));
            k.round_box(qx - 1.f, qy - 1.f, qx + qw + 1.f, qy + qh + 1.f, 11.f, Rgba{.44f, .74f, 1.f, .5f});
            k.round_box(qx, qy, qx + qw, qy + qh, 10.f, Rgba{.03f, .045f, .06f, .96f});
            for (std::size_t l = 0; l < lines.size(); ++l) k.text(lines[l], qx + 24.f, qy + 22.f + static_cast<float>(l) * 24.f, 20.f, lit, false);
            float bx = qx + qw - 24.f;
            for (const auto& [letter, label] : std::array<std::pair<const char*, const char*>, 2>{{{"B", "No"}, {"A", "Yes"}}}) {
                bx -= k.advance(label, label_size) + disc + 6.f;
                const float start = bx;
                const float d = draw_button(k, button, letter, bx, qy + qh - 34.f, disc);
                k.text(label, bx + d + 6.f, qy + qh - 33.f, label_size, title_ink, true);
                layout.buttons.push_back({letter, {start - 4.f, qy + qh - 38.f, start + d + 6.f + k.advance(label, label_size) + 4.f, qy + qh - 10.f}});
                bx -= gap;
            }
        }
        layout_ = std::move(layout);
    }

private:
    struct Layout {
        bool shown = false;
        std::vector<std::pair<int, std::array<float, 4>>> rows;           // index -> box
        std::vector<std::pair<std::string, std::array<float, 4>>> buttons; // "A", "B", "Y", "up", "down"
    };

    void log(const std::string& line) const {
        if (trace) std::printf("PB_OVERLAY %s\n", line.c_str());
    }
    void say(std::string text) {
        message_ = std::move(text);
        message_until_ = clock_ + 3.5;
        log("message: " + message_);
    }
    void play(const std::filesystem::path& file, bool confirmed) {
        std::error_code ec;
        if (!skate3::io::exists(file, ec)) { say("The demo file is gone (" + file.filename().string() + ")"); return; }
        if (!links.view_demo) { say("Demos cannot be played here"); return; }
        const auto answer = links.view_demo(file, confirmed);
        log("watch " + file.filename().string() + (confirmed ? " (confirmed)" : "") + ": " + (answer.empty() ? std::string("playing") : answer));
        if (answer.empty()) { close(); return; }
        if (answer.front() == '?') { question_ = answer.substr(1); question_file_ = file; if (links.sound) links.sound("FE_SOUND_CORE_A_BUTTON"); return; }
        say(answer.front() == '!' ? answer.substr(1) : answer);
    }
    // ==== delete ==== the run / the session's runs out of the book, the book saved, their demos to the host; the list as it is now
    void remove_now() {
        auto& book = pb::book();
        std::vector<std::string> demos;
        if (remove_run_) {
            if (auto d = book.remove_run(*remove_run_); !d.empty()) demos.push_back(std::move(d));
        } else demos = book.remove_session(remove_key_);
        const bool saved = book.save();
        log(std::string("deleted ") + (remove_run_ ? "run " + std::to_string(*remove_run_) : "session " + remove_key_) + (saved ? "" : " (the file was not written)"));
        if (links.demos_removed && !demos.empty()) links.demos_removed(demos);
        remove_run_.reset();
        remove_key_.clear();
        if (links.sound) links.sound("FE_SOUND_CORE_A_BUTTON");
        say(saved ? "Deleted" : "Deleted, but the PB file could not be written");
        refresh();
        if (!sessions_view_ && ranked_.empty() && from_sessions_) { // the session's last run gone: back to the sessions
            show_sessions();
        }
    }
    void show_runs(const std::string& key, bool from_sessions) {
        sessions_view_ = false;
        from_sessions_ = from_sessions;
        key_ = key;
        selected_ = 0;
        scroll_ = 0;
        scroll_by_mouse_ = false;
        refresh();
    }
    void show_sessions() {
        sessions_view_ = true;
        from_sessions_ = false;
        selected_ = 0;
        scroll_ = 0;
        scroll_by_mouse_ = false;
        refresh();
    }
    // the lists again from the book (a run recorded or a demo linked while it is open shows at once)
    void refresh() {
        if (sessions_view_) summaries_ = pb::book().summaries();
        else ranked_ = pb::book().ranked(key_);
        const int count = static_cast<int>(sessions_view_ ? summaries_.size() : ranked_.size());
        selected_ = std::clamp(selected_, 0, std::max(0, count - 1));
    }

    static std::string join(std::initializer_list<std::string> parts) {
        std::string out;
        for (const auto& p : parts)
            if (!p.empty()) out += (out.empty() ? "" : "  |  ") + p;
        return out;
    }
    static std::string map_name(const std::string& map) {
        auto stem = std::filesystem::path(map).stem().string();
        // "DownTown" -> "Down Town" is not wanted (the game's own names), but a stream's prefix is: DIST_AGPark -> AGPark
        if (const auto u = stem.find('_'); u != std::string::npos && u <= 4) stem = stem.substr(u + 1);
        return stem;
    }
    // "Today 14:32", "Yesterday 09:05", "Dec 9 21:40", "Dec 9 2025"
    static std::string when_text(std::int64_t when) {
        if (when <= 0) return {};
        const std::time_t t = static_cast<std::time_t>(when), now = std::time(nullptr);
        std::tm a{}, n{};
        if (localtime_s(&a, &t) != 0 || localtime_s(&n, &now) != 0) return {};
        static constexpr const char* months[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        char out[48];
        std::tm y = n;
        y.tm_mday -= 1;
        std::mktime(&y);
        if (a.tm_year == n.tm_year && a.tm_yday == n.tm_yday) std::snprintf(out, sizeof out, "Today %02d:%02d", a.tm_hour, a.tm_min);
        else if (a.tm_year == y.tm_year && a.tm_yday == y.tm_yday) std::snprintf(out, sizeof out, "Yesterday %02d:%02d", a.tm_hour, a.tm_min);
        else if (a.tm_year == n.tm_year) std::snprintf(out, sizeof out, "%s %d %02d:%02d", months[a.tm_mon], a.tm_mday, a.tm_hour, a.tm_min);
        else std::snprintf(out, sizeof out, "%s %d %d", months[a.tm_mon], a.tm_mday, a.tm_year + 1900);
        return out;
    }
    static float draw_button(CeListKit& k, const ButtonPicture& button, const std::string& letter, float bx, float by, float disc) {
        if (button)
            if (const auto pic = button(letter)) {
                const auto& [binding, uv] = *pic;
                const float aspect = (uv[2] - uv[0]) * static_cast<float>(binding.width) / std::max(1e-3f, (uv[3] - uv[1]) * static_cast<float>(binding.height));
                k.quad(bx, by, bx + disc * aspect, by + disc, {1.f, 1.f, 1.f, 1.f}, binding.slot, uv);
                return disc * aspect;
            }
        const CeListKit::Rgba c = letter == "B" ? CeListKit::Rgba{.72f, .12f, .08f, 1.f} : letter == "Y" ? CeListKit::Rgba{.85f, .65f, .05f, 1.f}
                                  : letter == "X" ? CeListKit::Rgba{.1f, .36f, .8f, 1.f} : CeListKit::Rgba{.38f, .62f, .12f, 1.f};
        k.round_box(bx, by, bx + disc, by + disc, disc * .5f, c);
        const float size = disc * .6f;
        k.text(letter, bx + disc * .5f - .5f * k.advance(letter, size), by + .14f * disc, size, {1.f, 1.f, 1.f, 1.f}, false);
        return disc;
    }
    void draw_run_row(CeListKit& k, int i, pb::Kind kind, float x0, float y0, float x1, bool sel) {
        using Rgba = CeListKit::Rgba;
        constexpr Rgba ink{.22f, .333f, .44f, 1.f}, lit{.439f, .733f, 1.f, 1.f}, lit_value{.216f, .647f, 1.f, 1.f}, soft{.55f, .66f, .76f, 1.f};
        const auto& run = pb::book().run(ranked_[static_cast<std::size_t>(i)]);
        // the place: 1 is the PB
        const std::string place = std::to_string(i + 1);
        const float place_w = 46.f;
        k.text(place, x0 + 14.f + .5f * (place_w - k.advance(place, 28.f)) - 6.f, y0 + 13.f, 28.f, sel ? lit : ink, false);
        // the score, and under it who and when
        const float sx = x0 + 14.f + place_w + 6.f;
        const std::string score = pb::score_text(kind, run);
        if (sel) k.glow_text(score, sx, y0 + 4.f, 28.f, Rgba{.0f, .8f, 1.f, .95f});
        k.text(score, sx, y0 + 4.f, 28.f, sel ? lit : soft, false);
        const std::string sub = (run.player.empty() ? std::string() : run.player + "   ") + when_text(run.when);
        k.text(k.fitted(sub, 16.f, x1 - sx - 150.f), sx, y0 + 34.f, 16.f, sel ? lit_value : ink, false);
        // PB / Demo tags on the right
        float tx = x1 - 14.f;
        if (!run.demo.empty()) {
            const std::string t = "DEMO";
            const float w = k.advance(t, 15.f) + 34.f;
            tx -= w;
            const Rgba tag = sel ? k.glow_tint({.12f, .55f, 1.f, .9f}) : k.glow_tint({.12f, .35f, .6f, .75f});
            k.round_box(tx, y0 + 17.f, tx + w, y0 + 41.f, 5.f, tag);
            k.triangle(tx + 10.f, y0 + 22.f, tx + 10.f, y0 + 36.f, tx + 21.f, y0 + 29.f, {1.f, 1.f, 1.f, .95f}); // play
            k.text(t, tx + 26.f, y0 + 20.f, 15.f, {1.f, 1.f, 1.f, .95f}, false);
            tx -= 8.f;
        }
        if (i == 0) {
            const std::string t = "PB";
            const float w = k.advance(t, 15.f) + 16.f;
            tx -= w;
            k.round_box(tx, y0 + 17.f, tx + w, y0 + 41.f, 5.f, Rgba{.86f, .83f, .74f, sel ? .95f : .7f});
            k.text(t, tx + 8.f, y0 + 20.f, 15.f, Rgba{.07f, .09f, .12f, 1.f}, false);
        }
    }
    void draw_session_row(CeListKit& k, const pb::Book::Summary& m, float x0, float y0, float x1, bool sel) {
        using Rgba = CeListKit::Rgba;
        constexpr Rgba ink{.22f, .333f, .44f, 1.f}, lit{.439f, .733f, 1.f, 1.f}, lit_value{.216f, .647f, 1.f, 1.f}, soft{.55f, .66f, .76f, 1.f};
        const auto& s = *m.session;
        const std::string score = pb::score_text(s.kind, pb::book().run(m.best));
        const float score_w = k.advance(score, 26.f);
        const float tx = x0 + 16.f;
        const std::string title = k.fitted(s.title.empty() ? s.key : s.title, 24.f, x1 - tx - score_w - 40.f);
        if (sel) k.glow_text(title, tx, y0 + 5.f, 24.f, Rgba{.0f, .8f, 1.f, .95f});
        k.text(title, tx, y0 + 5.f, 24.f, sel ? lit : soft, false);
        std::string sub = join({s.type, map_name(s.map), s.mode == "online" ? "Online" : "Party Play"});
        sub += "   " + std::to_string(m.count) + (m.count == 1 ? " run" : " runs");
        if (m.demos) sub += ", " + std::to_string(m.demos) + (m.demos == 1 ? " demo" : " demos");
        k.text(k.fitted(sub, 16.f, x1 - tx - 120.f), tx, y0 + 34.f, 16.f, sel ? lit_value : ink, false);
        k.text("PB", x1 - 16.f - score_w - 32.f, y0 + 12.f, 18.f, Rgba{.86f, .83f, .74f, .7f}, false);
        k.text(score, x1 - 16.f - score_w, y0 + 7.f, 26.f, sel ? lit : soft, false);
    }

    bool open_ = false, sessions_view_ = false, from_sessions_ = false;
    std::string key_;
    std::vector<std::size_t> ranked_;
    std::vector<pb::Book::Summary> summaries_;
    int selected_ = 0, scroll_ = 0;
    bool scroll_by_mouse_ = false;
    std::string question_;
    std::filesystem::path question_file_;
    // ==== delete ==== the question asks to delete: a run (remove_run_) or every run of a session (remove_key_)
    bool asking_delete_ = false;
    std::optional<std::size_t> remove_run_;
    std::string remove_key_;
    std::string message_;
    double message_until_ = 0.0, clock_ = 0.0;
    std::optional<std::array<float, 2>> mouse_at_;
    bool mouse_down_ = false;
    Layout layout_;
};

} // namespace skate3::viewer::host
