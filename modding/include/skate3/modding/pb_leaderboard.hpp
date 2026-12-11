#pragma once
// ==== PB Leaderboard ==== (Game Settings > Mods > PB Leaderboard) what the mod's page asks of the game: its Open PB Leaderboard row
// closes the pause menu and opens the overlay (viewer/examples/pb_overlay.hpp). Main thread only.
namespace skate3::modding {

struct PbLeaderboardControl {
    bool open_requested = false; // the mod page's Open PB Leaderboard
};
PbLeaderboardControl& pb_leaderboard_control();

} // namespace skate3::modding
