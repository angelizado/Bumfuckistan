// ==== demo files v2 ==== challenge_run.hpp: which range F10 saves in a challenge (the whole last run, not the two minutes).
#include "skate3/replay/challenge_run.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
using Range = std::optional<std::pair<std::uint64_t, std::uint64_t>>;
bool is(const Range& r, std::uint64_t from, std::uint64_t to) { return r && r->first == from && r->second == to; }
} // namespace

int main() {
    using skate3::replay::demo::ChallengeRun;
    { // outside a challenge there is no run: F10 keeps the two minutes
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 1000; ++t) run.tick(t, -1);
        check(!run.pick(1000), "no challenge, no run");
    }
    { // online: this player's turn from tick 300 to 1500, then another's
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 300; ++t) run.tick(t, -1);
        for (std::uint64_t t = 300; t < 1500; ++t) run.tick(t, 0);
        check(is(run.pick(1500), 300, 1500), "during the turn: from its start to now");
        for (std::uint64_t t = 1500; t < 2400; ++t) run.tick(t, -2);
        check(is(run.pick(2400), 300, 1500), "after the turn, in the challenge: the whole turn");
        for (std::uint64_t t = 2400; t < 6000; ++t) run.tick(t, -2);
        check(is(run.pick(6000), 300, 1500), "a long wait for the other players: still the turn");
    }
    { // the challenge ends: the run stays for 20 s, then F10 is the two minutes again
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 1200; ++t) run.tick(t, 0);
        for (std::uint64_t t = 1200; t < 1260; ++t) run.tick(t, -1);
        check(is(run.pick(1260), 0, 1200), "just after the challenge");
        for (std::uint64_t t = 1260; t < 1200 + ChallengeRun::kept_after; ++t) run.tick(t, -1);
        check(is(run.pick(1200 + ChallengeRun::kept_after), 0, 1200), "20 s after it ended: still kept");
        check(!run.pick(1200 + ChallengeRun::kept_after + 1), "20 s and a tick after: gone");
    }
    { // Party Play: a run a player's turn; the next player's turn has just begun: F10 means the round that just ended
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 900; ++t) run.tick(t, 0);
        for (std::uint64_t t = 900; t < 960; ++t) run.tick(t, 1);
        check(is(run.pick(960), 0, 900), "the next player's turn is a second old: the round that ended");
        for (std::uint64_t t = 960; t < 2000; ++t) run.tick(t, 1);
        check(is(run.pick(2000), 0, 900), "well into the next player's turn: still the round that ended (a turn going on never replaces it)");
        for (std::uint64_t t = 2000; t < 2100; ++t) run.tick(t, -2);
        check(is(run.pick(2100), 900, 2000), "once that turn has ended: it");
    }
    { // the first run of a challenge has no earlier one: it counts at once
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 30; ++t) run.tick(t, 0);
        check(is(run.pick(30), 0, 30), "the first run counts from its first tick");
    }
    { // a turn handed over and back in a blink, and a stretch under two seconds, are not runs
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 2000; ++t) run.tick(t, 0);
        for (std::uint64_t t = 2000; t < 2010; ++t) run.tick(t, 1);
        for (std::uint64_t t = 2010; t < 2100; ++t) run.tick(t, 0);
        check(is(run.pick(2100), 0, 2000), "the turn handed back after ten ticks: the earlier run is still the last");
        for (std::uint64_t t = 2100; t < 4000; ++t) run.tick(t, -2);
        check(is(run.pick(4000), 0, 2000), "a 90-tick stretch is no run either");
    }
    { // a new challenge after a pause: its first turn replaces nothing until it is ten seconds old
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 1000; ++t) run.tick(t, 0);
        for (std::uint64_t t = 1000; t < 1100; ++t) run.tick(t, -1);
        for (std::uint64_t t = 1100; t < 1300; ++t) run.tick(t, 2);
        check(is(run.pick(1300), 0, 1000), "a new challenge's first seconds: the earlier run");
        for (std::uint64_t t = 1300; t < 3000; ++t) run.tick(t, 2);
        check(is(run.pick(3000), 1100, 3000), "and then its own run");
    }
    { // the run is the time the skater is free: the intro scene, the round prompt and the 3-2-1 (pinned: -2) are not in it
      // (user: "it saves the last like 50 s when the run was 35")
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 100; ++t) run.tick(t, -1);
        for (std::uint64_t t = 100; t < 1000; ++t) run.tick(t, -2);      // the intro, "Round 1", 3-2-1
        for (std::uint64_t t = 1000; t < 3100; ++t) run.tick(t, 0);      // the 35 s round
        check(is(run.pick(3100), 1000, 3100), "during the round: from the moment the skater was free");
        for (std::uint64_t t = 3100; t < 3200; ++t) run.tick(t, -2);     // time expired: pinned again
        check(is(run.pick(3200), 1000, 3100), "just after the round: exactly the round, 35 s");
        for (std::uint64_t t = 3200; t < 4100; ++t) run.tick(t, -2);     // results, the next round's intro
        for (std::uint64_t t = 4100; t < 4300; ++t) run.tick(t, 0);      // round 2 has just begun
        check(is(run.pick(4300), 1000, 3100), "a few seconds into the next round: still the round that ended");
        for (std::uint64_t t = 4300; t < 6200; ++t) run.tick(t, 0);
        check(is(run.pick(6200), 1000, 3100), "well into the next round: still the round that ended");
    }
    { // a respawn pins the skater for a moment: still one run
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 1000; ++t) run.tick(t, 0);
        for (std::uint64_t t = 1000; t < 1180; ++t) run.tick(t, -2);     // three seconds
        for (std::uint64_t t = 1180; t < 2400; ++t) run.tick(t, 0);
        check(is(run.pick(2400), 0, 2400), "back within five seconds: the run goes on");
        for (std::uint64_t t = 2400; t < 2500; ++t) run.tick(t, -2);
        check(is(run.pick(2500), 0, 2400), "and ends where the skater was pinned for good");
        for (std::uint64_t t = 2500; t < 3000; ++t) run.tick(t, -2);
        check(is(run.pick(3000), 0, 2400), "the run is still the last once the gap has passed");
    }
    { // pinned for longer than five seconds: two runs
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 1000; ++t) run.tick(t, 0);
        for (std::uint64_t t = 1000; t < 1600; ++t) run.tick(t, -2);     // ten seconds
        for (std::uint64_t t = 1600; t < 1700; ++t) run.tick(t, 0);
        check(is(run.pick(1700), 0, 1000), "a new run a second old: the earlier one is the last");
        for (std::uint64_t t = 1700; t < 3000; ++t) run.tick(t, 0);
        check(is(run.pick(3000), 0, 1000), "and twenty seconds in: still the one that ended");
    }
    { // Better Party Play's LB + Up starts the round again: the attempt going on is no run, and the next one is new however soon
        ChallengeRun run;
        for (std::uint64_t t = 0; t < 1500; ++t) run.tick(t, 0);         // an attempt
        run.restart();                                                    // LB + Up
        for (std::uint64_t t = 1500; t < 1540; ++t) run.tick(t, -2);     // the 3-2-1, under the five seconds of a respawn
        for (std::uint64_t t = 1540; t < 2000; ++t) run.tick(t, 0);
        check(is(run.pick(2000), 1540, 2000), "after LB + Up: the new attempt alone, not joined to the dropped one");
        run.restart();                                                    // LB + Up during a bail's pin
        for (std::uint64_t t = 2000; t < 2060; ++t) run.tick(t, -2);
        for (std::uint64_t t = 2060; t < 2500; ++t) run.tick(t, 0);
        check(is(run.pick(2500), 2060, 2500), "LB + Up while held: that attempt is dropped too");
    }
    { // the round's timer: the line going at the buzzer is still the run (it scores when it lands); after it, nothing is
        ChallengeRun run;
        const auto step = [&](std::uint64_t t, int actor, bool timer, bool line) { run.tick(t, run.after_timer(actor, timer, line)); };
        for (std::uint64_t t = 0; t < 3900; ++t) step(t, 0, true, t > 3500);       // a 65 s round, a line from 3500
        for (std::uint64_t t = 3900; t < 4020; ++t) step(t, 0, false, t < 4010);   // the buzzer at 3900, the line lands at 4010
        check(is(run.pick(4020), 0, 4010), "the run ends where the line going at the buzzer landed");
        for (std::uint64_t t = 4020; t < 4200; ++t) step(t, 0, false, t > 4100);   // skating on after the round: another line
        check(is(run.pick(4200), 0, 4010), "a line after the round is not the run's");
        run.restart();                                                             // LB + Up on the end screen
        for (std::uint64_t t = 4200; t < 4240; ++t) step(t, -2, false, false);
        for (std::uint64_t t = 4240; t < 4400; ++t) step(t, 0, true, false);
        check(is(run.pick(4400), 0, 4010), "LB + Up after the time ran out: the round stays the last run; the next is new");
    }
    { // shxsta.s3demo (user, 2026-12-13: "it bugged out"): a solo Party Play Session Spot (Megapark, 65 s rounds, Better Party Play's
      // LB + Up), the ticks of the file's notes. The 80,688 round: free at 177461, buzzer at 177461 + 65 s, its last line landed at
      // 181476 (2 s after the buzzer; the board showed 80,688 at 181477), held 181635; the next round free at 181912; F10 at 184297
      // saved 181912..184297 (that round, not the 80,688 one), and F10 before 10 s into it would have saved 75044..181362: every LB + Up
      // pin (0.6 s) joined the attempts into one 29.5-minute run.
        ChallengeRun run;
        const std::uint64_t resets[] = {172354, 172620, 174018, 174499, 175522, 177159, 177420}; // party_reset notes
        const std::pair<std::uint64_t, std::uint64_t> held[] = { // [pinned from, free from): the "hold 1" / "hold 0" notes less a tick
            {168272, 168310}, {172332, 172395}, {172623, 172661}, {173982, 174059}, {174502, 174540}, {175506, 175563},
            {177162, 177200}, {177423, 177461}, {181635, 181912}};
        std::uint64_t free_from = 0; // 0: held
        Range at_end_of_round;
        for (std::uint64_t t = 168272; t < 184297; ++t) { // (from the pin before the 168310 round; the history before is left out)
            for (const auto r : resets) if (r == t) run.restart();
            bool pinned = false;
            for (const auto& [a, z] : held) pinned = pinned || (t >= a && t < z);
            if (pinned) free_from = 0;
            else if (!free_from) free_from = t;
            const bool timer = free_from && t < free_from + 3900; // the round's 65 s from the moment the skater is free
            const bool line = t >= 181000 && t < 181476;           // the 80,688 round's last line (12 tricks in sequence)
            run.tick(t, run.after_timer(pinned ? -2 : 0, timer, line));
            if (t == 181700) at_end_of_round = run.pick(t + 1);
        }
        const Range at_f10 = run.pick(184297);
        check(is(at_end_of_round, 177461, 181476), "shxsta: F10 after the round: the 80,688 round, its last line in");
        check(is(at_f10, 177461, 181476), "shxsta: F10 38 s into the next round: still the 80,688 round");
    }
    if (failures) std::printf("challenge_run_tests: %d failure(s)\n", failures);
    else std::printf("challenge_run_tests: all passed\n");
    return failures == 0 ? 0 : 1;
}
