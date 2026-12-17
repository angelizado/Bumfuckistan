// SPDX-License-Identifier: GPL-3.0-only
// ==== Party Play ==== headless check of the Better Party Play tweaks (party_play_tweaks.hpp) on the retail graphs from the
// player's own db.big: the 3-2-1 skip, the instant restart and 1-Up's turn retry, each against an untouched game of the same
// challenge played by the challenge lab's HeadlessPartyGame (auto policy). No viewer, no rendering, no game data written.
//   skate3_party_tweaks_tests <db.big> [--trace]
#define SKATE3_PARTY_TWEAKS_STANDALONE 1
#include "party_play_tweaks.hpp"
#include "skate3/assets/apt_localization.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/missions/challenge_data.hpp"
#include "skate3/missions/challenge_natives.hpp"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace skate3::missions;
namespace tw = party_play::tweaks;

namespace {
bool trace = false;
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "PASS " : "FAIL ") << what << '\n';
    if (!ok) ++failures;
}

struct Run {
    bool finished = false, errors = false;
    int end_frame = -1;
    std::vector<std::pair<int, std::string>> states;   // frame, "from -> to"
    std::vector<std::pair<int, std::string>> teleports; // frame, "player N -> locator"
    std::vector<std::string> prints;
    std::string results; // the results rows and winner
    int countdowns = 0, max_countdown_frames = 0;       // HUD2.StartCountdown count; frames from it to leaving the countdown
    int skipped = 0, restarts = 0, retries = 0;
    int entries(const std::string& to) const { int n = 0; for (const auto& s : states) if (s.second.ends_with("-> " + to)) ++n; return n; }
};

// The fast-forward step as main.cpp runs it each update: fast_forward, and the ready screen answered at once. False once a run
// plays. (The deck viewer's host also makes its fades and teleport transitions instant meanwhile; HeadlessPartyGame keeps its own
// fade times, so the times below still hold those.)
bool instant_step(ChallengeRuntime& rt, ChallengeContext& ctx) {
    const bool on = tw::fast_forward(rt);
    if (on && ctx.results.dialog == "press_a") { ctx.results.dialog.clear(); rt.post("hudcomplete"); }
    return on;
}

// One headless game. `hook(rt, ctx, frame, run)` runs before every update (the deck viewer applies the tweaks there too).
using Hook = std::function<void(ChallengeRuntime&, ChallengeContext&, int, Run&)>;
Run play(const ChallengeDatabase& db, const std::string& name, int players, const Hook& hook, int frames = 60000, int round = 0) {
    Run run;
    const auto ch = db.challenge(name);
    if (!ch) { run.errors = true; return run; }
    HeadlessPartyGame game(players);
    game.auto_play = true;
    game.self = tw::with_round(db.data(*ch), ch->type, round); // 1-Up: one round's spot only (0 = all, the data as it is)
    ChallengeRuntime rt(db.graph(*ch), game.self, ch->key);
    ChallengeContext ctx;
    ctx.game_mode = 2;
    ctx.challenge_name = ch->name;
    ctx.challenge_type = ch->type;
    game.context = &ctx;
    register_challenge_natives(rt, game, ctx);
    rt.start();
    int countdown_serial = 0, countdown_from = -1;
    bool pause_seen = ctx.pause_disabled;
    for (int f = 0; f < frames; ++f) {
        if (hook) hook(rt, ctx, f, run);
        game.frame(rt, f);
        rt.tick();
        if (trace && ctx.pause_disabled != pause_seen) { pause_seen = ctx.pause_disabled; std::cout << "  [" << f << "] PAUSE " << (pause_seen ? "disabled" : "enabled") << " in " << rt.state() << '\n'; }
        if (ctx.hud.countdown.serial != countdown_serial) { countdown_serial = ctx.hud.countdown.serial; countdown_from = f; ++run.countdowns; }
        for (const auto& l : rt.take_log()) {
            if (trace) std::cout << "  [" << f << "] " << l << '\n';
            if (l.starts_with("STATE ")) {
                run.states.push_back({f, l.substr(6)});
                if (countdown_from >= 0 && l.find("countdown ->") != std::string::npos) {
                    run.max_countdown_frames = std::max(run.max_countdown_frames, f - countdown_from);
                    countdown_from = -1;
                }
            }
            if (l.starts_with("ERROR") || l.starts_with("MISSING")) run.errors = true;
            if (l.starts_with("print: ")) run.prints.push_back(l.substr(7));
        }
        for (const auto& l : game.take_log()) {
            if (trace) std::cout << "  [" << f << "] GAME " << l << '\n';
            if (l.starts_with("teleport ")) run.teleports.push_back({f, l.substr(9)});
        }
        if (game.finished()) { run.finished = true; run.end_frame = f; break; }
    }
    if (rt.failed()) run.errors = true;
    std::ostringstream r;
    r << "winner " << ctx.winner;
    for (const auto& row : ctx.results.rows) {
        r << " | " << row.name;
        for (const auto& v : row.values) r << ' ' << (v.kind == ChallengeValue::Kind::Number ? std::to_string(static_cast<long long>(v.n)) : v.s);
    }
    run.results = r.str();
    return run;
}

// The skip as the deck viewer runs it: every update, once per StartCountdown.
Hook skip_hook() {
    auto serial = std::make_shared<int>(0);
    return [serial](ChallengeRuntime& rt, ChallengeContext& ctx, int, Run& run) { if (tw::skip_countdown(rt, ctx, *serial)) ++run.skipped; };
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: skate3_party_tweaks_tests <db.big> [--trace]\n"; return 2; }
    { // ==== Skate 2 timer cut ==== (tw::RunTimerCut) only the run whose timer was seen running is cut; the timer id the HUD keeps
      // after the run must not cut the vote / teleport stretch that follows (user 2026-12-14: the round "just doesnt finish")
        ChallengeRuntime rt(ChallengeGraphCode{}, nullptr, 0);
        ChallengeContext c;
        tw::RunTimerCut cut;
        c.hud.timer.on = true;
        c.hud.timer.timer_id = rt.add_timer(0.05); // 3 frames
        bool ok = !cut.update(c, rt, false);       // running: scores
        for (int i = 0; i < 5; ++i) rt.advance_timers();
        ok = ok && cut.update(c, rt, false);       // ran out: cut
        rt.remove_timer(c.hud.timer.timer_id);
        ok = ok && cut.update(c, rt, false);       // taken away after it ran: still cut
        ok = ok && !cut.update(c, rt, true);       // pinned: the run is over
        ok = ok && !cut.update(c, rt, false);      // free again, the old id still on the HUD: not cut
        c.hud.timer.timer_id = rt.add_timer(1.0);
        ok = ok && !cut.update(c, rt, false);      // the next run's timer: scores
        check(ok, "Skate 2 timer cut: only the run whose timer ran out, not the stretch after it (vote, teleport)");
    }
    std::string only;
    int only_players = 2; // --players N: the traced game's player count
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--players" && i + 1 < argc) { only_players = std::atoi(argv[++i]); continue; }
        if (std::string(argv[i]) == "--trace") trace = true;
        else if (std::string(argv[i]) == "--states" && i + 1 < argc) only = argv[++i]; // test aid: one untouched game, traced
    }
    try {
        const ChallengeDatabase db(argv[1], {});
        { // ==== manual boxes ==== (user 2026-12-16: "the map park this that has a manual zone isnt there") the records' manual boxes:
          // Park This' is its scoring boundary, Rock Blocks' its spot box; Library Exit (a revert map) and a 1-Up (manuals on) have none
            const auto boxes = [&](const char* name) { const auto ch = db.challenge(name); return ch ? db.manual_boxes(*ch) : std::vector<std::string>{"missing"}; };
            check(boxes("ots_indu_03_ol") == std::vector<std::string>{"2c70170600250473"}, "Park This: manuals connect in its scoring boundary");
            check(boxes("ots_indu_02_ol") == std::vector<std::string>{"0008938203e38706"}, "Rock Blocks: its spot box");
            check(boxes("ots_univ_01_ol").empty() && boxes("1up_univ_01").empty(), "no manual box: a revert map without one, a 1-Up");
        }
        if (const char* pack_path = std::getenv("SKATE3_TWEAKS_PACK")) { // test aid: a DLC pack's language files and one key's text
            const skate3::assets::BigArchive pack(pack_path);
            const skate3::assets::BigEntry* category = nullptr; const skate3::assets::BigEntry* histogram = nullptr;
            for (const auto& e : pack.entries()) {
                std::string p = e.path;
                for (auto& c : p) c = c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (p.find("language") != std::string::npos) std::cout << "entry " << e.path << '\n';
                if (!p.starts_with("data/fe/languages/english/") || !p.ends_with(".bin")) continue;
                (p.find("_histogram_") != std::string::npos ? histogram : category) = &e;
            }
            if (category && histogram) {
                const auto loc = skate3::assets::AptLocalization::parse(pack.read(*category), pack.read(*histogram));
                const auto t = loc.find(only);
                std::string text = t ? std::string() : std::string("(missing)");
                if (t) for (const auto c : *t) text += c < 0x80 ? static_cast<char>(c) : '?'; // (a test aid's print: ASCII only)
                std::cout << "lookup " << only << ": " << text << '\n';
            } else std::cout << "no english category/histogram pair\n";
            return 0;
        }
        if (const char* e = std::getenv("SKATE3_TWEAKS_STRINGS"); e && !only.empty()) { // test aid: printable strings of each handler
            const auto ch = db.challenge(only);
            if (!ch) return 1;
            for (const auto& st : db.graph(*ch).states)
                for (const auto& h : st.handlers) {
                    std::string run, out;
                    for (const auto b : h.bytecode) {
                        if (b >= 32 && b < 127) run.push_back(static_cast<char>(b));
                        else { if (run.size() >= 4) out += run + " | "; run.clear(); }
                    }
                    std::cout << st.name << "/" << h.message << ": " << out << '\n';
                }
            return 0;
        }
        if (!only.empty()) {
            trace = true;
            if (std::getenv("SKATE3_TWEAKS_SOLO")) { // test aid: a traced solo game with the host's round plan
                auto plan = std::make_shared<tw::RoundPlan>(tw::round_plan(*db.data(*db.challenge(only)), 1, 0));
                const auto r = play(db, only, 1, [plan](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run&) {
                    if (tw::follow_rounds(rt, ctx, *plan)) std::cout << "  [" << f << "] HOST carried on (done " << plan->rounds_done << ")" << std::endl;
                });
                std::cout << "finished " << r.finished << " at " << r.end_frame << std::endl;
                return 0;
            }
            const auto r = play(db, only, only_players, [](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run&) {
                static bool sent = false; // with SKATE3_TWEAKS_RESTART_AT=<frame>: the restart there, if offered
                static const int at = [] { char* e = nullptr; std::size_t n = 0; int v = -1; if (_dupenv_s(&e, &n, "SKATE3_TWEAKS_RESTART_AT") == 0 && e) v = std::atoi(e); std::free(e); return v; }();
                if (!sent && at >= 0 && f >= at) { sent = true; std::cout << "  [" << f << "] RESTART " << (tw::can_restart(rt, ctx) ? "sent" : "not offered") << " in " << rt.state() << '\n'; if (tw::can_restart(rt, ctx)) tw::restart(rt); }
            });
            std::cout << "finished " << r.finished << " at " << r.end_frame << " errors " << r.errors << '\n';
            return 0;
        }
        const std::vector<std::string> challenges{"ots_univ_01_ol", "skate_dwtn_01", "hom_univ_01", "1up_univ_01"};
        std::map<std::string, Run> base;
        for (const auto& c : challenges) {
            base[c] = play(db, c, 2, {});
            check(base[c].finished && !base[c].errors, c + ": untouched game finishes (frame " + std::to_string(base[c].end_frame) + ", " +
                  std::to_string(base[c].countdowns) + " countdowns, longest " + std::to_string(base[c].max_countdown_frames) + " frames)");
        }

        // 1. The 3-2-1 skip: each StartCountdown's timer expires at once and the graph leaves its countdown within two updates;
        //    the game plays out to the same result. S.K.A.T.E. starts no countdown, so the skip never acts there.
        for (const auto& c : challenges) {
            const auto r = play(db, c, 2, skip_hook());
            check(r.finished && !r.errors, c + ": with the skip the game finishes (frame " + std::to_string(r.end_frame) + " v " + std::to_string(base[c].end_frame) + ")");
            check(r.skipped == r.countdowns, c + ": every countdown skipped (" + std::to_string(r.skipped) + " of " + std::to_string(r.countdowns) + ")");
            check(r.max_countdown_frames <= 2, c + ": countdown left within 2 updates of the 3-2-1 (" + std::to_string(r.max_countdown_frames) + ")");
            if (base[c].countdowns > 0) check(r.end_frame < base[c].end_frame, c + ": the game is shorter");
            check(r.results == base[c].results, c + ": same result (" + r.results + ")");
        }

        // 2. The instant restart (LB + D-pad Up / game.party.restart) 200 updates into the first run: the graph goes back through its
        //    setup and plays the whole event again to the same end.
        for (const auto& c : challenges) {
            auto done = std::make_shared<bool>(false);
            auto seen = std::make_shared<int>(-1);
            const auto r = play(db, c, 2, [done, seen](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run& run) {
                const bool running = rt.state() == "perform_run" || rt.state() == "challenge_running" || rt.state() == "wait_for_leader";
                if (running && *seen < 0) *seen = f;
                if (!*done && *seen >= 0 && f >= *seen + 200 && tw::can_restart(rt, ctx)) { tw::restart(rt); *done = true; ++run.restarts; }
            });
            const std::string first_setup = c.starts_with("1up") ? "setup_challenge" : c.starts_with("skate") ? "setup_skate" : "reset";
            check(r.restarts == 1, c + ": restart accepted while the run plays");
            check(r.finished && !r.errors, c + ": restarted game finishes (frame " + std::to_string(r.end_frame) + ")");
            check(r.entries(first_setup) == base[c].entries(first_setup) + 1,
                  c + ": its setup ran again (" + first_setup + " x" + std::to_string(r.entries(first_setup)) + ")");
            check(r.results == base[c].results, c + ": same result after the restart");
        }

        // 3. 1-Up's turn retry (LB + D-pad Down / game.party.retry_turn): before the line (30 updates into the run) and after it
        //    (120 updates, the auto line comes at 60). The same player runs again from the same round's start locator, the abandoned
        //    run is not scored (the turn's evaluation sees the old best score of 0), and the game ends as the untouched one.
        for (const int at : {30, 120}) {
            auto done = std::make_shared<bool>(false);
            auto seen = std::make_shared<int>(-1);
            auto retried_at = std::make_shared<int>(-1);
            const auto r = play(db, "1up_univ_01", 2, [=](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run& run) {
                if (rt.state() == "perform_run" && *seen < 0) *seen = f;
                if (!*done && *seen >= 0 && f == *seen + at) { *done = tw::retry_turn(rt, ctx); if (*done) { ++run.retries; *retried_at = f; } }
            });
            const std::string tag = "1up_univ_01: retry " + std::to_string(at) + " updates into the run";
            check(r.retries == 1, tag + ": accepted");
            check(r.finished && !r.errors, tag + ": game finishes (frame " + std::to_string(r.end_frame) + ")");
            check(r.entries("setup_run") == base["1up_univ_01"].entries("setup_run") + 1, tag + ": one extra setup_run");
            std::vector<std::string> after;
            for (const auto& t : r.teleports) if (t.first >= *retried_at && after.size() < 2) after.push_back(t.second);
            check(after.size() == 2 && after[0] == "player 0 -> _1up_univ_01_startlocator_round_1" && after[1] == "player 1 -> _1up_univ_01_waitlocator_round_1",
                  tag + ": player 1 back at round 1's start (" + (after.empty() ? std::string("no teleport") : after[0]) + ")");
            int first_scores = 0;
            for (const auto& p : r.prints) if (p.find("greater than old round best score of 0") != std::string::npos) ++first_scores;
            int base_scores = 0;
            for (const auto& p : base["1up_univ_01"].prints) if (p.find("greater than old round best score of 0") != std::string::npos) ++base_scores;
            check(first_scores == base_scores, tag + ": the abandoned run was not scored (" + std::to_string(first_scores) + " first scores, untouched " + std::to_string(base_scores) + ")");
            check(r.results == base["1up_univ_01"].results, tag + ": same result (" + r.results + ")");
        }
        // Not offered outside 1-Up (and not in a 1-Up state with no run to retry).
        {
            auto offered = std::make_shared<bool>(false);
            play(db, "ots_univ_01_ol", 2, [offered](ChallengeRuntime& rt, ChallengeContext& ctx, int, Run&) { if (tw::can_retry_turn(rt, ctx)) *offered = true; });
            check(!*offered, "ots_univ_01_ol: turn retry never offered outside 1-Up");
        }
        // 3b. 1-Up's round choice: each round of the game at the chosen spot (start and wait locators of that round only).
        for (const std::string c : {"1up_univ_01", "1up_dwtn_04"}) {
            const auto ch = db.challenge(c);
            const int rounds = ch ? tw::round_count(*db.data(*ch)) : 0;
            check(rounds == 3, c + ": 3 rounds in its rotation (" + std::to_string(rounds) + ")");
            for (int pick = 1; pick <= rounds; ++pick) {
                const auto r = play(db, c, 2, {}, 60000, pick);
                char tag[8];
                std::snprintf(tag, sizeof tag, "%d", pick);
                char tag2[8];
                std::snprintf(tag2, sizeof tag2, "%02d", pick);
                bool only = !r.teleports.empty();
                int rounds_played = r.entries("setup_round");
                for (const auto& t : r.teleports) {
                    const bool start = t.second.find("startlocator") != std::string::npos;
                    const auto pos = t.second.rfind("round_");
                    if (start && (pos == std::string::npos || (t.second.substr(pos + 6) != tag && t.second.substr(pos + 6) != tag2))) only = false;
                    if (!start && pos != std::string::npos && t.second.substr(pos + 6) != tag && t.second.substr(pos + 6) != tag2) only = false;
                }
                check(r.finished && !r.errors && only && rounds_played >= 2,
                      c + ": round " + std::to_string(pick) + " only: " + std::to_string(rounds_played) + " rounds all at its spot, game finishes (frame " + std::to_string(r.end_frame) + ")");
            }
            const auto all = play(db, c, 2, {}, 60000, 0);
            std::set<std::string> spots;
            for (const auto& t : all.teleports) if (t.second.find("startlocator") != std::string::npos) spots.insert(t.second.substr(t.second.find("-> ") + 3));
            check(all.finished && spots.size() == 3, c + ": All Rounds still rotates through the 3 start spots");
        }
        // 4. Three and four players with every tweak: the skip, a restart and a retry.
        for (const int players : {3, 4}) {
            auto serial = std::make_shared<int>(0);
            auto step = std::make_shared<int>(0);
            auto seen = std::make_shared<int>(-1);
            const auto r = play(db, "1up_univ_01", players, [=](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run& run) {
                if (tw::skip_countdown(rt, ctx, *serial)) ++run.skipped;
                if (rt.state() == "perform_run" && *seen < 0) *seen = f;
                if (*step == 0 && *seen >= 0 && f == *seen + 30 && tw::retry_turn(rt, ctx)) { *step = 1; ++run.retries; }
                if (*step == 1 && rt.state() == "perform_run" && f > *seen + 400 && tw::can_restart(rt, ctx)) { tw::restart(rt); *step = 2; ++run.restarts; }
            }, 120000);
            check(r.finished && !r.errors && r.retries == 1 && r.restarts == 1,
                  "1up_univ_01 " + std::to_string(players) + " players, skip + retry + restart: finishes (frame " + std::to_string(r.end_frame) + ")");
        }
        // 5. Instant restart / turn reload: after LB + D-pad Up (or Down in 1-Up) fast_forward expires the setup's waits every update
        //    until a run plays. Measured from the restart to the next play state, against the same restart without it.
        for (const auto& c : challenges) {
            int normal = 0;
            for (const bool instant : {false, true}) {
                auto step = std::make_shared<int>(0);
                auto seen = std::make_shared<int>(-1);
                auto at = std::make_shared<int>(-1);
                auto back = std::make_shared<int>(-1);
                auto ff = std::make_shared<bool>(false);
                const auto r = play(db, c, 2, [=](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run& run) {
                    if (tw::in_play(rt) && *seen < 0) *seen = f;
                    if (*step == 0 && *seen >= 0 && f >= *seen + 200 && tw::can_restart(rt, ctx)) { tw::restart(rt); *step = 1; *at = f; *ff = instant; ++run.restarts; return; }
                    if (*step == 1 && !tw::in_play(rt)) *step = 2;              // the setup has begun
                    if (*step == 2 && tw::in_play(rt)) { *step = 3; *back = f; } // playing again
                    if (*ff) *ff = instant_step(rt, ctx);
                });
                const int took = *back - *at;
                std::cout << "  " << c << (instant ? " instant" : " normal") << " restart: play again after " << took << " updates\n";
                check(r.finished && !r.errors && r.restarts == 1 && *back > 0, c + (instant ? ": instant" : ": normal") + " restart plays again and the game finishes");
                if (!instant) normal = took;
                // HeadlessPartyGame keeps its own fade / teleport times (the deck viewer's host runs them through; checked on that host by
                // buildsetter-party-play\party_host_check.cpp): here only the graph's waits go
                else check(took < normal, c + ": instant restart plays again sooner (" + std::to_string(took) + " v " + std::to_string(normal) + ")");
            }
        }
        // 5b. The spawn hold after an instant reset (Better Party Play): the reset stays fast, but the skipped countdown's timer is
        //     kept by fast_forward and runs kResetSpawnHoldSeconds (v kGoHoldSeconds at a run's start) before the run plays.
        check(tw::countdown_hold_seconds(false) == tw::kGoHoldSeconds && tw::countdown_hold_seconds(true) == tw::kResetSpawnHoldSeconds &&
              tw::kResetSpawnHoldSeconds > tw::kGoHoldSeconds, "spawn hold: the reset's hold is the longer tunable");
        for (const auto& c : challenges) {
            auto step = std::make_shared<int>(0);
            auto serial = std::make_shared<int>(0);
            auto hold = std::make_shared<int>(-1);
            auto left = std::make_shared<double>(0.0);
            auto ff = std::make_shared<bool>(false);
            const auto r = play(db, c, 2, [=](ChallengeRuntime& rt, ChallengeContext& ctx, int, Run& run) {
                if (*step == 0 && tw::in_play(rt) && tw::can_restart(rt, ctx)) { tw::restart(rt); *step = 1; *ff = true; ++run.restarts; return; }
                const auto& cd = ctx.hud.countdown;
                if (*ff) *ff = tw::fast_forward(rt, cd.on && cd.serial == *serial ? cd.value : -1) &&
                               !(ctx.results.dialog == "press_a" && (ctx.results.dialog.clear(), rt.post("hudcomplete"), false));
                if (*step == 1 && !tw::in_play(rt)) *step = 2;
                if (*step == 2 && tw::skip_countdown(rt, ctx, *serial, tw::kResetSpawnHoldSeconds)) {
                    *left = rt.timer_seconds_left(cd.value).value_or(0.0); *hold = 0; *step = 3; ++run.skipped; return;
                }
                if (*step == 3) { if (tw::in_play(rt)) *step = 4; else ++*hold; }
                if (*step == 0 || *step >= 4) tw::skip_countdown(rt, ctx, *serial);
            });
            std::cout << "  " << c << " reset spawn hold: " << *hold << " updates, " << *left << " s on the timer\n";
            if (*step < 3) continue; // no countdown after this challenge's reset
            check(r.finished && !r.errors, c + ": with the reset's spawn hold the game finishes");
            check(*left > tw::kResetSpawnHoldSeconds - 0.05, c + ": the reset's countdown timer holds the spawn time (" + std::to_string(*left) + " s)");
            check(*hold >= 50, c + ": fast_forward kept the spawn hold (" + std::to_string(*hold) + " updates before play)");
        }
        // 5c. The 3-2-1 kept (the mod page's "3-2-1 Countdown" on): a round reset fast-forwards its setup, not the countdown
        //     (fast_forward_keep), which counts the player in again as at the game's start. Reported 2026-12-07: "after restarting
        //     Spot Battle or 1-UP, the countdown no longer works and immediately displays GO!" (the reset expired the 3-2-1's timer
        //     with the other waits). Measured: the updates from the reset's HUD2.StartCountdown to the run.
        for (const auto& c : challenges) {
            for (const bool kept : {false, true}) {
                auto step = std::make_shared<int>(0);
                auto serial = std::make_shared<int>(-1);
                auto from = std::make_shared<int>(-1);
                auto counted = std::make_shared<int>(-1);
                auto ff = std::make_shared<bool>(false);
                const auto r = play(db, c, 2, [=](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run& run) {
                    const auto& cd = ctx.hud.countdown;
                    if (*step == 0 && tw::in_play(rt) && tw::can_restart(rt, ctx)) { tw::restart(rt); *step = 1; *serial = cd.serial; *ff = true; ++run.restarts; return; }
                    if (*ff) *ff = tw::fast_forward(rt, tw::fast_forward_keep(ctx, 0, kept)) &&
                                   !(ctx.results.dialog == "press_a" && (ctx.results.dialog.clear(), rt.post("hudcomplete"), false));
                    if (*step == 1 && cd.serial != *serial) { *step = 2; *from = f; }       // the reset's 3-2-1 started
                    if (*step == 2 && tw::in_play(rt)) { *step = 3; *counted = f - *from; } // the run plays
                });
                if (*step < 3) continue; // no countdown after this challenge's reset (S.K.A.T.E.)
                std::cout << "  " << c << " reset with the 3-2-1 " << (kept ? "kept" : "not kept") << ": " << *counted << " updates of countdown\n";
                check(r.finished && !r.errors, c + ": a reset with the 3-2-1 " + (kept ? "kept" : "not kept") + " finishes");
                if (kept) check(*counted >= 150, c + ": a kept 3-2-1 counts in after a round reset (" + std::to_string(*counted) + " updates)");
                else check(*counted <= 3, c + ": without it the reset's countdown is gone at once (" + std::to_string(*counted) + " updates)");
            }
        }
        { // the same for 1-Up's turn reload (LB + D-pad Up in a 1-Up: retry_turn)
            auto seen = std::make_shared<int>(-1);
            auto at = std::make_shared<int>(-1);
            auto back = std::make_shared<int>(-1);
            auto ff = std::make_shared<bool>(false);
            const auto r = play(db, "1up_univ_01", 2, [=](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run& run) {
                if (rt.state() == "perform_run" && *seen < 0) *seen = f;
                if (*at < 0 && *seen >= 0 && f == *seen + 30 && tw::retry_turn(rt, ctx)) { *at = f; *ff = true; ++run.retries; return; }
                if (*at >= 0 && *back < 0 && f > *at && rt.state() == "perform_run") *back = f;
                if (*ff) *ff = tw::fast_forward(rt, tw::fast_forward_keep(ctx, 0, true)) &&
                               !(ctx.results.dialog == "press_a" && (ctx.results.dialog.clear(), rt.post("hudcomplete"), false));
            });
            check(r.finished && !r.errors && r.retries == 1 && *back - *at >= 150,
                  "1up_univ_01: a kept 3-2-1 counts in after the turn reload (" + std::to_string(*back - *at) + " updates)");
        }
        {
            auto seen = std::make_shared<int>(-1);
            auto at = std::make_shared<int>(-1);
            auto back = std::make_shared<int>(-1);
            auto ff = std::make_shared<bool>(false);
            const auto r = play(db, "1up_univ_01", 2, [=](ChallengeRuntime& rt, ChallengeContext& ctx, int f, Run& run) {
                if (rt.state() == "perform_run" && *seen < 0) *seen = f;
                if (*at < 0 && *seen >= 0 && f == *seen + 30 && tw::retry_turn(rt, ctx)) { *at = f; *ff = true; ++run.retries; return; }
                if (*at >= 0 && *back < 0 && f > *at && rt.state() == "perform_run") *back = f;
                if (*ff) *ff = instant_step(rt, ctx);
            });
            check(r.finished && !r.errors && r.retries == 1 && *back - *at <= 75,
                  "1up_univ_01: instant turn reload is running again within 75 updates (" + std::to_string(*back - *at) + ")");
            check(r.results == base["1up_univ_01"].results, "1up_univ_01: same result after the instant turn reload (" + r.results + ")");
        }

        // 6. Solo 1-Up (Better Party Play): the graph alone ends at once with one player; the host carries the rounds on with the
        //    lone player's runs. All Rounds plays every spot of the rotation once, a chosen round that round only; then the results.
        //    The run of each round is the player's (perform_run), scored as usual (end_run sets the round's score).
        const auto rounds_hook = [&db](const std::string& name, int players, int round_choice, int* carried) {
            auto plan = std::make_shared<tw::RoundPlan>();
            auto made = std::make_shared<bool>(false);
            return Hook([&db, name, players, round_choice, plan, made, carried](ChallengeRuntime& rt, ChallengeContext& ctx, int, Run&) {
                if (!*made) { const auto ch = db.challenge(name); *plan = tw::round_plan(*db.data(*ch), players, round_choice); *made = true; }
                if (tw::follow_rounds(rt, ctx, *plan) && carried) ++*carried;
            });
        };
        {
            const auto lone = play(db, "1up_univ_01", 1, {});
            check(lone.entries("perform_run") == 0, "1up_univ_01: the retail graph alone ends with no run (\"not enough competitors\")");
            for (const std::string c : {"1up_univ_01", "1up_dwtn_04"}) {
                const auto ch = db.challenge(c);
                const int spots = tw::round_count(*db.data(*ch));
                int carried = 0;
                const auto all = play(db, c, 1, rounds_hook(c, 1, 0, &carried), 60000, 0);
                std::set<std::string> starts;
                for (const auto& t : all.teleports) if (t.second.find("startlocator") != std::string::npos) starts.insert(t.second.substr(t.second.find("-> ") + 3));
                check(all.finished && !all.errors && all.entries("perform_run") >= 2 * spots && all.results.find(" 1 " + std::to_string(spots)) != std::string::npos && starts.size() == static_cast<std::size_t>(spots),
                      c + ": solo All Rounds plays its rounds (" + std::to_string(all.entries("perform_run")) + " runs) at " + std::to_string(starts.size()) + " spots of " +
                      std::to_string(spots) + ", then the results (frame " + std::to_string(all.end_frame) + ", " + all.results + ")");
                for (int pick = 1; pick <= spots; ++pick) {
                    const auto one = play(db, c, 1, rounds_hook(c, 1, pick, nullptr), 60000, pick);
                    bool at_pick = true;
                    for (const auto& t : one.teleports)
                        if (t.second.find("startlocator") != std::string::npos && t.second.find(std::to_string(pick)) == std::string::npos) at_pick = false;
                    check(one.finished && !one.errors && one.entries("perform_run") == 2 && at_pick,
                          c + ": solo Round " + std::to_string(pick) + " plays its round (" + std::to_string(one.entries("perform_run")) + " runs) at its spot, then the results");
                }
                // two players, a chosen round: one round (both players' runs), then the results; All Rounds untouched
                const auto duo = play(db, c, 2, rounds_hook(c, 2, 2, nullptr), 60000, 2);
                check(duo.finished && !duo.errors && duo.entries("perform_run") == 2 && duo.entries("setup_round") == 1,
                      c + ": two players, Round 2: one round of " + std::to_string(duo.entries("perform_run")) + " runs, then the results");
                const auto duo_all = play(db, c, 2, rounds_hook(c, 2, 0, nullptr));
                const auto plain = play(db, c, 2, {});
                check(duo_all.results == plain.results && duo_all.end_frame == plain.end_frame, c + ": two players, All Rounds is the retail game");
            }
            // with the 3-2-1 removed too
            auto plan = std::make_shared<tw::RoundPlan>();
            auto serial = std::make_shared<int>(0);
            const auto ch = db.challenge("1up_univ_01");
            *plan = tw::round_plan(*db.data(*ch), 1, 0);
            const auto fast = play(db, "1up_univ_01", 1, [plan, serial](ChallengeRuntime& rt, ChallengeContext& ctx, int, Run& run) {
                if (tw::skip_countdown(rt, ctx, *serial)) ++run.skipped;
                tw::follow_rounds(rt, ctx, *plan);
            });
            check(fast.finished && !fast.errors && fast.skipped == fast.countdowns && fast.max_countdown_frames <= 2,
                  "1up_univ_01: solo with no 3-2-1 (" + std::to_string(fast.skipped) + " countdowns skipped)");
            const auto spot = play(db, "ots_univ_01_ol", 1, skip_hook());
            check(spot.finished && !spot.errors && spot.entries("challenge_running") >= 3,
                  "ots_univ_01_ol: one player plays its attempts and finishes (" + std::to_string(spot.entries("challenge_running")) + " runs)");
        }
    } catch (const std::exception& e) {
        std::cerr << "ERROR " << e.what() << '\n';
        return 1;
    }
    std::cout << (failures ? "FAILED " : "ALL PASSED ") << failures << " failures\n";
    return failures ? 1 : 0;
}
