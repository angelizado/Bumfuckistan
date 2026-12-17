#pragma once
// Online play: the Skate 2 Rust port release this executable was built to play with (online/CMakeLists.txt,
// skate3_online_release_gen): its build secret, its default server and the version string players are matched on.
#include "skate3/online/crypto.hpp"

#include <string_view>

namespace skate3::online {

// The build the executable carries: a release's when private/online/release-secret.txt was there at build time, else
// the development build, which no release server takes.
Build release_build();
// The previous release's build (SKATE3_ONLINE_FALLBACK_RELEASE_VERSION), for a server not updated yet; none without a key.
// shortcut: the 0.3.7 -> 0.3.8 switch-over build only (user 2026-12-16); remove with SKATE3_ONLINE_FALLBACK_RELEASE_VERSION.
std::optional<Build> fallback_build();
// The key Community Edition map packs are sealed with (viewer/map_pack.hpp): derived from the release key like the build
// secret, but with no version in it. All zero in the development build (its packs open only in development builds).
Key32 map_pack_secret();
// The key official builds seal their demos with (replay/demo demo_file.hpp "seals"): the same kind of derivation with its own
// label. All zero in the development build, which makes and checks no seals.
Key32 demo_seal_secret();
std::string_view default_server();   // "host:port"
// The build string players are matched on: the Rust game's own, so this game shares its lobbies.
std::string_view game_version();

} // namespace skate3::online
