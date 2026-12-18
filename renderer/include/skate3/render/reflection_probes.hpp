// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== baked reflections ==== (HOST; research/modding/WEATHER.md "Baked reflections") what the wet ground reflects where the
// on-screen reflection runs out: the world as seen from points over the ground (probes), baked once by the game itself from its
// live reflection cube (tools/deck_viewer/main.cpp SKATE3_BAKE_REFLECTIONS) and read back at run time (vk_renderer.cpp, map.frag
// host_probe_reflection). This header is the file's layout and the bake's picture work; no Vulkan.
//
// One probe is three square BC1 pictures with mips, all in the same mapping:
//   0 the lit world (display values, the game's own lighting in clear weather, no HOST lighting, user exposure 0 EV)
//   1 the baked lightmap of what it shows (the --map-view lightmap picture: map.frag reads sun / shade from it to relight layer 0)
//   2 the distance to it, as knee / (knee + metres) (0 = the sky): the parallax between the probe and the reflecting pixel
// The mapping is a hemi-octahedron of the direction shifted up by `lift`, so it also holds what lies up to about 17 degrees below
// the probe's horizon (the foot of a wall seen from a probe that stands `Header::height` above the ground).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace skate3::render::probes {

inline constexpr std::uint32_t file_magic = 0x50523353u; // "S3RP"
inline constexpr std::uint32_t file_version = 1;
inline constexpr std::uint32_t layers = 3;
inline constexpr float lift = 0.3f;          // map.frag host_probe_uv has the same number
inline constexpr float distance_knee = 8.f;  // map.frag host_probe_distance has the same number

// The file: Header, grid_w x grid_h Nodes (row by row, z outer), then `count` probes of probe_bytes(size, mips) each.
struct Header {
    std::uint32_t magic = file_magic, version = file_version;
    std::uint32_t size = 0, mips = 0;     // level 0's texels across; its levels (down to 4 x 4)
    std::uint32_t grid_w = 0, grid_h = 0; // nodes along x, along z
    std::uint32_t count = 0;
    float origin_x = 0.f, origin_z = 0.f, spacing = 0.f; // node (i, j) stands at origin + (i, j) x spacing
    float height = 0.f;                   // a probe's eye above its ground (m)
    std::uint32_t reserved = 0;
};
static_assert(sizeof(Header) == 48);
struct Node { std::int32_t probe = -1; float y = 0.f; }; // its probe (-1: none here) and that probe's eye height (world y)
static_assert(sizeof(Node) == 8);

inline std::uint32_t mip_count(std::uint32_t size) { std::uint32_t n = 0; for (; size >= 4; size /= 2) ++n; return n; }
inline std::size_t level_bytes(std::uint32_t size) { return std::size_t{size / 4} * (size / 4) * 8; }
inline std::size_t layer_bytes(std::uint32_t size, std::uint32_t mips) {
    std::size_t n = 0;
    for (std::uint32_t m = 0; m < mips; ++m) n += level_bytes(size >> m);
    return n;
}
inline std::size_t probe_bytes(std::uint32_t size, std::uint32_t mips) { return layers * layer_bytes(size, mips); }

// A unit direction -> its place in the picture (0..1); what lies lower than the mapping reaches lands on the edge.
inline std::array<float, 2> direction_uv(std::array<float, 3> d) {
    const float y = std::max(d[1] + lift, 0.f);
    const float s = std::abs(d[0]) + y + std::abs(d[2]);
    const float x = d[0] / s, z = d[2] / s;
    return {(x + z) * 0.5f + 0.5f, (x - z) * 0.5f + 0.5f};
}
// The inverse: the unit direction d with d + (0, lift, 0) along the octahedron's point.
inline std::array<float, 3> uv_direction(float u, float v) {
    const float ex = u * 2.f - 1.f, ey = v * 2.f - 1.f;
    float qx = (ex + ey) * 0.5f, qz = (ex - ey) * 0.5f;
    float qy = std::max(1.f - std::abs(qx) - std::abs(qz), 0.f);
    const float l = std::sqrt(qx * qx + qy * qy + qz * qz);
    qx /= l, qy /= l, qz /= l;
    const float t = lift * qy + std::sqrt(lift * lift * qy * qy - lift * lift + 1.f);
    return {t * qx, t * qy - lift, t * qz};
}

// `faces`: six size x size RGBA8 pictures in a row (+X, -X, +Y, -Y, +Z, -Z, each row by row), as Vulkan reads a cube map by a
// world direction (the renderer's live reflection cube read back). Bilinear inside the face.
inline std::array<float, 4> sample_cube(const std::uint8_t* faces, std::uint32_t size, std::array<float, 3> d) {
    const float ax = std::abs(d[0]), ay = std::abs(d[1]), az = std::abs(d[2]);
    std::uint32_t face;
    float sc, tc, ma;
    if (ax >= ay && ax >= az) face = d[0] > 0.f ? 0u : 1u, sc = d[0] > 0.f ? -d[2] : d[2], tc = -d[1], ma = ax;
    else if (ay >= az) face = d[1] > 0.f ? 2u : 3u, sc = d[0], tc = d[1] > 0.f ? d[2] : -d[2], ma = ay;
    else face = d[2] > 0.f ? 4u : 5u, sc = d[2] > 0.f ? d[0] : -d[0], tc = -d[1], ma = az;
    const float most = static_cast<float>(size - 1);
    const float s = std::clamp((sc / ma * 0.5f + 0.5f) * static_cast<float>(size) - 0.5f, 0.f, most);
    const float t = std::clamp((tc / ma * 0.5f + 0.5f) * static_cast<float>(size) - 0.5f, 0.f, most);
    const std::uint32_t x0 = static_cast<std::uint32_t>(s), y0 = static_cast<std::uint32_t>(t);
    const std::uint32_t x1 = std::min(x0 + 1, size - 1), y1 = std::min(y0 + 1, size - 1);
    const float fx = s - static_cast<float>(x0), fy = t - static_cast<float>(y0);
    const std::uint8_t* base = faces + std::size_t{face} * size * size * 4;
    const auto texel = [&](std::uint32_t x, std::uint32_t y) { return base + (std::size_t{y} * size + x) * 4; };
    std::array<float, 4> out{};
    for (int c = 0; c < 4; ++c)
        out[c] = (texel(x0, y0)[c] * (1.f - fx) + texel(x1, y0)[c] * fx) * (1.f - fy) + (texel(x0, y1)[c] * (1.f - fx) + texel(x1, y1)[c] * fx) * fy;
    return out;
}

// One 4 x 4 block (16 RGBA8 texels, alpha not used) -> 8 bytes of BC1: its colours' box corners as the two end colours.
// shortcut: a range fit (no search for better end colours); fine for a reflection read through water, upgrade if blocks show.
inline void encode_bc1_block(const std::uint8_t* texels, std::uint8_t* out) {
    int lo[3]{255, 255, 255}, hi[3]{0, 0, 0};
    for (int i = 0; i < 16; ++i)
        for (int c = 0; c < 3; ++c) lo[c] = std::min<int>(lo[c], texels[i * 4 + c]), hi[c] = std::max<int>(hi[c], texels[i * 4 + c]);
    const auto pack = [](const int* c) { return static_cast<std::uint16_t>(((c[0] * 31 + 127) / 255) << 11 | ((c[1] * 63 + 127) / 255) << 5 | ((c[2] * 31 + 127) / 255)); };
    const auto unpack = [](std::uint16_t v, int* c) {
        const int r = v >> 11, g = (v >> 5) & 63, b = v & 31;
        c[0] = (r << 3) | (r >> 2), c[1] = (g << 2) | (g >> 4), c[2] = (b << 3) | (b >> 2);
    };
    const std::uint16_t c0 = pack(hi), c1 = pack(lo); // hi >= lo in every channel, so c0 >= c1: the four-colour mode
    std::uint32_t bits = 0;
    if (c0 != c1) {
        int e0[3], e1[3];
        unpack(c0, e0), unpack(c1, e1);
        const int axis[3]{e0[0] - e1[0], e0[1] - e1[1], e0[2] - e1[2]};
        const int length2 = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
        static constexpr std::uint32_t index_of_step[4]{1, 3, 2, 0}; // steps from c1 to c0: c1, (c0 + 2 c1) / 3, (2 c0 + c1) / 3, c0
        for (int i = 0; i < 16; ++i) {
            const int along = (texels[i * 4] - e1[0]) * axis[0] + (texels[i * 4 + 1] - e1[1]) * axis[1] + (texels[i * 4 + 2] - e1[2]) * axis[2];
            const int step = std::clamp((along * 3 + length2 / 2) / length2, 0, 3);
            bits |= index_of_step[step] << (2 * i);
        }
    }
    out[0] = static_cast<std::uint8_t>(c0), out[1] = static_cast<std::uint8_t>(c0 >> 8);
    out[2] = static_cast<std::uint8_t>(c1), out[3] = static_cast<std::uint8_t>(c1 >> 8);
    std::memcpy(out + 4, &bits, 4);
}
// The inverse, for the checks (tests/rendering/reflection_probe_tests.cpp).
inline void decode_bc1_block(const std::uint8_t* in, std::uint8_t* texels) {
    const std::uint16_t c0 = static_cast<std::uint16_t>(in[0] | in[1] << 8), c1 = static_cast<std::uint16_t>(in[2] | in[3] << 8);
    int colour[4][3];
    const auto unpack = [](std::uint16_t v, int* c) {
        const int r = v >> 11, g = (v >> 5) & 63, b = v & 31;
        c[0] = (r << 3) | (r >> 2), c[1] = (g << 2) | (g >> 4), c[2] = (b << 3) | (b >> 2);
    };
    unpack(c0, colour[0]), unpack(c1, colour[1]);
    for (int c = 0; c < 3; ++c) {
        colour[2][c] = c0 > c1 ? (2 * colour[0][c] + colour[1][c]) / 3 : (colour[0][c] + colour[1][c]) / 2;
        colour[3][c] = c0 > c1 ? (colour[0][c] + 2 * colour[1][c]) / 3 : 0;
    }
    std::uint32_t bits;
    std::memcpy(&bits, in + 4, 4);
    for (int i = 0; i < 16; ++i)
        for (int c = 0; c < 3; ++c) texels[i * 4 + c] = static_cast<std::uint8_t>(colour[(bits >> (2 * i)) & 3][c]);
}

// A size x size RGBA8 picture -> the one half as large (each texel the 2 x 2 box of four).
inline std::vector<std::uint8_t> halve(const std::vector<std::uint8_t>& rgba, std::uint32_t size) {
    const std::uint32_t half = size / 2;
    std::vector<std::uint8_t> next(std::size_t{half} * half * 4);
    for (std::uint32_t y = 0; y < half; ++y)
        for (std::uint32_t x = 0; x < half; ++x)
            for (std::uint32_t c = 0; c < 4; ++c) {
                const std::size_t a = (std::size_t{y * 2} * size + x * 2) * 4 + c, b = a + std::size_t{size} * 4;
                next[(std::size_t{y} * half + x) * 4 + c] = static_cast<std::uint8_t>((rgba[a] + rgba[a + 4] + rgba[b] + rgba[b + 4] + 2) / 4);
            }
    return next;
}
// A size x size RGBA8 picture (size a multiple of 4) -> its BC1 mip chain (`mips` levels, each a 2 x 2 box of the one before),
// appended to `out`.
inline void append_bc1_chain(std::vector<std::uint8_t> rgba, std::uint32_t size, std::uint32_t mips, std::vector<std::uint8_t>& out) {
    for (std::uint32_t m = 0; m < mips; ++m, size /= 2) {
        const std::size_t at = out.size();
        out.resize(at + level_bytes(size));
        std::uint8_t block[64];
        for (std::uint32_t by = 0; by < size / 4; ++by)
            for (std::uint32_t bx = 0; bx < size / 4; ++bx) {
                for (std::uint32_t y = 0; y < 4; ++y) std::memcpy(block + y * 16, rgba.data() + (std::size_t{by * 4 + y} * size + bx * 4) * 4, 16);
                encode_bc1_block(block, out.data() + at + (std::size_t{by} * (size / 4) + bx) * 8);
            }
        if (m + 1 == mips) break;
        rgba = halve(rgba, size);
    }
}

// One probe's bytes from its three cube read-backs (each six `cube` x `cube` RGBA8 faces): the lit world, its lightmap view, its
// distance view, each resampled into the mapping at `fine` (`size` times a power of two; 0: `size`), boxed down to `size` and
// compressed with `mips` levels. A probe smaller than the cube is so the cube's picture averaged, as its own lower mip would be,
// not a few of the cube's texels picked out.
inline std::vector<std::uint8_t> bake_probe(const std::uint8_t* lit, const std::uint8_t* light, const std::uint8_t* distance, std::uint32_t cube,
                                            std::uint32_t size, std::uint32_t mips, std::uint32_t fine = 0) {
    fine = std::max(fine, size);
    std::vector<std::uint8_t> out;
    out.reserve(probe_bytes(size, mips));
    for (const std::uint8_t* faces : {lit, light, distance}) {
        std::vector<std::uint8_t> picture(std::size_t{fine} * fine * 4);
        for (std::uint32_t y = 0; y < fine; ++y)
            for (std::uint32_t x = 0; x < fine; ++x) {
                const auto c = sample_cube(faces, cube, uv_direction((static_cast<float>(x) + 0.5f) / static_cast<float>(fine), (static_cast<float>(y) + 0.5f) / static_cast<float>(fine)));
                for (int k = 0; k < 4; ++k) picture[(std::size_t{y} * fine + x) * 4 + k] = static_cast<std::uint8_t>(c[k] + 0.5f);
            }
        for (std::uint32_t s = fine; s > size; s /= 2) picture = halve(picture, s);
        append_bc1_chain(std::move(picture), size, mips, out);
    }
    return out;
}

} // namespace skate3::render::probes
