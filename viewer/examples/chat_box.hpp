#pragma once
// ==== chat box ==== (HOST, Community Edition; user, 2026-12-16: "change chats, so its a proper chat with chat history, and a chat box
// the gold standard looks wise in my opinion is csgo", then "still do top left btw") The online game's text chat as Counter-Strike:
// Global Offensive shows it, at the top left where the game's online event log was (the Movable HUD moves it as that element):
//   closed  the newest lines over the game, shadowed, no box: each stays 12 s (CS:GO's hud_saytext_time) and fades out.
//   open    T: a see-through dark box with the history (the last 200 lines, newest at the bottom; the mouse wheel and Page Up / Down
//           scroll it) and the "Say:" line under it, typed through assets::TextEdit (the port's one text editing: key repeat, the
//           caret, Shift selection, Ctrl+A / C / X / V). Enter sends, Esc closes; the pad keeps playing.
// A name takes its player's colour (HUD Colours > Online Name Colour Boxes for their slot, else the slot's own); joins, leaves and the
// host changing are grey lines in the same feed.
#include "pb_overlay.hpp" // CeListKit

#include "skate3/assets/text_edit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::viewer::host {

class ChatBox {
public:
    using Rgba = CeListKit::Rgba;
    static constexpr std::size_t kHistory = 200;
    static constexpr double kShown = 12.0, kFade = 1.5;
    static constexpr int kFeedRows = 6, kOpenRows = 12;
    // UI units (720 high): under the FPS counter's row
    static constexpr float kLeft = 18.f, kTop = 52.f, kWidth = 480.f, kSize = 19.f, kRow = 23.f, kPad = 8.f;

    std::function<void(const std::string&)> send; // Enter: the line with its ends' spaces taken off (an empty line only closes)

    ChatBox() {
        edit_.max_length = 200; // the server's limits: 1 to 200 printable ASCII characters
        for (char c = 0x20; c < 0x7f; ++c) edit_.valid_characters += c;
    }

    void add(std::string name, std::string text, int slot, bool system) {
        lines_.push_back({std::move(name), std::move(text), slot, system, 0.0});
        while (lines_.size() > kHistory) lines_.pop_front();
    }
    void clear() { lines_.clear(); scroll_ = 0; }
    std::size_t lines() const { return lines_.size(); }
    std::string describe() const { // the log's view of the newest lines
        std::string out;
        for (std::size_t i = lines_.size() > 5 ? lines_.size() - 5 : 0; i < lines_.size(); ++i)
            out += " [" + (lines_[i].system ? std::string() : lines_[i].name + ": ") + lines_[i].text + "]";
        return out;
    }

    bool is_open() const { return open_; }
    void open() { open_ = true; scroll_ = 0; view_ = 0; blink_ = 0.0; edit_.set({}); }
    void close() { open_ = false; scroll_ = 0; edit_.set({}); }
    void key(const assets::TextKey& k, const assets::TextClipboard& clipboard = {}) {
        if (open_ && edit_.apply(k, clipboard)) blink_ = 0.0;
    }
    void type(char c) { key({assets::TextKey::Kind::character, c}); }
    void accept() {
        if (!open_) return;
        std::string line = edit_.text();
        line.erase(0, line.find_first_not_of(' '));
        line.erase(line.find_last_not_of(' ') + 1);
        close();
        if (!line.empty() && send) send(line);
    }
    void scroll(int rows) { if (open_) scroll_ = std::max(0, scroll_ + rows); } // + = older
    void update(double dt) {
        for (auto& l : lines_) l.age += dt;
        blink_ += dt;
    }

    // feed: the closed chat's lines may show (the HUD is up); the open box always draws.
    void render(CeListKit& k, bool feed) {
        if (!open_ && !feed) return;
        k.face_flags = 0; // the chat's own colours, not HUD Colours' text swatch
        const float room = kWidth - 2.f * kPad;
        struct Row { std::string text; std::size_t name_chars = 0; Rgba name{}; bool system = false; float alpha = 1.f; };
        std::vector<Row> rows;
        for (const auto& l : lines_) {
            if (!open_ && l.age >= kShown) continue;
            const float alpha = open_ ? 1.f : static_cast<float>(std::clamp((kShown - l.age) / kFade, 0.0, 1.0));
            auto wrapped = wrap(k, (l.system ? std::string() : l.name + ": ") + l.text, room);
            for (std::size_t i = 0; i < wrapped.size(); ++i) {
                Row r{std::move(wrapped[i]), 0, name_colour(l.slot), l.system, alpha};
                if (i == 0 && !l.system) r.name_chars = std::min(l.name.size() + 1, r.text.size()); // the name and its colon
                rows.push_back(std::move(r));
            }
        }
        const int count = static_cast<int>(rows.size());
        scroll_ = std::clamp(scroll_, 0, std::max(0, count - kOpenRows));
        const int last = count - (open_ ? scroll_ : 0);
        const int first = std::max(0, last - (open_ ? kOpenRows : kFeedRows));

        const float history_bottom = kTop + 2.f * kPad + kOpenRows * kRow;
        const float bar_top = history_bottom, bar_bottom = bar_top + kRow + 12.f;
        if (open_) {
            k.round_box(kLeft, kTop, kLeft + kWidth, bar_bottom + kPad, 4.f, {0.f, 0.f, 0.f, .55f});
            if (count > kOpenRows) { // the scroll bar: where the rows shown sit in the history
                const float x = kLeft + kWidth - 5.f, t = kTop + kPad, h = kOpenRows * kRow;
                k.quad(x, t, x + 2.f, t + h, {1.f, 1.f, 1.f, .12f});
                const float t0 = t + h * static_cast<float>(first) / count, t1 = t + h * static_cast<float>(last) / count;
                k.quad(x, t0, x + 2.f, std::max(t1, t0 + 6.f), {1.f, 1.f, 1.f, .55f});
            }
        }
        for (int i = first; i < last; ++i) {
            const auto& r = rows[static_cast<std::size_t>(i)];
            const float y = kTop + kPad + static_cast<float>(i - first) * kRow;
            float x = kLeft + kPad;
            if (r.name_chars) {
                const std::string head = r.text.substr(0, r.name_chars);
                k.text(head, x, y, kSize, {r.name[0], r.name[1], r.name[2], r.alpha}, true);
                x += k.advance(head, kSize);
            }
            const float grey = r.system ? .7f : .96f;
            k.text(std::string_view(r.text).substr(r.name_chars), x, y, kSize, {grey, grey, grey, r.alpha}, true);
        }
        if (!open_) return;

        // the line being typed: "Say:", then the text from view_ on (the caret kept in sight), its selection lit, the caret blinking
        k.round_box(kLeft + kPad - 3.f, bar_top, kLeft + kWidth - kPad + 3.f, bar_bottom, 3.f, {1.f, 1.f, 1.f, .08f});
        const float text_top = bar_top + 6.f;
        constexpr std::string_view say = "Say:";
        k.text(say, kLeft + kPad + 3.f, text_top, kSize, {.75f, .75f, .75f, 1.f}, false);
        const float x0 = kLeft + kPad + 3.f + k.advance(say, kSize) + 7.f, text_room = kLeft + kWidth - kPad - 3.f - x0;
        const std::string& text = edit_.text();
        const std::size_t caret = edit_.caret();
        view_ = std::min({view_, caret, text.size()});
        while (view_ > 0 && k.advance(std::string_view(text).substr(view_ - 1), kSize) <= text_room) --view_; // room again (a deletion)
        while (view_ < caret && k.advance(std::string_view(text).substr(view_, caret - view_), kSize) > text_room) ++view_;
        std::size_t end = text.size(); // the characters from view_ that fit
        while (end > view_ && k.advance(std::string_view(text).substr(view_, end - view_), kSize) > text_room) --end;
        const auto at = [&](std::size_t i) { return x0 + k.advance(std::string_view(text).substr(view_, std::clamp(i, view_, end) - view_), kSize); };
        if (edit_.has_selection()) k.quad(at(edit_.selection_begin()), text_top - 1.f, at(edit_.selection_end()), text_top + kSize + 1.f, {.25f, .5f, 1.f, .5f});
        k.text(std::string_view(text).substr(view_, end - view_), x0, text_top, kSize, {.96f, .96f, .96f, 1.f}, false);
        if (std::fmod(blink_, 1.0) < .55) { const float cx = at(caret); k.quad(cx, text_top, cx + 1.5f, text_top + kSize, {.96f, .96f, .96f, 1.f}); }
    }

    // A line in rows no wider than `room`, broken at its spaces; a word wider than a row goes on from the row it starts in, broken
    // where each row ends.
    static std::vector<std::string> wrap(const CeListKit& k, const std::string& s, float room) {
        std::vector<std::string> rows;
        std::string row;
        for (std::size_t i = 0; i < s.size();) {
            std::size_t j = s.find(' ', i);
            if (j == std::string::npos) j = s.size();
            std::string word = s.substr(i, j - i);
            i = j + 1;
            std::string longer = row.empty() ? word : row + ' ' + word;
            if (k.advance(longer, kSize) <= room) { row = std::move(longer); continue; }
            if (k.advance(word, kSize) <= room) { rows.push_back(std::exchange(row, std::move(word))); continue; }
            while (longer.size() > 1 && k.advance(longer, kSize) > room) {
                std::size_t n = 1;
                while (n + 1 < longer.size() && k.advance(std::string_view(longer).substr(0, n + 1), kSize) <= room) ++n;
                rows.push_back(longer.substr(0, n));
                longer.erase(0, longer[n] == ' ' && n + 1 < longer.size() ? n + 1 : n);
            }
            row = std::move(longer);
        }
        if (!row.empty() || rows.empty()) rows.push_back(std::move(row));
        return rows;
    }
    // A player's colour: the one picked for their slot (HUD Colours > Online Name Colour Boxes), else the slot's own: CS:GO's five
    // player colours (yellow, purple, green, blue, orange), then pink, teal, red. Not a player of the game: light blue.
    static Rgba name_colour(int slot) {
        static constexpr std::array<Rgba, 8> own{{{.97f, .96f, .18f, 1.f}, {.77f, .47f, 1.f, 1.f}, {.24f, .82f, .43f, 1.f}, {.36f, .66f, 1.f, 1.f},
                                                  {1.f, .61f, .15f, 1.f}, {1.f, .49f, .78f, 1.f}, {.25f, .88f, .82f, 1.f}, {1.f, .35f, .35f, 1.f}}};
        if (slot < 0 || slot >= static_cast<int>(own.size())) return {.6f, .8f, 1.f, 1.f};
        const auto pick = assets::apt_hud_palette().name_boxes[static_cast<std::size_t>(slot)];
        if (pick >= 0) return {static_cast<float>((pick >> 16) & 0xFF) / 255.f, static_cast<float>((pick >> 8) & 0xFF) / 255.f, static_cast<float>(pick & 0xFF) / 255.f, 1.f};
        return own[static_cast<std::size_t>(slot)];
    }

private:
    struct Line { std::string name, text; int slot = -1; bool system = false; double age = 0.0; };
    std::deque<Line> lines_;
    assets::TextEdit edit_;
    bool open_ = false;
    int scroll_ = 0;        // rows up from the newest (open)
    std::size_t view_ = 0;  // the typed line's first character shown
    double blink_ = 0.0;
};

} // namespace skate3::viewer::host
