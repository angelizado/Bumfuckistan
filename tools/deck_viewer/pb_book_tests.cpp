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

    const auto demo = dir / u8"Berm Run \u00e9.s3demo";
    b.link_demo(r1, demo);
    check(b.save(), "saved");
    Book c(file);
    check(c.load(), "read back");
    check(c.runs().size() == 5, "every run read back");
    check(c.session(spot.key) && c.session(spot.key)->title == "Berm Turn", "a tab in a title became a space");
    check(c.session(race.key) && c.session(race.key)->kind == Kind::time, "the kind read back");
    bool linked = false;
    for (const auto& r : c.runs())
        if (!r.demo.empty()) linked = text_path(r.demo) == demo;
    check(linked, "the demo link (a UTF-8 name) read back");
    const auto renamed = dir / "Best line.s3demo";
    check(c.rename_demo(demo, renamed), "a renamed demo is found");
    bool moved = false;
    for (const auto& r : c.runs())
        if (!r.demo.empty()) moved = text_path(r.demo) == renamed;
    check(moved, "and points at the new name");
    check(!c.rename_demo(dir / "other.s3demo", renamed), "a demo no run has is not");

    std::filesystem::remove_all(dir, ec);
    if (failures) { std::cout << failures << " failure(s)\n"; return 1; }
    std::cout << "pb_book: all checks passed\n";
    return 0;
}
