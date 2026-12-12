// ==== PB Leaderboard ==== the book of runs (viewer/examples/pb_book.hpp): ranking by kind, the sessions list, the file, demo links.
#include "pb_book.hpp"

#include <filesystem>
#include <iostream>
#include <string>

using namespace skate3::viewer::pb;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}

int main(int argc, char** argv) {
    const std::filesystem::path dir = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::temp_directory_path() / "skate3_pb_book_tests";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    const auto file = dir / "pbs.txt";

    Book b(file);
    check(!b.load(), "no file yet");
    const Session spot{"party|cc_s3c_berm_turn|DownTown", "Berm\tTurn", "Session Spot", "DownTown.skate", "party", Kind::points};
    const auto r1 = b.add(spot, "The Legend", 1765, 0.0, 1000);
    const auto r2 = b.add(spot, "Player 2", 2310, 0.0, 1100);
    const auto r3 = b.add(spot, "The Legend", 1765, 0.0, 1200);
    const auto ranked = b.ranked(spot.key);
    check(ranked.size() == 3 && ranked[0] == r2 && ranked[1] == r1 && ranked[2] == r3, "points: more first, a tie keeps the earlier run first");
    check(b.place(r2) == 1 && b.place(r3) == 3, "places");

    const Session race{"online|race_1|SanVanelona", "Race", "Death Race", "SanVanelona.skate", "online", Kind::time};
    b.add(race, "me", 0, 65.25, 1300);
    const auto fast = b.add(race, "me", 0, 61.5, 1250);
    check(b.ranked(race.key).front() == fast, "time: less first");
    check(score_text(Kind::time, b.run(fast)) == "1:01.50", "a time as the leaderboard writes it");
    check(score_text(Kind::points, b.run(r2)) == "2,310", "points grouped");
    Run big;
    big.value = 1234567;
    check(score_text(Kind::points, big) == "1,234,567", "a million grouped");

    const auto sums = b.summaries();
    check(sums.size() == 2 && sums[0].session->key == race.key && sums[0].count == 2, "sessions: the one played last first");
    check(sums[1].best == r2 && sums[1].count == 3, "a session's PB and its runs");

    check(!b.best_with_demo(spot.key), "no ghost run without a demo");
    const auto demo = dir / u8"Berm Run \u00e9.s3demo";
    b.link_demo(r1, demo, 501, 1823);
    check(b.best_with_demo(spot.key) == r1, "the ghost's run: the best one with a demo (not the PB without one)");
    // where runs began: the ghost is a run that began near the player's start (a run whose start is not known counts as near)
    const Session up{"party|1up_univ_01|University", "1-Up", "1-Up", "University.skate", "party", Kind::points};
    const auto round1 = b.add(up, "me", 300, 0.0, 2000, std::array<float, 3>{162.f, 21.f, 264.f});
    const auto round2 = b.add(up, "me", 120, 0.0, 2100, std::array<float, 3>{-79.f, 40.f, 97.f});
    b.link_demo(round1, dir / "r1.s3demo", 10, 20);
    b.link_demo(round2, dir / "r2.s3demo", 30, 40);
    check(b.best_with_demo(up.key) == round1, "before a run: the PB");
    check(b.best_with_demo(up.key, std::array<float, 3>{-80.f, 40.f, 99.f}) == round2, "in a run at round 2's spot: the best run that began there");
    check(b.best_with_demo(up.key, std::array<float, 3>{0.f, 0.f, 0.f}) == std::nullopt, "a spot no run began at: none");
    check(demo_name(spot, b.run(r2)) == "BermTurn PB 2,310", "a PB demo's name (a tab left out)");
    check(demo_name(race, b.run(fast)) == "Race PB 1.01.50", "a time's colon is not in a file name");
    check(b.save(), "saved");
    Book c(file);
    check(c.load(), "read back");
    check(c.runs().size() == 7, "every run read back");
    bool start_back = false;
    for (const auto& r : c.runs())
        if (r.key == up.key && r.value == 120) start_back = r.start && std::abs((*r.start)[0] + 79.f) < 1e-3f && std::abs((*r.start)[2] - 97.f) < 1e-3f;
    check(start_back, "where a run began read back");
    check(c.session(spot.key) && c.session(spot.key)->title == "Berm Turn", "a tab in a title became a space");
    check(c.session(race.key) && c.session(race.key)->kind == Kind::time, "the kind read back");
    bool linked = false;
    for (const auto& r : c.runs())
        if (!r.demo.empty()) linked = text_path(r.demo) == demo && r.demo_from == 501 && r.demo_to == 1823;
    check(linked, "the demo link (a UTF-8 name) and the run's ticks in it read back");
    {   // an older line (no ticks) reads as "not known"
        const auto old_file = dir / "old.txt";
        { skate3::io::ofstream o(old_file, std::ios::binary); o << "pb-leaderboard 1\nS\tk\tT\tSpot Battle\tDownTown.skate\tparty\tpoints\nR\tk\tme\t5\t0.000\t9\tx.s3demo\n"; }
        Book old(old_file);
        check(old.load() && old.runs().size() == 1 && old.run(0).demo == "x.s3demo" && old.run(0).demo_from == -1 && old.run(0).demo_to == -1,
              "an older run line keeps its demo, its ticks not known");
    }
    const auto renamed = dir / "Best line.s3demo";
    check(c.rename_demo(demo, renamed), "a renamed demo is found");
    bool moved = false;
    for (const auto& r : c.runs())
        if (!r.demo.empty()) moved = text_path(r.demo) == renamed;
    check(moved, "and points at the new name");
    check(!c.rename_demo(dir / "other.s3demo", renamed), "a demo no run has is not");

    {   // ==== delete ==== (user 2026-12-12: "allow a user to delete pbs in the menu")
        const auto runs_before = c.runs().size();
        const auto race_runs = c.ranked(race.key);
        check(race_runs.size() == 2, "the race has two runs");
        const auto gone = race_runs.front();
        c.remove_run(gone);
        check(c.ranked(race.key).size() == 1 && c.runs().size() == runs_before, "a deleted run leaves the ranking; the indices stay");
        check(c.remove_run(gone).empty() && c.ranked(race.key).size() == 1, "deleting it again does nothing");
        c.link_demo(gone, dir / "late.s3demo");
        check(c.run(gone).demo.empty(), "a demo written later does not link to a deleted run");
        check(c.demo_used(path_text(dir / "r1.s3demo")), "a run's demo is in use");
        const auto demos = c.remove_session(up.key);
        check(demos.size() == 2 && c.ranked(up.key).empty(), "a session's runs deleted, their demos returned");
        check(!c.demo_used(path_text(dir / "r1.s3demo")), "a deleted run's demo is no longer in use");
        check(c.ranked("").empty(), "deleted runs belong to no session");
        bool up_listed = false;
        for (const auto& m : c.summaries()) up_listed = up_listed || m.session->key == up.key;
        check(!up_listed, "a session with no runs is not listed");
        check(c.save(), "saved after deleting");
        Book e(file);
        check(e.load() && e.runs().size() == runs_before - 3 && !e.session(up.key) && e.ranked(race.key).size() == 1,
              "deleted runs and an emptied session are not written");
    }

    std::filesystem::remove_all(dir, ec);
    if (failures) { std::cout << failures << " failure(s)\n"; return 1; }
    std::cout << "pb_book: all checks passed\n";
    return 0;
}
