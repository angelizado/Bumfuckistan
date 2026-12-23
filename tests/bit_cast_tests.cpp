#include "skate3/bit_cast.hpp"

#include <array>
#include <cstdint>
#include <limits>

static_assert(skate3::bit_cast<float>(std::uint32_t{0x3f800000u}) == 1.0f);
static_assert(skate3::bit_cast<std::uint32_t>(-0.0f) == 0x80000000u);
static_assert(skate3::bit_cast<std::int32_t>(std::uint32_t{0x80000000u}) == std::numeric_limits<std::int32_t>::min());

int main() {
    constexpr std::array<std::uint32_t, 6> patterns{
        0x00000000u,
        0x80000000u,
        0x3f800000u,
        0xbf800000u,
        0x7f800000u,
        0x7fc00001u,
    };
    for (const std::uint32_t bits : patterns) {
        if (skate3::bit_cast<std::uint32_t>(skate3::bit_cast<float>(bits)) != bits) return 1;
    }
    return 0;
}
