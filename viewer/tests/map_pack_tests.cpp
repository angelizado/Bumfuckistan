// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition, custom maps): map packs (viewer/map_pack.hpp). An export is built here by hand (as Blender's exporter
// writes one), packed with a test key and read back: its textures as BC with every mip (or RGBA8 where the game changes them),
// its mesh welded, its .blend's folders gone, its gameplay hash the export's own. A pack opened with another key, changed in any
// byte of a section or of its META, or of another version is refused. The BC encoder is checked against its decoder.
#include "skate3/assets/bc_encode.hpp"
#include "skate3/assets/mesh_simplify.hpp"
#include "skate3/assets/xenos_texture.hpp"
#include "skate3/assets/zlib_inflate.hpp"
#include "skate3/viewer/custom_map_world.hpp"
#include "skate3/viewer/map_pack.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << '\n';
    if (!ok) ++failures;
}

using Bytes = std::vector<std::uint8_t>;
void put(Bytes& out, const void* p, std::size_t n) { out.insert(out.end(), static_cast<const std::uint8_t*>(p), static_cast<const std::uint8_t*>(p) + n); }
void u32(Bytes& out, std::uint32_t v) { put(out, &v, 4); }
void f32(Bytes& out, float v) { put(out, &v, 4); }
void str(Bytes& out, const std::string& s) {
    const auto n = static_cast<std::uint16_t>(s.size());
    put(out, &n, 2);
    put(out, s.data(), s.size());
}
Bytes zlib_stored(const Bytes& data) { // stored DEFLATE blocks in a zlib stream (what the exporter's zlib.compress makes, read the same way)
    Bytes out{0x78, 0x01};
    std::size_t at = 0;
    do {
        const std::size_t n = std::min<std::size_t>(data.size() - at, 65535);
        out.push_back(at + n == data.size() ? 1 : 0);
        const auto len = static_cast<std::uint16_t>(n), nlen = static_cast<std::uint16_t>(~n);
        put(out, &len, 2);
        put(out, &nlen, 2);
        put(out, data.data() + at, n);
        at += n;
    } while (at < data.size());
    const auto adler = skate3::assets::adler32(data);
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<std::uint8_t>(adler >> shift));
    return out;
}
struct Chunk { const char* tag; Bytes body; };
Bytes s3cm(const std::vector<Chunk>& chunks) {
    Bytes out;
    put(out, "S3CM", 4);
    u32(out, skate3::assets::custom_map::format_version);
    u32(out, static_cast<std::uint32_t>(chunks.size()));
    for (const auto& c : chunks) {
        put(out, c.tag, 4);
        u32(out, static_cast<std::uint32_t>(c.body.size()));
        put(out, c.body.data(), c.body.size());
    }
    return out;
}

Bytes ground_rgba() { // 8 x 4, opaque: a gradient
    Bytes out;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 8; ++x) {
            out.push_back(static_cast<std::uint8_t>(x * 30));
            out.push_back(static_cast<std::uint8_t>(y * 60));
            out.push_back(90);
            out.push_back(255);
        }
    return out;
}
const Bytes glass_rgba{200, 210, 220, 255, 10, 20, 30, 128, 1, 2, 3, 4, 5, 6, 7, 8};

// An export as the exporter writes it: two materials (an opaque one with an image, a glass at Alpha 0.5 with another), six
// corners of which three are distinct, one solid triangle at `wall`, a spawn, a picture.
Bytes export_file(float wall, std::uint8_t ground_texel) {
    std::vector<Chunk> chunks;
    Chunk info{"INFO", {}};
    for (const char* s : {"Packed Plaza", "University", "C:\\Users\\Someone\\Maps\\Packed Plaza.blend", "5.2.0"}) str(info.body, s);
    chunks.push_back(info);
    Chunk texs{"TEXS", {}};
    u32(texs.body, 2);
    auto ground = ground_rgba();
    ground[0] = ground_texel;
    for (const auto& [name, w, h, rgba] : {std::tuple<std::string, std::uint32_t, std::uint32_t, Bytes>{"ground.png", 8, 4, ground},
                                           std::tuple<std::string, std::uint32_t, std::uint32_t, Bytes>{"window.png", 2, 2, glass_rgba}}) {
        str(texs.body, name);
        u32(texs.body, w);
        u32(texs.body, h);
        u32(texs.body, 0);
        const auto z = zlib_stored(rgba);
        u32(texs.body, static_cast<std::uint32_t>(z.size()));
        put(texs.body, z.data(), z.size());
    }
    chunks.push_back(texs);
    Chunk mats{"MATS", {}};
    u32(mats.body, 2);
    for (const auto& [name, texture, alpha, mode] : {std::tuple<std::string, std::int32_t, float, std::uint32_t>{"ground", 0, 1.f, 0},
                                                     std::tuple<std::string, std::int32_t, float, std::uint32_t>{"glass", 1, 0.5f, 2}}) {
        str(mats.body, name);
        u32(mats.body, static_cast<std::uint32_t>(texture));
        u32(mats.body, 0xFFFFFFFFu);
        for (float v : {1.f, 1.f, 1.f, alpha}) f32(mats.body, v);
        u32(mats.body, mode);
        f32(mats.body, 0.5f);
        u32(mats.body, 0);
        str(mats.body, "concrete");
    }
    chunks.push_back(mats);
    Chunk mesh{"MESH", {}};
    u32(mesh.body, 6);
    u32(mesh.body, 6);
    for (int v = 0; v < 6; ++v) {
        skate3::assets::custom_map::Vertex vertex{};
        vertex.position[0] = static_cast<float>(v % 3);
        vertex.normal[1] = 1.f;
        put(mesh.body, &vertex, sizeof vertex);
    }
    for (std::uint32_t i = 0; i < 6; ++i) u32(mesh.body, i);
    chunks.push_back(mesh);
    Chunk coll{"COLL", {}};
    u32(coll.body, 1);
    for (int i = 0; i < 9; ++i) f32(coll.body, i == 3 ? wall : i == 8 ? 1.f : 0.f);
    u32(coll.body, 0);
    u32(coll.body, 0);
    u32(coll.body, 0);
    chunks.push_back(coll);
    Chunk rail{"RAIL", {}};
    u32(rail.body, 0);
    chunks.push_back(rail);
    Chunk objs{"OBJS", {}};
    u32(objs.body, 1);
    for (const char* s : {"Spawn", "spawn", "", "EMPTY"}) str(objs.body, s);
    for (int i = 0; i < 18; ++i) f32(objs.body, i == 3 || i == 7 || i == 11 ? 1.f : 0.f);
    u32(objs.body, 0);
    f32(objs.body, 0.f);
    u32(objs.body, 0);
    chunks.push_back(objs);
    Chunk prev{"PREV", {}};
    u32(prev.body, 2);
    u32(prev.body, 1);
    const auto picture = zlib_stored(Bytes{1, 2, 3, 255, 4, 5, 6, 255});
    u32(prev.body, static_cast<std::uint32_t>(picture.size()));
    put(prev.body, picture.data(), picture.size());
    chunks.push_back(prev);
    return s3cm(chunks);
}

std::filesystem::path write_temp(const std::string& name, const Bytes& bytes) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return path;
}
Bytes read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(in)), {});
}
template <class F> bool refused(F&& f, const std::string& part) {
    try {
        f();
    } catch (const std::exception& e) {
        if (std::string(e.what()).find(part) != std::string::npos) return true;
        std::cout << "         (said: " << e.what() << ")\n";
        return false;
    }
    std::cout << "         (was not refused)\n";
    return false;
}
} // namespace

int main() {
    namespace v = skate3::viewer;
    using skate3::assets::GpuTextureFormat;
    try {
        // ==== the BC encoder ====
        Bytes gradient;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 48; ++x)
                for (int c : {x * 255 / 47, y * 255 / 63, 90, 40 + x * 215 / 47}) gradient.push_back(static_cast<std::uint8_t>(c));
        for (const bool alpha : {false, true}) {
            const auto back = skate3::assets::bc::decode(skate3::assets::bc::encode(gradient.data(), 48, 64, alpha).data(), 48, 64, alpha);
            int colour = 0, a = 0;
            for (std::size_t i = 0; i < back.size(); ++i) (i % 4 == 3 ? a : colour) = std::max(i % 4 == 3 ? a : colour, std::abs(int(back[i]) - int(gradient[i])));
            check(colour <= 12 && (!alpha || a <= 6), std::string(alpha ? "BC3" : "BC1") + " brings a gradient back within 12 (alpha within 6)");
        }
        Bytes flat;
        for (int i = 0; i < 5 * 7; ++i) flat.insert(flat.end(), {200, 30, 60, 255});
        const auto flat_back = skate3::assets::bc::decode(skate3::assets::bc::encode(flat.data(), 7, 5, false).data(), 7, 5, false);
        bool close = flat_back.size() == flat.size();
        for (std::size_t i = 0; close && i < flat.size(); ++i) close = std::abs(int(flat_back[i]) - int(flat[i])) <= 4;
        check(close, "a flat colour of 7 x 5 texels (not whole blocks) comes back as 565 holds it");
        std::uint32_t hw = 0, hh = 0;
        const auto halved = skate3::assets::bc::half(flat.data(), 7, 5, hw, hh);
        check(hw == 3 && hh == 2 && halved.size() == 3 * 2 * 4 && halved[0] == 200, "a mip is half the size (an odd row and column left out)");

        // ==== the simplifier (levels of detail) ====
        {
            constexpr int n = 21; // a 20 x 20 flat grid: 800 triangles, its border locked
            std::vector<std::array<float, 3>> grid;
            std::vector<std::uint8_t> locked;
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    grid.push_back({static_cast<float>(x), 0.f, static_cast<float>(y)});
                    locked.push_back(x == 0 || y == 0 || x == n - 1 || y == n - 1 ? 1 : 0);
                }
            std::vector<std::uint32_t> tris;
            for (int y = 0; y + 1 < n; ++y)
                for (int x = 0; x + 1 < n; ++x) {
                    const std::uint32_t a = y * n + x, b = a + 1, c = a + n, d = c + 1;
                    tris.insert(tris.end(), {a, c, b, b, c, d});
                }
            const auto r = skate3::assets::simplify::simplify(grid, tris, locked, 200, 1e-6);
            std::set<std::uint32_t> used(r.indices.begin(), r.indices.end());
            bool border_kept = true;
            for (std::uint32_t v = 0; v < locked.size(); ++v) border_kept = border_kept && (!locked[v] || used.count(v));
            bool upright = true; // every kept triangle still faces the way the grid's own do (none flipped; its winding gives -y here)
            int down = 0, level = 0;
            for (std::size_t t = 0; t + 2 < r.indices.size(); t += 3) {
                const auto& a = grid[r.indices[t]]; const auto& b = grid[r.indices[t + 1]]; const auto& c = grid[r.indices[t + 2]];
                const float ny = (c[2] - a[2]) * (b[0] - a[0]) - (c[0] - a[0]) * (b[2] - a[2]);
                upright = upright && ny < 0.f;
                down += ny > 0.f; level += ny == 0.f;
            }
            check(r.indices.size() / 3 <= 300 && r.indices.size() / 3 >= 60, "a flat 800-triangle grid simplifies to " + std::to_string(r.indices.size() / 3) + " triangles");
            check(border_kept && *used.rbegin() < grid.size(), "every locked border vertex is kept, and only the grid's own vertices are used");
            check(upright, "no triangle is flipped (" + std::to_string(down) + " turned over, " + std::to_string(level) + " flat)");
            const auto none = skate3::assets::simplify::simplify(grid, tris, std::vector<std::uint8_t>(grid.size(), 1), 10, 1e-6);
            check(none.indices.size() == tris.size(), "with every vertex locked nothing changes");
        }

        { // ==== custom maps ==== a .blend from another player is exported with the Python it carries switched off
            const std::wstring command = v::custom_map_export_command("blender.exe", "map.blend", "export_map.py", "out.s3cm");
            const auto off = command.find(L"--disable-autoexec"), blend = command.find(L"map.blend");
            check(off != std::wstring::npos && blend != std::wstring::npos && off < blend, "a .blend map is exported with auto-run Python off, set before the file is read");
        }

        // ==== a pack ====
        v::MapPackKey key{}, other{};
        for (std::size_t i = 0; i < key.size(); ++i) { key[i] = static_cast<std::uint8_t>(i + 1); other[i] = static_cast<std::uint8_t>(200 - i); }
        const auto exported = write_temp("s3pack_test_export.s3cm", export_file(1.f, 0));
        const auto pack = std::filesystem::temp_directory_path() / "s3pack_test.s3map";
        const auto report = v::write_map_pack(exported, pack, "Packed Plaza", key);
        check(report.vertices == 6 && report.welded == 3, "the mesh's six corners are welded to its three distinct vertices");
        check(report.textures_bc == 1 && report.textures_rgba == 1, "the opaque image is BC, the glass's (faded per material) stays RGBA8");
        check(report.gameplay.size() == 64 && report.gameplay == v::gameplay_hash_of_export(exported), "the pack's gameplay hash is its export's");

        const auto file = v::read_map_pack(pack, false, key);
        check(file.title == "Packed Plaza" && file.blend == "Packed Plaza.blend", "the title is kept; the .blend's folders are not in the pack");
        check(file.vertices.size() == 3 && file.indices.size() == 6 && file.indices[3] == 0 && file.collision.size() == 1, "the welded mesh and the collision");
        check(file.objects.size() == 1 && file.default_spawn() && file.picture && file.picture->width == 2, "the spawn and the picture");
        check(file.textures.size() == 2, "both textures");
        if (file.textures.size() == 2 && file.textures[0].original) {
            const auto& gpu = *file.textures[0].original;
            bool levels = gpu.format == GpuTextureFormat::bc1 && gpu.levels.size() == 4;
            for (std::size_t k = 0; levels && k < gpu.levels.size(); ++k)
                levels = gpu.levels[k].width == std::max(8u >> k, 1u) && gpu.levels[k].height == std::max(4u >> k, 1u) && gpu.levels[k].offset % 16 == 0;
            check(levels && file.textures[0].rgba.empty(), "the ground is BC1 with its 4 mips (8x4 .. 1x1), as the GPU takes it");
            const auto src = ground_rgba();
            const auto made = skate3::assets::bc::encode(src.data(), 8, 4, false);
            check(gpu.levels[0].face_size == made.size() && std::memcmp(gpu.data.data(), made.data(), made.size()) == 0,
                  "its level 0 is the encoder's blocks of the image");
        } else check(false, "the ground is BC1 with its mips");
        if (file.textures.size() == 2) check(!file.textures[1].original && file.textures[1].rgba == glass_rgba, "the glass's image is its RGBA8 as exported");
        check(file.lods.size() >= 1 && file.lod_cell_size > 0.f, "the pack carries its levels of detail (LODS) covering the mesh");
        {
            const auto lods = skate3::assets::custom_map::visual_lods(file);
            std::uint32_t covered = 0;
            for (const auto& l : lods) covered += l.triangle_count;
            check(covered * 3 == file.indices.size() && lods.front().from_distance == 0.f, "its runs cover every triangle, the first from 0 m");
        }
        const auto markers = v::read_map_pack(pack, true, key);
        check(markers.objects.size() == 1 && markers.vertices.empty() && markers.textures.empty() && markers.picture, "a markers-only read opens only the small section");
        check(v::map_pack_gameplay_hash(pack, key) == report.gameplay, "the sealed gameplay hash reads back");
        check(v::map_pack_meta(pack, "title") == "Packed Plaza" && v::map_pack_meta(pack, "gameplay") == report.gameplay, "META says the title and hash");

        // ==== the picture replaced (the picture camera's) ====
        {
            const auto copy = std::filesystem::temp_directory_path() / "s3pack_picture.s3map";
            std::filesystem::copy_file(pack, copy, std::filesystem::copy_options::overwrite_existing);
            skate3::assets::custom_map::Texture picture;
            picture.width = 4;
            picture.height = 2;
            for (int i = 0; i < 8; ++i) picture.rgba.insert(picture.rgba.end(), {static_cast<std::uint8_t>(i * 30), 100, 200, 255});
            v::replace_map_pack_picture(copy, picture, key);
            const auto after = v::read_map_pack(copy, false, key);
            check(after.picture && after.picture->width == 4 && after.picture->rgba[4] == 30 && after.vertices.size() == 3 && after.objects.size() == 1,
                  "a new picture goes in; the map and markers stay as they were");
            check(v::map_pack_gameplay_hash(copy, key) == report.gameplay, "and its gameplay hash");
            check(refused([&] { v::read_map_pack(copy, true, other); }, "changed since it was packed"), "it is sealed again (with the game's key only)");
            std::error_code e;
            std::filesystem::remove(copy, e);
        }

        // ==== refused ====
        const std::string changed = "changed since it was packed";
        check(refused([&] { v::read_map_pack(pack, true, other); }, changed), "another key (another build) cannot open it");
        const Bytes original = read_file(pack);
        {
            Bytes bytes = original;
            bytes[bytes.size() - 40] ^= 1; // inside the MAP section
            const auto bad = write_temp("s3pack_bad.s3map", bytes);
            check(refused([&] { v::read_map_pack(bad, false, key); }, changed), "a byte changed in the map is refused");
            check(v::read_map_pack(bad, true, key).objects.size() == 1, "(its untouched small section still lists)");
        }
        {
            Bytes bytes = original;
            const std::string meta(reinterpret_cast<const char*>(bytes.data()) + 32, 40);
            const auto at = meta.find("Packed");
            bytes[32 + at] = 'H'; // the title in META, readable without the key but part of every seal
            const auto bad = write_temp("s3pack_bad.s3map", bytes);
            check(refused([&] { v::read_map_pack(bad, true, key); }, changed), "a changed META is refused");
        }
        {
            Bytes bytes = original;
            bytes[4] = 3;
            check(refused([&] { v::read_map_pack(write_temp("s3pack_bad.s3map", bytes), true, key); }, "newer version"), "a newer pack version is refused");
        }
        check(refused([&] { v::read_map_pack(exported, true, key); }, "not a map pack"), "an export is not a pack");
        check(refused([&] { v::write_map_pack(pack, std::filesystem::temp_directory_path() / "s3pack_again.s3map", "again", key); }, "not a map export"),
              "a pack cannot be packed again");

        // ==== the gameplay hash ====
        const auto moved = write_temp("s3pack_test_moved.s3cm", export_file(1.25f, 0));
        const auto repainted = write_temp("s3pack_test_painted.s3cm", export_file(1.f, 77));
        check(v::gameplay_hash_of_export(moved) != report.gameplay, "a wall moved: another gameplay hash");
        check(v::gameplay_hash_of_export(repainted) == report.gameplay, "a texture repainted: the same gameplay hash");

        std::error_code ec;
        for (const char* name : {"s3pack_test_export.s3cm", "s3pack_test.s3map", "s3pack_bad.s3map", "s3pack_test_moved.s3cm", "s3pack_test_painted.s3cm",
                                 "s3pack_again.s3map"})
            std::filesystem::remove(std::filesystem::temp_directory_path() / name, ec);
    } catch (const std::exception& e) {
        std::cout << "  FAIL threw: " << e.what() << '\n';
        ++failures;
    }
    std::cout << (failures ? "map_pack_tests: FAILED\n" : "map_pack_tests: all passed\n");
    return failures ? 1 : 0;
}
