// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== TAS ==== The game's side of the TAS tools mod (HOST, Community Edition; docs/TAS.md, research/TAS.md). One TAS session lives for
// the process: the core (opened once with the installed mod's key, tas/core_loader.hpp), its project, the file it is saved to. A TAS
// RUN is a run of the game started from the project's start (a header-only demo: demo_launch sets the map, spawn, skater and settings
// from it, the props and the population as a demo playback has them) whose ticks read the pad the core gives (play: the take; record:
// the player's pad, written into the take). Going back to an earlier tick = the run starts again and runs unseen to it (no in-process
// snapshots: research/DEMO_FILES.md).
#include "online_hud_record.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/replay/capture.hpp"
#include "skate3/replay/demo_file.hpp"
#include "skate3/tas/core_loader.hpp"
#include "skate3/tas/tas_screen.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace skate3::missions { struct ChallengeHud; }

namespace tas_host {

// ==== TAS in Party Play ==== the tick a party starts on in a TAS run (the game's own: once the scene has settled, frame 30): the take's
// first ticks (neutral) lead up to it, so every run of the event starts the party on the same tick.
inline constexpr std::uint64_t kPartyStartTick = 30;

// ==== TAS scrubbing ==== (user, 2026-12-03: "scrubbing the timeline makes it so it sometimes loads which is really anoyying and needs
// fixing pronto") no snapshots of the game exist, so going back to a tick re-runs the run from its start (a load). Instead the run keeps
// the PICTURE of every tick it shows (the Replay Editor's sample: bodies, skater pose, game camera, the extra actors), with that tick's
// checksum: the TAS screen shows a tick behind the game from it at once while the core still knows that very checksum for the inputs as
// they are (an edit before it or another take: not shown). Kept across the run's restarts (its pictures stay true for unchanged inputs).
// ==== TAS HUD ==== (user, 2026-12-16: "i still dont got the skate 3 party play UI when i change inputs, or rerunning also i want some
// debug info, like have i landed the speed im going") a picture also keeps what the HUD showed after its tick, so a viewed tick has its
// own HUD (the live one is the held game's, ticks ahead; its end-of-event cards are up) and the readout its own values.
struct Readout {
    int state = 0;                  // the physics state (PhysicsGround 100, PhysicsAir 200 ...)
    const char* phase = "";         // what the board is doing
    int wheels = 0;                 // wheels on the ground
    float speed = 0.f;              // m/s along the ground (in the air: across it)
    float vertical = 0.f;           // m/s up
    float height = 0.f;             // the deck's height (world Y, m)
    std::uint32_t air_ticks = 0;    // ticks since the board left the ground
    float takeoff_height = 0.f;     // the deck's height as it left the ground (in the air)
    std::uint64_t land_at = 0;      // the playhead where the last air ended (0: none yet), how: 1 clean, 2 sketchy, 3 bailed
    int land = 0;
    float land_height = 0.f, land_drop = 0.f; // that air's height and drop (m)
};
struct ViewFrame {
    std::uint64_t sum = 0;          // the checksum of the tick before (as the core stores it: never 0)
    skate3::replay::Sample sample;  // the picture at this playhead (after that tick)
    std::optional<online_hud::Record> trick; // ==== TAS HUD ==== the trick display's record
    std::shared_ptr<const skate3::missions::ChallengeHud> party; // a party's HUD (the same one as the tick before's while unchanged)
    std::optional<float> party_timer; // the challenge timer's seconds left
    Readout readout;
};
inline constexpr std::size_t kMaxViews = 36000; // ten minutes of ticks

struct State {
    bool tried = false;                               // the core was looked for (once a process)
    std::shared_ptr<skate3::tas::Core> core;
    std::string unavailable;                          // why not, for the player
    std::unique_ptr<skate3::tas::Session> session;    // a TAS project is open
    std::filesystem::path file;                       // its .s3tas (empty: not saved yet)
    std::filesystem::path start_demo;                 // the project's start as a header-only demo (what a TAS run launches from)
    std::optional<std::vector<std::string>> return_arguments; // the player's own game, for leaving the TAS
    bool restart = false;                             // the run must start again from the project's start (the main loop)
    bool leave = false;                               // back to the player's own game (the main loop)
    std::vector<std::filesystem::path> key_places;    // --tas-key files first, then the folders
    std::filesystem::path base;                       // gamedata (the playtest) or local (a dev run): tas\ (keys), tas-runs\ (projects)
    std::size_t runs = 0;                             // runs with the TAS screen so far (--tas-script's pieces, one a run)
    bool editor_open = false;                         // the graph editor was open when the run started again (it stays open)
    std::optional<std::pair<double, double>> view;    // and its view (first tick, ticks shown)
    std::optional<std::chrono::steady_clock::time_point> seek_began; // a restart or seek under way: when it was asked (the log's timing)
    std::vector<std::shared_ptr<const ViewFrame>> views; // by playhead (views[p]: the picture after tick p - 1)
    std::size_t view_count = 0;
    std::optional<skate3::tas::TasScreen::Pending> pending; // Record / Play from a viewed tick: done once the new run is there
    std::optional<std::uint64_t> seek_target;         // a seek under way (the core's control): the tick it runs to
    // the picture held while a seek runs (where the player was; user, 2026-12-03: "it seems to get hung up frame rate wise after
    // changing anything and rerunning": the run going again showed as a choppy fast-forward)
    std::shared_ptr<const ViewFrame> freeze;
    skate3::tas::TasScreen::Layout layout = skate3::tas::TasScreen::Layout::over_game; // the editor's layout (kept across runs)
    std::optional<std::array<int, 4>> tool_rect;      // the popped-out window's place on screen (it comes back there)
    int controller_cam = 0;                           // ==== TAS controller cam ==== 0 off, 1 Xbox, 2 PlayStation (kept across runs: the menu host is per scene)
    bool readout = true;                              // ==== TAS HUD ==== the debug readout (Ctrl+D)
    std::optional<std::uint64_t> done_tick;           // the last tick this run ran, and its checksum (this frame's picture is after it)
    std::uint64_t done_sum = 0;
};
inline State& state() { static State s; return s; }

inline void clear_views() {
    auto& s = state();
    s.views.clear();
    s.view_count = 0;
    s.done_tick.reset();
    s.freeze.reset();
}
// The picture shown now (a viewed tick's, else the last one the run showed), for holding while a seek runs.
inline std::shared_ptr<const ViewFrame> shown_picture(std::optional<std::uint64_t> viewed) {
    auto& s = state();
    const std::uint64_t p = viewed ? *viewed : (s.done_tick ? *s.done_tick + 1 : 0);
    for (std::uint64_t k = std::min<std::uint64_t>(p, s.views.empty() ? 0 : s.views.size() - 1) + 1; k-- > 0 && p - k <= 30;)
        if (k < s.views.size() && s.views[k]) return s.views[k];
    return nullptr;
}
// Whether this frame's picture (after tick done_tick) is still to be kept.
inline bool want_view(std::uint64_t playhead, std::uint64_t sum) {
    const auto& s = state();
    const bool have = playhead < s.views.size() && s.views[playhead];
    if (have) return s.views[playhead]->sum != sum;
    return s.view_count < kMaxViews;
}
inline void keep_view(std::uint64_t playhead, std::shared_ptr<const ViewFrame> frame) {
    auto& s = state();
    if (playhead >= s.views.size()) s.views.resize(static_cast<std::size_t>(playhead) + 1);
    const bool fresh = !s.views[playhead];
    s.views[playhead] = std::move(frame);
    if (fresh && ++s.view_count % 1200 == 0) std::cout << "TAS pictures kept: " << s.view_count << " ticks\n";
}
// The picture for a playhead: its own, or the nearest of the 30 before it the run showed (a frame can skip ticks), while the core knows
// the playhead's checksum and that picture's is the one it knows now. Playhead 0 (no tick run yet) shows the first tick's. nullptr: none.
inline const ViewFrame* view_frame(std::uint64_t playhead) {
    auto& s = state();
    if (!s.session) return nullptr;
    const std::uint64_t at = playhead ? playhead : 1;
    const std::uint64_t from = at > 30 ? at - 30 : 1;
    const auto sums = s.session->checks(from - 1, at - from + 1); // the checksums of ticks from - 1 .. at - 1
    if (sums.size() < at - from + 1 || !sums.back()) return nullptr;
    for (std::uint64_t p = at + 1; p-- > from;) {
        const auto sum = sums[static_cast<std::size_t>(p - from)];
        if (sum && p < s.views.size() && s.views[p] && s.views[p]->sum == sum) return s.views[p].get();
    }
    return nullptr;
}
// The picture on screen while a tick is viewed (not a seek's held one): its own, else (an edit before it) its old one until the inputs
// run again (`keep` holds that). nullptr: no tick viewed, or no picture.
inline const ViewFrame* viewed_frame(std::optional<std::uint64_t> viewed, std::shared_ptr<const ViewFrame>& keep) {
    if (!viewed) return nullptr;
    if (const auto* vf = view_frame(*viewed)) return vf;
    keep = shown_picture(viewed);
    return keep.get();
}
// ==== TAS HUD ==== the picture after the last tick the run ran (the game's own tick).
inline const ViewFrame* last_frame() {
    const auto& s = state();
    if (!s.done_tick) return nullptr;
    const auto p = *s.done_tick + 1;
    return p < s.views.size() ? s.views[p].get() : nullptr;
}
// How many playheads in [from, to) have their own picture of the inputs as they are (the core's checksum): the log's check that a load /
// re-run kept every tick.
inline std::uint64_t pictures(std::uint64_t from, std::uint64_t to) {
    auto& s = state();
    if (!s.session || to <= from || from == 0) return 0;
    const auto sums = s.session->checks(from - 1, to - from);
    std::uint64_t n = 0;
    for (std::uint64_t p = from; p < to && p - from < sums.size(); ++p)
        if (const auto sum = sums[static_cast<std::size_t>(p - from)]; sum && p < s.views.size() && s.views[p] && s.views[p]->sum == sum) ++n;
    return n;
}
// The frame's extra actors (the population, Party Play's ghosts: posed as the frame draws them) into the kept picture of this playhead,
// while it has none.
inline bool wants_actors(std::uint64_t playhead, std::uint64_t sum) {
    const auto& s = state();
    return playhead < s.views.size() && s.views[playhead] && s.views[playhead]->sum == sum && !s.views[playhead]->sample.actors.recorded;
}
inline void add_actors(std::uint64_t playhead, std::uint64_t sum, skate3::replay::Actors actors) {
    auto& s = state();
    if (!actors.recorded || !wants_actors(playhead, sum)) return;
    auto copy = std::make_shared<ViewFrame>(*s.views[playhead]);
    copy->sample.actors = std::move(actors);
    s.views[playhead] = std::move(copy);
}

inline std::filesystem::path runs_dir() { return state().base / "tas-runs"; }

// The core, opened once (the key places must be set). nullptr: state().unavailable says why.
inline skate3::tas::Core* core() {
    auto& s = state();
    if (!s.tried) {
        s.tried = true;
        auto places = s.key_places;
        places.push_back(s.base / "tas");
        const auto files = skate3::tas::find_key_files(places);
        std::string why;
        auto opened = skate3::tas::Core::open(skate3::tas::sealed_core(), files, &why);
        if (opened) {
            std::cout << "TAS core " << opened->version() << " opened with " << opened->key_file().filename().string() << '\n';
            s.core = std::shared_ptr<skate3::tas::Core>(std::move(opened));
        } else {
            s.unavailable = "TAS tools unavailable: " + why;
            std::cout << "TAS " << s.unavailable << " (" << files.size() << " key file(s) looked at)\n";
        }
    }
    return s.core.get();
}

inline std::unique_ptr<skate3::tas::Session> make_session() {
    if (!core()) return nullptr;
    return std::make_unique<skate3::tas::Session>(state().core, [](const std::string& line) { std::cout << "TAS core: " << line << '\n'; });
}

// The project's start written as a header-only demo (demo_launch reads it). false: it could not be written.
inline bool write_start_demo() {
    auto& s = state();
    if (!s.session) return false;
    std::filesystem::path dir = s.base / "tas-runs" / ".work";
    std::error_code ec;
    skate3::io::create_directories(dir, ec);
    s.start_demo = std::filesystem::absolute(dir / "start.s3demo", ec);
    skate3::io::ofstream out(s.start_demo, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "S3DEMO " << skate3::replay::demo::text_format_version << '\n' << s.session->start() << "ticks\nend 0\n";
    return static_cast<bool>(out);
}

// The start's header lines from a demo header (the run's own, with the TAS spot and heading).
inline std::string header_text(const skate3::replay::demo::Header& h) {
    std::ostringstream out;
    skate3::replay::demo::write_header_lines(out, h);
    return out.str();
}

// A pad (graph_skater.hpp PadState: buttons, triggers, sticks, subtype_7) as a TAS row.
template <class Pad>
inline S3TasPad row_of(const Pad& p) {
    S3TasPad r{};
    r.buttons = p.buttons;
    r.left_trigger = p.left_trigger;
    r.right_trigger = p.right_trigger;
    r.lx = p.left_x;
    r.ly = p.left_y;
    r.rx = p.right_x;
    r.ry = p.right_y;
    r.flags = p.subtype_7 ? 1 : 0;
    return r;
}

// Reads a .s3tas into a fresh session. "" = loaded.
inline std::string open_file(const std::filesystem::path& file) {
    auto& s = state();
    auto session = make_session();
    if (!session) return s.unavailable;
    skate3::io::ifstream in(file, std::ios::binary);
    if (!in) return "cannot read " + file.string();
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    std::string error;
    if (!session->load(bytes, &error)) return file.filename().string() + ": " + error;
    s.session = std::move(session);
    s.file = file;
    clear_views();
    if (!write_start_demo()) return "cannot write the TAS run's start";
    std::cout << "TAS opened " << file.string() << '\n';
    return "";
}

} // namespace tas_host
