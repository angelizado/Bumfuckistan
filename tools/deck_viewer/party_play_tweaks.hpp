// SPDX-License-Identifier: GPL-3.0-only
// ==== Better Party Play ==== (the built-in mod, config.ini [mods] party_play_plus): the 3-2-1 removed, the instant round reset,
// 1-Up's round choice and solo 1-Up.
//
// HOST (not TU3): the Better Party Play mod's changes. With the mod off, nothing here runs and Party Play is unchanged. They work on the challenge's own graph (missions/challenge_runtime) the same way in the deck viewer and in the
// headless check (tools/deck_viewer/party_play_tweaks_tests.cpp):
// - skip_countdown: HUD2.StartCountdown names the ChallengeTimer the 3-2-1 counts (ChallengeHud::Countdown::value); expiring that
//   timer now (frames 0) makes the next update send its timerexpired, which is what the countdown state waits for (spot_battle /
//   hall_of_meat / 1up countdown -> the run). S.K.A.T.E. has no countdown state and never starts one.
// - restart: the pause menu's Restart Challenge without its popup: `restartchallenge` to the graph (every party graph's global
//   handler: S.K.A.T.E. restarted -> setup_skate, Spot Battle / Hall of Meat challenge_cleanup -> reset, 1-Up setup_challenge: the
//   whole event again with the same players), offered when the pause menu would be (the graph has not disabled it with
//   Pause.DisablePauseMenuAndBackpack: not in the intro or a ready screen's setup). 1up disables the pause menu for the whole game
//   (the retail Start menu never opens in a 1-Up), so there the restart is offered in its countdown and run states instead. A
//   finished event restarts through the host's own rematch.
// - retry_turn (1-Up only): the current player's run again. 1up's turn is setup_run -> countdown -> perform_run -> end_run, and the
//   run is scored and the turn order advanced only in end_run (vars.RoundOrderIndex, the round best, letters), so going back to
//   setup_run from the countdown or the run replays the same player's turn at the same round's locators without counting the
//   abandoned attempt. The abandoned states' timers (the countdown, the run's time limit) are removed first so their expiries do not
//   reach setup_run.
#pragma once
#if defined(SKATE3_HAS_MISSIONS) || defined(SKATE3_PARTY_TWEAKS_STANDALONE)
#include "skate3/missions/challenge_natives.hpp"
#include "skate3/missions/challenge_runtime.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace party_play::tweaks {
namespace sm = skate3::missions;

inline bool is_1up(const sm::ChallengeContext& ctx) { return ctx.challenge_type == 32; }

// ==== Skate 2 timer cut ==== (party_play_host.hpp, online_challenge.hpp; HOST, user 2026-12-13: "just make skate 2 challenges cut the
// points off at the end of the timer") on once the run timer the HUD shows (HUD2.StartTimer) has run out or was taken away after it
// was seen running in this stretch of skating. Only that run (user 2026-12-14: "sometimes at the end of your skate 2 round, your round
// just doesnt finish"): hud.timer keeps the removed timer's id for the rest of the game, so every later unpinned stretch (the vote, the
// next round's teleport) was cut too and online sent no vote and no teleport-finished. reset() when the skater is pinned or moved.
struct RunTimerCut {
    bool running = false, on = false;
    bool update(const sm::ChallengeContext& c, const sm::ChallengeRuntime& rt, bool pinned) {
        if (pinned) { reset(); return false; }
        const auto left = c.hud.timer.on && c.hud.timer.timer_id >= 0 ? rt.timer_seconds_left(c.hud.timer.timer_id) : std::nullopt;
        if (left && *left > 0.) running = true, on = false;
        else if (running) on = true;
        return on;
    }
    void reset() { running = on = false; }
};

// ==== Better Party Play ==== tunables: GO! stays up (the skater held) this long at a run's start; after a round reset (LB + D-pad
// Up / Down, a restart) the hold is longer so the skater has spawned in fully before the timer starts. The reset itself stays instant.
inline constexpr double kGoHoldSeconds = 0.5;
inline constexpr double kResetSpawnHoldSeconds = 1.0;
inline constexpr double countdown_hold_seconds(bool after_reset) { return after_reset ? kResetSpawnHoldSeconds : kGoHoldSeconds; }

// Expires the 3-2-1's timer once per HUD2.StartCountdown (serial). True when it did.
inline bool skip_countdown(sm::ChallengeRuntime& rt, const sm::ChallengeContext& ctx, int& skipped_serial, double seconds = 0.0) {
    const auto& cd = ctx.hud.countdown;
    if (!cd.on || cd.serial == skipped_serial) return false;
    const auto left = rt.timer_seconds_left(cd.value);
    if (!left || *left <= 0.0) return false;
    skipped_serial = cd.serial;
    return rt.reset_timer(cd.value, seconds); // 0 = at once; Better Party Play holds GO! for 0.5 s
}

// As the pause menu's Restart Challenge row: not while the graph keeps the pause menu off (the intro, the ready screen's setup).
inline bool can_restart(const sm::ChallengeRuntime& rt, const sm::ChallengeContext& ctx) {
    if (rt.failed()) return false;
    if (is_1up(ctx)) return rt.state() == "countdown" || rt.state() == "perform_run";
    return !ctx.pause_disabled;
}
inline void restart(sm::ChallengeRuntime& rt) { rt.post("restartchallenge"); }

// ---- Instant restart / turn reload (HOST). After LB + D-pad Up / Down the graph walks its setup again (fade-out delay, the
// teleports, the fade-in delay, the 3-2-1; Spot Battle / Hall of Meat also the intro fly-through), about 2.5 s plus the ready screen.
// fast_forward expires every timer the graph is waiting on until a run is playing again, so each setup step follows on the next
// update; the host also makes its fades and the NIS instant and answers the ready screen (main.cpp). The graph's own order of
// steps is kept: only the waits go.
inline bool in_play_state(const std::string& s) {
    return s == "perform_run" || s == "challenge_running" || s == "wait_for_leader" || s == "wait_for_follower";
}
inline bool in_play(const sm::ChallengeRuntime& rt) { return in_play_state(rt.state()); }
// True while it is still fast-forwarding (not in play yet). `keep`: a timer left running (the skipped countdown's spawn hold).
inline bool fast_forward(sm::ChallengeRuntime& rt, int keep = -1) {
    if (rt.failed() || in_play(rt)) return false;
    for (const auto& t : rt.timers()) if (t.frames_left > 0 && t.id != keep) rt.reset_timer(t.id, 0.0);
    return true;
}
// The timer a round reset's fast-forward leaves running (fast_forward's `keep`): the countdown's, when this game removed its 3-2-1
// (`skipped_serial`: the GO! hold, skip_countdown) or keeps the 3-2-1 (`countdown_kept`: the mod page's "3-2-1 Countdown" on). The
// reset is then instant up to the countdown, which counts the player in as at the game's start. Before 2026-12-07 a kept 3-2-1 was
// expired with the setup's other waits, so GO! came at once after every round reset (reported: "after restarting Spot Battle or
// 1-UP, the countdown no longer works and immediately displays GO!"). -1: nothing is kept.
inline int fast_forward_keep(const sm::ChallengeContext& ctx, int skipped_serial, bool countdown_kept) {
    const auto& cd = ctx.hud.countdown;
    return cd.on && (countdown_kept || cd.serial == skipped_serial) ? cd.value : -1;
}

inline bool can_retry_turn(const sm::ChallengeRuntime& rt, const sm::ChallengeContext& ctx) {
    return is_1up(ctx) && !rt.failed() && (rt.state() == "countdown" || rt.state() == "perform_run");
}
inline bool retry_turn(sm::ChallengeRuntime& rt, sm::ChallengeContext& ctx) {
    if (!can_retry_turn(rt, ctx)) return false;
    for (const auto& t : rt.timers()) rt.remove_timer(t.id); // the abandoned countdown / run timers
    ctx.hud.countdown.on = false;
    ctx.hud.timer.on = false;
    rt.change_state("setup_run");
    return true;
}

// ---- 1-Up round choice (game.party.set_start_choices). RECOVERED: 1up's setup_round takes each round's spot from
// self.StartLocationRotation[vars.CurrentStartIndex] and self.WaitLocationRotation[vars.CurrentWaitIndex], both stepping through their
// lists (Count) round after round until the game is won (1up_dwtn_04 / 1up_univ_01: three start spots; one or three wait spots).
// HOST: playing one round's spot = those two lists cut down to that round's entry (the wait list's entry at the same place, wrapped),
// so every round of the game is played there. Round 0 = all rounds (the challenge's own data).
inline int round_count(const sm::ChallengeDataProvider& self) {
    const auto v = self.field("StartLocationRotation");
    return v ? static_cast<int>(v->items.size()) : 0;
}
class OneRoundData final : public sm::ChallengeDataProvider {
public:
    OneRoundData(std::shared_ptr<const sm::ChallengeDataProvider> base, int round) : base_(std::move(base)), round_(round) {}
    std::optional<sm::ChallengeValue> field(std::string_view name) const override {
        auto v = base_->field(name);
        if (!v || (name != "StartLocationRotation" && name != "WaitLocationRotation") || v->items.empty()) return v;
        sm::ChallengeValue one = sm::ChallengeValue::table();
        one.items.push_back(v->items[static_cast<std::size_t>(round_ - 1) % v->items.size()]);
        for (const auto& [k, f] : v->fields) one.set(k, k == "Count" ? sm::ChallengeValue::number(1) : f);
        return one;
    }
private:
    std::shared_ptr<const sm::ChallengeDataProvider> base_;
    int round_;
};
// The challenge's data with 1-Up's round `round` (1-based) only; any other round / challenge: the data as it is.
inline std::shared_ptr<const sm::ChallengeDataProvider> with_round(std::shared_ptr<const sm::ChallengeDataProvider> self, int challenge_type, int round) {
    if (challenge_type != 32 || round <= 0 || !self || round > round_count(*self)) return self;
    return std::make_shared<OneRoundData>(std::move(self), round);
}

// ---- Rounds (1-Up). RECOVERED (the 1up stategraph, headless lab): a round is setup_round, then runs (setup_run .. end_run): each
// run must one-up the round's best score, the first sets it; a miss is a letter and ends the round (end_round). Letters up to
// MaxLetters eliminate. setup_round, and end_run with a round over, end the game when fewer than two competitors are left ("Challenge
// ended early because there are not enough competitors to continue!": ChallengeOver = true), and end_round's timer then goes to
// highlight_reel -> show_results instead of round_highlight -> setup_round.
// HOST (Better Party Play):
// - Solo: one player plays 1-Up's own loop: he sets the round's score, then has to one-up it himself run after run; a miss is a
//   letter and ends the round, the next round goes to the next spot, and the game ends at the round limit or when he is out. Where
//   the graph would end the game for want of a second competitor, the host carries on: at a round's end it clears ChallengeOver
//   (end_round's timer goes on to the next round); at setup_round's early end (no run yet) it drops that end's timers and message
//   and goes to setup_run (setup_round has already set the round up: its spot, the run order, the best score reset).
// - The round limit: All Rounds solo = every spot of the rotation once; a chosen round (round_choice > 0) = that round, solo or
//   not: after it, ChallengeOver is set before end_round's timer reads it, so the results come without another round. All Rounds
//   with two or more players is untouched (until elimination).
struct RoundPlan {
    int players = 2;      // the party's players
    int limit = 0;        // rounds to play: 0 = the graph's own end
    int rounds_done = 0;  // rounds with at least one run, ended
    bool ran = false;     // a run since the last end_round
    std::uint64_t seen_entry = ~0ull;
};
inline bool challenge_over(const sm::ChallengeRuntime& rt) {
    const auto v = rt.var("ChallengeOver", 1);
    return v && v->truthy();
}
inline bool anyone_eliminated(const sm::ChallengeRuntime& rt) {
    const auto c = rt.var("Competitor", 3);
    if (!c) return false;
    for (const auto& item : c->items) if (const auto* e = item.get("Eliminated"); e && e->truthy()) return true;
    return false;
}
// After each runtime update. True when it changed the game's course (for the host's log).
inline bool follow_rounds(sm::ChallengeRuntime& rt, sm::ChallengeContext& ctx, RoundPlan& plan) {
    if (!is_1up(ctx) || rt.failed()) return false;
    if (rt.state() == "setup_challenge") { plan.rounds_done = 0; plan.ran = false; } // a restart (restartchallenge) starts the count again
    if (rt.state() == "perform_run") plan.ran = true;
    if (rt.state() != "end_round" || rt.state_entries() == plan.seen_entry) return false;
    plan.seen_entry = rt.state_entries();
    const bool over = challenge_over(rt);
    const bool solo = plan.players == 1;
    if (plan.ran) { // a played round ends
        plan.ran = false;
        ++plan.rounds_done;
        if (plan.limit > 0 && plan.rounds_done >= plan.limit) {
            if (!over) rt.set_var("ChallengeOver", sm::ChallengeValue::boolean(true));
            return !over;
        }
        if (over && solo && !anyone_eliminated(rt)) { // only for want of a second competitor: on to the next round
            rt.set_var("ChallengeOver", sm::ChallengeValue::boolean(false));
            ctx.hud.central = {};
            ++ctx.hud.central.serial;
            return true;
        }
        return false;
    }
    if (over && solo && !anyone_eliminated(rt) && (plan.limit <= 0 || plan.rounds_done < plan.limit)) {
        // setup_round's early end for a lone player: play the round it has just set up
        for (const auto& t : rt.timers()) rt.remove_timer(t.id);
        rt.set_var("ChallengeOver", sm::ChallengeValue::boolean(false));
        ctx.hud.central = {};
        ++ctx.hud.central.serial;
        ctx.challenge_completed = false;
        rt.change_state("setup_run");
        return true;
    }
    return false;
}
// The plan for a 1-Up: All Rounds (round_choice 0) solo = every spot once; a chosen round = one round.
// ---- Infinite Rounds (Spot Battle; user 2026-12-04: "add infinite rounds ... in party play"): the online 0.3.6 option's rule
// (online_challenge.hpp EndlessRounds, the Skate 2 Rust port's AttribHost::field_override): NumRounds reads infinity, so no
// round is the last. The pause menu's End Challenge sets it to 0 in the script's own table (pc_end_spot_battle_now of
// sm::spot_battle_online_graph) and the battle ends through its own last-round end. round_choice -1 asks for it.
class EndlessRoundsData final : public sm::ChallengeDataProvider {
public:
    explicit EndlessRoundsData(std::shared_ptr<const sm::ChallengeDataProvider> base) : base_(std::move(base)) {}
    std::optional<sm::ChallengeValue> field(std::string_view name) const override {
        if (name == "NumRounds") return sm::ChallengeValue::number(std::numeric_limits<double>::infinity());
        return base_->field(name);
    }
private:
    std::shared_ptr<const sm::ChallengeDataProvider> base_;
};
inline bool endless(int challenge_type, int round_choice) { return challenge_type == 53 && round_choice < 0; }

inline RoundPlan round_plan(const sm::ChallengeDataProvider& self, int players, int round_choice) {
    RoundPlan plan;
    plan.players = players;
    plan.limit = round_choice > 0 ? 1 : players == 1 ? std::max(1, round_count(self)) : 0;
    return plan;
}

} // namespace party_play::tweaks
#endif
