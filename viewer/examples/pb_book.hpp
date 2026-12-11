// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== PB Leaderboard ==== (HOST, Community Edition; user, 2026-12-11: "want a PB leaderboard, so basically it shows a list of all the
// scores youve got on that session ... if someone saves a demo run while on this map it will show the demo file and allow you to
// click it to view the run") The book of every score a run got: one session = one challenge on one map (a Party Play game, a
// challenge pack's game, an online game), its runs best first, the demo saved of a run beside it.
//
// The file (local\mod-data\pb-leaderboard\pbs.txt; the playtest: gamedata\mod-data\...): a "pb-leaderboard 1" line, then tab-separated
// lines, a session's line before its runs':
//   S <key> <title> <type> <map> <mode> <kind>        kind: points | distance | time (HudLeaderboardScreen::value_text's layouts)
//   R <key> <player> <value> <fvalue> <when> <demo>   value: points; fvalue: metres / seconds; when: Unix seconds; demo: a file or empty
// A line that does not read is skipped (a newer file read by an older game keeps what it can).
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace skate3::viewer::pb {

enum class Kind { points, distance, time };

inline std::string_view kind_name(Kind k) { return k == Kind::distance ? "distance" : k == Kind::time ? "time" : "points"; }
inline Kind kind_of(std::string_view s) { return s == "distance" ? Kind::distance : s == "time" ? Kind::time : Kind::points; }

// One session: a challenge on a map. `key` names it ("party|cc_s3c_berm_turn|DownTown", "online|ots_dwtn_02_ol|DownTown").
struct Session {
    std::string key, title, type, map, mode; // mode: "party" / "online"
    Kind kind = Kind::points;
};

struct Run {
    std::string key, player;
    std::int64_t value = 0; // points
    double fvalue = 0.0;    // metres (distance) or seconds (time)
    std::int64_t when = 0;  // Unix seconds
    std::string demo;       // the demo saved of this run (its file), empty: none
};

// The score as the game's leaderboard writes it (HudLeaderboardScreen::value_text, without its "#").
inline std::string score_text(Kind kind, const Run& r) {
    char text[64];
    if (kind == Kind::time) {
        const double t = std::max(0.0, r.fvalue);
        const int whole = static_cast<int>(t);
        std::snprintf(text, sizeof text, "%d:%02d.%02d", whole / 60, whole % 60, static_cast<int>((t - whole) * 100.0));
        return text;
    }
    if (kind == Kind::distance) {
        std::snprintf(text, sizeof text, "%.1f", std::max(0.0, r.fvalue));
        return text;
    }
    const bool negative = r.value < 0;
    const auto digits = std::to_string(negative ? -r.value : r.value);
    std::string out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) out.push_back(',');
        out.push_back(digits[i]);
    }
    return negative ? "-" + out : out;
}

// a is better than b. Points and distance: more; time: less (a race's). INFERRED: the time layout's games are races.
inline bool better(Kind kind, const Run& a, const Run& b) {
    if (kind == Kind::time) return a.fvalue < b.fvalue;
    if (kind == Kind::distance) return a.fvalue > b.fvalue;
    return a.value > b.value;
}

// A file's path as the book keeps it (UTF-8) and back.
inline std::string path_text(const std::filesystem::path& p) {
    const auto u = p.u8string();
    return std::string(reinterpret_cast<const char*>(u.data()), u.size());
}
inline std::filesystem::path text_path(std::string_view s) {
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

// The text kept on one line of the file: tabs and line breaks become spaces.
inline std::string field(std::string_view s) {
    std::string out(s);
    for (auto& c : out)
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    return out;
}

class Book {
public:
    struct Summary {
        const Session* session = nullptr;
        std::size_t best = 0;   // into runs()
        std::size_t count = 0;  // runs
        std::int64_t last = 0;  // the newest run's time
        std::size_t demos = 0;  // runs with a demo
    };

    Book() = default;
    explicit Book(std::filesystem::path file) : file_(std::move(file)) {}
    const std::filesystem::path& file() const { return file_; }
    void set_file(std::filesystem::path file) { file_ = std::move(file); }

    bool load() {
        sessions_.clear();
        runs_.clear();
        skate3::io::ifstream in(file_, std::ios::binary);
        if (!in) return false;
        std::string line;
        bool first = true;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (first) {
                first = false;
                if (line.rfind("pb-leaderboard", 0) == 0) continue;
            }
            std::vector<std::string> f;
            std::size_t at = 0;
            while (true) {
                const auto tab = line.find('\t', at);
                f.push_back(line.substr(at, tab == std::string::npos ? std::string::npos : tab - at));
                if (tab == std::string::npos) break;
                at = tab + 1;
            }
            if (f[0] == "S" && f.size() >= 7) {
                Session s{f[1], f[2], f[3], f[4], f[5], kind_of(f[6])};
                sessions_[s.key] = std::move(s);
            } else if (f[0] == "R" && f.size() >= 6 && sessions_.contains(f[1])) {
                Run r;
                r.key = f[1];
                r.player = f[2];
                try {
                    r.value = std::stoll(f[3]);
                    r.fvalue = std::stod(f[4]);
                    r.when = std::stoll(f[5]);
                } catch (const std::exception&) { continue; }
                if (f.size() >= 7) r.demo = f[6];
                runs_.push_back(std::move(r));
            }
        }
        return true;
    }

    bool save() const {
        if (file_.empty()) return false;
        std::error_code ec;
        skate3::io::create_directories(file_.parent_path(), ec);
        auto temp = file_;
        temp += ".tmp";
        {
            skate3::io::ofstream out(temp, std::ios::binary | std::ios::trunc);
            if (!out) return false;
            out << "pb-leaderboard 1\n";
            for (const auto& [key, s] : sessions_) {
                out << "S\t" << field(s.key) << '\t' << field(s.title) << '\t' << field(s.type) << '\t' << field(s.map) << '\t'
                    << field(s.mode) << '\t' << kind_name(s.kind) << '\n';
                for (const auto& r : runs_) {
                    if (r.key != key) continue;
                    char f[64];
                    std::snprintf(f, sizeof f, "%.3f", r.fvalue);
                    out << "R\t" << field(r.key) << '\t' << field(r.player) << '\t' << r.value << '\t' << f << '\t' << r.when << '\t'
                        << field(r.demo) << '\n';
                }
            }
            if (!out) return false;
        }
        skate3::io::rename(temp, file_, ec);
        if (ec) {
            skate3::io::remove(file_, ec);
            skate3::io::rename(temp, file_, ec);
        }
        return !ec;
    }

    // A run's score in `s` (the session's title / type / kind updated to these). Returns the run's index.
    std::size_t add(const Session& s, std::string player, std::int64_t value, double fvalue, std::int64_t when) {
        sessions_[s.key] = s;
        Run r;
        r.key = s.key;
        r.player = std::move(player);
        r.value = value;
        r.fvalue = fvalue;
        r.when = when;
        runs_.push_back(std::move(r));
        return runs_.size() - 1;
    }

    void link_demo(std::size_t run, const std::filesystem::path& demo) {
        if (run < runs_.size()) runs_[run].demo = path_text(demo);
    }
    // A demo renamed (Rename Demo): the runs that pointed at its old file point at the new one. True when one did.
    bool rename_demo(const std::filesystem::path& from, const std::filesystem::path& to) {
        bool any = false;
        for (auto& r : runs_)
            if (!r.demo.empty() && text_path(r.demo) == from) { r.demo = path_text(to); any = true; }
        return any;
    }

    const Session* session(std::string_view key) const {
        const auto it = sessions_.find(std::string(key));
        return it == sessions_.end() ? nullptr : &it->second;
    }
    const std::vector<Run>& runs() const { return runs_; }
    const Run& run(std::size_t i) const { return runs_[i]; }

    // The session's runs, best first (a tie: the earlier run first).
    std::vector<std::size_t> ranked(std::string_view key) const {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < runs_.size(); ++i)
            if (runs_[i].key == key) out.push_back(i);
        const auto* s = session(key);
        const Kind kind = s ? s->kind : Kind::points;
        std::stable_sort(out.begin(), out.end(), [&](std::size_t a, std::size_t b) { return better(kind, runs_[a], runs_[b]); });
        return out;
    }

    // Every session with a run, the one played last first.
    std::vector<Summary> summaries() const {
        std::vector<Summary> out;
        for (const auto& [key, s] : sessions_) {
            const auto r = ranked(key);
            if (r.empty()) continue;
            Summary m;
            m.session = &s;
            m.best = r.front();
            m.count = r.size();
            for (const auto i : r) {
                m.last = std::max(m.last, runs_[i].when);
                if (!runs_[i].demo.empty()) ++m.demos;
            }
            out.push_back(m);
        }
        std::stable_sort(out.begin(), out.end(), [](const Summary& a, const Summary& b) { return a.last > b.last; });
        return out;
    }

    // A run's place in its session's ranking, 1 = the PB.
    std::size_t place(std::size_t run) const {
        if (run >= runs_.size()) return 0;
        const auto r = ranked(runs_[run].key);
        const auto it = std::find(r.begin(), r.end(), run);
        return it == r.end() ? 0 : static_cast<std::size_t>(it - r.begin()) + 1;
    }

private:
    std::filesystem::path file_;
    std::map<std::string, Session> sessions_;
    std::vector<Run> runs_;
};

// The game's one book (the scenes come and go; the book stays loaded): main.cpp writes the runs, the overlay and the Party Play map
// read them. Read at its first use (a menu a scene opens at its start may be first): local\mod-data\pb-leaderboard\pbs.txt, the mod's
// data folder (ModManager's "local", the game's working folder).
inline Book& book() {
    static Book b = [] {
        Book x(std::filesystem::absolute(std::filesystem::path("local") / "mod-data" / "pb-leaderboard" / "pbs.txt"));
        x.load();
        return x;
    }();
    return b;
}

} // namespace skate3::viewer::pb
