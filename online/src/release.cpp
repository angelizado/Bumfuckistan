// Online play: the release this executable plays with. See release.hpp.
#include "skate3/online/release.hpp"

#include "online_release.inc"

namespace skate3::online {

Build release_build() {
    return Build::from_hex(SKATE3_ONLINE_BUILD_SECRET).value_or(Build());
}

std::optional<Build> fallback_build() {
    const auto build = Build::from_hex(SKATE3_ONLINE_FALLBACK_SECRET);
    return build && !build->is_development() ? build : std::nullopt;
}

Key32 map_pack_secret() {
    return key_from_hex(SKATE3_MAP_PACK_SECRET).value_or(Key32{});
}

Key32 demo_seal_secret() {
    return key_from_hex(SKATE3_DEMO_SEAL_SECRET).value_or(Key32{});
}

std::string_view default_server() { return SKATE3_ONLINE_DEFAULT_SERVER; }
std::string_view game_version() { return SKATE3_ONLINE_GAME_VERSION; }

} // namespace skate3::online
