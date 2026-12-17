// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== demo files v2 ==== THE RUN'S HISTORY (research/DEMO_FILES.md "Version 2"): every tick since this map's load, kept always.
// F9 / F10 cut clips from it: a clip = the history up to its end + the range it shows, so verifying it re-runs the whole run from
// the load. The game says how the run started (the header: map, spawn, the skater's set-up, the pinned settings, the props), hands
// over each tick's row and each teleport asked from outside a tick, and says when the run did something a re-run cannot repeat
// yet (taint): a clip that reaches that tick is saved "unverifiable" with the reason. Every map load starts a new history.
#include "skate3/replay/demo_file.hpp"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace skate3::replay::demo {

class History {
public:
    static constexpr std::uint64_t buffer_ticks = 120 * 60; // F10: the last two minutes of 60 Hz ticks

    // The run's first tick: how it started. Whatever was kept before goes. `seal`: its clips are sealed (demo_file.hpp "seals": a
    // run played live on a pad, not a scripted, test or TAS run).
    void begin(Header header, bool seal = false) {
        header_ = std::move(header);
        seal_ = seal;
        rows_.clear();
        events_.clear();
        notes_.clear();
        taint_.reset();
        clip_from_.reset();
        on_ = true;
    }
    bool on() const { return on_; }
    const Header& header() const { return header_; }
    std::uint64_t ticks() const { return rows_.size(); }
    void record(const Row& row) { rows_.push_back(row); }
    // The row of a tick (nullptr past the end): the controller cam shows a tick's inputs.
    const Row* row(std::uint64_t tick) const { return tick < rows_.size() ? &rows_[static_cast<std::size_t>(tick)] : nullptr; }
    void note(const Teleport& event) { events_.push_back(event); }
    // A round event (Note) of this tick: an online round's hold, wipeout limit, set, play area.
    void note(Note event) { notes_.push_back(std::move(event)); }
    const std::vector<Note>& notes() const { return notes_; }
    // A "set" line of the header changed during the run (the Realistic Mod's "realistic_changes": each change with its tick, so a
    // clip that crosses it plays back with it).
    void set_setting(std::string key, std::string value) { header_.set(std::move(key), std::move(value)); }

    // The first tick a re-run cannot repeat, and why; a later one changes nothing. True when this call set it.
    bool taint(std::uint64_t tick, std::string why) {
        if (taint_) return false;
        taint_ = std::make_pair(tick, std::move(why));
        return true;
    }
    const std::optional<std::pair<std::uint64_t, std::string>>& tainted() const { return taint_; }

    // F9's clip: open from a tick (--demo-record: from the first), and closed once saved.
    void open_clip(std::uint64_t from) { clip_from_ = from; }
    void close_clip() { clip_from_.reset(); }
    const std::optional<std::uint64_t>& clip_from() const { return clip_from_; }

    // A clip [from, to) written as a demo file: the header with the clip's range (and "unverifiable" when the run did something
    // a re-run cannot repeat before `to`), the ticks up to `to`, the events. Written to `file`.part, then renamed.
    struct Saved {
        bool ok = false, sealed = false;
        std::uintmax_t bytes = 0;
        double milliseconds = 0.0;
        std::string error, unverifiable;
    };
    // The clip [from, to) copied out of the history, to be written on another thread (the history goes on growing meanwhile; packing
    // a clip's recorded frames takes seconds). nullopt: no such clip in this run.
    struct ClipCopy {
        Header header;
        std::vector<Row> rows;
        std::vector<Teleport> events;
        std::vector<Note> notes;
        bool seal = false;
    };
    std::optional<ClipCopy> copy_clip(std::uint64_t from, std::uint64_t to) const {
        if (!on_ || to <= from || to > rows_.size()) return std::nullopt;
        ClipCopy c{header_, std::vector<Row>(rows_.begin(), rows_.begin() + static_cast<std::ptrdiff_t>(to)), events_, {}, seal_};
        // The HUD's notes ("hud_*", the HUD a demo keeps) before the clip: only what its first tick still shows, per kind from the
        // last full value on (a value starting '+' changes the one before it). The other notes all (a re-run needs them).
        std::map<std::string, std::size_t> hud_from;
        for (std::size_t i = 0; i < notes_.size(); ++i)
            if (notes_[i].tick < from && notes_[i].kind.starts_with("hud_") && !notes_[i].value.starts_with('+')) hud_from[notes_[i].kind] = i;
        c.notes.reserve(notes_.size());
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            const auto& n = notes_[i];
            if (n.tick < from && n.kind.starts_with("hud_")) {
                const auto at = hud_from.find(n.kind);
                if (at == hud_from.end() || i < at->second) continue;
            }
            c.notes.push_back(n);
        }
        c.header.clip = std::make_pair(from, to);
        if (taint_ && taint_->first < to) c.header.unverifiable = taint_->second;
        return c;
    }
    // `track`: the clip's recorded frames (track.hpp), for the Replay Editor to play it at once.
    static Saved write_clip(const ClipCopy& c, const std::filesystem::path& file, std::span<const std::uint8_t> track = {}) {
        Saved out;
        out.unverifiable = c.header.unverifiable;
        const auto began = std::chrono::steady_clock::now();
        out.ok = demo::save(file, c.header, c.rows, c.events, c.notes, track, &out.error, c.seal);
        out.sealed = out.ok && c.seal && can_seal();
        std::error_code size_error;
        if (out.ok) out.bytes = skate3::io::file_size(file, size_error);
        out.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        return out;
    }
    Saved save(std::uint64_t from, std::uint64_t to, const std::filesystem::path& file, std::span<const std::uint8_t> track = {}) const {
        const auto c = copy_clip(from, to);
        if (!c) {
            Saved out;
            out.error = "no such clip in this run's history";
            return out;
        }
        return write_clip(*c, file, track);
    }

    // <folder>\<map>-<date>-<time><suffix>.s3demo, numbered (-2, -3, ...) rather than over a file already there.
    static std::filesystem::path clip_file(const std::filesystem::path& folder, const std::string& map, std::string_view suffix) {
        const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm tm{};
        localtime_s(&tm, &now);
        char stamp[32];
        std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &tm);
        const std::string stem = map + "-" + stamp + std::string(suffix);
        auto file = folder / (stem + ".s3demo");
        for (int n = 2; skate3::io::exists(file) && n < 100; ++n) file = folder / (stem + "-" + std::to_string(n) + ".s3demo");
        return file;
    }

    // ==== demo names ==== (Rename Demo, user 2026-12-09) a typed name as a demo file's name (without ".s3demo"): spaces and dots
    // trimmed from both ends (Windows drops trailing ones), then refused (nullopt, `why` says it) if empty, if it holds a character
    // Windows does not allow in a file name (\ / : * ? " < > | or a control character), or if it is a device name (CON, NUL, COM1 ...).
    static std::optional<std::string> clean_name(std::string_view typed, std::string* why = nullptr) {
        const auto say = [&](std::string text) { if (why) *why = std::move(text); return std::nullopt; };
        std::size_t a = 0, b = typed.size();
        while (a < b && (typed[a] == ' ' || typed[a] == '.')) ++a;
        while (b > a && (typed[b - 1] == ' ' || typed[b - 1] == '.')) --b;
        std::string name(typed.substr(a, b - a));
        if (name.empty()) return say("the name is empty");
        for (const char c : name)
            if (static_cast<unsigned char>(c) < 0x20 || std::string_view("\\/:*?\"<>|").find(c) != std::string_view::npos)
                return say(std::string("a file name cannot hold ") + c);
        std::string upper = name.substr(0, name.find('.'));
        for (auto& c : upper) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
        const bool device = upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL" ||
                            (upper.size() == 4 && (upper.starts_with("COM") || upper.starts_with("LPT")) && upper[3] >= '1' && upper[3] <= '9');
        if (device) return say(name + " is a name Windows keeps for itself");
        return name;
    }

private:
    bool on_ = false, seal_ = false;
    Header header_;
    std::vector<Row> rows_;
    std::vector<Teleport> events_;
    std::vector<Note> notes_;
    std::optional<std::pair<std::uint64_t, std::string>> taint_;
    std::optional<std::uint64_t> clip_from_;
};

} // namespace skate3::replay::demo
