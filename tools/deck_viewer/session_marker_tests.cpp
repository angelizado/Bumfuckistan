// The online lobby's own session marker (session_marker.hpp LobbyMark): set on arriving and after a challenge, never during one.
#include "session_marker.hpp"
#include <iostream>

using skate3::viewer::marker::LobbyMark;
using skate3::viewer::marker::SessionMarker;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}
// The steps (1-based) until the marker is set, 0 when it is not within `steps`.
static int run(LobbyMark& m, int steps, bool in_game = true, bool challenge = false, bool by_hand = false, bool settled = true) {
    for (int k = 1; k <= steps; ++k) if (m.tick(in_game, challenge, by_hand, settled)) return k;
    return 0;
}

// Instant Marker Teleport: the first held tick returns, with no static (progress 0) before or after; once per hold.
static void instant_checks() {
    SessionMarker m;
    m.host_instant = true;
    skate3::viewer::marker::Mark away{}, here{};
    away[3] = {500.f, 0.f, 0.f, 0.f};
    m.tick(true, false, away, true);
    const auto first = m.tick(false, true, here, true);
    check(first.event == SessionMarker::Event::teleport && first.progress == 0.f, "instant: the first held tick returns with no static");
    const auto after = m.tick(false, true, here, true);
    check(after.event == SessionMarker::Event::none && after.progress == 0.f, "instant: no static after, one return per hold");
    m.tick(false, false, here, true);
    check(m.tick(false, true, here, false).event == SessionMarker::Event::none, "instant: not while unsafe");
    m.host_instant = false;
    m.tick(false, false, here, true);
    const auto held = m.tick(false, true, here, true);
    check(held.event == SessionMarker::Event::none && held.progress > 0.f, "off: the retail hold and its static");
}

int main() {
    instant_checks();
    constexpr int settle = LobbyMark::kSettledTicks;
    LobbyMark m;
    check(run(m, 100) == 0, "nothing asked, nothing set");
    m.request();
    check(run(m, 20, true, false, false, false) == 0, "not while the arrival's teleport runs");
    check(run(m, 100) == settle, "set once settled after joining");
    check(run(m, 100) == 0, "once per arrival");

    m.request(); // joined, then a round starts before the player settled
    check(run(m, 500, true, true) == 0, "never during a challenge");
    m.request(); // the round ended
    check(run(m, 100) == settle, "set after the challenge");
    check(run(m, 100) == 0, "once per challenge");

    m.request(); // a round over with the next one at once
    check(run(m, settle - 1) == 0 && run(m, 500, true, true) == 0, "the next round holds it");
    check(run(m, 100) == settle, "and it is set after that one");

    m.request();
    check(run(m, 1, true, false, true) == 0 && run(m, 100) == 0, "a marker placed by hand is not replaced");
    m.request();
    check(run(m, 1, false) == 0 && run(m, 100) == 0, "leaving the online game drops it");
    m.request();
    check(run(m, settle - 1) == 0 && run(m, 1, true, false, false, false) == 0 && run(m, 100) == settle, "the settled steps are in a row");
    if (!failures) std::cout << "session marker tests passed\n";
    return failures ? 1 : 0;
}
