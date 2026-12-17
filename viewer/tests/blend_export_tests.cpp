// SPDX-License-Identifier: GPL-3.0-only
// ==== blend export ==== (research/DEMO_BLEND_EXPORT.md) the files a demo's .blend is assembled from: a PC2 cache read back as
// Blender's Mesh Cache reads it, a mesh file round trip, the game's axes in Blender's, the drawn camera's axes, the assembler script
// built into the exe. Blender itself is checked by hand (research/DEMO_BLEND_EXPORT.md "Checked").
#include "skate3/viewer/blend_export.hpp"
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << '\n';
    if (!ok) ++failures;
}
bool near(float a, float b) { return std::abs(a - b) < 1e-5f; }
} // namespace

int main() {
    using namespace skate3::viewer::blend_export;
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "skate3_blend_export_tests";
    fs::create_directories(dir);

    { // PC2: header, frames, the sample count written at close
        {
            Pc2Writer w(dir / "a.pc2", 2);
            const std::vector<std::array<float, 3>> f0{{1, 2, 3}, {4, 5, 6}}, f1{{7, 8, 9}, {10, 11, 12}};
            w.add(f0);
            w.add(f1);
            bool threw = false;
            try { w.add(std::vector<std::array<float, 3>>{{0, 0, 0}}); } catch (const std::invalid_argument&) { threw = true; }
            check(threw, "PC2 refuses a frame with another point count");
        }
        std::ifstream in(dir / "a.pc2", std::ios::binary);
        char sig[12]{};
        std::int32_t version{}, points{}, samples{};
        float start{}, rate{};
        in.read(sig, 12);
        in.read(reinterpret_cast<char*>(&version), 4);
        in.read(reinterpret_cast<char*>(&points), 4);
        in.read(reinterpret_cast<char*>(&start), 4);
        in.read(reinterpret_cast<char*>(&rate), 4);
        in.read(reinterpret_cast<char*>(&samples), 4);
        std::vector<float> data(12);
        in.read(reinterpret_cast<char*>(data.data()), 48);
        check(std::memcmp(sig, "POINTCACHE2\0", 12) == 0 && version == 1 && points == 2 && start == 1.f && rate == 1.f, "PC2 header");
        check(samples == 2 && in && data[0] == 1.f && data[11] == 12.f, "PC2 two frames, the count patched at close");
    }
    { // mesh file
        Mesh m;
        m.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
        m.uv0 = {{0, 1}, {1, 1}, {0, 0}};
        m.uv1 = {{.5f, .5f}, {.25f, .5f}, {.5f, .25f}};
        m.corners = {0, 1, 2};
        m.material = {7};
        write_mesh(dir / "m.bin", m);
        const Mesh r = read_mesh(dir / "m.bin");
        check(r.positions == m.positions && r.uv0 == m.uv0 && r.uv1 == m.uv1 && r.corners == m.corners && r.material == m.material, "mesh file round trip");
    }
    { // axes: the game's y up is Blender's z up, the game's +z is Blender's -y
        const float p[3]{1, 2, 3};
        const auto b = to_blender(p);
        check(b[0] == 1.f && b[1] == -3.f && b[2] == 2.f, "game (1, 2, 3) is Blender (1, -3, 2)");
    }
    { // the camera: yaw 0, pitch 0 looks down the game's +z (Blender -y); Blender's camera looks down its local -z
        skate3::render::FreeFlyCamera c;
        c.position = {1, 2, 3};
        const auto k = camera_key(c);
        check(near(k.back[0], 0) && near(k.back[1], 1) && near(k.back[2], 0), "camera looking down game +z: its back axis is Blender +y");
        check(near(k.up[2], 1) && near(k.right[0], -1), "its up is Blender +z, its right Blender -x");
        c.roll = 0.5f;
        const auto r = camera_key(c);
        check(near(r.up[0] * r.up[0] + r.up[1] * r.up[1] + r.up[2] * r.up[2], 1.f) && !near(r.up[2], 1) && near(r.back[1], 1), "roll turns up about the view axis");
    }
    { // the assembler script is built into the exe
        const auto s = assembler_script();
        check(s.find("S3BLEND") != std::string::npos && s.find("import bpy") != std::string::npos, "assemble_demo.py is embedded");
    }
    fs::remove_all(dir);
    std::cout << (failures ? "FAILED " : "PASSED ") << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
