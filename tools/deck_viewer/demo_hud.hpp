// SPDX-License-Identifier: GPL-3.0-only
// ==== demo files v2: the HUD a demo keeps ==== HOST (Community Edition; research/DEMO_FILES.md "The HUD in a demo"). User, 2026-12-06:
// "make sure its got the ui n shi too where it shows the cumulative score", "add in the options menu to toggle UI on/off in replay
// playback too".
//
// A demo is inputs: a re-run makes its own HUD where the game that makes it runs again (free skate's trick display, a Party Play
// party). An online round does not run again (the other players are not in a demo), so its HUD (the score bar with a Session Spot's
// cumulative score, the turn timer, the leaderboard, the central messages, the 3-2-1, the S.K.A.T.E. / 1-Up letters, the spot's
// banner, Hall of Meat's bail score) would be missing; and the Replay Editor shows recorded frames, with no HUD at all.
//
// So the run keeps its HUD as round events (replay::demo::Note, kinds "hud_*"): the Recorder looks at the HUD movies once a frame and
// notes what changed, on the tick that runs next; the trick display's state is noted per tick as the online frames' trick HUD record
// (online_hud_record.hpp, "hud_trick": a full record now and then, the changed words between). The Player puts the HUD as the notes
// have it at any tick on the same movies: a played online demo's frames (the round is not there to do it), and the Replay Editor's
// frames when its HUD row is On (the tick on screen, scrubbing included). The timer is noted only where it stops following the
// clock (a count down of 1/60 s a tick from its last note).
#pragma once

#include "online_hud_record.hpp"
#include "skate3/assets/hud_central.hpp"
#include "skate3/assets/hud_countdown.hpp"
#include "skate3/assets/hud_leaderboard.hpp"
#include "skate3/assets/hud_party.hpp"
#include "skate3/assets/hud_spotfound.hpp"
#include "skate3/assets/hud_timer.hpp"
#include "skate3/replay/demo_file.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace demo_hud {

namespace sa = skate3::assets;
using Note = skate3::replay::demo::Note;

// The HUD movies a demo keeps (any may be missing: nullptr).
struct Screens {
    sa::HudDpoScreen* dpo = nullptr;
    sa::HudLeaderboardScreen* board = nullptr;
    sa::HudTimerScreen* timer = nullptr;
    sa::HudCentralScreen* central = nullptr;
    sa::HudCountdownScreen* countdown = nullptr;
    sa::HudThrowMesScreen* letters = nullptr;
    sa::HudSpotFoundScreen* banner = nullptr;
    sa::HudHomScoringScreen* hom = nullptr;
    std::function<bool()> trick_hidden;           // the round turned the trick display off (S.K.A.T.E.)
    std::function<void(bool)> set_trick_hidden;
    std::function<void(std::uint32_t)> sound;     // a letter's FE sound (GlobalFEPlaySound key half)
    // the round's black: the challenge effect fade (a turn's end, the "blackscreen drop") and the FE loading fader, 0..1 each; set
    // for one drawn frame (PauseMenuHost::set_party_fade)
    std::function<std::array<float, 2>()> fade;
    std::function<void(float, float)> set_fade;
};

// The kinds, in the order the Player applies them.
inline constexpr std::array<std::string_view, 10> kKinds{"hud_dpo", "hud_board", "hud_timer", "hud_central", "hud_count", "hud_letters", "hud_banner", "hud_hom", "hud_trickhide", "hud_fade"};
inline constexpr std::uint64_t kLetterTicks = 90; // a letter is shown when its note is this close before the tick (the movie hides itself)

// A list of fields as one value: '|' between them, '\' escapes ('\\', '\p' = '|', '\n', '\r').
inline std::string join(const std::vector<std::string>& fields) {
    std::string out;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i) out += '|';
        for (const char c : fields[i]) {
            if (c == '\\') out += "\\\\";
            else if (c == '|') out += "\\p";
            else if (c == '\n') out += "\\n";
            else if (c == '\r') out += "\\r";
            else out += c;
        }
    }
    return out;
}
inline std::vector<std::string> split(std::string_view value) {
    std::vector<std::string> out(1);
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        if (c == '|') out.emplace_back();
        else if (c == '\\' && i + 1 < value.size()) {
            const char e = value[++i];
            out.back() += e == 'p' ? '|' : e == 'n' ? '\n' : e == 'r' ? '\r' : e;
        } else out.back() += c;
    }
    return out;
}
inline std::string number(double v) { char b[40]; std::snprintf(b, sizeof b, "%.9g", v); return b; }
inline int to_int(const std::vector<std::string>& f, std::size_t i) { return i < f.size() ? std::atoi(f[i].c_str()) : 0; }
inline double to_double(const std::vector<std::string>& f, std::size_t i) { return i < f.size() ? std::atof(f[i].c_str()) : 0.0; }
inline const std::string& field(const std::vector<std::string>& f, std::size_t i) { static const std::string none; return i < f.size() ? f[i] : none; }

// ---------------------------------------------------------------- the values
inline std::string dpo_value(const sa::HudDpoScreen& s) {
    if (!s.showing()) return "-";
    const auto& d = s.data();
    return join({"1", d.text_a, d.text_b, d.title, std::to_string(d.icon), std::to_string(d.highlight)});
}
inline std::string board_value(const sa::HudLeaderboardScreen& s) {
    if (!s.showing()) return "-";
    const auto& d = s.data();
    std::vector<std::string> f{"1", std::to_string(d.layout), std::to_string(d.count), d.teams ? "1" : "0", d.show_players ? "1" : "0", d.party_play ? "1" : "0",
                               d.online ? "1" : "0", d.variant, d.title, std::to_string(d.rows.size())};
    for (const auto& r : d.rows) {
        f.insert(f.end(), {r.name, std::to_string(r.rank), std::to_string(r.value), std::to_string(r.team), std::to_string(r.index), number(r.fvalue), number(r.fvalue2)});
        f.push_back(std::string() + (r.highlight ? 'h' : '-') + (r.ignored ? 'i' : '-') + (r.turn ? 't' : '-') + (r.flag ? 'f' : '-'));
    }
    return join(f);
}
inline std::string hom_value(const sa::HudHomScoringScreen& s) {
    if (!s.showing()) return "-";
    const auto& d = s.data();
    std::vector<std::string> f{"1", std::to_string(d.score)};
    for (const int b : d.bonus_scores) f.push_back(std::to_string(b));
    for (const double b : d.bonus_data) f.push_back(number(b));
    return join(f);
}

// ---------------------------------------------------------------- recording
class Recorder {
public:
    // This frame's HUD (the movies as the frame left them), `tick` = the tick that runs next: `note(kind, value)` for each change.
    void sample(const Screens& s, std::uint64_t tick, const std::function<void(std::string, std::string)>& note) {
        const auto put = [&](const char* kind, std::string value) {
            auto& last = last_[kind];
            if (last.empty()) last = "-"; // the run starts with nothing shown
            if (value == last) return;
            last = value;
            note(kind, std::move(value));
        };
        if (s.dpo) put("hud_dpo", dpo_value(*s.dpo));
        if (s.board) put("hud_board", board_value(*s.board));
        if (s.countdown) put("hud_count", s.countdown->showing() ? std::to_string(s.countdown->count()) : std::string("-"));
        if (s.banner) put("hud_banner", s.banner->showing() ? join({"1", s.banner->party_play() ? "1" : "0", s.banner->title()}) : std::string("-"));
        if (s.hom) put("hud_hom", hom_value(*s.hom));
        if (s.trick_hidden) put("hud_trickhide", s.trick_hidden() ? "1" : "0");
        if (s.fade) { // to 1/100 (a 0.5 s fade is some 30 notes)
            const auto f = s.fade();
            const auto q = [](float v) { char b[16]; std::snprintf(b, sizeof b, "%.2f", std::clamp(v, 0.f, 1.f)); return std::string(b); };
            put("hud_fade", f[0] < 0.005f && f[1] < 0.005f ? std::string("-") : join({q(f[0]), q(f[1])}));
        }
        if (s.central) { // a show is an event (its serial), a hide a state
            if (!central_seen_) { central_seen_ = true; central_serial_ = s.central->serial(); }
            if (s.central->serial() != central_serial_ && s.central->showing()) {
                central_serial_ = s.central->serial();
                const auto& m = s.central->message();
                std::string value = join({"c", s.central->celebratory() ? "1" : "0", std::to_string(m.colour), m.audio_hook, m.text, std::to_string(central_serial_)});
                last_["hud_central"] = value;
                note("hud_central", std::move(value));
            } else if (!s.central->showing()) put("hud_central", "-");
        }
        if (s.letters) { // an event: the movie hides itself
            if (!letters_seen_) { letters_seen_ = true; letters_serial_ = s.letters->serial(); }
            if (s.letters->serial() != letters_serial_) {
                letters_serial_ = s.letters->serial();
                note("hud_letters", join({std::to_string(s.letters->last_letters()), s.letters->last_skate() ? "1" : "0", s.letters->last_local() ? "1" : "0",
                                          std::to_string(letters_serial_)}));
            }
        }
        if (s.timer) timer(*s.timer, tick, note);
    }
    // The trick display's record after a tick (noted on that tick): a full record every kKeyEvery notes, the changed words between.
    void trick(const online_hud::Record& r, const std::function<void(std::string, std::string)>& note) {
        const auto words = online_hud::encode(r);
        if (words == trick_words_) return;
        std::string value;
        if (trick_words_.size() != words.size() || trick_since_key_ >= kKeyEvery) {
            value = "k";
            for (std::size_t i = 0; i < words.size(); ++i) { char b[16]; std::snprintf(b, sizeof b, "%c%x", i ? ',' : ' ', words[i]); value += b; }
            trick_since_key_ = 0;
        } else {
            value = "+";
            for (std::size_t i = 0; i < words.size(); ++i)
                if (words[i] != trick_words_[i]) { char b[24]; std::snprintf(b, sizeof b, "%s%zu=%x", value.size() > 1 ? "," : "", i, words[i]); value += b; }
            ++trick_since_key_;
        }
        trick_words_ = words;
        note("hud_trick", std::move(value));
    }
    static constexpr int kKeyEvery = 120;

private:
    void timer(const sa::HudTimerScreen& t, std::uint64_t tick, const std::function<void(std::string, std::string)>& note) {
        std::string value;
        if (t.text()) value = join({"x", t.red() ? "1" : "0", *t.text()});
        else if (!t.time()) value = "-";
        if (!value.empty()) {
            prev_.reset();
            if (value != last_["hud_timer"]) { last_["hud_timer"] = value; anchor_.reset(); note("hud_timer", std::move(value)); }
            return;
        }
        const float left = *t.time();
        const bool running = prev_ && tick > prev_tick_ ? left < *prev_ - 1e-4f : anchor_ ? anchor_->running : true;
        bool fresh = !anchor_ || anchor_->red != t.red();
        if (!fresh) {
            const float expected = std::max(0.f, anchor_->left - (anchor_->running ? static_cast<float>(tick - anchor_->tick) / 60.f : 0.f));
            fresh = !(std::fabs(left - expected) <= 0.034f);
        }
        if (fresh) {
            anchor_ = Anchor{tick, left, running, t.red()};
            std::string v = join({"t", number(left), running ? "1" : "0", t.red() ? "1" : "0"});
            last_["hud_timer"] = v;
            note("hud_timer", std::move(v));
        }
        prev_ = left;
        prev_tick_ = tick;
    }
    struct Anchor { std::uint64_t tick = 0; float left = 0.f; bool running = true, red = false; };
    std::map<std::string, std::string> last_;
    bool central_seen_ = false, letters_seen_ = false;
    std::uint32_t central_serial_ = 0, letters_serial_ = 0;
    std::optional<Anchor> anchor_;
    std::optional<float> prev_;
    std::uint64_t prev_tick_ = 0;
    std::vector<std::uint32_t> trick_words_;
    int trick_since_key_ = 0;
};

// ---------------------------------------------------------------- playing
class Player {
public:
    // The HUD as `notes` (in tick order) have it at `tick`, on the movies. A show / hide only where the shown note changes. `source`:
    // which list the notes are (the run's history, a file): another one starts over. `fades`: the round's black too (a playback; the
    // editor leaves it out: the replay stays to be seen)
    void seek(int source, std::span<const Note> notes, std::uint64_t tick, const Screens& s, bool fades = true) {
        index(source, notes);
        for (const auto kind : kKinds) {
            const auto found = by_kind_.find(std::string(kind));
            std::optional<std::size_t> at;
            if (found != by_kind_.end()) {
                const auto& list = found->second;
                const auto it = std::upper_bound(list.begin(), list.end(), tick, [&](std::uint64_t t, std::size_t i) { return t < notes[i].tick; });
                if (it != list.begin()) at = *std::prev(it);
            }
            auto& applied = applied_[std::string(kind)];
            if (kind == "hud_timer") { timer(at ? &notes[*at] : nullptr, tick, s); applied = at; continue; }
            if (kind == "hud_fade") { // set for each drawn frame
                if (fades && s.set_fade && at && notes[*at].value != "-") { const auto f = split(notes[*at].value); s.set_fade(static_cast<float>(to_double(f, 0)), static_cast<float>(to_double(f, 1))); }
                applied = at;
                continue;
            }
            if (at == applied) continue;
            applied = at;
            apply(kind, at ? &notes[*at] : nullptr, tick, s);
        }
    }
    // Everything it put on the movies off again (the editor left, a playback over).
    void clear(const Screens& s) {
        for (const auto kind : kKinds) {
            auto& applied = applied_[std::string(kind)];
            if (applied) apply(kind, nullptr, 0, s);
            applied.reset();
        }
        if (s.timer) s.timer->set_time(std::nullopt), s.timer->set_text(std::nullopt, false);
        built_ = 0;
        source_ = -1;
        by_kind_.clear();
    }
    bool active() const { for (const auto& [k, a] : applied_) if (a) return true; return false; }
    // Every part off, whoever showed it (a live round's HUD under a demo file's: the editor over Party Play); seek shows the file's after.
    void hide_all(const Screens& s) {
        for (const auto kind : kKinds) { apply(kind, nullptr, 0, s); applied_[std::string(kind)].reset(); }
        if (s.timer) s.timer->set_time(std::nullopt), s.timer->set_text(std::nullopt, false);
    }

private:
    void index(int source, std::span<const Note> notes) {
        if (source_ != source || notes.size() < built_) { source_ = source; built_ = 0; by_kind_.clear(); applied_.clear(); }
        for (; built_ < notes.size(); ++built_)
            if (notes[built_].kind.starts_with("hud_") && notes[built_].kind != "hud_trick") by_kind_[notes[built_].kind].push_back(built_);
    }
    static void apply(std::string_view kind, const Note* n, std::uint64_t tick, const Screens& s) {
        const auto f = n ? split(n->value) : std::vector<std::string>{"-"};
        const bool on = n && n->value != "-";
        if (kind == "hud_dpo" && s.dpo) {
            if (on) s.dpo->set({field(f, 1), field(f, 2), field(f, 3), to_int(f, 4), to_int(f, 5)});
            if (on != s.dpo->showing()) s.dpo->show(on);
        } else if (kind == "hud_board" && s.board) {
            if (on) {
                sa::HudLeaderboardScreen::Data d;
                d.layout = to_int(f, 1); d.count = to_int(f, 2); d.teams = field(f, 3) == "1"; d.show_players = field(f, 4) == "1";
                d.party_play = field(f, 5) == "1"; d.online = field(f, 6) == "1"; d.variant = field(f, 7); d.title = field(f, 8);
                const int rows = std::clamp(to_int(f, 9), 0, 64);
                for (int r = 0; r < rows; ++r) {
                    const std::size_t b = 10 + static_cast<std::size_t>(r) * 8;
                    sa::HudLeaderboardScreen::Row row;
                    row.name = field(f, b); row.rank = to_int(f, b + 1); row.value = to_int(f, b + 2); row.team = to_int(f, b + 3); row.index = to_int(f, b + 4);
                    row.fvalue = to_double(f, b + 5); row.fvalue2 = to_double(f, b + 6);
                    const auto& flags = field(f, b + 7);
                    row.highlight = flags.find('h') != std::string::npos; row.ignored = flags.find('i') != std::string::npos;
                    row.turn = flags.find('t') != std::string::npos; row.flag = flags.find('f') != std::string::npos;
                    d.rows.push_back(std::move(row));
                }
                s.board->set(d);
            }
            if (on != s.board->showing()) s.board->show(on);
        } else if (kind == "hud_central" && s.central) {
            if (on && field(f, 0) == "c") s.central->show(sa::HudCentralMessage{field(f, 4), to_int(f, 2), field(f, 3).empty() ? std::string("kAUDIOHOOK_NONE") : field(f, 3)}, field(f, 1) == "1");
            else if (!on) s.central->hide();
        } else if (kind == "hud_count" && s.countdown) {
            if (on) s.countdown->show(to_int(f, 0));
            else if (s.countdown->showing()) s.countdown->hide();
        } else if (kind == "hud_letters" && s.letters) {
            if (on && tick >= n->tick && tick - n->tick < kLetterTicks) {
                const auto cue = s.letters->message(to_int(f, 0), field(f, 1) == "1", field(f, 2) == "1");
                if (cue && s.sound) s.sound(cue);
            }
        } else if (kind == "hud_banner" && s.banner) {
            if (on) s.banner->show(field(f, 2), field(f, 1) == "1");
            else if (s.banner->showing()) s.banner->hide();
        } else if (kind == "hud_hom" && s.hom) {
            if (on) {
                sa::HudHomScoringScreen::Data d;
                d.score = to_int(f, 1);
                for (std::size_t i = 0; i < d.bonus_scores.size(); ++i) d.bonus_scores[i] = to_int(f, 2 + i);
                for (std::size_t i = 0; i < d.bonus_data.size(); ++i) d.bonus_data[i] = to_double(f, 2 + d.bonus_scores.size() + i);
                s.hom->set(d);
            }
            if (on != s.hom->showing()) s.hom->show(on);
        } else if (kind == "hud_trickhide" && s.set_trick_hidden) s.set_trick_hidden(on && n->value == "1");
    }
    static void timer(const Note* n, std::uint64_t tick, const Screens& s) {
        if (!s.timer) return;
        if (!n || n->value == "-") { s.timer->set_text(std::nullopt, false); s.timer->set_time(std::nullopt); return; }
        const auto f = split(n->value);
        if (field(f, 0) == "x") { s.timer->set_text(field(f, 2), field(f, 1) == "1"); return; }
        const float left = static_cast<float>(to_double(f, 1));
        const bool running = field(f, 2) == "1";
        const float now = std::max(0.f, left - (running && tick > n->tick ? static_cast<float>(tick - n->tick) / 60.f : 0.f));
        // out of the text mode only when it is in it: set_text(nullopt) hides a shown timer, and set_time then shows it again
        // from its intro's first (faint) frame, every frame it is applied (user 2026-12-15: "timer is partially transparent in
        // demo rendering or replay editor")
        if (s.timer->text()) s.timer->set_text(std::nullopt, field(f, 3) == "1");
        s.timer->set_time(now);
    }
    int source_ = -1;
    std::size_t built_ = 0;
    std::map<std::string, std::vector<std::size_t>> by_kind_;
    std::map<std::string, std::optional<std::size_t>> applied_;
};

// The trick display's records ("hud_trick") at a tick: what to feed the display (score_feed watched_step) to show it.
class TrickPlayer {
public:
    struct Feed {
        bool reset = false;                // start the display clean (a jump), then the steps
        std::vector<online_hud::Step> steps;
    };
    Feed seek(int source, std::span<const Note> notes, std::uint64_t tick) {
        index(source, notes);
        Feed out;
        const auto it = std::upper_bound(records_.begin(), records_.end(), tick, [](std::uint64_t t, const auto& r) { return t < r.first; });
        if (it == records_.begin()) {
            if (fed_) { out.reset = true; fed_.reset(); }
            return out;
        }
        const std::size_t at = static_cast<std::size_t>(std::prev(it) - records_.begin());
        if (fed_ && *fed_ == at) return out;
        if (fed_ && at > *fed_ && at - *fed_ <= 60) {
            for (std::size_t i = *fed_ + 1; i <= at; ++i) out.steps.push_back({records_[i].second, online_hud::between(records_[i - 1].second, records_[i].second)});
        } else { // a jump: the display starts clean and is fed from the record before the last trick event within kJumpTicks of the
                 // tick (a trick's name comes with its event), so the trick on show then is on show now
            out.reset = true;
            std::size_t first = at;
            for (std::size_t i = at; i > 0 && records_[i].first + kJumpTicks >= tick; --i)
                if (records_[i].second.counts[online_hud::trick] != records_[i - 1].second.counts[online_hud::trick]) { first = i - 1; break; }
            out.steps.push_back({records_[first].second, {}});
            for (std::size_t i = first + 1; i <= at; ++i) out.steps.push_back({records_[i].second, online_hud::between(records_[i - 1].second, records_[i].second)});
        }
        fed_ = at;
        return out;
    }
    void clear() { source_ = -1; built_ = 0; records_.clear(); words_.clear(); fed_.reset(); }
    bool any() const { return !records_.empty(); }
    static constexpr std::uint64_t kJumpTicks = 360; // 6 s

private:
    void index(int source, std::span<const Note> notes) {
        if (source_ != source || notes.size() < built_) { source_ = source; built_ = 0; records_.clear(); words_.clear(); fed_.reset(); }
        for (; built_ < notes.size(); ++built_) {
            const auto& n = notes[built_];
            if (n.kind != "hud_trick" || n.value.empty()) continue;
            if (n.value[0] == 'k') {
                words_.clear();
                const char* p = n.value.c_str() + 1;
                while (*p) { while (*p == ' ' || *p == ',') ++p; if (!*p) break; char* end = nullptr; words_.push_back(static_cast<std::uint32_t>(std::strtoul(p, &end, 16))); if (end == p) break; p = end; }
            } else if (n.value[0] == '+' && !words_.empty()) {
                const char* p = n.value.c_str() + 1;
                while (*p) {
                    char* end = nullptr;
                    const auto i = std::strtoul(p, &end, 10);
                    if (end == p || *end != '=') break;
                    p = end + 1;
                    const auto v = static_cast<std::uint32_t>(std::strtoul(p, &end, 16));
                    if (end == p) break;
                    if (i < words_.size()) words_[i] = v;
                    p = *end == ',' ? end + 1 : end;
                }
            } else continue;
            if (const auto r = online_hud::decode(words_)) records_.emplace_back(n.tick, *r);
        }
    }
    int source_ = -1;
    std::size_t built_ = 0;
    std::vector<std::uint32_t> words_;
    std::vector<std::pair<std::uint64_t, online_hud::Record>> records_;
    std::optional<std::size_t> fed_;
};

// ==== TAS HUD ==== TrickPlayer::seek over a record per tick (a TAS run's kept pictures: `record(t)` the one after tick t - 1, nullptr
// where none): on from the tick fed last when that is up to 60 ticks back, else the jump (the display clean, fed from the record before
// the last trick event within kJumpTicks). `fed`: the tick fed last (the caller keeps it).
inline TrickPlayer::Feed trick_feed(const std::function<const online_hud::Record*(std::uint64_t)>& record, std::uint64_t tick,
                                    std::optional<std::uint64_t>& fed) {
    TrickPlayer::Feed out;
    if (!record(tick)) {
        if (fed) { out.reset = true; fed.reset(); }
        return out;
    }
    if (fed && *fed == tick) return out;
    std::uint64_t first = tick;
    if (fed && tick > *fed && tick - *fed <= 60 && record(*fed)) first = *fed;
    else {
        out.reset = true;
        for (std::uint64_t t = tick; t > 0 && t + TrickPlayer::kJumpTicks >= tick; --t) {
            const auto* a = record(t - 1);
            const auto* b = record(t);
            if (!a || !b) break;
            if (a->counts[online_hud::trick] != b->counts[online_hud::trick]) { first = t - 1; break; }
        }
        out.steps.push_back({*record(first), {}});
    }
    for (std::uint64_t t = first + 1; t <= tick; ++t)
        if (const auto *a = record(t - 1), *b = record(t); a && b) out.steps.push_back({*b, online_hud::between(*a, *b)});
    fed = tick;
    return out;
}

} // namespace demo_hud
