#pragma once

// ==== PB Leaderboard ==== HOST: the PBs crossbar row's icon (user, 2026-12-11: "add a thing in the party play menu that says PBs and
// same in online make a custom icon for it in the game too"). The same kind of tile as the Mods and Challenge Options rows'
// (ce_mods_icon.hpp, ce_challenge_options_icon.hpp): the neighbouring icons' dark rounded footprint with the symbol cut out, so the
// row's own themed accent and glow show through it. The symbol: a trophy cup with handles on a stepped base, a star left in the cup.

#include "ce_mods_icon.hpp"

#include "skate3/assets/skate_map.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace skate3::viewer::host::ce_pbs_icon {

inline constexpr std::uint32_t size = ce_mods_icon::size;

// Even-odd point in polygon.
template <std::size_t N>
inline bool in_polygon(float u, float v, const std::array<std::array<float, 2>, N>& p) {
    bool in = false;
    for (std::size_t i = 0, j = N - 1; i < N; j = i++)
        if ((p[i][1] > v) != (p[j][1] > v) && u < (p[j][0] - p[i][0]) * (v - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    return in;
}

// A five-pointed star, point up, centred on (cx, cy).
inline bool in_star(float u, float v, float cx, float cy, float outer, float inner) {
    std::array<std::array<float, 2>, 10> p{};
    for (int k = 0; k < 10; ++k) {
        const float a = static_cast<float>(k) * 0.62831853f; // 36 degrees
        const float r = k % 2 == 0 ? outer : inner;
        p[static_cast<std::size_t>(k)] = {cx + r * std::sin(a), cy - r * std::cos(a)};
    }
    return in_polygon(u, v, p);
}

// Whether the point (u, v), 0..1 from the tile's top left, is part of the symbol.
inline bool in_symbol(float u, float v) {
    const float du = std::abs(u - 0.5f);
    if (in_star(u, v, 0.5f, 0.315f, 0.088f, 0.036f)) return false;     // the star stays tile
    if (v >= 0.165f && v < 0.205f && du < 0.228f) return true;          // the rim
    if (v >= 0.205f && v < 0.530f) {                                    // the cup: a half ellipse down to the stem
        const float t = (v - 0.205f) / 0.325f;
        if (du < 0.205f * std::sqrt(std::max(0.f, 1.f - t * t))) return true;
    }
    for (const float side : {-1.f, 1.f}) {                              // the handles: rings beside the cup
        const float cx = 0.5f + side * 0.205f, cy = 0.300f;
        const float r = std::hypot((u - cx) / 1.15f, v - cy);
        if (side * (u - cx) > 0.f && r < 0.090f && r > 0.052f) return true;
    }
    if (du < 0.030f && v >= 0.480f && v < 0.640f) return true;          // the stem
    if (du < 0.085f && v >= 0.615f && v < 0.660f) return true;          // the collar
    if (du < 0.125f && v >= 0.660f && v < 0.700f) return true;          // the step
    if (du < 0.170f && v >= 0.700f && v < 0.800f) return true;          // the base
    return false;
}

// The symbol's coverage of a pixel, 0..1 (4 x 4 samples).
inline float symbol_cover(std::uint32_t x, std::uint32_t y) {
    constexpr int samples = 4;
    int hit = 0;
    for (int sy = 0; sy < samples; ++sy)
        for (int sx = 0; sx < samples; ++sx)
            if (in_symbol((static_cast<float>(x) + (static_cast<float>(sx) + 0.5f) / samples) / size,
                          (static_cast<float>(y) + (static_cast<float>(sy) + 0.5f) / samples) / size))
                ++hit;
    return static_cast<float>(hit) / (samples * samples);
}

inline assets::SkateTexture make_texture() {
    assets::SkateTexture icon{"ce:pbs-icon", size, size};
    icon.rgba.resize(size * size * 4);
    for (std::uint32_t y = 0; y < size; ++y)
        for (std::uint32_t x = 0; x < size; ++x) {
            const float tile = ce_mods_icon::tile_cover(x, y, 0.418f, 0.028f);
            const auto out = (y * size + x) * 4;
            icon.rgba[out] = 28;
            icon.rgba[out + 1] = 44;
            icon.rgba[out + 2] = 53;
            icon.rgba[out + 3] = static_cast<std::uint8_t>(std::lround(255.f * tile * (1.f - symbol_cover(x, y))));
        }
    return icon;
}

} // namespace skate3::viewer::host::ce_pbs_icon
