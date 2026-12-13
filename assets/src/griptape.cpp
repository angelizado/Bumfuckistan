// SPDX-License-Identifier: GPL-3.0-only
// ==== griptape ==== (HOST) griptape.hpp: the grip's colour and picture painted on a deck's map.
#include "skate3/assets/griptape.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <execution>
#include <numeric>

namespace skate3::assets {

std::array<float, 4> checked_grip_placement(std::array<float, 4> p, bool unlimited) {
    for (std::size_t k = 0; k < 4; ++k) if (!std::isfinite(p[k])) p[k] = GripGraphic::start[k];
    p[0] = std::remainder(p[0], 6.2831853f);
    const float far = unlimited ? 1000.f : 0.f;
    p[1] = std::clamp(p[1], unlimited ? .001f : .02f, unlimited ? far : 60.f);
    p[2] = std::clamp(p[2], -std::max(4.f, far), std::max(4.f, far));
    p[3] = std::clamp(p[3], -std::max(1.f, far), std::max(1.f, far));
    return p;
}
std::string grip_graphic_text(const GripGraphic& g) {
    char text[96];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(g.material));
    std::string out = g.local_png.empty() ? std::string(text) : g.local_png;
    const auto& p = g.placement;
    std::snprintf(text, sizeof text, "|%.4f|%.4f|%.4f|%.4f", p[0], p[1], p[2], p[3]);
    return out + text;
}
std::optional<GripGraphic> parse_grip_graphic(std::string_view text) {
    GripGraphic g;
    for (std::size_t k = 4; k-- > 0;) {
        const auto bar = text.rfind('|');
        if (bar == std::string_view::npos) return std::nullopt;
        const auto n = text.substr(bar + 1);
        const auto r = std::from_chars(n.data(), n.data() + n.size(), g.placement[k]);
        if (r.ec != std::errc{} || r.ptr != n.data() + n.size()) return std::nullopt;
        text = text.substr(0, bar);
    }
    g.placement = checked_grip_placement(g.placement, true);
    if (is_local_cas_graphic(text)) { g.local_png = text; return g; } // (a moving picture too since 2026-12-10: its first frame)
    const auto r = std::from_chars(text.data(), text.data() + text.size(), g.material, 16);
    if (text.size() != 16 || r.ec != std::errc{} || r.ptr != text.data() + text.size() || !g.material) return std::nullopt;
    return g;
}

std::uint32_t grip_map_side(std::uint32_t side) { return std::max(side, 1024u); }

namespace {
using Pixel = std::array<float, 4>;
// Bilinear, edges clamped; x / y in texels
Pixel fetch(const SkateTexture& t, float x, float y) {
    x -= .5f, y -= .5f;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
    Pixel out{};
    for (int k = 0; k < 4; ++k) {
        const auto px = static_cast<std::size_t>(std::clamp(x0 + (k & 1), 0, static_cast<int>(t.width) - 1));
        const auto py = static_cast<std::size_t>(std::clamp(y0 + (k >> 1), 0, static_cast<int>(t.height) - 1));
        const float w = ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
        const auto* s = &t.rgba[(py * t.width + px) * 4];
        for (std::size_t c = 0; c < 4; ++c) out[c] += w * static_cast<float>(s[c]);
    }
    return out;
}
bool usable(const SkateTexture& t) { return t.width && t.height && t.rgba.size() == std::size_t(t.width) * t.height * 4; }
// The part of a picture with anything on it (a stamp sheet and an imported picture have clear margins), colours multiplied by their alpha
SkateTexture trimmed(const SkateTexture& t) {
    std::uint32_t x0 = t.width, x1 = 0, y0 = t.height, y1 = 0;
    for (std::uint32_t y = 0; y < t.height; ++y)
        for (std::uint32_t x = 0; x < t.width; ++x)
            if (t.rgba[(std::size_t(y) * t.width + x) * 4 + 3] > 8) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    SkateTexture out;
    if (x1 < x0 || y1 < y0) return out;
    out.width = x1 - x0 + 1, out.height = y1 - y0 + 1;
    out.rgba.resize(std::size_t(out.width) * out.height * 4);
    for (std::uint32_t y = 0; y < out.height; ++y)
        for (std::uint32_t x = 0; x < out.width; ++x) {
            const auto* s = &t.rgba[(std::size_t(y + y0) * t.width + x + x0) * 4];
            auto* d = &out.rgba[(std::size_t(y) * out.width + x) * 4];
            for (int c = 0; c < 3; ++c) d[c] = static_cast<std::uint8_t>((s[c] * s[3] + 127) / 255);
            d[3] = s[3];
        }
    return out;
}
SkateTexture halved(const SkateTexture& t, bool across, bool down) {
    SkateTexture out;
    out.width = across ? std::max(1u, t.width / 2) : t.width;
    out.height = down ? std::max(1u, t.height / 2) : t.height;
    out.rgba.resize(std::size_t(out.width) * out.height * 4);
    for (std::uint32_t y = 0; y < out.height; ++y)
        for (std::uint32_t x = 0; x < out.width; ++x)
            for (std::size_t c = 0; c < 4; ++c) {
                unsigned sum = 0;
                for (unsigned k = 0; k < 4; ++k) {
                    const auto sx = across ? std::min(t.width - 1, x * 2 + (k & 1)) : x, sy = down ? std::min(t.height - 1, y * 2 + (k >> 1)) : y;
                    sum += t.rgba[(std::size_t(sy) * t.width + sx) * 4 + c];
                }
                out.rgba[(std::size_t(y) * out.width + x) * 4 + c] = static_cast<std::uint8_t>((sum + 2) / 4);
            }
    return out;
}
float lightness(const Pixel& c) { return .299f * c[0] + .587f * c[1] + .114f * c[2]; }
// The middle lightness of the deck's own tape (the grip's texels, not its margin or bolts; every second texel each way, nearest): the
// median, so a scuffed patch or a print on the grip does not move it. 0 when the map has no grip.
float tape_median(const SkateTexture& diffuse, const GripTexels& texels) {
    std::array<std::uint32_t, 256> count{};
    std::uint32_t n = 0;
    for (std::uint32_t y = 0; y < texels.height; y += 2)
        for (std::uint32_t x = 0; x < texels.width; x += 2) {
            if (texels.on[std::size_t(y) * texels.width + x] != 1) continue;
            const auto sx = std::min(diffuse.width - 1, static_cast<std::uint32_t>(std::uint64_t(x) * diffuse.width / texels.width));
            const auto sy = std::min(diffuse.height - 1, static_cast<std::uint32_t>(std::uint64_t(y) * diffuse.height / texels.height));
            const auto* s = &diffuse.rgba[(std::size_t(sy) * diffuse.width + sx) * 4];
            ++count[static_cast<std::size_t>(std::clamp(lightness({float(s[0]), float(s[1]), float(s[2]), 0.f}) + .5f, 0.f, 255.f))];
            ++n;
        }
    for (std::uint32_t k = 0, seen = 0; k < 256; ++k)
        if ((seen += count[k]) * 2 >= n && n) return static_cast<float>(k) + .5f;
    return 0.f;
}
// (user 2026-12-10: "colored griptape has no scratches") A colour, or a picture, printed on the deck's own tape takes its shading: `v`
// (0 .. `alpha`, premultiplied) where the tape is `t` light against its middle `median`. Darker than the middle scales it down (the
// grain, the dirt); lighter goes towards white by that share of the way from the middle to white (a scuff or a scratch shows pale on
// any colour, where scaling up would clip a light tape and only brighten a red one).
float on_tape(float v, float alpha, float t, float median) {
    if (median <= 1.f) return v;
    if (t <= median) return v * t / median;
    return v + (alpha - v) * std::min(1.f, (t - median) / std::max(1.f, 255.f - median));
}
} // namespace

std::vector<SkateTexture> grip_picture(const SkateTexture& picture) {
    std::vector<SkateTexture> out;
    if (usable(picture)) out.push_back(trimmed(picture));
    if (!out.empty() && !out[0].width) out.clear();
    while (!out.empty() && std::max(out.back().width, out.back().height) > 4) out.push_back(halved(out.back(), out.back().width > 1, out.back().height > 1));
    return out;
}
SkateTexture paint_griptape(const SkateTexture& diffuse, const GripTexels& texels, const GripLook& look, const std::vector<SkateTexture>& picture,
                            const std::optional<std::array<float, 3>>& deck_tint) {
    const auto w = texels.width, h = texels.height;
    if (!usable(diffuse) || texels.on.size() != std::size_t(w) * h) return diffuse;
    SkateTexture out;
    out.name = diffuse.name;
    out.colour_space = diffuse.colour_space;
    out.width = w, out.height = h;
    const bool same = w == diffuse.width && h == diffuse.height;
    if (same) out.rgba = diffuse.rgba;
    else out.rgba.resize(std::size_t(w) * h * 4);
    const float ex = static_cast<float>(diffuse.width) / static_cast<float>(w), ey = static_cast<float>(diffuse.height) / static_cast<float>(h);

    // The picture in half deck widths (the grip is 2 aspect x 2): pw x ph
    const SkateTexture* art = nullptr;
    float pw = 1.f, ph = 1.f, cs = 1.f, sn = 0.f;
    const auto place = look.graphic ? look.graphic->placement : GripGraphic::start;
    if (look.graphic && !picture.empty()) {
        const float shape = static_cast<float>(picture[0].width) / static_cast<float>(picture[0].height);
        const bool upright = shape < 1.15f; // a tall or square one stands upright on a board held on its tail
        ph = .86f * 2.f * std::min(texels.aspect, std::max(shape, 1.f / shape)) * place[1] / std::max(1.f, shape); // (the longer side first)
        pw = ph * shape;
        const float angle = place[0] + (upright ? -1.5707963f : 0.f);
        cs = std::cos(angle), sn = std::sin(angle);
        const float texel = 1.5f * texels.aspect / static_cast<float>(w); // between a map texel's length along the deck and its width across
        for (const auto& level : picture) {
            art = &level;
            if (std::max(static_cast<float>(level.width) / pw, static_cast<float>(level.height) / ph) * texel <= 1.5f) break;
        }
    }
    const auto byte = [](float v) { return static_cast<std::uint8_t>(std::clamp(v + .5f, 0.f, 255.f)); };
    const float median = look.empty() ? 0.f : tape_median(diffuse, texels);
    std::vector<std::uint32_t> rows(h);
    std::iota(rows.begin(), rows.end(), 0u);
    std::for_each(std::execution::par, rows.begin(), rows.end(), [&](std::uint32_t y) { // (the Adjust screen paints as the stick moves)
        for (std::uint32_t x = 0; x < w; ++x) {
            const auto i = std::size_t(y) * w + x;
            auto* px = &out.rgba[i * 4];
            const bool grip = texels.on[i] != 0;
            if (same && !grip && !deck_tint) continue;
            Pixel c = same ? Pixel{float(px[0]), float(px[1]), float(px[2]), float(px[3])}
                           : fetch(diffuse, (static_cast<float>(x) + .5f) * ex, (static_cast<float>(y) + .5f) * ey);
            // the deck's own tape here (before the deck's colour); the margin round the grip (only the mips read it) in the tape's middle
            const float t = texels.on[i] == 2 ? median : lightness(c);
            if (deck_tint) for (std::size_t k = 0; k < 3; ++k) c[k] *= (*deck_tint)[k];
            if (grip) {
                float over = look.colour ? 1.f : 0.f; // how much of the deck's own grip is covered
                if (look.colour) for (std::size_t k = 0; k < 3; ++k) c[k] = on_tape((*look.colour)[k] * 255.f, 255.f, t, median);
                if (art) {
                    const float along = texels.at[i][0] * texels.aspect - place[2], across = texels.at[i][1] - place[3];
                    const float u = (cs * along + sn * across) / pw + .5f, v = (cs * across - sn * along) / ph + .5f;
                    if (u >= 0.f && u < 1.f && v >= 0.f && v < 1.f) {
                        const auto a = fetch(*art, u * static_cast<float>(art->width), v * static_cast<float>(art->height));
                        for (std::size_t k = 0; k < 3; ++k) c[k] = c[k] * (1.f - a[3] / 255.f) + on_tape(a[k], a[3], t, median);
                        over = std::max(over, a[3] / 255.f);
                    }
                }
                if (texels.on[i] == 3) for (std::size_t k = 0; k < 3; ++k) c[k] = c[k] * (1.f - over) + 215.f * over; // a bolt's head
            }
            for (std::size_t k = 0; k < 4; ++k) px[k] = byte(c[k]);
        }
    });
    return out;
}

} // namespace skate3::assets
