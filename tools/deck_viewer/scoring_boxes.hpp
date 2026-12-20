// SPDX-License-Identifier: GPL-3.0-only
// ==== Better Party Play ==== "Scoring Boxes" (HOST; user 2026-12-07: "im not seeing any scoring boxes on any maps"): a Spot
// Battle's SpotVolumes, which TU3 never draws, as their twelve edges (user: no blue fill, just the outline). World-ribbon triangles of the plain
// `indicator` program (depth tested, no depth write) with the white texture. Display only.
// "Bounding Box Walls" (user 2026-12-20: "walls u can see and not just the outline ... same colour as the box ... change the oppacity"):
// with `wall_alpha` > 0 the six faces too, see-through in the outline's colour. Same pipeline: alpha blended, no depth write (the skater
// stays drawn through them), depth tested (world geometry hides them), no culling (seen from inside the box too).
#pragma once
#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/render/ui.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace scoring_boxes {
using V3 = std::array<float, 3>;
inline constexpr std::uint32_t kWhite = 0xFFFFFFFFu; // ribbon.frag reads images[texture + 1]; image 0 is the 1x1 white
// The outline's colour: HUD Colours' glow swatch (what recolours the HUD's blue panels and frames), else its text swatch, else the
// boxes' own cyan (HUD Colours at Retail or off: as before). User 2026-12-11: "make it so the scoring boxes change colour with the hud".
inline constexpr V3 kRetailCyan{0.1f, 0.75f, 1.f};
inline V3 hud_colour() {
    const auto palette = skate3::assets::apt_hud_palette();
    const std::int64_t rgb = palette.glow >= 0 ? palette.glow : palette.text;
    if (rgb < 0) return kRetailCyan;
    return {static_cast<float>(rgb >> 16 & 0xFF) / 255.f, static_cast<float>(rgb >> 8 & 0xFF) / 255.f, static_cast<float>(rgb & 0xFF) / 255.f};
}


inline void append(const skate3::assets::ArenaTriggerVolume& box, const V3& eye, std::vector<skate3::render::RibbonVertex>& out,
                   std::vector<skate3::render::RibbonBatch>& batches, const V3& colour = kRetailCyan, float wall_alpha = 0.f) {
    // a box wider than a world (a challenge pack's "area": "anywhere", challenge_packs.hpp kAnywhere) has no outline to show
    if (std::max({box.half_extent[0], box.half_extent[1], box.half_extent[2]}) > 5000.f) return;
    const std::uint32_t first = static_cast<std::uint32_t>(out.size());
    std::array<V3, 3> axis{}; // half edges in the world
    for (std::size_t k = 0; k < 3; ++k) {
        const auto& a = box.rows[k];
        const float len = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        if (len <= 0.f) return;
        for (std::size_t c = 0; c < 3; ++c) axis[k][c] = a[c] / len * (box.half_extent[k] + box.fatness);
    }
    const auto corner = [&](int i) { // bit k: the + side of axis k
        V3 p{box.rows[3][0], box.rows[3][1], box.rows[3][2]};
        for (int k = 0; k < 3; ++k) for (std::size_t c = 0; c < 3; ++c) p[c] += (i >> k & 1 ? 1.f : -1.f) * axis[static_cast<std::size_t>(k)][c];
        return p;
    };
    const auto quad = [&](const V3& a, const V3& b, const V3& c, const V3& d, float alpha) {
        for (const V3* p : {&a, &b, &c, &a, &c, &d}) {
            skate3::render::RibbonVertex v;
            for (std::size_t k = 0; k < 3; ++k) v.position[k] = (*p)[k];
            v.colour[0] = colour[0]; v.colour[1] = colour[1]; v.colour[2] = colour[2]; v.colour[3] = alpha;
            v.texture = kWhite;
            out.push_back(v);
        }
    };
    if (wall_alpha > 0.f) // the six faces, before the edges so the edges blend over them
        for (int k = 0; k < 3; ++k) {
            const int j = 1 << (k + 1) % 3, l = 1 << (k + 2) % 3;
            for (int side : {0, 1 << k}) quad(corner(side), corner(side | j), corner(side | j | l), corner(side | l), wall_alpha);
        }
    for (int k = 0; k < 3; ++k) // the twelve edges, each a strip turned to the camera, at least about two pixels wide
        for (int i = 0; i < 8; ++i) {
            if (i >> k & 1) continue;
            const V3 a = corner(i), b = corner(i | 1 << k);
            const V3 along{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            const auto side_at = [&](const V3& p) {
                const V3 to{eye[0] - p[0], eye[1] - p[1], eye[2] - p[2]};
                V3 s{along[1] * to[2] - along[2] * to[1], along[2] * to[0] - along[0] * to[2], along[0] * to[1] - along[1] * to[0]};
                const float len = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
                const float half = std::max(0.025f, 0.0015f * std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]));
                for (auto& c : s) c = len > 1e-6f ? c / len * half : 0.f;
                return s;
            };
            const V3 sa = side_at(a), sb = side_at(b);
            quad({a[0] - sa[0], a[1] - sa[1], a[2] - sa[2]}, {a[0] + sa[0], a[1] + sa[1], a[2] + sa[2]},
                 {b[0] + sb[0], b[1] + sb[1], b[2] + sb[2]}, {b[0] - sb[0], b[1] - sb[1], b[2] - sb[2]}, 0.9f);
        }
    skate3::render::RibbonBatch batch;
    batch.first_vertex = first;
    batch.vertex_count = static_cast<std::uint32_t>(out.size()) - first;
    batches.push_back(batch);
}
} // namespace scoring_boxes
