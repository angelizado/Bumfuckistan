// SPDX-License-Identifier: GPL-3.0-only
// ==== baked reflections ==== render/reflection_probes.hpp: the probe picture's mapping, the cube lookup and the BC1 blocks, with no
// window, GPU or game files. ctest reflection_probes.
#include "skate3/render/reflection_probes.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
namespace probes = skate3::render::probes;
} // namespace

int main() {
    { // the mapping and its inverse agree over the whole picture; every direction is a unit one, none lower than the mapping reaches
        float worst = 0.f, lowest = 1.f;
        bool unit = true;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) {
                const float u = (static_cast<float>(x) + 0.5f) / 64.f, v = (static_cast<float>(y) + 0.5f) / 64.f;
                const auto d = probes::uv_direction(u, v);
                unit = unit && std::abs(d[0] * d[0] + d[1] * d[1] + d[2] * d[2] - 1.f) < 1e-4f;
                lowest = std::min(lowest, d[1]);
                const auto back = probes::direction_uv(d);
                worst = std::max({worst, std::abs(back[0] - u), std::abs(back[1] - v)});
            }
        check(unit, "uv_direction gives unit directions");
        check(worst < 1e-4f, "direction_uv inverts uv_direction");
        check(lowest > -probes::lift - 1e-3f && lowest < -0.2f, "the picture reaches below the horizon, no lower than the lift");
        const auto up = probes::direction_uv({0.f, 1.f, 0.f});
        check(std::abs(up[0] - 0.5f) < 1e-5f && std::abs(up[1] - 0.5f) < 1e-5f, "straight up is the middle");
        const auto down = probes::direction_uv({0.6f, -0.8f, 0.f}); // lower than the mapping reaches: on the edge, toward +x
        check(std::abs(down[0] - 1.f) < 1e-5f && std::abs(down[1] - 1.f) < 1e-5f, "a direction below the reach lands on the edge");
    }
    { // the cube lookup reads the face Vulkan names for a direction, and the texel its s / t rule names
        constexpr std::uint32_t size = 4;
        std::vector<std::uint8_t> faces(6 * size * size * 4);
        for (std::uint32_t f = 0; f < 6; ++f)
            for (std::uint32_t y = 0; y < size; ++y)
                for (std::uint32_t x = 0; x < size; ++x) {
                    std::uint8_t* t = faces.data() + ((f * size + y) * size + x) * 4;
                    t[0] = static_cast<std::uint8_t>(f * 40), t[1] = static_cast<std::uint8_t>(x * 60), t[2] = static_cast<std::uint8_t>(y * 60), t[3] = 255;
                }
        const std::array<float, 3> axes[6]{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        bool right_face = true;
        for (std::uint32_t f = 0; f < 6; ++f) right_face = right_face && std::abs(probes::sample_cube(faces.data(), size, axes[f])[0] - static_cast<float>(f * 40)) < 0.5f;
        check(right_face, "each axis reads its own face");
        // +X: s runs with -z, t with -y: up and toward -z is the face's top right texel
        const auto corner = probes::sample_cube(faces.data(), size, {1.f, 0.9f, -0.9f});
        check(corner[1] > 170.f && corner[2] < 10.f, "+X face: -z is right, +y is the top row");
        // +Y: s runs with x, t with z
        const auto top = probes::sample_cube(faces.data(), size, {0.9f, 1.f, 0.9f});
        check(top[1] > 170.f && top[2] > 170.f, "+Y face: +x is right, +z is the bottom row");
    }
    { // BC1: a flat block comes back exact to the format's 5 / 6 / 5 bits, a two-colour block keeps both colours apart, a ramp keeps its order
        std::uint8_t texels[64], coded[8], back[64];
        for (int i = 0; i < 16; ++i) texels[i * 4] = 200, texels[i * 4 + 1] = 100, texels[i * 4 + 2] = 50, texels[i * 4 + 3] = 255;
        probes::encode_bc1_block(texels, coded);
        probes::decode_bc1_block(coded, back);
        check(std::abs(back[0] - 200) <= 4 && std::abs(back[1] - 100) <= 2 && std::abs(back[2] - 50) <= 4, "a flat block survives");
        for (int i = 0; i < 16; ++i) { const std::uint8_t v = i < 8 ? 20 : 230; texels[i * 4] = texels[i * 4 + 1] = texels[i * 4 + 2] = v; }
        probes::encode_bc1_block(texels, coded);
        probes::decode_bc1_block(coded, back);
        check(back[0] < 30 && back[15 * 4] > 220, "two colours stay two colours");
        for (int i = 0; i < 16; ++i) texels[i * 4] = texels[i * 4 + 1] = texels[i * 4 + 2] = static_cast<std::uint8_t>(i * 16);
        probes::encode_bc1_block(texels, coded);
        probes::decode_bc1_block(coded, back);
        bool ordered = true;
        int worst = 0;
        for (int i = 0; i < 16; ++i) {
            if (i) ordered = ordered && back[i * 4] >= back[(i - 1) * 4];
            worst = std::max(worst, std::abs(back[i * 4] - i * 16));
        }
        check(ordered && worst <= 48, "a ramp keeps its order, within a third of its range");
    }
    { // a probe's bytes: three layers of the chain's size; a cube of one colour bakes to that colour everywhere
        constexpr std::uint32_t cube = 8, size = 16;
        const std::uint32_t mips = probes::mip_count(size);
        check(mips == 3 && probes::layer_bytes(size, mips) == (16 + 4 + 1) * 8, "16 texels across: levels 16, 8, 4");
        std::vector<std::uint8_t> red(6 * cube * cube * 4), green(red.size()), blue(red.size());
        for (std::size_t i = 0; i < red.size(); i += 4) red[i] = 255, green[i + 1] = 255, blue[i + 2] = 255;
        const auto blob = probes::bake_probe(red.data(), green.data(), blue.data(), cube, size, mips);
        check(blob.size() == probes::probe_bytes(size, mips), "the probe is as long as the header says");
        std::uint8_t back[64];
        probes::decode_bc1_block(blob.data(), back);
        check(back[0] == 255 && back[1] == 0, "layer 0 is the lit cube");
        probes::decode_bc1_block(blob.data() + probes::layer_bytes(size, mips), back);
        check(back[1] == 255 && back[0] == 0, "layer 1 is the light cube");
        probes::decode_bc1_block(blob.data() + 2 * probes::layer_bytes(size, mips) + probes::level_bytes(16) + probes::level_bytes(8), back);
        check(back[2] == 255 && back[0] == 0, "layer 2's last level is the distance cube");
        // sampled four times as fine and boxed down: the same length, and one colour stays that colour
        const auto boxed = probes::bake_probe(red.data(), green.data(), blue.data(), cube, size, mips, size * 4);
        check(boxed.size() == blob.size(), "a probe boxed down from a finer sample is as long");
        probes::decode_bc1_block(boxed.data(), back);
        check(back[0] == 255 && back[1] == 0, "and keeps the cube's colour");
        std::vector<std::uint8_t> checker(8 * 8 * 4);
        for (std::uint32_t i = 0; i < 64; ++i) checker[i * 4] = ((i % 8) + (i / 8)) % 2 ? 200 : 100;
        const auto half = probes::halve(checker, 8);
        check(half.size() == 4 * 4 * 4 && half[0] == 150 && half[15 * 4] == 150, "halve: each texel the mean of its four");
    }
    if (failures) { std::printf("%d reflection probe checks failed\n", failures); return 1; }
    std::printf("reflection probes: all checks passed\n");
    return 0;
}
