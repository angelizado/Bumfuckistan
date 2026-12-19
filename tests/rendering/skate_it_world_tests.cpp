// ==== skate it world ==== assets/skate_it_world.hpp on synthetic data (no game files): the GX texture decoders (CMPR -> BC1, RGB5A3 ->
// B8G8R8A8, mip chain), the Wii ClusteredMesh header shuffle and the data folder lookup (a Dolphin extract; an encrypted image refused).
// With SKATE_IT_DATA set (the player's decrypted Skate It image or Dolphin extract) every world is read whole as well: its streams, meshes,
// textures and material references (research/SKATE_IT_WORLD.md).
#include "skate3/assets/skate_it_world.hpp"
#include "skate3/assets/world_district.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace skate3::assets;

namespace {

unsigned failures = 0, checks = 0;
void check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) { ++failures; std::printf("FAIL: %s\n", what.c_str()); }
}

struct Be {
    std::vector<std::uint8_t> b;
    void u8(std::uint8_t v) { b.push_back(v); }
    void u16(std::uint16_t v) { b.push_back(static_cast<std::uint8_t>(v >> 8)); b.push_back(static_cast<std::uint8_t>(v)); }
    void u32(std::uint32_t v) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<std::uint8_t>(v >> (8 * i))); }
    void f32(float v) { u32(std::bit_cast<std::uint32_t>(v)); }
    void pad(std::size_t to) { while (b.size() < to) b.push_back(0); }
};
std::uint32_t be32(const std::vector<std::uint8_t>& b, std::size_t at) {
    return std::uint32_t(b[at]) << 24 | std::uint32_t(b[at + 1]) << 16 | std::uint32_t(b[at + 2]) << 8 | b[at + 3];
}

// texture object header: {1, (bits << 8) | format, width, height, mips}
Be texture_header(std::uint32_t format, std::uint32_t bits, std::uint16_t w, std::uint16_t h, std::uint8_t mips) {
    Be t;
    t.u32(1); t.u32(bits << 8 | format); t.u16(w); t.u16(h); t.u8(mips);
    t.pad(0x20);
    return t;
}

void texture_tests() {
    // CMPR 8 x 8, one tile: four DXT1 blocks (top-left, top-right, bottom-left, bottom-right) with their own colours; block k's index
    // rows 0x1B = texels 0 1 2 3 left to right (GX: the leftmost in the top bits)
    Be t = texture_header(14, 4, 8, 8, 1);
    for (std::uint16_t k = 0; k < 4; ++k) { t.u16(static_cast<std::uint16_t>(0xF800 + k)); t.u16(static_cast<std::uint16_t>(0x001F + k)); for (int r = 0; r < 4; ++r) t.u8(0x1B); }
    const GpuTexture c = decode_skate_it_texture(t.b);
    check(c.format == GpuTextureFormat::bc1 && c.width == 8 && c.height == 8 && c.levels.size() == 1, "CMPR 8x8: BC1, one level");
    check(c.levels.size() == 1 && c.levels[0].face_size == 32 && c.data.size() >= 32, "CMPR 8x8: four BC1 blocks");
    if (c.data.size() >= 32) {
        // BC1 block (bx, by) at (by * 2 + bx) * 8: the GX order is the same raster order for one tile
        for (std::size_t k = 0; k < 4; ++k) {
            const auto* d = c.data.data() + k * 8;
            check(d[0] == static_cast<std::uint8_t>(0x00 + k) && d[1] == 0xF8, "CMPR: colour 0 little-endian, block " + std::to_string(k));
            check(d[2] == static_cast<std::uint8_t>(0x1F + k) && d[3] == 0x00, "CMPR: colour 1 little-endian, block " + std::to_string(k));
            check(d[4] == 0xE4 && d[7] == 0xE4, "CMPR: index row reversed (0 1 2 3 -> 0xE4), block " + std::to_string(k));
        }
    }
    // CMPR 16 x 16 with a second level (8 x 8): 4 tiles, then 1 tile; BC1 rows: tile (1, 0)'s first block is BC1 block (2, 0)
    Be m = texture_header(14, 4, 16, 16, 2);
    for (std::uint16_t k = 0; k < 20; ++k) { m.u16(k); m.u16(0); m.u32(0); }
    const GpuTexture mm = decode_skate_it_texture(m.b);
    check(mm.levels.size() == 2 && mm.levels[0].face_size == 128 && mm.levels[1].width == 8 && mm.levels[1].face_size == 32, "CMPR 16x16: two levels");
    if (mm.levels.size() == 2) {
        check(mm.data[mm.levels[0].offset + 2 * 8] == 4, "CMPR 16x16: second tile's first block lands at BC1 block (2, 0)");
        check(mm.data[mm.levels[0].offset + 4 * 8] == 2, "CMPR 16x16: first tile's bottom-left block lands at BC1 block (0, 1)");
        check(mm.data[mm.levels[1].offset] == 16, "CMPR 16x16: level 1 follows level 0's 128 bytes");
    }
    // RGB5A3 4 x 4: texel 0 opaque red (0xFC00), texel 1 A3RGB4 alpha 7 white (0x7FFF), texel 2 alpha 0 (0x0000), texel 3 opaque blue
    Be r = texture_header(5, 16, 4, 4, 1);
    r.u16(0xFC00); r.u16(0x7FFF); r.u16(0x0000); r.u16(0x801F);
    for (int k = 4; k < 16; ++k) r.u16(0x8000);
    const GpuTexture rr = decode_skate_it_texture(r.b);
    check(rr.format == GpuTextureFormat::b8g8r8a8 && rr.levels.size() == 1 && rr.data.size() >= 64, "RGB5A3 4x4: BGRA8, one level");
    if (rr.data.size() >= 16) {
        const auto* p = rr.data.data();
        check(p[0] == 0 && p[1] == 0 && p[2] == 255 && p[3] == 255, "RGB5A3: opaque red -> B 0 G 0 R 255 A 255");
        check(p[4] == 255 && p[5] == 255 && p[6] == 255 && p[7] == 255, "RGB5A3: A3RGB4 alpha 7, rgb 15 -> 255");
        check(p[11] == 0, "RGB5A3: alpha 0");
        check(p[12] == 255 && p[14] == 0 && p[15] == 255, "RGB5A3: opaque blue");
    }
    // RGBA8 4 x 4: the tile's 16 (A, R) pairs, then its 16 (G, B) pairs; texel 0 = A 0x11 R 0x22 G 0x33 B 0x44, texel 15 = A 0xF0 R 0xE1 G 0xD2 B 0xC3
    Be q = texture_header(6, 32, 4, 4, 1);
    for (int k = 0; k < 16; ++k) { q.u8(k == 0 ? 0x11 : k == 15 ? 0xF0 : 0); q.u8(k == 0 ? 0x22 : k == 15 ? 0xE1 : 0); }
    for (int k = 0; k < 16; ++k) { q.u8(k == 0 ? 0x33 : k == 15 ? 0xD2 : 0); q.u8(k == 0 ? 0x44 : k == 15 ? 0xC3 : 0); }
    const GpuTexture qq = decode_skate_it_texture(q.b);
    check(qq.format == GpuTextureFormat::b8g8r8a8 && qq.data.size() >= 64, "RGBA8 4x4: BGRA8");
    if (qq.data.size() >= 64) {
        check(qq.data[0] == 0x44 && qq.data[1] == 0x33 && qq.data[2] == 0x22 && qq.data[3] == 0x11, "RGBA8: texel 0 from the AR and GB halves");
        check(qq.data[60] == 0xC3 && qq.data[61] == 0xD2 && qq.data[62] == 0xE1 && qq.data[63] == 0xF0, "RGBA8: texel 15");
    }
    bool threw = false;
    try { (void)decode_skate_it_texture(texture_header(1, 8, 8, 4, 1).b); } catch (const std::runtime_error&) { threw = true; }
    check(threw, "an unread GX format (I8) is refused, not guessed");
}

// The lightmap colour table's fill (main.dol 0x802810C4): level 0 = b1 = b2 = 255, A -> B over 0..255 then C -> D from 255 (loop 3
// overwrites the texel the empty B -> C segment wrote); bytes truncated and wrapped, alpha 255.
void lightmap_table_tests() {
    SkateItLightmapLut lut;
    lut.a = {0.f, 0.f, 0.f};
    lut.b = {0.73f, 0.31f, 0.17f}; // products off the integers, so truncation is not decided by an ulp
    lut.c = {0.f, 0.f, 1.f};
    lut.d = {1.5f, -0.5f, 1.f}; // out of 0..1: the game wraps the byte, it does not clamp
    lut.level = 0.f;
    const auto t = lut.texels();
    const auto rgb = [](std::uint32_t w) { return std::array<unsigned, 4>{w >> 24, w >> 16 & 0xFFu, w >> 8 & 0xFFu, w & 0xFFu}; };
    check(rgb(t[0]) == std::array<unsigned, 4>{0, 0, 0, 255}, "table: texel 0 = A, alpha 255");
    check(rgb(t[101]) == std::array<unsigned, 4>{73, 31, 17, 255}, "table: texel 101 = A + (B - A) x 101 / 255, truncated (73.73, 31.31, 17.17)");
    check(rgb(t[255]) == std::array<unsigned, 4>{0, 0, 255, 255}, "table: texel 255 = C (loop 3 starts on it)");
    check(rgb(t[511]) == std::array<unsigned, 4>{382u & 0xFFu, static_cast<unsigned>(-127) & 0xFFu, 255, 255}, "table: texel 511 = D, bytes wrapped");
    lut.level = 1.f; // b1 = 127.5, b2 = 382.5
    const auto u = lut.texels();
    check(rgb(u[126]) == std::array<unsigned, 4>{183, 78, 42, 255}, "table: level 1, texel 126 on A -> B (t = 126 / 127.5)");
    check(rgb(u[127]) == std::array<unsigned, 4>{186, 79, 42, 255}, "table: level 1, texel 127 = loop 2's first, t = -0.5 / 255 (just past B)");
    check(rgb(u[383]) == std::array<unsigned, 4>{1, 0, 255, 255}, "table: level 1, texel 383 on C -> D (t = 0.5 / 128.5; G -0.496 truncates to 0)");
    // the water row: the colours as the game sends them ((int)(255 c)), then the floats' bits
    check(lut.water_texels()[0] == 0 && lut.water_texels()[9] == 0, "water row: all 0 without water");
    lut.water = SkateItLightmapLut::Water{{0.051f, 0.2627f, 0.4784f, 1.f}, {0.6863f, 0.7373f, 0.7451f, 1.f}, {0.2824f, 0.5843f, 0.6941f, 1.f},
                                          0.03f, 15.f, 10.f, {0.f, 0.0002f}, {0.0002f, 0.f}, "default"};
    const auto wt = lut.water_texels();
    check(rgb(wt[0]) == std::array<unsigned, 4>{13, 66, 121, 255}, "water row: C0 truncated (13.0, 66.99, 121.99)");
    check(rgb(wt[2]) == std::array<unsigned, 4>{72, 148, 176, 255}, "water row: C2");
    check(std::bit_cast<float>(wt[3]) == 0.03f && std::bit_cast<float>(wt[4]) == 15.f && std::bit_cast<float>(wt[7]) == 0.0002f && wt[10] == 0,
          "water row: s, k1, then the scrolls' bits; nothing after");
}

void collision_tests() {
    // a Wii ClusteredMesh: six packed floats of bounds, triangles +0x20, table +0x2C, granularity +0x30, flags +0x34, clusters +0x38, size +0x48
    Be w;
    for (const float f : {-1.f, -2.f, -3.f, 4.f, 5.f, 6.f}) w.f32(f);
    w.pad(0x20); w.u32(1);
    w.pad(0x2C); w.u32(0x60);
    w.f32(0.001f);
    w.u8(0x00); w.u8(0x10); w.u8(2); w.u8(2);
    w.u32(1);
    w.pad(0x48); w.u32(0x80);
    w.pad(0x60); w.u32(0x70); // the cluster table: one cluster at 0x70
    w.pad(0x80);
    const auto s3 = skate_it_clustered_mesh(w.b);
    check(s3.size() == 0x80, "collision: same size");
    check(be32(s3, 40) == 1 && be32(s3, 52) == 0x60 && be32(s3, 64) == 1 && be32(s3, 80) == 0x80, "collision: count, table, clusters, size in Skate 3's places");
    check(std::bit_cast<float>(be32(s3, 56)) == 0.001f && s3[60] == 0x00 && s3[61] == 0x10 && s3[62] == 2 && s3[63] == 2, "collision: granularity, flags, id widths");
    check(std::bit_cast<float>(be32(s3, 0)) == -1.f && std::bit_cast<float>(be32(s3, 16)) == 4.f && std::bit_cast<float>(be32(s3, 24)) == 6.f && be32(s3, 12) == 0,
          "collision: bounds as two vec4s");
    check(be32(s3, 0x60) == 0x70, "collision: the body after 96 bytes is unchanged");
    auto bad = w.b;
    bad[0x4B] = 0x40; // size disagrees with the object
    bool threw = false;
    try { (void)skate_it_clustered_mesh(bad); } catch (const std::runtime_error&) { threw = true; }
    check(threw, "collision: a header whose size disagrees is refused");
}

void data_lookup_tests() {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "skate3_skate_it_world_tests";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path level = root / "extract" / "DATA" / "files" / "data" / "level" / "DIST_Sk8it_Xgames";
    fs::create_directories(level);
    std::ofstream(level / "DIST_Sk8it_Xgames_Pres.wst", std::ios::binary) << "ATOC";
    check(resolve_skate_it_data(root / "extract") == root / "extract" / "DATA" / "files" / "data", "a Dolphin extract (DATA/files/data)");
    check(resolve_skate_it_data(root / "extract" / "DATA" / "files") == root / "extract" / "DATA" / "files" / "data", "its files/ folder");
    check(!resolve_skate_it_data(root / "missing") && !resolve_skate_it_data(root), "no world: nothing");
    const auto worlds = skate_it_worlds(root / "extract" / "DATA" / "files" / "data");
    check(worlds.size() == 1 && worlds[0].title == "X Games" && worlds[0].stem() == "Sk8it_Xgames", "the world list: the worlds present, Skate It's names");
    check(find_skate_it_world("sk8it_london") && find_skate_it_world("DIST_sk8it_London")->title == "London" && !find_skate_it_world("London"),
          "a world by stem or stream, any case");
    // an encrypted Wii image (magic at 0x18, 0x61 = 0) is refused with a message that says to extract it
    {
        std::vector<unsigned char> head(0x100, 0);
        head[0x18] = 0x5D; head[0x19] = 0x1C; head[0x1A] = 0x9E; head[0x1B] = 0xA3;
        std::ofstream(root / "encrypted.iso", std::ios::binary).write(reinterpret_cast<const char*>(head.data()), static_cast<std::streamsize>(head.size()));
    }
    check(!resolve_skate_it_data(root / "encrypted.iso") && skate_it_data_problem(root / "encrypted.iso").find("Dolphin") != std::string::npos,
          "an encrypted Wii image: refused, the message names Dolphin");
    fs::remove_all(root, ec);
}

// With the player's data: every world read whole.
void retail_tests() {
    const auto data = find_skate_it_data();
    if (!data) { std::printf("SKIP: SKATE_IT_DATA not set (the player's decrypted Skate It image or Dolphin extract)\n"); return; }
    for (const auto& w : skate_it_worlds(*data)) {
        std::size_t meshes = 0, triangles = 0, collision = 0;
        std::set<std::uint64_t> textures, wanted;
        std::vector<std::string> notes;
        for (const char* stream : {"Pres", "Sim"})
            visit_skate_it_stream(*data, w.stream, stream, [&](const AtocRecord&, const std::string&, std::span<const std::uint8_t> bytes) {
                if (!is_skate_it_arena(bytes)) return;
                for (const auto& m : read_skate_it_meshes(bytes, &notes)) {
                    ++meshes;
                    triangles += m.faces.size() / 3;
                    for (const auto& [role, guid] : m.material.textures) if (role == "diffuse" || role == "lightmap") wanted.insert(guid);
                }
                for (const auto& t : read_skate_it_textures(bytes)) textures.insert(t.guid);
                const std::uint32_t count = std::uint32_t(bytes[0x20]) << 24 | std::uint32_t(bytes[0x21]) << 16 | std::uint32_t(bytes[0x22]) << 8 | bytes[0x23];
                const std::uint32_t dict = std::uint32_t(bytes[0x30]) << 24 | std::uint32_t(bytes[0x31]) << 16 | std::uint32_t(bytes[0x32]) << 8 | bytes[0x33];
                for (std::uint32_t i = 0; i < count; ++i) {
                    const auto* e = bytes.data() + dict + 24ull * i;
                    const std::uint32_t ptr = std::uint32_t(e[0]) << 24 | std::uint32_t(e[1]) << 16 | std::uint32_t(e[2]) << 8 | e[3];
                    const std::uint32_t size = std::uint32_t(e[8]) << 24 | std::uint32_t(e[9]) << 16 | std::uint32_t(e[10]) << 8 | e[11];
                    const std::uint32_t type = std::uint32_t(e[20]) << 24 | std::uint32_t(e[21]) << 16 | std::uint32_t(e[22]) << 8 | e[23];
                    if (type == 0x00080006u) { (void)skate_it_clustered_mesh(bytes.subspan(ptr, size)); ++collision; }
                }
            });
        std::size_t missing = 0;
        for (const auto g : wanted) missing += !textures.contains(g);
        const auto locations = read_skate_it_locations(*data, w.stream);
        const auto start = skate_it_world_start(locations);
        std::printf("%s (%s): %zu meshes, %zu triangles, %zu textures, %zu collision meshes, %zu of %zu diffuse / lightmap references unresolved, "
                    "%zu locations, start %s, %zu notes\n", std::string(w.stream).c_str(), std::string(w.title).c_str(), meshes, triangles, textures.size(),
                    collision, missing, wanted.size(), locations.size(), start ? start->locator.c_str() : "none", notes.size());
        check(meshes > 0 && triangles > 10000 && collision > 0, std::string(w.stream) + ": geometry and collision");
        check(missing * 50 <= wanted.size(), std::string(w.stream) + ": at most 2 % of the diffuse / lightmap references unresolved");
        check(start.has_value(), std::string(w.stream) + ": freeskate_spawn_locator");
        const auto lut = read_skate_it_lightmap_lut(*data, w.stream);
        check(lut.has_value(), std::string(w.stream) + ": its lightmap colour table");
        if (lut) std::printf("   lighting %s: B %.3f %.3f %.3f C %.3f %.3f %.3f D %.3f %.3f %.3f level %.3f\n", lut->collection.c_str(), lut->b[0], lut->b[1],
                             lut->b[2], lut->c[0], lut->c[1], lut->c[2], lut->d[0], lut->d[1], lut->d[2], lut->level);
        check(lut && lut->water.has_value(), std::string(w.stream) + ": the water's inputs (its collection or default's)");
        if (lut && lut->water) std::printf("   water %s: C0 %.3f %.3f %.3f s %.3f k %.0f / %.0f\n", lut->water->collection.c_str(), lut->water->c0[0], lut->water->c0[1],
                                           lut->water->c0[2], lut->water->s, lut->water->k1, lut->water->k2);
    }
    const auto water = read_skate_it_common_texture(*data, "water.Texture"), light = read_skate_it_common_texture(*data, "water_light1.Texture");
    check(water && water->width == 128 && water->height == 128 && water->format == GpuTextureFormat::b8g8r8a8, "common.rg2: water.Texture, 128 x 128 RGBA8");
    check(light && light->width == 64 && light->height == 64, "common.rg2: water_light1.Texture, 64 x 64");
    check(!read_skate_it_common_texture(*data, "no_such.Texture"), "common.rg2: an unknown name is nullopt");
    // the score attacks: 19 Best Trick, 13 Best Line, 7 Hall of Meat (CE notes skate-it/challenges.md), each placed in its level
    const auto attacks = read_skate_it_score_attacks(*data);
    std::map<std::string, int> kinds;
    std::size_t placed = 0, timed = 0, titled = 0, waiting = 0;
    for (const auto& a : attacks) {
        ++kinds[a.kind];
        placed += a.start.has_value();
        timed += a.round_time && *a.round_time >= 10.f && *a.round_time <= 60.f;
        titled += !a.title.empty();
        if (a.start && a.wait) {
            const float dx = a.wait->position[0] - a.start->position[0], dz = a.wait->position[2] - a.start->position[2], dy = a.wait->position[1] - a.start->position[1];
            waiting += std::sqrt(dx * dx + dy * dy + dz * dz) >= 4.f;
        }
        std::printf("   %s %s \"%s\" %.0f s, start %s, wait %s\n", a.stream.c_str(), a.id.c_str(), a.title.c_str(), a.round_time.value_or(0.f),
                    a.start ? a.start->locator.c_str() : "-", a.wait ? a.wait->locator.c_str() : "-");
    }
    check(kinds["besttrick"] == 19 && kinds["bestline"] == 13 && kinds["hallofmeat"] == 7, "score attacks: 19 Best Trick, 13 Best Line, 7 Hall of Meat");
    check(placed == attacks.size() && timed == attacks.size() && titled == attacks.size(), "score attacks: every one has its start, its round time and a title");
    check(waiting == attacks.size(), "score attacks: every one's waiting spot is an authored spot 4 m or more from its start");
    const auto paris = std::find_if(attacks.begin(), attacks.end(), [](const SkateItScoreAttack& a) { return a.id == "paris_besttrick01"; });
    check(paris != attacks.end() && paris->title == "Flying High" && paris->round_time == 20.f && paris->stream == "DIST_Sk8it_Paris",
          "paris_besttrick01: \"Flying High\", 20 s, in Paris");
    const auto london = read_skate_it_lightmap_lut(*data, "DIST_sk8it_London");
    check(london && london->water && london->water->collection == "dist_sk8it_london" && std::abs(london->water->c0[0] - 0.336f) < 0.001f,
          "London's water: its own collection's C0 (0.336, the river's brown)");
}

} // namespace

int main() {
    try {
        texture_tests();
        lightmap_table_tests();
        collision_tests();
        data_lookup_tests();
        retail_tests();
    } catch (const std::exception& e) {
        std::printf("FAIL: exception %s\n", e.what());
        return 1;
    }
    std::printf("%u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
