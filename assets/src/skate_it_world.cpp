// SPDX-License-Identifier: GPL-3.0-only
// ==== skate it world ==== research/SKATE_IT_WORLD.md: every layout here was read on the user's disc (RVSP69) and checked over all 14
// worlds with the research scripts (side-session notes skate-it/) before it was written down.
#include "skate3/assets/skate_it_world.hpp"
#include "skate3/assets/attrib_vlt.hpp"  // the level's lighting collection (db/skater.vlt)
#include "skate3/assets/apt_localization.hpp" // the score attacks' titles
#include "skate3/assets/fe_format.hpp"       // fe_utf8
#include "skate3/assets/big_archive.hpp" // refpack_decompress
#include "skate3/assets/game_volume.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace skate3::assets {
namespace {

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error("Skate It: " + what); }

struct Be {
    std::span<const std::uint8_t> b;
    const char* what;
    void need(std::uint64_t at, std::uint64_t n) const {
        if (at > b.size() || n > b.size() - at) fail(std::string(what) + ": read past the end");
    }
    std::uint8_t u8(std::uint64_t at) const { need(at, 1); return b[at]; }
    std::uint16_t u16(std::uint64_t at) const { need(at, 2); return static_cast<std::uint16_t>(b[at] << 8 | b[at + 1]); }
    std::uint32_t u32(std::uint64_t at) const {
        need(at, 4);
        return std::uint32_t(b[at]) << 24 | std::uint32_t(b[at + 1]) << 16 | std::uint32_t(b[at + 2]) << 8 | b[at + 3];
    }
    std::uint64_t u64(std::uint64_t at) const { return std::uint64_t(u32(at)) << 32 | u32(at + 4); }
    float f32(std::uint64_t at) const { return std::bit_cast<float>(u32(at)); }
    std::string cstr(std::uint64_t at, std::uint64_t end) const {
        std::string s;
        for (std::uint64_t i = at; i < std::min<std::uint64_t>(end, b.size()) && b[i]; ++i) s.push_back(static_cast<char>(b[i]));
        return s;
    }
};

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    skate3::io::ifstream in(path, std::ios::binary);
    if (!in) fail("cannot open " + path.string());
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(skate3::io::file_size(path)));
    if (!bytes.empty() && !in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) fail("short read of " + path.string());
    return bytes;
}

constexpr std::array<SkateItWorld, 14> kWorlds{{
    {"DIST_Sk8it_Barcelona", "Barcelona"},
    {"DIST_Sk8it_Commcenter", "Community Center"},
    {"DIST_Sk8it_DIY", "DIY Park"},
    {"DIST_Sk8it_Library", "Library"},
    {"DIST_sk8it_London", "London"},
    {"DIST_Sk8it_Matrix", "Matrix Plaza"},
    {"DIST_Sk8it_Megapark", "Danny Way's Mega Park"},
    {"DIST_Sk8it_Paris", "Paris"},
    {"DIST_Sk8it_PlanB", "Plan B Warehouse"},
    {"DIST_Sk8it_Rio", "Rio"},
    {"DIST_Sk8it_Schoolyard", "Elementary School"},
    {"DIST_Sk8it_Shanghai", "Shanghai"},
    {"DIST_Sk8it_Spillway", "Spillway"},
    {"DIST_Sk8it_Xgames", "X Games"},
}};

// A world stream's file, found without case (the disc spells London "DIST_sk8it_London").
std::filesystem::path level_dir(const std::filesystem::path& data_dir, std::string_view stream) { return data_dir / "level" / std::string(stream); }

bool holds_world(const std::filesystem::path& dir) {
    std::error_code ec;
    for (const auto& w : kWorlds) {
        const auto s = std::string(w.stream);
        if (skate3::io::is_regular_file(level_dir(dir, s) / (s + "_Pres.wst"), ec)) return true;
    }
    return false;
}

// A Wii disc image's header (RECOVERED: Wii magic 0x5D1C9EA3 at +0x18; +0x61 = 1 marks the partitions unencrypted).
enum class WiiImage { none, encrypted, decrypted };
WiiImage wii_image(const std::filesystem::path& path) {
    std::error_code ec;
    if (!skate3::io::is_regular_file(path, ec)) return WiiImage::none;
    skate3::io::ifstream in(path, std::ios::binary);
    std::array<std::uint8_t, 0x64> h{};
    if (!in.read(reinterpret_cast<char*>(h.data()), static_cast<std::streamsize>(h.size()))) return WiiImage::none;
    const Be r{h, "disc header"};
    if (r.u32(0x18) != 0x5D1C9EA3u) return WiiImage::none;
    return h[0x61] != 0 ? WiiImage::decrypted : WiiImage::encrypted;
}

// ---------------------------------------------------------------- GX vertex attributes (RECOVERED, research/SKATE_IT_WORLD.md 3)

struct GxElement {
    std::uint8_t attribute{}, count{}, type{}, index{}, frac{}, stride{};
    std::uint32_t offset{};
};
constexpr std::uint8_t kGxPos = 9, kGxNrm = 10, kGxTex0 = 13, kGxTex1 = 14, kGxTex2 = 15;

std::size_t gx_components(const GxElement& e) {
    switch (e.attribute) {
    case kGxPos: return e.count == 0 ? 2 : 3;          // GX_POS_XY / GX_POS_XYZ
    case kGxNrm: return e.count == 0 ? 3 : 9;          // GX_NRM_XYZ / GX_NRM_NBT
    default: return e.count == 0 ? 1 : 2;              // GX_TEX_S / GX_TEX_ST
    }
}
std::size_t gx_type_bytes(std::uint8_t type) {
    switch (type) {
    case 0: case 1: return 1; // U8, S8
    case 2: case 3: return 2; // U16, S16
    case 4: return 4;         // F32
    default: fail("GX component type " + std::to_string(type));
    }
}
float gx_component(const Be& r, std::uint64_t at, const GxElement& e, std::size_t k) {
    const std::uint64_t p = at + e.offset + gx_type_bytes(e.type) * k;
    const float scale = 1.f / float(1u << e.frac);
    switch (e.type) {
    case 0: return float(r.u8(p)) * scale;
    case 1: return float(static_cast<std::int8_t>(r.u8(p))) * scale;
    case 2: return float(r.u16(p)) * scale;
    case 3: return float(static_cast<std::int16_t>(r.u16(p))) * scale;
    default: return r.f32(p);
    }
}

// ---------------------------------------------------------------- GX textures (Dolphin's TextureDecoder layouts, GX hardware)

// CMPR: 8 x 8 tiles of four DXT1 blocks (top-left, top-right, bottom-left, bottom-right), colours big-endian RGB565, each index byte a
// row with the leftmost texel in its top two bits. BC1: colours little-endian, the leftmost texel in the low two bits.
void cmpr_level_to_bc1(const Be& r, std::uint64_t at, std::uint32_t w, std::uint32_t h, std::uint8_t* out) {
    const std::uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4;
    const std::uint32_t tw = (w + 7) / 8, th = (h + 7) / 8;
    for (std::uint32_t ty = 0; ty < th; ++ty)
        for (std::uint32_t tx = 0; tx < tw; ++tx)
            for (std::uint32_t sb = 0; sb < 4; ++sb) {
                const std::uint64_t src = at + (std::uint64_t(ty) * tw + tx) * 32 + sb * 8;
                const std::uint32_t bx = tx * 2 + (sb & 1), by = ty * 2 + (sb >> 1);
                if (bx >= bw || by >= bh) continue;
                std::uint8_t* d = out + (std::size_t(by) * bw + bx) * 8;
                const std::uint16_t c0 = r.u16(src), c1 = r.u16(src + 2);
                d[0] = static_cast<std::uint8_t>(c0); d[1] = static_cast<std::uint8_t>(c0 >> 8);
                d[2] = static_cast<std::uint8_t>(c1); d[3] = static_cast<std::uint8_t>(c1 >> 8);
                for (int row = 0; row < 4; ++row) {
                    const std::uint8_t s = r.u8(src + 4 + static_cast<std::uint64_t>(row));
                    d[4 + row] = static_cast<std::uint8_t>(((s >> 6) & 3) | ((s >> 4) & 3) << 2 | ((s >> 2) & 3) << 4 | (s & 3) << 6);
                }
            }
}
std::uint64_t cmpr_level_bytes(std::uint32_t w, std::uint32_t h) { return std::uint64_t((w + 7) / 8) * ((h + 7) / 8) * 32; }

// RGB5A3: 4 x 4 tiles of big-endian u16 texels; top bit set = RGB555 opaque, else A3 RGB4. Expanded as the GX hardware does (Dolphin:
// 5 bits (x << 3) | (x >> 2), 4 bits x * 17, 3 bits (x << 5) | (x << 2) | (x >> 1)). Written as B8G8R8A8.
void rgb5a3_level(const Be& r, std::uint64_t at, std::uint32_t w, std::uint32_t h, std::uint8_t* out) {
    const std::uint32_t tw = (w + 3) / 4, th = (h + 3) / 4;
    for (std::uint32_t ty = 0; ty < th; ++ty)
        for (std::uint32_t tx = 0; tx < tw; ++tx)
            for (std::uint32_t i = 0; i < 16; ++i) {
                const std::uint32_t x = tx * 4 + (i & 3), y = ty * 4 + (i >> 2);
                const std::uint16_t v = r.u16(at + (std::uint64_t(ty) * tw + tx) * 32 + i * 2);
                if (x >= w || y >= h) continue;
                std::uint8_t rr, gg, bb, aa;
                if (v & 0x8000u) {
                    const auto e5 = [](std::uint32_t c) { return static_cast<std::uint8_t>((c << 3) | (c >> 2)); };
                    rr = e5((v >> 10) & 31); gg = e5((v >> 5) & 31); bb = e5(v & 31); aa = 255;
                } else {
                    const std::uint32_t a = (v >> 12) & 7;
                    aa = static_cast<std::uint8_t>((a << 5) | (a << 2) | (a >> 1));
                    rr = static_cast<std::uint8_t>(((v >> 8) & 15) * 17); gg = static_cast<std::uint8_t>(((v >> 4) & 15) * 17); bb = static_cast<std::uint8_t>((v & 15) * 17);
                }
                std::uint8_t* d = out + (std::size_t(y) * w + x) * 4;
                d[0] = bb; d[1] = gg; d[2] = rr; d[3] = aa;
            }
}
std::uint64_t rgb5a3_level_bytes(std::uint32_t w, std::uint32_t h) { return std::uint64_t((w + 3) / 4) * ((h + 3) / 4) * 32; }

// RGBA8 (GX 6): 4 x 4 tiles of 64 bytes, the 16 texels' (A, R) pairs, then their (G, B) pairs, texels row-major. Written as B8G8R8A8.
void rgba8_level(const Be& r, std::uint64_t at, std::uint32_t w, std::uint32_t h, std::uint8_t* out) {
    const std::uint32_t tw = (w + 3) / 4, th = (h + 3) / 4;
    for (std::uint32_t ty = 0; ty < th; ++ty)
        for (std::uint32_t tx = 0; tx < tw; ++tx)
            for (std::uint32_t i = 0; i < 16; ++i) {
                const std::uint32_t x = tx * 4 + (i & 3), y = ty * 4 + (i >> 2);
                const std::uint64_t tile = at + (std::uint64_t(ty) * tw + tx) * 64;
                const std::uint8_t a = r.u8(tile + 2 * i), rr = r.u8(tile + 2 * i + 1), g = r.u8(tile + 32 + 2 * i), b = r.u8(tile + 33 + 2 * i);
                if (x >= w || y >= h) continue;
                std::uint8_t* d = out + (std::size_t(y) * w + x) * 4;
                d[0] = b; d[1] = g; d[2] = rr; d[3] = a;
            }
}
std::uint64_t rgba8_level_bytes(std::uint32_t w, std::uint32_t h) { return std::uint64_t((w + 3) / 4) * ((h + 3) / 4) * 64; }

// ---------------------------------------------------------------- arena

struct Arena {
    Be r;
    struct Entry { std::uint32_t ptr{}, size{}, type{}; };
    std::vector<Entry> dict;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> subrefs; // {dictionary index, byte offset}
};

constexpr std::uint32_t kBaseResource = 0x00010031, kTexture = 0x000200E8, kDeclaration = 0x000200E9, kVertexBuffer = 0x000200EA,
                        kIndexBuffer = 0x000200EB, kMesh = 0x00EB0000, kSceneNode = 0x00EB0001, kMaterialTable = 0x00EB0005,
                        kReferences = 0x00EB000B, kClusteredMesh = 0x00080006, kTextureReference = 0xAC462E4Au;

Arena open_arena(std::span<const std::uint8_t> data) {
    if (!is_skate_it_arena(data)) fail("not a Wii RW4 arena");
    Arena a{Be{data, "RW4 arena"}, {}, {}};
    const auto count = a.r.u32(0x20), dict = a.r.u32(0x30), base = a.r.u32(0x44);
    if (count > 1000000) fail("implausible dictionary count");
    a.r.need(dict, 24ull * count);
    std::uint64_t first = dict;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint64_t o = dict + 24ull * i;
        Arena::Entry e{a.r.u32(o), a.r.u32(o + 8), a.r.u32(o + 20)};
        if (e.type == kBaseResource) e.ptr += base;
        a.r.need(e.ptr, e.size);
        if (e.type != kBaseResource) first = std::min<std::uint64_t>(first, e.ptr);
        a.dict.push_back(e);
    }
    // the subreference section (tag 0x00010007, count +4, records +0x14, count again +0x18), as in Skate 1 / 3 arenas
    for (std::uint64_t o = 0x5C; o + 0x1C <= first; o += 4) {
        if (a.r.u32(o) != 0x00010007u) continue;
        const auto n = a.r.u32(o + 4), off = a.r.u32(o + 0x14), n2 = a.r.u32(o + 0x18);
        if (n != n2 || std::uint64_t(off) + 8ull * n > data.size()) continue;
        for (std::uint32_t i = 0; i < n; ++i) a.subrefs.emplace_back(a.r.u32(off + 8ull * i), a.r.u32(off + 8ull * i + 4));
        break;
    }
    return a;
}

// 0x00EB000B: u32 count, u32 entries offset; entries {name offset, name hash, guid (u64), type, dictionary index}.
std::vector<std::pair<std::uint64_t, std::uint32_t>> texture_references(const Arena& a) {
    std::vector<std::pair<std::uint64_t, std::uint32_t>> out;
    for (const auto& e : a.dict) {
        if (e.type != kReferences) continue;
        const auto n = a.r.u32(e.ptr), entries = a.r.u32(e.ptr + 4);
        if (std::uint64_t(entries) + 24ull * n > e.size) fail("reference table out of range");
        for (std::uint32_t k = 0; k < n; ++k) {
            const std::uint64_t o = e.ptr + entries + 24ull * k;
            const auto type = a.r.u32(o + 16), handle = a.r.u32(o + 20);
            if (type == kTextureReference && handle < a.dict.size() && a.dict[handle].type == kTexture) out.emplace_back(a.r.u64(o + 8), handle);
        }
    }
    return out;
}

// Material table (0x00EB0005): u32 materials, u32 parameters, u32 entries offset, u32 records offset, u32 strings offset; entries 12 bytes
// {parameter count, -, first record offset}; records 24 bytes {name offset, type (0xFFFF reference, 0x20000 float), u64 reference (a
// float's value in the high word), string offset, -}; every offset from the table's start.
std::vector<SkateItMaterial> material_table(const Arena& a, const Arena::Entry& t) {
    const auto& r = a.r;
    const std::uint64_t end = std::uint64_t(t.ptr) + t.size;
    const auto materials = r.u32(t.ptr), params = r.u32(t.ptr + 4), entries = r.u32(t.ptr + 8), records = r.u32(t.ptr + 12);
    if (materials > 100000 || params > 1000000 || std::uint64_t(entries) + 12ull * materials > t.size || std::uint64_t(records) + 24ull * params > t.size)
        fail("material table out of range");
    std::vector<SkateItMaterial> out;
    for (std::uint32_t m = 0; m < materials; ++m) {
        const std::uint64_t eo = t.ptr + entries + 12ull * m;
        const auto n = r.u32(eo), first = r.u32(eo + 8);
        if (first < records || (first - records) % 24 || std::uint64_t(first) + 24ull * n > std::uint64_t(records) + 24ull * params)
            fail("material entry out of range");
        SkateItMaterial mat;
        for (std::uint32_t i = 0; i < n; ++i) {
            const std::uint64_t po = t.ptr + first + 24ull * i;
            const std::string name = r.cstr(t.ptr + r.u32(po), end);
            const auto type = r.u32(po + 4);
            const auto string_offset = r.u32(po + 16);
            const std::string value = string_offset ? r.cstr(t.ptr + string_offset, end) : std::string();
            if (type == 0x00020000u) { mat.floats[name] = r.f32(po + 8); continue; }
            if (name == "Name") mat.name = value.substr(0, value.find("_0x"));
            else if (name == "AttribulatorMaterialName") mat.material_class = value;
            else if (const auto ref = r.u64(po + 8); ref != 0) mat.textures[name] = ref;
        }
        out.push_back(std::move(mat));
    }
    return out;
}

// A mesh's material, Skate 1's binding: the scene node (0x00EB0001) holds (mesh dictionary index, handle) pairs at +0x24 (offset), u16
// count at +0x30; handle 0x00800000 | k = subreference k = (material table, entry offset).
struct MaterialLookup {
    std::vector<SkateItMaterial> materials;
    std::map<std::uint32_t, std::size_t> table_first; // material table dictionary index -> its first material
    std::map<std::uint32_t, std::uint32_t> binding;   // mesh dictionary index -> handle
    const SkateItMaterial* of(const Arena& a, std::uint32_t mesh) const {
        const auto b = binding.find(mesh);
        if (b == binding.end() || (b->second & 0xFF800000u) != 0x00800000u) return nullptr;
        const auto k = b->second & 0x007FFFFFu;
        if (k >= a.subrefs.size()) return nullptr;
        const auto [table, offset] = a.subrefs[k];
        const auto first = table_first.find(table);
        if (first == table_first.end()) return nullptr;
        const auto entries = a.r.u32(a.dict[table].ptr + 8);
        if (offset < entries || (offset - entries) % 12) return nullptr;
        const std::size_t index = first->second + (offset - entries) / 12;
        return index < materials.size() ? &materials[index] : nullptr;
    }
};
MaterialLookup material_lookup(const Arena& a) {
    MaterialLookup m;
    for (std::uint32_t i = 0; i < a.dict.size(); ++i)
        if (a.dict[i].type == kMaterialTable) {
            m.table_first[i] = m.materials.size();
            auto t = material_table(a, a.dict[i]);
            m.materials.insert(m.materials.end(), std::make_move_iterator(t.begin()), std::make_move_iterator(t.end()));
        }
    for (const auto& e : a.dict) {
        if (e.type != kSceneNode || e.size < 0x34) continue;
        const std::uint32_t off = a.r.u32(e.ptr + 0x24), n = a.r.u16(e.ptr + 0x30);
        if (std::uint64_t(off) + 8ull * n > e.size) fail("scene node bindings out of range");
        for (std::uint32_t k = 0; k < n; ++k) m.binding.emplace(a.r.u32(e.ptr + off + 8ull * k), a.r.u32(e.ptr + off + 8ull * k + 4));
    }
    return m;
}

} // namespace

// ================================================================ data

std::optional<std::filesystem::path> resolve_skate_it_data(const std::filesystem::path& path) {
    std::error_code ec;
    if (path.empty()) return std::nullopt;
    if (wii_image(path) == WiiImage::decrypted) {
        try { mount_container(path); } catch (const std::exception&) { return std::nullopt; }
    } else if (wii_image(path) == WiiImage::encrypted) {
        return std::nullopt;
    }
    for (const auto& dir : {path, path / "data", path / "files" / "data", path / "DATA" / "files" / "data"})
        if (holds_world(dir)) return dir;
    return std::nullopt;
}

std::optional<std::filesystem::path> find_skate_it_data() {
#ifdef _WIN32
    wchar_t* buffer = nullptr;
    if (_wdupenv_s(&buffer, nullptr, L"SKATE_IT_DATA") != 0) return std::nullopt;
    const std::unique_ptr<wchar_t, decltype(&std::free)> owned(buffer, &std::free);
    if (!owned || !*owned) return std::nullopt;
    const std::filesystem::path setting(owned.get());
#else
    const char* raw = std::getenv("SKATE_IT_DATA");
    if (!raw || !*raw) return std::nullopt;
    const std::filesystem::path setting(raw);
#endif
    static std::mutex mutex;
    static std::map<std::filesystem::path, std::optional<std::filesystem::path>> cache;
    std::lock_guard lock(mutex);
    if (const auto it = cache.find(setting); it != cache.end()) return it->second;
    return cache[setting] = resolve_skate_it_data(setting);
}

std::string skate_it_data_problem(const std::filesystem::path& path) {
    if (resolve_skate_it_data(path)) return {};
    if (wii_image(path) == WiiImage::encrypted)
        return "an encrypted Wii disc image: extract it with Dolphin (right-click the game > Extract Entire Disc) and choose that folder, "
               "or choose a decrypted copy of the disc";
    std::error_code ec;
    if (!skate3::io::exists(path, ec)) return "not found";
    return "no Skate It world here (expected data/level/DIST_Sk8it_<World>/, a Dolphin extract, or a decrypted Skate It disc image)";
}

std::span<const SkateItWorld> skate_it_world_table() { return kWorlds; }

const SkateItWorld* find_skate_it_world(std::string_view name) {
    const auto key = lower(name);
    for (const auto& w : kWorlds)
        if (lower(w.stream) == key || lower(w.stem()) == key) return &w;
    return nullptr;
}

std::vector<SkateItWorld> skate_it_worlds(const std::filesystem::path& data_dir) {
    std::vector<SkateItWorld> out;
    std::error_code ec;
    for (const auto& w : kWorlds) {
        const auto s = std::string(w.stream);
        if (skate3::io::is_regular_file(level_dir(data_dir, s) / (s + "_Pres.wst"), ec)) out.push_back(w);
    }
    return out;
}

// ================================================================ lighting

namespace {
// PowerPC fctiwz: truncation toward zero, saturating at the int32 range; NaN gives 0x80000000 (INFERRED from the PowerPC rules: the
// game's 0 / 0 on a zero-length segment)
std::int32_t fctiwz(float v) {
    if (std::isnan(v)) return std::numeric_limits<std::int32_t>::min();
    if (v >= 2147483647.f) return std::numeric_limits<std::int32_t>::max();
    if (v <= -2147483648.f) return std::numeric_limits<std::int32_t>::min();
    return static_cast<std::int32_t>(v);
}
} // namespace

std::array<std::uint32_t, 512> SkateItLightmapLut::texels() const {
    std::array<std::uint32_t, 512> out{};
    const float f = 0.5f * level;                       // 0x80281154
    const float b1 = -std::fma(255.f, f, -255.f);        // fnmsubs 0x80281168
    const float b2 = std::fma(255.f, f, 255.f);          // fmadds 0x80281170
    const auto store = [&](int i, const std::array<float, 3>& from, const std::array<float, 3>& to, float t) {
        if (i < 0 || i >= 512) return; // the game's row is 512 texels (a level outside 0..2 writes past it; none on the disc)
        std::uint32_t word = 0xFFu;
        for (int k = 0; k < 3; ++k) {
            const float c = std::fma(to[std::size_t(k)] - from[std::size_t(k)], t, from[std::size_t(k)]); // fmadds t*(to-from)+from
            word |= (static_cast<std::uint32_t>(fctiwz(255.f * c)) & 0xFFu) << (24 - 8 * k);
        }
        out[std::size_t(i)] = word;
    };
    // three loops, each inclusive, a later one overwriting the texel it starts on (0x80281184 / 0x8028129C / 0x802813C0); bounded to
    // the row (the game's float tests end there for a level in 0..2)
    for (int i = 0; i < 4096 && float(i) <= b1; ++i) store(i, a, b, float(i) / b1);
    for (int i = fctiwz(b1); i < 4096 && float(i) <= b2; ++i) store(i, b, c, (float(i) - b1) / (b2 - b1));
    for (int i = fctiwz(b2); i < 4096 && float(i) <= 511.f; ++i) store(i, c, d, (float(i) - b2) / (511.f - b2));
    return out;
}

std::optional<SkateItLightmapLut> read_skate_it_lightmap_lut(const std::filesystem::path& data_dir, std::string_view stream) {
    std::error_code ec;
    const auto vlt_path = data_dir / "db" / "skater.vlt", bin_path = data_dir / "db" / "skater.bin";
    if (!skate3::io::is_regular_file(vlt_path, ec) || !skate3::io::is_regular_file(bin_path, ec)) return std::nullopt;
    const auto vlt = read_file(vlt_path), bin = read_file(bin_path);
    const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
    constexpr std::uint64_t kB = 0xAA30C7408E799B70ull, kC = 0x95AA1EA3A65CF682ull, kD = 0x88FC5B53ACF237F7ull, kLevel = 0xDBC377BE5D1B05DAull;
    const std::uint64_t level_key = attrib_hash64(lower(stream)), default_key = attrib_hash64("default");
    const AttribCollection* own = nullptr;
    const AttribCollection* fallback = nullptr;
    for (const auto& c : db.collections()) {
        if (c.key != level_key && c.key != default_key) continue;
        if (!db.resolve_field(c, kB)) continue;
        (c.key == level_key ? own : fallback) = &c;
    }
    const AttribCollection* c = own ? own : fallback;
    if (!c) return std::nullopt;
    const auto vec3 = [&](std::uint64_t key) -> std::optional<std::array<float, 3>> {
        const auto f = db.resolve_field(*c, key);
        if (!f || !f->value || f->value->raw.size() < 12) return std::nullopt;
        std::array<float, 3> v{};
        for (std::size_t k = 0; k < 3; ++k) v[k] = Be{f->value->raw, "lightmap table"}.f32(4 * k);
        return v;
    };
    const auto b = vec3(kB), cc = vec3(kC), d = vec3(kD);
    const auto level = db.resolve_field(*c, kLevel);
    if (!b || !cc || !d || !level || !level->value || level->value->raw.size() < 4) return std::nullopt;
    SkateItLightmapLut lut;
    lut.b = *b;
    lut.c = *cc;
    lut.d = *d;
    lut.level = Be{level->value->raw, "lightmap table"}.f32(0);
    lut.collection = own ? lower(stream) : std::string("default");
    // the water's fields sit in another class's collections of the same names (dist_sk8it_london, else that class's `default`)
    constexpr std::uint64_t kWaterC0 = 0xA1ABF632902FCD7Dull;
    const AttribCollection* water_own = nullptr;
    const AttribCollection* water_default = nullptr;
    for (const auto& wc : db.collections()) {
        if (wc.key != level_key && wc.key != default_key) continue;
        if (!db.resolve_field(wc, kWaterC0)) continue;
        (wc.key == level_key ? water_own : water_default) = &wc;
    }
    const AttribCollection* wcol = water_own ? water_own : water_default;
    const auto floats = [&](std::uint64_t key, std::size_t count, float* out) {
        if (!wcol) return false;
        const auto f = db.resolve_field(*wcol, key);
        if (!f || !f->value || f->value->raw.size() < 4 * count) return false;
        for (std::size_t k = 0; k < count; ++k) out[k] = Be{f->value->raw, "water"}.f32(4 * k);
        return true;
    };
    SkateItLightmapLut::Water w; // field keys: the (r5, r6) pairs of the water draws' attribute reads (tev.md "Water")
    if (floats(kWaterC0, 4, w.c0.data()) && floats(0x7C0B3FA7A8939690ull, 4, w.c1.data()) && floats(0x0DE4C1E2CE3BD796ull, 4, w.c2.data()) &&
        floats(0x96C2D730BC669900ull, 1, &w.s) && floats(0xFD55788753FD635Aull, 1, &w.k1) && floats(0x142D3688A1EAA118ull, 1, &w.k2) &&
        floats(0xF42A1FC998B152A2ull, 2, w.scroll1.data()) && floats(0xA2F106797C15CD01ull, 2, w.scroll2.data())) {
        w.collection = water_own ? lower(stream) : std::string("default");
        lut.water = w;
    }
    return lut;
}

std::array<std::uint32_t, 512> SkateItLightmapLut::water_texels() const {
    std::array<std::uint32_t, 512> out{};
    if (!water) return out;
    const auto byte = [](float c) { return static_cast<std::uint32_t>(static_cast<int>(255.f * c)) & 0xFFu; }; // (int)(255 f), as sent
    const std::array<float, 4>* colours[3] = {&water->c0, &water->c1, &water->c2};
    for (int i = 0; i < 3; ++i) out[i] = byte((*colours[i])[0]) << 24 | byte((*colours[i])[1]) << 16 | byte((*colours[i])[2]) << 8 | byte((*colours[i])[3]);
    const float f[7] = {water->s, water->k1, water->k2, water->scroll1[0], water->scroll1[1], water->scroll2[0], water->scroll2[1]};
    for (int i = 0; i < 7; ++i) out[3 + i] = std::bit_cast<std::uint32_t>(f[i]);
    return out;
}

std::vector<SkateItWorld> available_skate_it_worlds() {
    const auto data = find_skate_it_data();
    return data ? skate_it_worlds(*data) : std::vector<SkateItWorld>{};
}

std::vector<Skate2Location> read_skate_it_locations(const std::filesystem::path& data_dir, std::string_view stream) {
    const auto s = std::string(stream);
    const auto path = level_dir(data_dir, s) / (s + "_Sim.loc");
    std::error_code ec;
    if (!skate3::io::is_regular_file(path, ec)) return {};
    const auto bytes = read_file(path);
    return parse_skate2_location_table(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
}

std::optional<DistrictStart> skate_it_world_start(const std::vector<Skate2Location>& locations) {
    if (const auto* l = find_skate2_location(locations, "freeskate_spawn_locator")) return skate2_location_start(*l, "Skate It freeskate_spawn_locator");
    return std::nullopt;
}

// ================================================================ stream

std::size_t visit_skate_it_stream(const std::filesystem::path& data_dir, std::string_view world_stream, std::string_view stream,
                                  const std::function<void(const AtocRecord&, const std::string&, std::span<const std::uint8_t>)>& visit,
                                  std::map<std::uint64_t, std::vector<std::string>>* asset_cells) {
    const auto w = std::string(world_stream), s = std::string(stream);
    const auto dir = level_dir(data_dir, w);
    // ATOC (.wst): "ATOC", version 3, table id +12, count +16, then 56-byte records (u64 id, u32 processor, u32 total, u32 total, u32
    // alignment, then (0, 1) pairs: no GPU section, no asset type).
    const auto atoc = read_file(dir / (w + "_" + s + ".wst"));
    const Be ar{atoc, "ATOC"};
    if (atoc.size() < 24 || std::memcmp(atoc.data(), "ATOC", 4) != 0 || ar.u32(4) != 3) fail("stream: " + w + "_" + s + ".wst is not a version 3 ATOC");
    const auto table_id = ar.u32(12), count = ar.u32(16);
    if (24ull + 56ull * count != atoc.size()) fail("stream: " + w + "_" + s + ".wst is not 56-byte records");
    std::unordered_map<std::uint64_t, AtocRecord> records;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint64_t o = 24 + 56ull * i;
        AtocRecord rec;
        rec.asset_id = ar.u64(o);
        rec.processor_id = ar.u32(o + 8);
        rec.total_size = ar.u32(o + 12);
        rec.header_size = ar.u32(o + 16);
        rec.alignment = ar.u32(o + 20);
        std::memcpy(rec.raw.data(), atoc.data() + o, 56);
        records.emplace(rec.asset_id, rec);
    }
    // CMAP (.wsm): "CMAP", version 3, table id +12, count +16, 104-byte entries from +32, the cell's name at +28 of each.
    const auto cmap = read_file(dir / (w + "_" + s + ".wsm"));
    const Be cr{cmap, "CMAP"};
    if (cmap.size() < 32 || std::memcmp(cmap.data(), "CMAP", 4) != 0 || cr.u32(4) != 3 || cr.u32(12) != table_id) fail("stream: bad CMAP for " + w + "_" + s);
    const auto cells = cr.u32(16);
    if (32ull + 104ull * cells != cmap.size()) fail("stream: CMAP of " + w + "_" + s + " is not 104-byte entries");
    std::unordered_set<std::uint64_t> seen;
    for (std::uint32_t c = 0; c < cells; ++c) {
        const std::uint64_t e = 32 + 104ull * c;
        const std::string cell = cr.cstr(e + 28, e + 104) + ".wsf";
        const auto bytes = read_file(dir / cell);
        // SFIL (.wsf): "SFIL", version 3, table id +12, first slot +16; a slot = u64 asset id, u32 stored size, u32 header size, u32
        // stride, the data at +header: raw when stored == the ATOC total, else one RefPack stream. Zero padding ends the cell.
        const Be sr{bytes, "SFIL"};
        if (bytes.size() < 0x20 || std::memcmp(bytes.data(), "SFIL", 4) != 0 || sr.u32(4) != 3 || sr.u32(12) != table_id) fail("stream: bad SFIL " + cell);
        const std::uint64_t first = sr.u32(16);
        if (first < 0x20 || first > bytes.size()) fail("stream: bad first slot in " + cell);
        for (std::uint64_t at = first; at < bytes.size();) {
            if (std::all_of(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.end(), [](std::uint8_t b) { return b == 0; })) break;
            const std::uint64_t id = sr.u64(at);
            const std::uint32_t stored = sr.u32(at + 8), header = sr.u32(at + 12), stride = sr.u32(at + 16);
            if (!stride || stride % first || stride < std::uint64_t(header) + stored || at + stride > bytes.size()) fail("stream: bad slot in " + cell);
            if (asset_cells) (*asset_cells)[id].push_back(cell);
            if (seen.insert(id).second) {
                const auto rec = records.find(id);
                if (rec == records.end()) fail("stream: asset in " + cell + " missing from the ATOC");
                const std::span<const std::uint8_t> slot(bytes.data() + at + header, stored);
                if (stored == rec->second.total_size) visit(rec->second, cell, slot);
                else {
                    const auto decoded = refpack_decompress(slot, rec->second.total_size);
                    visit(rec->second, cell, decoded);
                }
            }
            at += stride;
        }
    }
    return cells;
}

// ================================================================ arena objects

bool is_skate_it_arena(std::span<const std::uint8_t> arena) {
    static constexpr std::uint8_t magic[8] = {0x89, 'R', 'W', '4', 'r', 'e', 'v', 0};
    return arena.size() >= 0x5C && std::memcmp(arena.data(), magic, 8) == 0;
}

GpuTexture decode_skate_it_texture(std::span<const std::uint8_t> object) {
    const Be r{object, "GX texture"};
    const auto format = r.u32(4) & 0xFFu;
    const std::uint32_t width = r.u16(8), height = r.u16(10);
    const std::uint32_t mips = std::max<std::uint32_t>(1, r.u8(12));
    if (!width || !height || width > 4096 || height > 4096) fail("GX texture size");
    if (format != 14 && format != 5 && format != 6) fail("GX texture format " + std::to_string(format));
    GpuTexture t;
    t.format = format == 14 ? GpuTextureFormat::bc1 : GpuTextureFormat::b8g8r8a8;
    t.width = width;
    t.height = height;
    std::uint64_t src = 0x20;
    for (std::uint32_t level = 0; level < mips; ++level) {
        const std::uint32_t w = std::max<std::uint32_t>(1, width >> level), h = std::max<std::uint32_t>(1, height >> level);
        const std::uint64_t stored = format == 14 ? cmpr_level_bytes(w, h) : format == 6 ? rgba8_level_bytes(w, h) : rgb5a3_level_bytes(w, h);
        if (src + stored > object.size()) {
            if (level == 0) fail("GX texture data short");
            break; // a short mip chain: keep the levels that are there
        }
        GpuTextureLevel l;
        l.width = w;
        l.height = h;
        l.offset = (t.data.size() + 15) & ~std::size_t(15);
        l.face_size = format == 14 ? std::size_t((w + 3) / 4) * ((h + 3) / 4) * 8 : std::size_t(w) * h * 4;
        t.data.resize(l.offset + l.face_size);
        if (format == 14) cmpr_level_to_bc1(r, src, w, h, t.data.data() + l.offset);
        else if (format == 6) rgba8_level(r, src, w, h, t.data.data() + l.offset);
        else rgb5a3_level(r, src, w, h, t.data.data() + l.offset);
        t.levels.push_back(l);
        src += stored;
    }
    return t;
}

std::vector<SkateItTexture> read_skate_it_textures(std::span<const std::uint8_t> data) {
    const Arena a = open_arena(data);
    std::vector<SkateItTexture> out;
    std::set<std::uint32_t> done;
    for (const auto& [guid, index] : texture_references(a)) {
        if (!done.insert(index).second) continue;
        const auto& e = a.dict[index];
        out.push_back({guid, decode_skate_it_texture(data.subspan(e.ptr, e.size))});
    }
    return out;
}

std::optional<GpuTexture> read_skate_it_texture_named(std::span<const std::uint8_t> data, std::string_view name) {
    const Arena a = open_arena(data);
    for (const auto& e : a.dict) {
        if (e.type != kReferences) continue;
        const auto n = a.r.u32(e.ptr), entries = a.r.u32(e.ptr + 4);
        if (std::uint64_t(entries) + 24ull * n > e.size) fail("reference table out of range");
        for (std::uint32_t k = 0; k < n; ++k) {
            const std::uint64_t o = e.ptr + entries + 24ull * k;
            const auto at = a.r.u32(o), type = a.r.u32(o + 16), handle = a.r.u32(o + 20);
            if (type != kTextureReference || handle >= a.dict.size() || a.dict[handle].type != kTexture || at >= e.size) continue;
            const auto* text = reinterpret_cast<const char*>(data.data() + e.ptr + at);
            if (std::string_view(text, strnlen(text, e.size - at)) != name) continue;
            return decode_skate_it_texture(data.subspan(a.dict[handle].ptr, a.dict[handle].size));
        }
    }
    return std::nullopt;
}

std::optional<GpuTexture> read_skate_it_common_texture(const std::filesystem::path& data_dir, std::string_view name) {
    std::error_code ec;
    const auto path = data_dir / "content" / "textures" / "common.rg2";
    if (!skate3::io::is_regular_file(path, ec)) return std::nullopt;
    const auto bytes = read_file(path);
    return read_skate_it_texture_named(bytes, name);
}

std::vector<SkateItMesh> read_skate_it_meshes(std::span<const std::uint8_t> data, std::vector<std::string>* notes) {
    const Arena a = open_arena(data);
    const auto& r = a.r;
    const MaterialLookup lookup = material_lookup(a);
    const auto material_of = [&](std::uint32_t mesh) { return lookup.of(a, mesh); };
    std::vector<SkateItMesh> out;
    for (std::uint32_t mi = 0; mi < a.dict.size(); ++mi) {
        const auto& d = a.dict[mi];
        if (d.type != kMesh) continue;
        if (d.size < 0x50) fail("mesh descriptor too small");
        const auto word = [&](std::uint32_t w) { return r.u32(d.ptr + 4ull * w); };
        const auto decl_i = word(8), ib_i = word(10), vb_i = word(11), range_off = word(13), range_count = word(15);
        const auto n = a.dict.size();
        if (decl_i >= n || ib_i >= n || vb_i >= n || a.dict[decl_i].type != kDeclaration || a.dict[ib_i].type != kIndexBuffer ||
            a.dict[vb_i].type != kVertexBuffer)
            fail("mesh " + std::to_string(mi) + ": buffer references");
        if (range_count != 1 || std::uint64_t(range_off) + 12ull > d.size) {
            if (notes) notes->push_back("mesh " + std::to_string(mi) + ": " + std::to_string(range_count) + " primitive ranges (one expected): left out");
            continue;
        }
        const auto primitive = r.u32(d.ptr + range_off + 8);
        if (primitive != 0x90u) { // GX_DRAW_TRIANGLES; no other primitive is on the disc
            if (notes) notes->push_back("mesh " + std::to_string(mi) + ": GX primitive " + std::to_string(primitive) + ": left out");
            continue;
        }
        // declaration: u8 1, u8 element count, 10-byte elements {attribute, count, type, index type, fraction bits, stride, u32 offset}
        const auto& de = a.dict[decl_i];
        const std::uint32_t elements = r.u8(de.ptr + 1);
        if (2ull + 10ull * elements > de.size) fail("mesh " + std::to_string(mi) + ": declaration size");
        std::vector<GxElement> decl;
        for (std::uint32_t k = 0; k < elements; ++k) {
            const std::uint64_t o = de.ptr + 2 + 10ull * k;
            decl.push_back({r.u8(o), r.u8(o + 1), r.u8(o + 2), r.u8(o + 3), r.u8(o + 4), r.u8(o + 5), r.u32(o + 6)});
        }
        const auto find = [&](std::uint8_t attribute) -> const GxElement* {
            for (const auto& e : decl) if (e.attribute == attribute) return &e;
            return nullptr;
        };
        const GxElement* pos = find(kGxPos);
        if (!pos || gx_components(*pos) != 3) fail("mesh " + std::to_string(mi) + ": no xyz position");
        const std::uint32_t stride = pos->stride;
        for (const auto& e : decl)
            if (e.stride != stride || e.index != 3 || e.offset + gx_components(e) * gx_type_bytes(e.type) > stride)
                fail("mesh " + std::to_string(mi) + ": declaration is not one interleaved INDEX16 array");
        // vertex buffer: u32 bytes, u32 1, vertices at +0x20
        const auto& vb = a.dict[vb_i];
        const auto vb_bytes = r.u32(vb.ptr);
        if (0x20ull + vb_bytes > vb.size || !stride || vb_bytes % stride) fail("mesh " + std::to_string(mi) + ": vertex buffer size");
        const std::uint32_t count = vb_bytes / stride;
        // index list: u32 4, u32 16, u32 bytes, u32 vertices; a 3-byte draw command slot at +0x20, then one u16 per element per vertex
        const auto& ib = a.dict[ib_i];
        const auto ib_bytes = r.u32(ib.ptr + 8), ib_vertices = r.u32(ib.ptr + 12);
        if (std::uint64_t(ib_vertices) * 2 * elements != ib_bytes || 0x23ull + ib_bytes > ib.size || ib_vertices % 3)
            fail("mesh " + std::to_string(mi) + ": index list size");
        SkateItMesh m;
        m.dict_index = mi;
        if (const auto* mat = material_of(mi)) m.material = *mat;
        else if (notes) notes->push_back("mesh " + std::to_string(mi) + ": material binding unresolved");
        std::size_t outside = 0;
        for (std::uint32_t t = 0; t < ib_vertices; t += 3) {
            std::array<std::uint32_t, 3> v{};
            for (int k = 0; k < 3; ++k) v[k] = r.u16(ib.ptr + 0x23 + (std::uint64_t(t) + k) * 2 * elements);
            if (v[0] >= count || v[1] >= count || v[2] >= count) { ++outside; continue; }
            m.faces.insert(m.faces.end(), v.begin(), v.end());
        }
        if (outside && notes) notes->push_back("mesh " + std::to_string(mi) + ": " + std::to_string(outside) + " triangles index outside the vertices");
        if (m.faces.empty() || !count) continue;
        const GxElement* nrm = find(kGxNrm);
        const GxElement* tex0 = find(kGxTex0);
        const GxElement* tex1 = find(kGxTex1);
        const GxElement* tex2 = find(kGxTex2);
        m.stored_normals = nrm && gx_components(*nrm) >= 3;
        m.vertices.resize(count);
        const std::uint64_t base = vb.ptr + 0x20ull;
        for (std::uint32_t v = 0; v < count; ++v) {
            const std::uint64_t at = base + std::uint64_t(v) * stride;
            auto& o = m.vertices[v];
            std::memset(&o, 0, sizeof o);
            for (int k = 0; k < 3; ++k) o.position[k] = gx_component(r, at, *pos, std::size_t(k));
            if (m.stored_normals) for (int k = 0; k < 3; ++k) o.normal[k] = gx_component(r, at, *nrm, std::size_t(k));
            const auto uv = [&](const GxElement* e, float* dst) {
                if (!e || gx_components(*e) != 2) return false;
                dst[0] = gx_component(r, at, *e, 0);
                dst[1] = 1.f - gx_component(r, at, *e, 1);
                return true;
            };
            uv(tex0, o.uv);
            if (!uv(tex1, o.lightmap_uv)) { o.lightmap_uv[0] = o.uv[0]; o.lightmap_uv[1] = o.uv[1]; }
            if (!uv(tex2, o.decal_uv)) { o.decal_uv[0] = 0.f; o.decal_uv[1] = 1.f; }
        }
        if (!m.stored_normals) { // face-averaged, front = (p1 - p0) x (p2 - p0) (the stored normals agree on 99 % of triangles)
            std::vector<std::array<float, 3>> sum(count, {0.f, 0.f, 0.f});
            for (std::size_t f = 0; f + 2 < m.faces.size(); f += 3) {
                const float* p0 = m.vertices[m.faces[f]].position;
                const float* p1 = m.vertices[m.faces[f + 1]].position;
                const float* p2 = m.vertices[m.faces[f + 2]].position;
                const float e1[3]{p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]}, e2[3]{p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
                const float g[3]{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
                for (int c = 0; c < 3; ++c) for (int k = 0; k < 3; ++k) sum[m.faces[f + std::size_t(c)]][std::size_t(k)] += g[k];
            }
            for (std::uint32_t v = 0; v < count; ++v) {
                const auto& s = sum[v];
                const float l = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
                for (int k = 0; k < 3; ++k) m.vertices[v].normal[k] = l > 0.f ? s[std::size_t(k)] / l : (k == 1 ? 1.f : 0.f);
            }
        }
        out.push_back(std::move(m));
    }
    return out;
}

SkateItDmo skate_it_dmo_objects(std::span<const std::uint8_t> data) {
    const Arena a = open_arena(data);
    const auto& r = a.r;
    const MaterialLookup lookup = material_lookup(a);
    SkateItDmo out;
    const auto n = static_cast<std::uint32_t>(a.dict.size());
    for (const auto& e : a.dict) {
        if (e.type != 0x00EB000Du) continue;
        const auto count = r.u32(e.ptr + 4), records = r.u32(e.ptr + 12);
        if (std::uint64_t(records) + 144ull * count > e.size) fail("instance records out of range");
        for (std::uint32_t k = 0; k < count; ++k) {
            const std::uint64_t at = e.ptr + records + 144ull * k;
            const auto model = r.u32(at + 112), collision = r.u32(at + 116);
            if (model >= n || a.dict[model].type != kSceneNode) continue;
            const auto& node = a.dict[model];
            const std::uint32_t off = r.u32(node.ptr + 0x24), meshes = r.u16(node.ptr + 0x30);
            bool dmo = false;
            for (std::uint32_t m = 0; m < meshes && !dmo; ++m)
                if (const auto* mat = lookup.of(a, r.u32(node.ptr + off + 8ull * m)); mat && mat->material_class == "dmo") dmo = true;
            if (!dmo) continue;
            ++out.instances;
            for (std::uint32_t m = 0; m < meshes; ++m) out.meshes.insert(r.u32(node.ptr + off + 8ull * m));
            if (collision < n && a.dict[collision].type == 0x00EB000Au) { // tCModelData: count +4, table +8 {volume, name}; volume word 13
                const auto& cm = a.dict[collision];
                const auto volumes = r.u32(cm.ptr + 4), table = r.u32(cm.ptr + 8);
                for (std::uint32_t v = 0; v < volumes; ++v) {
                    const auto vi = r.u32(cm.ptr + table + 8ull * v);
                    if (vi >= n || a.dict[vi].type != 0x00080001u) continue;
                    const auto mesh = r.u32(a.dict[vi].ptr + 52);
                    if (mesh < n && a.dict[mesh].type == kClusteredMesh) out.collision.insert(mesh);
                }
                for (std::uint32_t i = std::min(model, collision); i <= std::max(model, collision); ++i)
                    if (a.dict[i].type == 0x00EB0004u) out.splines.insert(i);
            }
        }
    }
    return out;
}

bool skate_it_class_drawn(std::string_view c) {
    return !(c == "dmo" || c == "dmo_region" || c == "flash" || c == "invalid" || c.empty());
}

std::vector<SkateItScoreAttack> read_skate_it_score_attacks(const std::filesystem::path& data_dir) {
    std::error_code ec;
    const auto vlt_path = data_dir / "db" / "skater.vlt", bin_path = data_dir / "db" / "skater.bin";
    if (!skate3::io::is_regular_file(vlt_path, ec) || !skate3::io::is_regular_file(bin_path, ec)) return {};
    const auto vlt = read_file(vlt_path), bin = read_file(bin_path);
    const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
    // the English strings: Global, then InGame and FrontEnd (a title key may sit in any of them)
    std::shared_ptr<const AptLocalization> language;
    const auto lang_dir = data_dir / "fe" / "languages" / "english";
    if (skate3::io::is_regular_file(lang_dir / "LANGUAGE_English_HISTOGRAM.BIN", ec)) {
        const auto histogram = read_file(lang_dir / "LANGUAGE_English_HISTOGRAM.BIN");
        for (const char* category : {"FrontEnd", "InGame", "Global"}) {
            const auto file = lang_dir / (std::string("LANGUAGE_English_") + category + ".BIN");
            if (!skate3::io::is_regular_file(file, ec)) continue;
            auto next = std::make_shared<AptLocalization>(AptLocalization::parse(read_file(file), histogram));
            next->set_fallback(language);
            language = std::move(next);
        }
    }
    const auto challenge_class = attrib_hash64("challenges"), round_class = attrib_hash64("challenge_contest_round"), global_class = attrib_hash64("challenge_global_data");
    std::unordered_map<std::uint64_t, const AttribCollection*> records, rounds, globals;
    for (const auto& c : db.collections()) {
        if (c.class_key == challenge_class) records.emplace(c.key, &c);
        else if (c.class_key == round_class) rounds.emplace(c.key, &c);
        else if (c.class_key == global_class) globals.emplace(c.key, &c);
    }
    // a RefSpec field (24 bytes: u64 class, u64 collection, -): the collection it names in `in`, nullptr when there is none
    const auto referenced = [](std::span<const std::uint8_t> raw, const std::unordered_map<std::uint64_t, const AttribCollection*>& in) -> const AttribCollection* {
        if (raw.size() < 16) return nullptr;
        const Be r{raw, "reference"};
        const auto it = in.find(r.u64(8));
        return it != in.end() && it->second->class_key == r.u64(0) ? it->second : nullptr;
    };
    const auto text = [&](const AttribCollection& c, std::string_view field) {
        const auto f = db.resolve_field(c, field);
        return f && f->value && f->value->raw.size() >= 4 ? f->value->heap_string(f->value->as_u32()) : std::string{};
    };
    constexpr std::pair<std::string_view, std::string_view> kKinds[] = {{"besttrick", "besttrick_mp_wii"}, {"bestline", "line_street_wii"}, {"hallofmeat", "hallofmeat_mp_wii"}};
    std::vector<SkateItScoreAttack> out;
    for (const auto& w : skate_it_worlds(data_dir)) {
        const std::string stream(w.stream), level = lower(stream.substr(stream.find_last_of('_') + 1));
        const auto locations = read_skate_it_locations(data_dir, stream);
        const auto place = [&](const std::string& name) -> std::optional<DistrictStart> {
            const auto* l = name.empty() ? nullptr : find_skate2_location(locations, name);
            return l ? std::optional(skate2_location_start(*l, "Skate It " + name)) : std::nullopt;
        };
        for (const auto& [kind, parent] : kKinds)
            for (int n = 1; n <= 20; ++n) {
                char name[64];
                std::snprintf(name, sizeof name, "%s_%.*s%02d", level.c_str(), static_cast<int>(kind.size()), kind.data(), n);
                const auto it = records.find(attrib_hash64(name));
                if (it == records.end() || it->second->parent != attrib_hash64(parent)) continue;
                const AttribCollection& record = *it->second;
                SkateItScoreAttack a;
                a.id = name;
                a.kind = kind;
                a.stream = stream;
                const auto global = db.resolve_field(record, "GlobalData");
                const auto* globals_record = global && global->value ? referenced(global->value->raw, globals) : nullptr;
                if (std::string key = globals_record ? text(*globals_record, "Title") : std::string{}; language && !key.empty()) {
                    auto found = language->find(key);
                    if (!found && key.starts_with('$')) found = language->find(key.substr(1));
                    if (found) {
                        a.title = fe_utf8(*found);
                        bool first = true; // the game's titles are capitals ("FLYING HIGH"): shown as the packs' are, "Flying High"
                        for (auto& ch : a.title) {
                            const bool letter = std::isalpha(static_cast<unsigned char>(ch)) != 0;
                            ch = static_cast<char>(letter && first ? std::toupper(static_cast<unsigned char>(ch)) : std::tolower(static_cast<unsigned char>(ch)));
                            first = !letter && ch != '\'';
                        }
                    }
                }
                std::string start_name;
                if (const auto f = db.resolve_field(record, "ContestRounds"); f && f->value && f->value->array && !f->value->array->items.empty()) {
                    if (const auto* round = referenced(f->value->array->items.front(), rounds)) {
                        if (const auto t = db.resolve_field(*round, "RoundTime"); t && t->value && t->value->raw.size() >= 2)
                            a.round_time = static_cast<float>(Be{t->value->raw, "RoundTime"}.u16(0)); // a 16-bit count of seconds (20 -> 0x0014)
                        start_name = text(*round, "StartLocation");
                    }
                }
                if (start_name.empty()) start_name = text(record, "StartLocation");
                a.start = place(start_name);
                float nearest = std::numeric_limits<float>::max();
                for (const auto& l : locations) { // the waiting spot (header): the nearest authored spot off the lines, 4 m out at least
                    if (!a.start) break;
                    const auto name_lower = lower(l.name);
                    if (!name_lower.ends_with("_mapstartlocation") && !name_lower.ends_with("_location") && name_lower.find("crowd") == std::string::npos) continue;
                    const float dx = l.transform[12] - a.start->position[0], dy = l.transform[13] - a.start->position[1], dz = l.transform[14] - a.start->position[2];
                    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (d >= 4.f && d < nearest) { nearest = d; a.wait = skate2_location_start(l, "Skate It " + l.name); }
                }
                out.push_back(std::move(a));
            }
    }
    return out;
}

std::vector<std::uint8_t> skate_it_clustered_mesh(std::span<const std::uint8_t> object) {
    const Be r{object, "Wii ClusteredMesh"};
    if (object.size() < 0x60) fail("collision mesh header is truncated");
    const auto triangles = r.u32(0x20), table = r.u32(0x2C), granularity = r.u32(0x30), clusters = r.u32(0x38), size = r.u32(0x48);
    if (size != object.size() || table < 96 || !clusters || std::uint64_t(table) + 4ull * clusters > size)
        fail("invalid collision mesh header");
    std::vector<std::uint8_t> mesh(object.begin(), object.end());
    const auto put32 = [&](std::size_t at, std::uint32_t v) {
        for (std::uint32_t i = 0; i < 4; ++i) mesh[at + i] = static_cast<std::uint8_t>(v >> (24 - i * 8));
    };
    const std::uint8_t flags_hi = object[0x34], flags_lo = object[0x35], group = object[0x36], surface = object[0x37];
    std::fill(mesh.begin(), mesh.begin() + 0x60, std::uint8_t(0));
    for (std::uint32_t k = 0; k < 3; ++k) { // the bounds as Skate 3's two vec4s (min at 0, max at 16); the Wii packs six floats
        put32(4 * k, r.u32(4 * k));
        put32(16 + 4 * k, r.u32(12 + 4 * k));
    }
    put32(40, triangles);
    put32(52, table);
    put32(56, granularity);
    mesh[60] = flags_hi;
    mesh[61] = flags_lo;
    mesh[62] = group;
    mesh[63] = surface;
    put32(64, clusters);
    put32(80, size);
    return mesh;
}

} // namespace skate3::assets
