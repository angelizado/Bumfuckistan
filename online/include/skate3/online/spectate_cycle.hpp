#pragma once
// HOST (TU3 has no free-skate spectating): LB + B in an online game's free skate starts watching a player and moves on.
#include <cstdint>
#include <set>

namespace skate3::online {

// The player to watch after `current` (0: none yet), in user id order, wrapping; 0: nobody can be watched. `current`
// need not be in the set (he left).
inline std::uint64_t next_watch(const std::set<std::uint64_t>& watchable, std::uint64_t current) {
    if (watchable.empty()) return 0;
    const auto at = watchable.upper_bound(current);
    return at == watchable.end() ? *watchable.begin() : *at;
}

// The B of an LB + B. update() is true on the press; `held` then stays set until B is let go, so the caller can keep
// that B from every other reader (bail, menu back, stop watching).
struct SpectateCombo {
    bool b_before = false, held = false;
    bool update(bool lb, bool b, bool allowed) {
        const bool pressed = allowed && lb && b && !b_before;
        b_before = b;
        held = b && (held || pressed);
        return pressed;
    }
};

} // namespace skate3::online
