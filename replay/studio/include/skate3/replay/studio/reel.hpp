// SPDX-License-Identifier: GPL-3.0-only
// ==== skate.Reel ==== (user, 2026-12-19: "make skate reel work have it show demos and replays with demos having a little icon next to
// them") The player's demos (.s3demo: the demos folder and its subfolders, e.g. PBs) and saved replays (.s3replay: the Replay Editor's
// Save Replay, the replay-edits folder) as one list, newest first: what Create > skate.Reel > My Replays shows. The launcher's Reel tab
// reads the same files (launcher/backend/reel.py). HOST (Community Edition).
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace skate3::replay::studio {

struct ReelItem {
    bool demo = true;                         // a demo (else a saved replay)
    std::filesystem::path file;
    std::string name;                         // the file's name without .s3demo / .s3replay
    std::string map;                          // the map it was recorded on ("University"), "" when the file does not say
    double seconds = -1.0;                    // the clip's (a replay: its ride's) length, < 0 when not known
    std::filesystem::file_time_type written;  // when the file was saved
    std::vector<std::uint8_t> thumb;          // a JPEG of it (a demo's "thumb" line, a replay's manifest "thumb"), empty: none
};

// Every readable demo and replay, newest first. A file this build cannot read is left out. Either folder may be missing.
std::vector<ReelItem> reel_list(const std::filesystem::path& demos, const std::filesystem::path& replays);
// "1 min 23 s" (the demo notices' wording), "" for an unknown length.
std::string reel_length_text(double seconds);

} // namespace skate3::replay::studio
