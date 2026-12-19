// SPDX-License-Identifier: GPL-3.0-only
// See world_district.hpp. Converter references (read only, MIT, (c) 2026 duckyinnit and the Skate 3 Custom Engine Layer
// contributors): skate 3 recomp/tools/asset_pipeline/map_writer.py, retail_material.py, build_retail_collision_archive.py and
// vendor/university/.../prepare_hawaiian_dream.py, retail_lightmap_uv.py, retail_grind_splines.py, skate3_streams.py,
// vendor/utt/mdl_parser/parser.py. The SHA-256 and float-repr helpers are the ones park_models.cpp uses.
#include "skate3/assets/world_district.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate_it_world.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/park_world_data.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>
#include <unordered_set>

namespace skate3::assets {
namespace {

using Clock = std::chrono::steady_clock;
double ms_since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

[[noreturn]] void fail(const std::string& m) { throw std::runtime_error("district: " + m); }

std::uint32_t be32(std::span<const std::uint8_t> b, std::size_t p) {
    if (p > b.size() || b.size() - p < 4) fail("read past the arena");
    return std::uint32_t(b[p]) << 24 | std::uint32_t(b[p + 1]) << 16 | std::uint32_t(b[p + 2]) << 8 | b[p + 3];
}
std::uint16_t be16(std::span<const std::uint8_t> b, std::size_t p) {
    if (p > b.size() || b.size() - p < 2) fail("read past the arena");
    return static_cast<std::uint16_t>(b[p] << 8 | b[p + 1]);
}
float bef(std::span<const std::uint8_t> b, std::size_t p) { return std::bit_cast<float>(be32(b, p)); }
std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c);
    return out;
}
std::string hex_upper(std::uint64_t id) {
    char t[24];
    std::snprintf(t, sizeof t, "0x%016llX", static_cast<unsigned long long>(id));
    return t;
}
bool is_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

float half_to_float(std::uint16_t h) {
    const unsigned e = (h >> 10) & 31u, m = h & 1023u;
    float v;
    if (e == 0) v = std::ldexp(float(m), -24);
    else if (e == 31) v = m ? std::numeric_limits<float>::quiet_NaN() : std::numeric_limits<float>::infinity();
    else v = std::ldexp(float(1024u + m), int(e) - 25);
    return (h & 0x8000u) ? -v : v;
}
float finite(float v) { // np.nan_to_num
    if (std::isnan(v)) return 0.f;
    if (std::isinf(v)) return v > 0 ? std::numeric_limits<float>::max() : -std::numeric_limits<float>::max();
    return v;
}

std::string sha256_hex(std::span<const std::uint8_t> data) {
    static constexpr std::uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const auto block = [&](const std::uint8_t* p) {
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = (std::uint32_t(p[4 * i]) << 24) | (std::uint32_t(p[4 * i + 1]) << 16) | (std::uint32_t(p[4 * i + 2]) << 8) | p[4 * i + 3];
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = std::rotr(w[i - 15], 7) ^ std::rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = std::rotr(w[i - 2], 17) ^ std::rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t t1 = hh + (std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const std::uint32_t t2 = (std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    };
    const std::size_t full = data.size() / 64;
    for (std::size_t i = 0; i < full; ++i) block(data.data() + 64 * i);
    std::uint8_t tail[128]{};
    const std::size_t rest = data.size() - 64 * full;
    if (rest) std::memcpy(tail, data.data() + 64 * full, rest);
    tail[rest] = 0x80;
    const std::size_t tail_blocks = rest + 9 > 64 ? 2 : 1;
    const std::uint64_t bits = std::uint64_t(data.size()) * 8;
    for (int i = 0; i < 8; ++i) tail[tail_blocks * 64 - 1 - std::size_t(i)] = static_cast<std::uint8_t>(bits >> (8 * i));
    for (std::size_t i = 0; i < tail_blocks; ++i) block(tail + 64 * i);
    std::string out;
    char hex[9];
    for (const auto v : h) { std::snprintf(hex, sizeof hex, "%08x", v); out += hex; }
    return out;
}

std::string python_repr(double v) { // repr(float)
    if (std::isnan(v)) return "nan";
    if (std::isinf(v)) return v < 0 ? "-inf" : "inf";
    if (v == 0) return std::signbit(v) ? "-0.0" : "0.0";
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::scientific);
    std::string s(buf, r.ptr), sign;
    if (s[0] == '-') { sign = "-"; s.erase(0, 1); }
    const auto e = s.find('e');
    std::string digits = s.substr(0, e);
    digits.erase(std::remove(digits.begin(), digits.end(), '.'), digits.end());
    const int exponent = std::stoi(s.substr(e + 1));
    const int decpt = exponent + 1;
    const int n = static_cast<int>(digits.size());
    std::string out;
    if (decpt <= -4 || decpt > 16) {
        out = digits.substr(0, 1);
        if (n > 1) out += "." + digits.substr(1);
        char ex[16];
        std::snprintf(ex, sizeof ex, "e%c%02d", exponent < 0 ? '-' : '+', exponent < 0 ? -exponent : exponent);
        out += ex;
    } else if (decpt <= 0) out = "0." + std::string(static_cast<std::size_t>(-decpt), '0') + digits;
    else if (decpt >= n) out = digits + std::string(static_cast<std::size_t>(decpt - n), '0') + ".0";
    else out = digits.substr(0, static_cast<std::size_t>(decpt)) + "." + digits.substr(static_cast<std::size_t>(decpt));
    return sign + out;
}

// _symbolic_texture_id: "retail_symbolic_" + sha256(name without ".Texture", lower case)[:24]
std::string symbolic_texture_id(std::string_view name) {
    std::string n(name);
    while (!n.empty() && std::isspace(static_cast<unsigned char>(n.back()))) n.pop_back();
    while (!n.empty() && std::isspace(static_cast<unsigned char>(n.front()))) n.erase(n.begin());
    if (n.size() >= 8 && n.ends_with(".Texture")) n.resize(n.size() - 8);
    n = lower(n);
    return "retail_symbolic_" + sha256_hex(std::span(reinterpret_cast<const std::uint8_t*>(n.data()), n.size())).substr(0, 24);
}

// The last match of `prefix`[^\0\r\n]+?\.Texture (non-greedy: up to the first ".Texture" after the prefix) in the bytes.
std::string last_symbolic(std::span<const std::uint8_t> bytes, std::string_view prefix) {
    std::string last;
    const std::string_view s(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    for (std::size_t at = s.find(prefix); at != std::string_view::npos; at = s.find(prefix, at + 1)) {
        std::size_t e = at + prefix.size();
        bool ok = e < s.size();
        std::size_t end = std::string_view::npos;
        for (std::size_t k = e + 1; ok && k + 8 <= s.size(); ++k) {
            const char c = s[k - 1];
            if (c == '\0' || c == '\r' || c == '\n') { ok = false; break; }
            if (s.compare(k, 8, ".Texture") == 0) { end = k; break; }
        }
        if (ok && end != std::string_view::npos) last = std::string(s.substr(at, end - at));
    }
    return last;
}

constexpr const char* kChannels[] = {"diffuse", "transparent", "normal", "normal2", "specular", "lightmap", "chromaticity",
                                     "detail", "macrooverlay", "decal", "decal2", "environment", "noise"};
// HOST (the converter's choice, prepare_university.EXCLUDED_NORMAL_TEXTURE_IDS, kept for parity): normal maps it leaves unbound
constexpr const char* kExcludedNormals[] = {"0x0000043d03e3870a", "0x0000475d03e3870a", "0x2c70170a00171210", "0x2c70170a00171211",
                                            "0x0000676403e3870a", "0x0000676703e3870a", "0x0000677003e3870a"};
// map_writer's fixed environment block (not authored)
constexpr float kEnvironment[45] = {.10f, .36f, .75f, .64f, .82f, 1.f, .18f, .24f, .30f, 0.f, 11.f, 0.f, 18.f, 0.f,
                                    .045f, .10f, .26f, 1.f, .32f, .10f, .05f, .035f, .06f, .007f, .015f, .045f, .045f, .085f, .17f, .008f, .014f, .032f,
                                    1.f, .96f, .86f, .42f, .56f, .92f, 1.f, .18f, .34f, .10f, 1.f, 1.f, 1.f};

std::uint32_t shader_family(const std::string& name) { // retail_material.py, checks in this order
    const auto s = lower(name);
    if (s.starts_with("environment.reflective_simple")) return 6;
    if (s.starts_with("environment.reflective_trans")) return 13;
    if (s.starts_with("environment.reflective")) return 5;
    if (s.starts_with("environment.decal_tileable")) return 4;
    if (s.starts_with("environment.decal")) return 3;
    if (s.starts_with("environment.default")) return 1;
    if (s == "environment.transparent") return 16;
    if (s.starts_with("environmentsimple.alphatest")) return 7;
    if (s.starts_with("environmentsimple.diffuse")) return 8;
    if (s.starts_with("environmentsimple.default")) return 2;
    if (s.starts_with("tree.default")) return 9;
    if (s.starts_with("animated.tree")) return 10;
    if (s.starts_with("proxyworld.")) return 11;
    if (s.starts_with("incandescent.backlituvscroll")) return 14;
    if (s.starts_with("incandescent.default")) return 12;
    if (s.starts_with("water.flowing")) return 30;
    if (s == "water.default" || s == "water.alpha" || s == "water.skatepark") return 33;
    if (s.starts_with("ocean.default")) return 31;
    if (s.starts_with("ocean.reflection")) return 32;
    if (s.starts_with("sky.")) return 40;
    return 0;
}
std::uint32_t render_flags(const std::string& name, std::uint32_t alpha_mode) {
    const auto s = lower(name);
    std::uint32_t f = alpha_mode == 1 ? 1u : alpha_mode == 2 ? 2u : 0u;
    if (s.starts_with("tree.") || s.starts_with("animated.tree") || s.find("alphatest") != std::string::npos) f |= 1 | 4;
    if (s.starts_with("sky.")) f |= 8;
    if (s.starts_with("environment.decal")) f |= 16;
    if (s.starts_with("environment.decal_tileable")) f |= 32;
    if (s.starts_with("water.") || s.starts_with("ocean.")) f |= 64;
    return f;
}

void le32(std::vector<std::uint8_t>& out, std::uint32_t v) { for (int s = 0; s < 32; s += 8) out.push_back(static_cast<std::uint8_t>(v >> s)); }
void le_string(std::vector<std::uint8_t>& out, const std::string& s) { le32(out, static_cast<std::uint32_t>(s.size())); out.insert(out.end(), s.begin(), s.end()); }
std::vector<std::uint8_t> retail_bytes(const RetailMaterial& r) { // map_writer's retail block (parse_skate_map keeps it as retail_definition)
    std::vector<std::uint8_t> out;
    le32(out, static_cast<std::uint32_t>(r.guid)); le32(out, static_cast<std::uint32_t>(r.guid >> 32));
    le32(out, r.handle); le32(out, static_cast<std::uint32_t>(r.group));
    le_string(out, r.shader);
    le32(out, r.family); le32(out, r.render_flags);
    le32(out, static_cast<std::uint32_t>(r.bindings.size()));
    for (const auto& b : r.bindings) { le_string(out, b.role); le32(out, b.texture); le32(out, b.uv_set); le32(out, b.clamp_u); le32(out, b.clamp_v); }
    le32(out, static_cast<std::uint32_t>(r.parameters.size()));
    for (const auto& p : r.parameters) {
        le_string(out, p.name);
        le32(out, static_cast<std::uint32_t>(p.values.size()));
        for (const auto& v : p.values) le_string(out, v);
    }
    le_string(out, r.provenance_json);
    return out;
}

using Vec3 = std::array<float, 3>;
Vec3 cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float norm(const Vec3& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }
Vec3 normalise(const Vec3& a) { const float l = std::max(norm(a), 1e-20f); return {a[0] / l, a[1] / l, a[2] / l}; }

// ---- RX2 dictionary (24-byte records {ptr, reloc, size, alignment, type index, type id}; count at 0x20, table at 0x30)
struct DictEntry { std::uint32_t ptr, size, type; };
std::vector<DictEntry> dictionary(std::span<const std::uint8_t> b) {
    const std::uint32_t n = be32(b, 0x20), at = be32(b, 0x30);
    std::vector<DictEntry> d(n);
    for (std::uint32_t i = 0; i < n; ++i) d[i] = {be32(b, at + 24 * i), be32(b, at + 24 * i + 8), be32(b, at + 24 * i + 20)};
    return d;
}

// ---- per-asset results
struct MeshOut {
    std::uint32_t index{};
    std::vector<SkateVertex> vertices;
    std::vector<std::uint32_t> faces;
    SkateMaterial material;   // textures / retail bindings hold texture NAMES until assembly (names[])
    std::array<std::string, 5> texture_names; // albedo, light, normal, -, -
    std::vector<std::string> binding_names;   // per retail binding
    // The material's texture references (Rx2Material::texture_refs, role -> the texture's reference GUID): the fallback when a name
    // does not resolve (the proxy world's materials name their textures by GUID only).
    std::array<std::uint64_t, 3> texture_guids{};
    std::vector<std::uint64_t> binding_guids;
};
struct ModelOut { std::vector<MeshOut> meshes; std::vector<std::string> notes;
                  std::size_t glass_meshes = 0, glass_odd = 0; std::string glass_first; }; // (the glass normals' check, below)
struct TextureOut { std::vector<std::pair<std::string, std::shared_ptr<const GpuTexture>>> textures; std::vector<std::array<std::uint32_t, 3>> dims; std::vector<std::uint64_t> guids; };
struct RailOut { SkateRail rail; std::uint32_t section_index{}, section_offset{}, rail_index{}; std::uint64_t spline_id{}, type_signature{}; std::uint32_t flags{}, trailing{}, segments{}; };
struct SimOut { std::vector<std::vector<std::uint8_t>> collision; std::vector<RailOut> rails; };

std::string first_value(const std::vector<RetailParameter>& params, std::string_view name) {
    for (const auto& p : params) if (p.name == name) return p.values.empty() ? std::string() : p.values.front();
    return {};
}

// retail_frames false: every mesh takes the face-averaged normals and a zero frame (the converter path without frame decoding).
// ==== skate 1 unlocks ==== the arena objects of a Skate 1 model asset that belong to hidden env instances (DistrictLoadOptions::
// skate1_hidden_instances). RECOVERED from the disc (skate3_district_check --skate1-records): pegasus::tInstanceData (0x00EB000D: count +4,
// m_Instances +12 relative to the object) holds 160-byte tInstances (Matrix44Affine, tAABB, m_pRModel +96 and m_pCModel +100 as dictionary
// indices, m_uiGuid +104, m_uiGuidLocal +112, ...); tRModelData (0x00EB0001) m_pMeshTable +36 (relative), u16 m_iNumMeshes +50, entries
// {mesh descriptor dict index, material}; tCModelData (0x00EB000A) m_iNumMeshes +4, m_pMeshTable +8 (relative), entries {Volume dict index,
// bone name}; the Volume (0x00080001, 96 bytes) names its clustered mesh (0x00080006) in word 17 (+68). E.g. the Mega Park's gate_1001:
// meshes 11 and 20, collision 22.
struct Skate1Hidden { std::set<std::uint32_t> meshes, collision; std::size_t instances = 0; };
static Skate1Hidden skate1_hidden_objects(std::span<const std::uint8_t> data, const std::unordered_set<std::uint64_t>& hidden) {
    Skate1Hidden out;
    if (hidden.empty() || data.size() < 0x34 || std::memcmp(data.data() + 1, "RW4", 3) != 0) return out;
    const auto dict = dictionary(data);
    const auto in = [&](std::size_t at, std::size_t n) { return at <= data.size() && n <= data.size() - at; };
    for (const auto& d : dict) {
        if (d.type != 0x00EB000Du || !in(d.ptr, 20)) continue;
        const std::uint32_t count = be32(data, d.ptr + 4), first = be32(data, d.ptr + 12);
        for (std::uint32_t k = 0; k < count; ++k) {
            const std::size_t at = std::size_t(d.ptr) + first + std::size_t(k) * 160;
            if (!in(at, 152)) break;
            const std::uint64_t local = std::uint64_t(be32(data, at + 112)) << 32 | be32(data, at + 116);
            if (!hidden.contains(local)) continue;
            ++out.instances;
            if (const auto rm = be32(data, at + 96); rm < dict.size() && dict[rm].type == 0x00EB0001u && in(dict[rm].ptr, 52)) {
                const auto& r = dict[rm];
                const std::uint32_t table = be32(data, r.ptr + 36), meshes = be16(data, r.ptr + 50);
                for (std::uint32_t m = 0; m < meshes && in(std::size_t(r.ptr) + table + 8 * m, 8); ++m) out.meshes.insert(be32(data, r.ptr + table + 8 * m));
            }
            if (const auto cm = be32(data, at + 100); cm < dict.size() && dict[cm].type == 0x00EB000Au && in(dict[cm].ptr, 12)) {
                const auto& c = dict[cm];
                const std::uint32_t meshes = be32(data, c.ptr + 4), table = be32(data, c.ptr + 8);
                for (std::uint32_t m = 0; m < meshes && in(std::size_t(c.ptr) + table + 8 * m, 8); ++m) {
                    const auto volume = be32(data, c.ptr + table + 8 * m);
                    if (volume >= dict.size() || dict[volume].type != 0x00080001u || !in(dict[volume].ptr, 72)) continue;
                    const auto geometry = be32(data, dict[volume].ptr + 68);
                    if (geometry < dict.size() && dict[geometry].type == 0x00080006u) out.collision.insert(geometry);
                }
            }
        }
    }
    return out;
}

ModelOut process_model(std::span<const std::uint8_t> data, std::uint64_t asset_id, bool retail_frames = true, Rx2Layout layout = Rx2Layout::retail,
                       const std::set<std::uint32_t>* skip_meshes = nullptr) {
    ModelOut out;
    const Rx2Arena arena = parse_rx2(data, {}, layout);
    const std::string asset = hex_upper(asset_id);
    // material groups over every material table in arena order, split at each Name record; values: the string at table + w6, the
    // five scalar names as repr(float) (prepare_hawaiian_dream._group_material_parameters / mdl_parser)
    struct Group { std::vector<RetailParameter> params; std::uint64_t guid = 0; };
    std::vector<Group> groups;
    std::vector<std::optional<std::size_t>> group_of_material(arena.materials.size());
    static const std::set<std::string, std::less<>> scalar{"detailNormalUVScale", "macroOverlayUVScale", "macroOverlayOpacity", "uAnimationSpeed", "vAnimationSpeed"};
    for (std::size_t mi = 0; mi < arena.materials.size(); ++mi) {
        const auto& m = arena.materials[mi];
        const std::size_t table = arena.dictionary.at(m.table_dict_index).ptr;
        for (const auto& p : m.params) {
            if (p.name == "Name") {
                groups.emplace_back();
                groups.back().guid = (std::uint64_t(p.words[4]) << 32) | p.words[5];
                if (!group_of_material[mi]) group_of_material[mi] = groups.size() - 1;
            }
            if (groups.empty()) continue;
            auto& g = groups.back().params;
            std::string value;
            if (layout == Rx2Layout::skate1) value = p.string_value;
            else if (scalar.contains(p.name)) value = python_repr(double(std::bit_cast<float>(p.words[4])));
            // ==== skate 2 world ==== a Skate 2 terrain's layer scales (ScalarConstant channels, f32 at +0x10 like the five above;
            // viewer/src/retail_world.cpp apply_skate2_terrain): float-typed records of these names only
            // (and building_ceiling_worldspace's i_floorHeightMeters / i_floorCount, apply_skate2_programs)
            else if (p.type_word == kRx2ParamFloat && (p.name == "diffuse1UVScale" || p.name == "diffuse2UVScale" ||
                                                       p.name == "floorHeightMeters" || p.name == "floorCount" ||
                                                       p.name == "glareScale")) // (glare_defaultVS's i_glareScale)
                value = python_repr(double(std::bit_cast<float>(p.words[4])));
            else {
                const std::size_t at = table + p.words[6];
                if (at < data.size()) {
                    std::size_t e = at;
                    while (e < data.size() && e < at + 65536 && data[e]) ++e;
                    value.assign(reinterpret_cast<const char*>(data.data() + at), e - at);
                }
            }
            auto it = std::find_if(g.begin(), g.end(), [&](const RetailParameter& q) { return q.name == p.name; });
            if (it == g.end()) { g.push_back({p.name, {}}); it = g.end() - 1; }
            it->values.push_back(std::move(value));
            // ==== skate 2 world ==== Skate 2's lightmap selector: AddPegasusMaterialToScope 0x82e17bb0 `LightMapDot` binds the LAST
            // channel whose name starts with "li" to entry `image_channel & 3` (R, G, B, or the 0.33 / 0.34 / 0.33 grey) of the
            // four-lightmap texture (Rust render_inspection.rs LIGHTMAP_DOT). image_channel = the record's low half-word (+6); Skate 3's
            // texture references store 0xFFFF there, so the parameter only appears for Skate 2's raster channels.
            if (p.name.starts_with("li") && (p.type_word & 0xFFFFu) != 0xFFFFu && p.type_word != kRx2ParamFloat) {
                auto ch = std::find_if(g.begin(), g.end(), [](const RetailParameter& q) { return q.name == kSkate2LightmapChannel; });
                if (ch == g.end()) { g.push_back({std::string(kSkate2LightmapChannel), {}}); ch = g.end() - 1; }
                ch->values = {std::to_string(p.type_word & 3u)};
                // ==== skate 1 world ==== Skate 1 has the same selector but no chromaticity texture (renderer/src/visual_map.cpp)
                if (layout == Rx2Layout::skate1 && std::none_of(g.begin(), g.end(), [](const RetailParameter& q) { return q.name == "__skate1_lightmap"; }))
                    g.push_back({"__skate1_lightmap", {"1"}});
            }
        }
    }
    for (std::size_t mi = 0; mi < arena.meshes.size(); ++mi) {
        const auto& mesh = arena.meshes[mi];
        if (skip_meshes && skip_meshes->contains(mesh.descriptor_dict_index)) continue; // ==== skate 1 unlocks ==== a hidden env instance's
        const auto& decl = arena.declarations.at(mesh.declaration_index);
        const std::size_t stride = decl.stride();
        if (!stride) continue;
        const std::size_t count = mesh.vertices.size_bytes / stride;
        // index count (face info +32), clamped to the buffer, floored to triangles; out-of-range triangles dropped
        std::size_t index_count = std::min<std::size_t>(mesh.indices.count, mesh.indices.data_size / 2);
        index_count -= index_count % 3;
        MeshOut md;
        md.index = static_cast<std::uint32_t>(mi);
        for (std::size_t j = 0; j + 3 <= index_count; j += 3) {
            const std::size_t at = std::size_t(mesh.indices.data_offset) + 2 * j;
            const std::uint32_t a = be16(data, at), b = be16(data, at + 2), c = be16(data, at + 4);
            if (a >= count || b >= count || c >= count) continue;
            md.faces.insert(md.faces.end(), {a, b, c});
        }
        if (!count || md.faces.empty()) continue; // map_writer skips them (no material, no ids)
        // elements: position (first usage 0), texcoords sorted by (usage index, declaration index)
        const XenosVertexElement* pos = nullptr;
        std::vector<std::pair<std::size_t, const XenosVertexElement*>> texcoords;
        const XenosVertexElement* tangent = nullptr;
        const XenosVertexElement* binormal = nullptr; // ==== skate 1 programs ==== BINORMAL (usage 7): Skate 1's meshes carry T and B
        for (std::size_t k = 0; k < decl.elements.size(); ++k) {
            const auto& e = decl.elements[k];
            if (e.usage == 0 && !pos) pos = &e;
            if (e.usage == 5) texcoords.emplace_back(k, &e);
            if (e.usage == 6 && e.gpu_format() == 16 && !tangent) tangent = &e;
            if (e.usage == 7 && !binormal) binormal = &e;
        }
        std::stable_sort(texcoords.begin(), texcoords.end(), [](const auto& a, const auto& b) {
            return a.second->usage_index != b.second->usage_index ? a.second->usage_index < b.second->usage_index : a.first < b.first;
        });
        const XenosVertexElement* uv = nullptr; // the first TEXCOORD0 of a known uv kind
        for (const auto& [k, e] : texcoords)
            if (e->usage_index == 0 && (e->gpu_format() == 31 || e->gpu_format() == 32 || e->gpu_format() == 37 || e->gpu_format() == 25)) { uv = e; break; }
        const XenosVertexElement* lm = texcoords.size() >= 2 ? texcoords[1].second : nullptr;
        if (lm && !(lm->gpu_format() == 25 || lm->gpu_format() == 26 || lm->gpu_format() == 31 || lm->gpu_format() == 32 || lm->gpu_format() == 37 || lm->gpu_format() == 38)) {
            out.notes.push_back(asset + " mesh " + std::to_string(mi) + ": lightmap format " + std::to_string(lm->gpu_format()));
            lm = nullptr;
        }
        const XenosVertexElement* decal = !texcoords.empty() && (texcoords[0].second->gpu_format() == 32 || texcoords[0].second->gpu_format() == 38) ? texcoords[0].second : nullptr;
        // ==== skate 1 world ==== Skate 1's decal coordinate is its own element, TEXCOORD2 (its vertex inputs VS_IN_DECAL / _TBN: UV0
        // TEXCOORD0, LM TEXCOORD1, UV1 TEXCOORD2, and a second decal's UV2 TEXCOORD3; vtx_decal.vsh Out.DecalUV = In.UV1), where Skate 3
        // packs it into TEXCOORD0's z / w. A mesh without the element gives the program D3D's default (0, 0).
        const XenosVertexElement* skate1_decal = nullptr;
        if (layout == Rx2Layout::skate1)
            for (const auto& [k, e] : texcoords)
                if (e->usage_index == 2 && (e->gpu_format() == 31 || e->gpu_format() == 32 || e->gpu_format() == 37 || e->gpu_format() == 38)) { skate1_decal = e; break; }
        // positions: float32 x3 (57), float16 x3 (32: FLOAT16_4 read as three halves), int16 x3 / 32768 (26) (mdl_parser kinds)
        if (!pos || (pos->gpu_format() != 57 && pos->gpu_format() != 32 && pos->gpu_format() != 26)) {
            out.notes.push_back(asset + " mesh " + std::to_string(mi) + ": position format " + std::to_string(pos ? pos->gpu_format() : 0) + " not read");
            continue;
        }
        const std::size_t base = std::size_t(mesh.vertices.data_offset);
        md.vertices.resize(count);
        // material group (handle -> subreference -> entry, else the import GUID)
        std::optional<std::size_t> group;
        if (mesh.material_index && group_of_material[*mesh.material_index]) group = group_of_material[*mesh.material_index];
        else if (mesh.material_import_guid)
            for (std::size_t g = 0; g < groups.size(); ++g) if (groups[g].guid == *mesh.material_import_guid) { group = g; break; }
        static const std::vector<RetailParameter> none;
        const auto& params = group ? groups[*group].params : none;
        const std::string shader = first_value(params, "AttribulatorMaterialName");
        // An animated.* mesh whose TEXCOORD1 is a signed normalized short4 (16_16_16_16, University's animated.tree): its z / w are the
        // treeanimate sway weights (research/TREE_ANIMATION.md).
        const bool animation_weights = shader.starts_with("animated.") && lm && lm->gpu_format() == 26 && lm->is_signed() && !lm->is_integer();
        // An environment.decal2 mesh's second decal coordinate (research/WORLD_MATERIALS_DECAL2.md, RECOVERED): its own TEXCOORD3
        // (FLOAT16_2; Industrial's / Downtown's decl: TEXCOORD0 FLOAT16_4 at 12, TEXCOORD1 16_16_16_16 at 20, TEXCOORD3 at 28, TANGENT at
        // 32, stride 36), which decal2environment_defaultVS fetches into o5.zw (o5.z = v, o5.w = u; the PS samples i_decal2 at r5.wz).
        // Both decal coordinates are halves in the data, so the vertex keeps them bit-exact in decal_uv (SkateMaterial::host_decal2_uv).
        const XenosVertexElement* decal2_element = nullptr;
        if (layout != Rx2Layout::skate1 && decal && decal->gpu_format() == 32 && shader.starts_with("environment.decal2"))
            for (const auto& [k, e] : texcoords)
                if (e->usage_index == 3 && (e->gpu_format() == 31 || e->gpu_format() == 32)) { decal2_element = e; break; }
        // ==== skate 1 programs ==== Skate 1's two-decal meshes (model_decal2*: vtx_decal2_tbn.vsh DecalUV = (UV1, UV2), its TEXCOORD2
        // and TEXCOORD3, both FLOAT16_2 in the data; a mesh without TEXCOORD3 gives D3D's (0, 0)): kept as their halves the same way
        const bool skate1_decal2 = layout == Rx2Layout::skate1 && skate1_decal && skate1_decal->gpu_format() == 31 && shader.starts_with("model_decal2");
        if (skate1_decal2)
            for (const auto& [k, e] : texcoords)
                if (e->usage_index == 3 && e->gpu_format() == 31) { decal2_element = e; break; }
        const bool decal2_packed = decal2_element != nullptr || skate1_decal2;
        { // HOST diagnostic: SKATE3_DECL_DUMP=<material prefix> prints each distinct vertex declaration of those meshes once, with the
          // first vertex's texcoord words (research/TREE_ANIMATION.md).
            static const std::string dump = [] { char* e = nullptr; std::size_t n = 0; std::string s; if (_dupenv_s(&e, &n, "SKATE3_DECL_DUMP") == 0 && e) s = e; std::free(e); return s; }();
            static std::set<std::string> dumped;
            static std::mutex dumped_lock;
            if (!dump.empty() && shader.starts_with(dump)) {
                const std::lock_guard<std::mutex> hold(dumped_lock);
                std::string key = shader;
                for (const auto& e : decl.elements) key += ' ' + std::to_string(e.usage) + '/' + std::to_string(e.usage_index) + ':' + std::to_string(e.format) + '@' + std::to_string(e.offset);
                if (dumped.insert(key).second) {
                    std::printf("DECL_DUMP %s %s stride %zu vertices %zu:", asset.c_str(), shader.c_str(), stride, count);
                    for (const auto& e : decl.elements)
                        std::printf(" [usage %u.%u fmt %u signed %d int %d off %u]", e.usage, e.usage_index, e.gpu_format(), e.is_signed() ? 1 : 0, e.is_integer() ? 1 : 0, e.offset);
                    std::printf("\n");
                    for (std::size_t v = 0; v < std::min<std::size_t>(count, 3); ++v) {
                        std::printf("DECL_DUMP   vertex %zu bytes:", v);
                        for (std::size_t b = 0; b < stride; ++b) std::printf("%s%02X", b % 4 ? "" : " ", data[std::size_t(mesh.vertices.data_offset) + v * stride + b]);
                        std::printf("\n");
                    }
                }
            }
        }
        for (std::size_t v = 0; v < count; ++v) {
            const std::size_t at = base + v * stride;
            auto& o = md.vertices[v];
            for (int c = 0; c < 3; ++c) {
                const std::size_t p = at + pos->offset;
                const float x = pos->gpu_format() == 57 ? bef(data, p + 4 * std::size_t(c))
                              : pos->gpu_format() == 32 ? half_to_float(be16(data, p + 2 * std::size_t(c)))
                                                        : float(static_cast<std::int16_t>(be16(data, p + 2 * std::size_t(c)))) / 32768.f;
                o.position[c] = finite(x);
            }
            float u0 = 0.f, v0 = 0.f;
            if (uv) {
                const std::size_t p = at + uv->offset;
                switch (uv->gpu_format()) {
                case 31: case 32: u0 = half_to_float(be16(data, p)); v0 = half_to_float(be16(data, p + 2)); break;
                case 37: case 38: u0 = bef(data, p); v0 = bef(data, p + 4); break;
                case 25: // int16 / 32768, or uint16 / 65535 (mdl_parser's two short uv kinds)
                    if (uv->is_signed()) { u0 = float(static_cast<std::int16_t>(be16(data, p))) / 32768.f; v0 = float(static_cast<std::int16_t>(be16(data, p + 2))) / 32768.f; }
                    else { u0 = float(be16(data, p)) / 65535.f; v0 = float(be16(data, p + 2)) / 65535.f; }
                    break;
                default: break;
                }
                u0 = finite(u0); v0 = finite(v0);
            }
            o.uv[0] = u0; o.uv[1] = 1.f - v0;
            if (lm) {
                const std::size_t p = at + lm->offset;
                float lu = 0, lv = 0; // retail_lightmap_uv returns float32 (int16 / 32767.0 in float64, then cast); abs / 1 - v in float32
                switch (lm->gpu_format()) {
                case 25: case 26: lu = static_cast<float>(double(static_cast<std::int16_t>(be16(data, p))) / 32767.0); lv = static_cast<float>(double(static_cast<std::int16_t>(be16(data, p + 2))) / 32767.0); break;
                case 31: case 32: lu = half_to_float(be16(data, p)); lv = half_to_float(be16(data, p + 2)); break;
                default: lu = bef(data, p); lv = bef(data, p + 4); break;
                }
                if (shader != "ocean.default") { lu = std::fabs(lu); lv = std::fabs(lv); }
                o.lightmap_uv[0] = lu;
                o.lightmap_uv[1] = 1.f - lv;
            } else { o.lightmap_uv[0] = o.uv[0]; o.lightmap_uv[1] = o.uv[1]; }
            if (animation_weights) {
                // ==== tree animation ==== (research/TREE_ANIMATION.md) TU3 treeanimate_defaultVS fetches this TEXCOORD1 whole (vfetch 6,
                // r3): x / y the lightmap uv (abs, o0.zw), z / w the sway weights (ucode 7: r3.zw - 0.5). Signed normalized shorts, read as
                // the lightmap's (int16 / 32767.0, float32). HOST carrier: decal_uv (the animated materials bind no decal).
                const std::size_t p = at + lm->offset;
                o.decal_uv[0] = static_cast<float>(double(static_cast<std::int16_t>(be16(data, p + 4))) / 32767.0);
                o.decal_uv[1] = static_cast<float>(double(static_cast<std::int16_t>(be16(data, p + 6))) / 32767.0);
            } else if (skate1_decal2) { // ==== skate 1 programs ==== both decal coordinates as their stored halves (map.vert unpacks)
                const std::size_t p = at + skate1_decal->offset;
                o.decal_uv[0] = std::bit_cast<float>(std::uint32_t(be16(data, p)) | std::uint32_t(be16(data, p + 2)) << 16);
                o.decal_uv[1] = 0.f;
                if (decal2_element) {
                    const std::size_t q = at + decal2_element->offset;
                    o.decal_uv[1] = std::bit_cast<float>(std::uint32_t(be16(data, q)) | std::uint32_t(be16(data, q + 2)) << 16);
                }
            } else if (layout == Rx2Layout::skate1) { // ==== skate 1 world ==== TEXCOORD2, else (0, 0): never the base uv
                float du = 0.f, dv = 0.f;
                if (skate1_decal) {
                    const std::size_t p = at + skate1_decal->offset;
                    const bool half = skate1_decal->gpu_format() == 31 || skate1_decal->gpu_format() == 32;
                    du = finite(half ? half_to_float(be16(data, p)) : bef(data, p));
                    dv = finite(half ? half_to_float(be16(data, p + 2)) : bef(data, p + 4));
                }
                o.decal_uv[0] = du; o.decal_uv[1] = 1.f - dv;
            } else if (decal2_packed) { // both decal coordinates as their stored halves (u low, v high; map.vert unpacks and flips v)
                const std::size_t p = at + decal->offset, q = at + decal2_element->offset;
                o.decal_uv[0] = std::bit_cast<float>(std::uint32_t(be16(data, p + 4)) | std::uint32_t(be16(data, p + 6)) << 16);
                o.decal_uv[1] = std::bit_cast<float>(std::uint32_t(be16(data, q)) | std::uint32_t(be16(data, q + 2)) << 16);
            } else if (decal) {
                const std::size_t p = at + decal->offset;
                const float du = decal->gpu_format() == 32 ? half_to_float(be16(data, p + 4)) : bef(data, p + 8);
                const float dv = decal->gpu_format() == 32 ? half_to_float(be16(data, p + 6)) : bef(data, p + 12);
                o.decal_uv[0] = du; o.decal_uv[1] = 1.f - dv;
            } else { o.decal_uv[0] = o.uv[0]; o.decal_uv[1] = o.uv[1]; }
        }
        // normals and frames: the retail world frame for environment.default / .decal / .reflective* (decode_retail_world_frame); the
        // .s3frames correction (skate3_world_frames) for environmentsimple.* / water.flowing; else face-averaged normals, no frame
        const bool retail_frame = retail_frames && (shader.starts_with("environment.default") || shader.starts_with("environment.decal") || shader.starts_with("environment.reflective")) &&
                                  lm && lm->gpu_format() == 26 && tangent;
        const bool sidecar_frame = retail_frames && (shader.starts_with("environmentsimple.") || shader == "water.flowing") && lm && lm->gpu_format() == 26 && tangent &&
                                   uv && (uv->gpu_format() == 31 || uv->gpu_format() == 32);
        const auto tangent_of = [&](std::size_t v) -> Vec3 {
            const std::uint32_t bits = be32(data, base + v * stride + tangent->offset);
            const auto part = [&](unsigned shift, unsigned nbits) { int x = static_cast<int>((bits >> shift) & ((1u << nbits) - 1u)); if (x >= (1 << (nbits - 1))) x -= 1 << nbits; return float(x); };
            return {part(0, 11) / 1023.f, part(11, 11) / 1023.f, part(22, 10) / 511.f};
        };
        const auto short4 = [&](std::size_t v, int k) { return static_cast<std::int16_t>(be16(data, base + v * stride + lm->offset + 2 * std::size_t(k))); };
        if (retail_frame || sidecar_frame) {
            for (std::size_t v = 0; v < count; ++v) {
                Vec3 n{float(short4(v, 2)) / 32767.f, float(short4(v, 3)) / 32767.f, 0.f};
                n[2] = std::sqrt(std::max(0.f, 1.f - n[0] * n[0] - n[1] * n[1])) * (short4(v, 1) > 0 ? 1.f : -1.f);
                const float hand = short4(v, 0) > 0 ? 1.f : -1.f;
                const Vec3 t = tangent_of(v);
                auto& o = md.vertices[v];
                if (retail_frame) { // decode_retail_world_frame / map_writer on float32 arrays (bit-identical to University.skate)
                    const float nx = static_cast<float>(double(short4(v, 2)) / 32767.0), ny = static_cast<float>(double(short4(v, 3)) / 32767.0);
                    // the normal: decode_retail_world_frame's float32 array, then map_writer.normalise in float32
                    Vec3 nf32{nx, ny, 0.f};
                    nf32[2] = std::sqrt(std::max(0.f, 1.f - nf32[0] * nf32[0] - nf32[1] * nf32[1])) * (short4(v, 1) > 0 ? 1.f : -1.f);
                    const Vec3 nf = normalise(nf32);
                    // the frame in float32 from the float32 normal and tangent (map_writer works on the float32 arrays)
                    const float d32 = t[0] * nf[0] + t[1] * nf[1] + t[2] * nf[2];
                    const Vec3 tt32{t[0] - nf[0] * d32, t[1] - nf[1] * d32, t[2] - nf[2] * d32};
                    const float sign32 = norm(tt32) < 1e-12f ? 0.f : hand;
                    const Vec3 b32 = cross(nf, normalise(tt32));
                    for (int k = 0; k < 3; ++k) {
                        o.normal[k] = nf[std::size_t(k)];
                        o.tangent_frame[k] = static_cast<std::int8_t>(std::nearbyint(std::clamp(b32[std::size_t(k)] * sign32, -1.f, 1.f) * 127.f));
                    }
                    o.tangent_frame[3] = static_cast<std::int8_t>(std::nearbyint(sign32 * 127.f));
                } else { // the sidecar's values as apply_world_frames writes them (normal as decoded, B = n x t * hand rounded half away)
                    const Vec3 b{(n[1] * t[2] - n[2] * t[1]) * hand, (n[2] * t[0] - n[0] * t[2]) * hand, (n[0] * t[1] - n[1] * t[0]) * hand};
                    for (int k = 0; k < 3; ++k) {
                        o.normal[k] = n[std::size_t(k)];
                        o.tangent_frame[k] = static_cast<std::int8_t>(std::lround(std::clamp(b[std::size_t(k)], -1.f, 1.f) * 127.f));
                    }
                    o.tangent_frame[3] = static_cast<std::int8_t>(hand > 0 ? 127 : -127);
                }
            }
        } else if (layout == Rx2Layout::skate1 && tangent && binormal && binormal->gpu_format() == 16) {
            // ==== skate 1 programs ==== (research/SHADER_LEAN.md 20) Skate 1's tangent-frame meshes (VS_IN_TBN_UV_LM: TANGENT and
            // BINORMAL, no NORMAL; vtx_tbn_uv_lm.vsh: vNormal = GetNormal(T, B) = cross(T, B), both passed on as stored). Kept as the
            // port's frame (map.vert: N, the stored B, T = cross(B, N) x w): the normal cross(T, B) normalised, B and the sign that
            // gives T back. HOST: the int8 frame; a T not at right angles to B comes back squared to it. A vertex whose T or B is
            // not a direction (the 11:11:10 decode far from unit length) is counted in a note: the format guess (TANGENT's) is wrong then.
            const auto vector_of = [&](const XenosVertexElement* e, std::size_t v) -> Vec3 {
                const std::uint32_t bits = be32(data, base + v * stride + e->offset);
                const auto part = [&](unsigned shift, unsigned nbits) { int x = static_cast<int>((bits >> shift) & ((1u << nbits) - 1u)); if (x >= (1 << (nbits - 1))) x -= 1 << nbits; return float(x); };
                return {part(0, 11) / 1023.f, part(11, 11) / 1023.f, part(22, 10) / 511.f};
            };
            std::size_t odd = 0;
            for (std::size_t v = 0; v < count; ++v) {
                const Vec3 t = vector_of(tangent, v), b = vector_of(binormal, v);
                const float lt = norm(t), lb = norm(b);
                if (lt < .5f || lt > 1.5f || lb < .5f || lb > 1.5f) ++odd;
                const Vec3 n = normalise(cross(t, b));
                const Vec3 bn = normalise(b), back = cross(bn, n);
                const float sign = back[0] * t[0] + back[1] * t[1] + back[2] * t[2] < 0.f ? -1.f : 1.f;
                auto& o = md.vertices[v];
                for (int k = 0; k < 3; ++k) {
                    o.normal[k] = n[std::size_t(k)];
                    o.tangent_frame[k] = static_cast<std::int8_t>(std::lround(std::clamp(bn[std::size_t(k)], -1.f, 1.f) * 127.f));
                }
                o.tangent_frame[3] = static_cast<std::int8_t>(sign > 0.f ? 127 : -127);
            }
            if (odd * 4 > count) out.notes.push_back("skate 1 frames: " + asset + " mesh " + std::to_string(mi) + ": " + std::to_string(odd) + " of " + std::to_string(count) + " vertices have a tangent or binormal that is no direction");
            // the same check on the direction: cross(T, B) must look the way the triangles face (a wrong component order or cross
            // order still gives unit vectors)
            std::size_t away = 0;
            for (std::size_t f = 0; f + 2 < md.faces.size(); f += 3) {
                const auto& v0 = md.vertices[md.faces[f]];
                const auto* p1 = md.vertices[md.faces[f + 1]].position;
                const auto* p2 = md.vertices[md.faces[f + 2]].position;
                const Vec3 g = cross({p1[0] - v0.position[0], p1[1] - v0.position[1], p1[2] - v0.position[2]}, {p2[0] - v0.position[0], p2[1] - v0.position[1], p2[2] - v0.position[2]});
                if (g[0] * v0.normal[0] + g[1] * v0.normal[1] + g[2] * v0.normal[2] < 0.f) ++away;
            }
            if (away * 6 > md.faces.size()) out.notes.push_back("skate 1 frames: " + asset + " mesh " + std::to_string(mi) + ": " + std::to_string(away) + " of " + std::to_string(md.faces.size() / 3) + " triangles face away from cross(T, B)");
        } else if (layout != Rx2Layout::skate1 && lm && lm->gpu_format() == 26 && lm->is_signed() && !lm->is_integer() &&
                   (shader == "environment.transparent" || shader == "environment.reflective_trans")) {
            // ==== the last effects ==== glass: transparentenvironment(_reflective)_defaultVS (Skate 3's and Skate 2's, one listing)
            // builds its normal as the frame meshes' is built above: TEXCOORD1.zw, z = sqrt(1 - x^2 - y^2) by TEXCOORD1.y's sign.
            // These meshes have no tangent: the normal alone, no frame.
            std::size_t away = 0, across = 0;
            for (std::size_t v = 0; v < count; ++v) {
                Vec3 n{float(short4(v, 2)) / 32767.f, float(short4(v, 3)) / 32767.f, 0.f};
                n[2] = std::sqrt(std::max(0.f, 1.f - n[0] * n[0] - n[1] * n[1])) * (short4(v, 1) > 0 ? 1.f : -1.f);
                const float l = norm(n);
                for (int k = 0; k < 3; ++k) md.vertices[v].normal[k] = l > 1e-12f ? n[std::size_t(k)] / l : 0.f;
            }
            // the check on the decode: the normal must look the way the triangles face (as the Skate 1 frames' check above)
            for (std::size_t f = 0; f + 2 < md.faces.size(); f += 3) {
                const auto& v0 = md.vertices[md.faces[f]];
                const auto* p1 = md.vertices[md.faces[f + 1]].position;
                const auto* p2 = md.vertices[md.faces[f + 2]].position;
                const Vec3 g = cross({p1[0] - v0.position[0], p1[1] - v0.position[1], p1[2] - v0.position[2]}, {p2[0] - v0.position[0], p2[1] - v0.position[1], p2[2] - v0.position[2]});
                const float along = g[0] * v0.normal[0] + g[1] * v0.normal[1] + g[2] * v0.normal[2];
                if (along < 0.f) ++away;
                if (std::abs(along) < 0.5f * norm(g)) ++across; // more than 60 degrees off either face direction
            }
            // (a pane modelled with both faces has half its triangles facing away: only a mesh that mostly does, or whose normals
            // lie across its faces, is a wrong decode)
            ++out.glass_meshes;
            if (away * 4 > md.faces.size() || across * 12 > md.faces.size()) {
                if (!out.glass_odd++) out.glass_first = asset + " mesh " + std::to_string(mi) + ": of " + std::to_string(md.faces.size() / 3) + " triangles " +
                                                        std::to_string(away) + " face away, " + std::to_string(across) + " lie across";
            }
        } else { // mdl_parser._compute_vertex_normals, then map_writer.normalise; zero frame
            std::vector<Vec3> sum(count, Vec3{});
            std::vector<Vec3> face_normal(md.faces.size() / 3);
            for (std::size_t f = 0; f < face_normal.size(); ++f) {
                const auto* p0 = md.vertices[md.faces[3 * f]].position;
                const auto* p1 = md.vertices[md.faces[3 * f + 1]].position;
                const auto* p2 = md.vertices[md.faces[3 * f + 2]].position;
                Vec3 n = cross({p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]}, {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]});
                const float l = norm(n);
                if (l > 1e-12f) for (auto& c : n) c /= l;
                face_normal[f] = n;
            }
            for (std::size_t corner = 0; corner < 3; ++corner) // np.add.at per corner column, faces in order
                for (std::size_t f = 0; f < face_normal.size(); ++f)
                    for (std::size_t k = 0; k < 3; ++k) sum[md.faces[3 * f + corner]][k] += face_normal[f][k];
            for (std::size_t v = 0; v < count; ++v) {
                Vec3 n = sum[v];
                const float l = norm(n);
                if (l > 1e-12f) for (auto& c : n) c /= l;
                n = normalise(n);
                for (int k = 0; k < 3; ++k) md.vertices[v].normal[k] = n[std::size_t(k)];
            }
        }
        // the material (map_writer constants; textures by name until assembly)
        std::map<std::string, std::string> roles; // channel -> texture name, sorted by role
        for (const char* channel : kChannels) {
            const std::string name = converter_material_texture(first_value(params, channel));
            if (!name.empty()) roles[channel] = name;
        }
        // ==== skate 2 world ==== a Skate 2 terrain's second layer (baseterrain / decalterrain i_diffuse2, the Rust port's
        // EnvironmentEffect::channels; viewer/src/retail_world.cpp apply_skate2_terrain): bound for Skate 2's own materials only, so a
        // Skate 3 district reads as before
        if (std::any_of(params.begin(), params.end(), [](const RetailParameter& p) { return p.name == kSkate2LightmapChannel; }))
        {
            if (const std::string name = converter_material_texture(first_value(params, "diffuse2")); !name.empty()) roles["diffuse2"] = name;
            // (and the second layer's i_specular2, which baseterrain's own pixel program samples: apply_skate2_programs)
            if (const std::string name = converter_material_texture(first_value(params, "specular2")); !name.empty()) roles["specular2"] = name;
            // ==== skate 1 programs ==== decalnormal.psh's decal normal map (sampler decal_n)
            if (const std::string name = converter_material_texture(first_value(params, "decal_n")); !name.empty()) roles["decal_n"] = name;
        }
        std::string albedo_value = first_value(params, "diffuse");
        if (albedo_value.empty()) albedo_value = first_value(params, "transparent");
        const std::string albedo = converter_material_texture(albedo_value);
        const auto s = lower(shader);
        std::uint32_t alpha = 0;
        if (s == "environment.reflective_trans" || s == "environment.transparent") alpha = 2;
        else if (!first_value(params, "transparent").empty() || s.find("alphatest") != std::string::npos || s == "animated.tree" || s == "tree.default") alpha = 1;
        // (map_writer reads "transparent" as present when the parameter exists at all)
        if (alpha == 0) for (const auto& p : params) if (p.name == "transparent") { alpha = 1; break; }
        // ==== skate 2 world ==== Skate 2's decal.default runs decalzbias (Rust environment_shading.rs; decalzbias.xml): SRCALPHA /
        // INVSRCALPHA blended over the drawn ground with alpha = diffuse.a, alpha test >= 16, depth bias; Skate 3's materials keep their rule.
        if (s == "decal.default" && std::any_of(params.begin(), params.end(), [](const RetailParameter& p) { return p.name == kSkate2LightmapChannel; }))
            alpha = 2;
        const bool light = lm && roles.contains("lightmap") && !shader.starts_with("water.") && !shader.starts_with("ocean.");
        std::string normal = roles.contains("normal") ? roles["normal"] : std::string();
        for (const char* x : kExcludedNormals) if (normal == x) normal.clear();
        SkateMaterial& m = md.material;
        m.name = asset + "_" + std::to_string(mi);
        m.flags = 1;
        m.friction = .82f;
        m.restitution = 0.f;
        m.colour = albedo == "0x0000119903e3870a" ? std::array<float, 3>{0.f, 0.f, 0.f} : std::array<float, 3>{.8f, .8f, .8f};
        m.roughness = .68f;
        m.emissive = 0.f;
        md.texture_names = {albedo, light ? roles["lightmap"] : std::string(), normal, {}, {}};
        const std::map<std::string, std::uint64_t>* refs = mesh.material_index && *mesh.material_index < arena.materials.size() ? &arena.materials[*mesh.material_index].texture_refs : nullptr;
        const auto guid_of = [&](std::string_view role) -> std::uint64_t {
            if (!refs) return 0;
            const auto it = refs->find(std::string(role));
            return it == refs->end() ? 0 : it->second;
        };
        md.texture_guids = {guid_of("diffuse") ? guid_of("diffuse") : guid_of("transparent"), light ? guid_of("lightmap") : 0, normal.empty() ? 0 : guid_of("normal")};
        m.indirect_strength = light ? .25f : 0.f;
        m.alpha_mode = alpha;
        m.alpha_cutoff = .5f;
        m.audio = 3; m.physics = 1; m.pattern = 0;
        m.depth_layer = alpha == 2 ? 3u : alpha == 1 ? 1u : 0u;
        m.host_animation_weights = animation_weights;
        m.host_decal2_uv = decal2_packed;
        if (!shader.empty()) {
            RetailMaterial r;
            r.guid = group ? groups[*group].guid : 0;
            r.handle = mesh.material_handle;
            r.group = group ? static_cast<std::int32_t>(*group) : -1;
            r.shader = shader;
            r.family = shader_family(shader);
            r.render_flags = render_flags(shader, alpha);
            for (const auto& [role, name] : roles) {
                RetailTextureBinding b;
                b.role = role;
                b.uv_set = (role == "lightmap" || role == "chromaticity" || role == "alpha") ? 1u : role == "decal" ? 2u : role == "decal2" ? 3u : 0u;
                b.clamp_u = b.clamp_v = role == "lightmap" || role == "chromaticity" || (role == "decal" && !shader.starts_with("environment.decal_tileable"));
                r.bindings.push_back(std::move(b));
                md.binding_names.push_back(name);
                md.binding_guids.push_back(guid_of(role));
            }
            r.parameters = params;
            // A mesh that binds a lightmap page without a TEXCOORD1 (University's entrance sign, POSITION + TEXCOORD0, the one such
            // mesh there): its base uv drew a strip of the page across the letters. The console draws those letters black (the user's
            // picture of the real game, 2026-12-17), as D3D's default (0, 0) for the absent element does here: an empty texel of the
            // page. HOST, the user's choice ("i think its meant to be white cause otherwise its hard to see keep it white"): it takes
            // no lightmap on a program either, as `light` above has it on the plain path. Only a mesh of the world stream: a model
            // read apart (asset 0: the far sea's plane is one such mesh) keeps what it had.
            if (!lm && asset_id != 0 && roles.contains("lightmap")) r.parameters.push_back({"__no_lightmap_uv", {"1"}});
            char provenance[256];
            std::snprintf(provenance, sizeof provenance,
                          "{\"asset_id\": \"%s\", \"mesh_index\": %zu, \"source_offsets\": {\"mesh_info\": %llu, \"vertex_buffer\": %llu, \"face_buffer\": %llu}}",
                          asset.c_str(), mi, static_cast<unsigned long long>(decl.offset), static_cast<unsigned long long>(mesh.vertices.data_offset),
                          static_cast<unsigned long long>(mesh.indices.data_offset));
            r.provenance_json = provenance;
            m.retail = std::move(r);
        }
        out.meshes.push_back(std::move(md));
    }
    return out;
}

// Skate 1 stores the cluster table pointer relative to the arena and omits
// each cluster's size. Normalize the header in memory for CE's collision decoder.
std::vector<std::uint8_t> skate1_clustered_mesh(std::span<const std::uint8_t> bytes, std::uint32_t arena_offset) {
    if (bytes.size() < 0x70) fail("Skate 1 collision mesh header is truncated");
    const auto size = be32(bytes, 0x4C);
    const auto table_ptr = be32(bytes, 0x34);
    const auto count = be32(bytes, 0x38);
    if (size != bytes.size() || table_ptr < arena_offset || !count)
        fail("invalid Skate 1 collision mesh header");
    const auto table = table_ptr - arena_offset;
    const std::uint64_t table_end = table + 4ull * count;
    if (table < 0x70 || table_end > size) fail("Skate 1 collision cluster table out of range");

    std::vector<std::uint8_t> mesh(bytes.begin(), bytes.end());
    const auto put32 = [&](std::size_t at, std::uint32_t v) {
        for (std::uint32_t i = 0; i < 4; ++i) mesh[at + i] = static_cast<std::uint8_t>(v >> (24 - i * 8));
    };
    put32(52, table);
    put32(56, be32(bytes, 0x48));
    mesh[60] = bytes[0x50];
    mesh[61] = bytes[0x51];
    mesh[62] = 2;
    mesh[63] = bytes[0x57];
    put32(64, count);
    put32(80, size);
    std::uint64_t previous_end = table_end;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto off = be32(bytes, table + 4ull * i);
        const auto end = i + 1 < count ? be32(bytes, table + 4ull * (i + 1)) : size;
        if (off < previous_end || end > size || end < off || end - off < 16 || end - off > 65535)
            fail("invalid Skate 1 collision cluster range");
        const auto length = end - off;
        mesh[off + 8] = static_cast<std::uint8_t>(length >> 8);
        mesh[off + 9] = static_cast<std::uint8_t>(length);
        mesh[off + 10] = bytes[off + 8];
        mesh[off + 12] = bytes[off + 10];
        previous_end = end;
    }
    return mesh;
}

// skate_it: a Skate It (Wii) arena: its ClusteredMesh header moved to Skate 3's places (skate_it_clustered_mesh) and 132-byte rail
// segments (research/SKATE_IT_WORLD.md 3).
SimOut process_sim(std::span<const std::uint8_t> data, std::uint64_t asset_id, std::vector<std::string>& notes, bool skate1 = false,
                   const std::set<std::uint32_t>* skip_collision = nullptr, bool skate_it = false) {
    SimOut out;
    const std::uint32_t segment = skate_it ? kSkateItRailSegmentBytes : 144; // ==== skate it world ====
    if (data.size() < 0x34 || std::memcmp(data.data() + 1, "RW4", 3) != 0) return out;
    const auto dict = dictionary(data);
    const std::string asset = hex_upper(asset_id);
    for (std::size_t di = 0; di < dict.size(); ++di) {
        const auto& d = dict[di];
        if (d.ptr > data.size() || d.size > data.size() - d.ptr) continue;
        if (d.type == 0x00080006u) {
            if (skip_collision && skip_collision->contains(static_cast<std::uint32_t>(di))) continue; // ==== skate 1 unlocks ====
            const auto bytes = data.subspan(d.ptr, d.size);
            if (skate1) out.collision.push_back(skate1_clustered_mesh(bytes, d.ptr));
            else if (skate_it) out.collision.push_back(skate_it_clustered_mesh(bytes)); // ==== skate it world ====
            else out.collision.emplace_back(bytes.begin(), bytes.end());
            continue;
        }
        if (d.type != 0x00EB0004u || d.size < 16) continue;
        // tSplineData (retail_grind_splines.decode_grind_splines; park_models.cpp)
        const std::span<const std::uint8_t> sec(data.data() + d.ptr, d.size);
        const std::uint32_t rails = be16(sec, 2), rail_table = be32(sec, 8), segment_table = be32(sec, 12);
        if (rail_table != 16 || segment_table != 16 + rails * 32) { notes.push_back(asset + " tSplineData " + std::to_string(di) + ": table layout"); continue; }
        for (std::uint32_t r = 0; r < rails; ++r) {
            const std::size_t at = rail_table + std::size_t(r) * 32;
            const std::uint32_t first = be32(sec, at + 20), last = be32(sec, at + 24);
            if (first < segment_table || last < first || (first - segment_table) % segment || (last - first) % segment || std::size_t(last) + segment > sec.size()) {
                notes.push_back(asset + " tSplineData " + std::to_string(di) + " rail " + std::to_string(r) + ": segment links");
                continue;
            }
            RailOut ro;
            ro.segments = (last - first) / segment + 1;
            ro.section_index = static_cast<std::uint32_t>(di);
            ro.section_offset = d.ptr;
            ro.rail_index = r;
            ro.spline_id = (std::uint64_t(be32(sec, at)) << 32) | be32(sec, at + 4);
            ro.type_signature = (std::uint64_t(be32(sec, at + 8)) << 32) | be32(sec, at + 12);
            ro.flags = be32(sec, at + 16);
            ro.trailing = be32(sec, at + 28);
            SkateRail& rail = ro.rail;
            rail.name = asset + "_" + std::to_string(di) + "_" + std::to_string(r);
            const auto le = [&](std::uint32_t w) { le32(rail.native, w); };
            le(be32(sec, at + 4)); le(be32(sec, at));
            le(be32(sec, at + 12)); le(be32(sec, at + 8));
            le(ro.flags); le(ro.trailing);
            le(ro.segments);
            for (std::uint32_t k = 0; k < ro.segments; ++k)
                for (std::uint32_t w = 0; w < 30; ++w) le(be32(sec, first + k * segment + w * 4));
            double start[3], end[3];
            for (std::size_t k = 0; k < 3; ++k) {
                start[k] = bef(sec, first + 48 + 4 * k);
                end[k] = 0.0 + double(bef(sec, last + 48 + 4 * k)) + double(bef(sec, last + 32 + 4 * k)) + double(bef(sec, last + 16 + 4 * k)) + double(bef(sec, last + 4 * k));
            }
            const double dx = start[0] - end[0], dy = start[1] - end[1], dz = start[2] - end[2];
            rail.closed = std::sqrt(dx * dx + dy * dy + dz * dz) <= 1.0e-3;
            out.rails.push_back(std::move(ro));
        }
    }
    return out;
}

// A small fixed pool: jobs pushed from the reading thread, run on `n` workers.
class Pool {
public:
    explicit Pool(unsigned n) { for (unsigned i = 0; i < std::max(1u, n); ++i) threads_.emplace_back([this] { run(); }); }
    ~Pool() { finish(); }
    void push(std::function<void()> job) {
        { std::lock_guard l(m_); q_.push_back(std::move(job)); }
        cv_.notify_one();
    }
    void finish() {
        { std::lock_guard l(m_); done_ = true; }
        cv_.notify_all();
        for (auto& t : threads_) if (t.joinable()) t.join();
        threads_.clear();
    }
private:
    void run() {
        for (;;) {
            std::function<void()> job;
            {
                std::unique_lock l(m_);
                cv_.wait(l, [&] { return done_ || !q_.empty(); });
                if (q_.empty()) return;
                job = std::move(q_.front());
                q_.pop_front();
            }
            job();
        }
    }
    std::vector<std::thread> threads_;
    std::deque<std::function<void()>> q_;
    std::mutex m_;
    std::condition_variable cv_;
    bool done_ = false;
};

} // namespace

std::string converter_material_texture(std::string_view value) {
    if (value.size() >= 18) {
        const std::string_view tail = value.substr(value.size() - 18);
        if (tail[0] == '0' && (tail[1] == 'x' || tail[1] == 'X') && std::all_of(tail.begin() + 2, tail.end(), is_hex)) return lower(tail);
    }
    const auto l = lower(value);
    if (l.starts_with("layerpage_") || l.starts_with("chromo_")) return symbolic_texture_id(value);
    return {};
}

std::string converter_texture_name(std::span<const std::uint8_t> asset, std::uint64_t asset_id, std::size_t index) {
    std::string base;
    { // the last 0x<16 hex>.Texture
        const std::string_view s(reinterpret_cast<const char*>(asset.data()), asset.size());
        for (std::size_t at = s.find(".Texture"); at != std::string_view::npos; at = s.find(".Texture", at + 1)) {
            if (at < 18) continue;
            const std::string_view id = s.substr(at - 18, 18);
            if (id[0] == '0' && (id[1] == 'x' || id[1] == 'X') && std::all_of(id.begin() + 2, id.end(), is_hex)) base = lower(id);
        }
    }
    if (base.empty()) {
        std::string sym = last_symbolic(asset, "layerpage_");
        if (sym.empty()) sym = last_symbolic(asset, "chromo_");
        if (!sym.empty()) base = symbolic_texture_id(sym);
    }
    if (base.empty()) {
        char t[32];
        std::snprintf(t, sizeof t, "asset_%016llx", static_cast<unsigned long long>(asset_id));
        base = t;
    }
    return index == 0 ? base : base + "_" + std::to_string(index);
}

// ==== skate 1 proxy world ==== one DIST_ProxyWorld mesh cut along Skate 1's 200 m collection grid (split_skate1_by_cell), each
// piece a copy of the mesh with that cell's triangles
static std::map<std::pair<int, int>, MeshOut> split_skate1_proxy_mesh(const MeshOut& mesh) {
    std::map<std::pair<int, int>, MeshOut> out;
    for (auto& [cell, piece] : split_skate1_by_cell(mesh.vertices, mesh.faces)) {
        MeshOut& p = out[cell];
        p.index = mesh.index;
        p.material = mesh.material;
        p.texture_names = mesh.texture_names;
        p.binding_names = mesh.binding_names;
        p.texture_guids = mesh.texture_guids;
        p.binding_guids = mesh.binding_guids;
        p.vertices = std::move(piece.vertices);
        p.faces = std::move(piece.faces);
    }
    return out;
}

// ==== skate it world ==== one Skate It material as the map takes it: no retail block (the Wii draws with TEV stages, no programs):
// albedo = the diffuse (else the `transparent` texture), indirect = the lightmap; alpha and cull from the class (below). The lightmap is
// lit through the level's colour table (load_skate_it_district, research/SKATE_IT_WORLD.md 5). The water's two textures (common.rg2) are
// set by load_skate_it_district too (host_skate_it_water); a video screen (jumbotron) shows "__video_screen", the frame before.
static ModelOut skate_it_model(std::span<const std::uint8_t> data, const std::set<std::uint32_t>& dmo_meshes,
                               std::map<std::string, std::size_t>& left_out) {
    ModelOut out;
    const auto name = [](std::uint64_t guid) { char b[24]; std::snprintf(b, sizeof b, "0x%016llx", static_cast<unsigned long long>(guid)); return std::string(b); };
    for (auto& mesh : read_skate_it_meshes(data, &out.notes)) {
        const auto& cls = mesh.material.material_class;
        if (dmo_meshes.contains(mesh.dict_index)) { ++left_out["dmo (player-placed objects)"]; continue; }
        if (!skate_it_class_drawn(cls)) { ++left_out[cls.empty() ? std::string("unresolved material") : cls]; continue; }
        MeshOut md;
        md.index = mesh.dict_index;
        md.vertices = std::move(mesh.vertices);
        md.faces = std::move(mesh.faces);
        SkateMaterial& m = md.material;
        m.name = mesh.material.name.empty() ? cls : mesh.material.name;
        const auto texture = [&](const char* role) -> std::uint64_t {
            const auto it = mesh.material.textures.find(role);
            return it == mesh.material.textures.end() ? 0 : it->second;
        };
        const std::uint64_t albedo = texture("diffuse") ? texture("diffuse") : texture("transparent");
        const std::uint64_t light = cls.find("lm") != std::string::npos ? texture("lightmap") : 0;
        if (albedo) { md.texture_names[0] = name(albedo); md.texture_guids[0] = albedo; }
        if (light) { md.texture_names[1] = name(light); md.texture_guids[1] = light; }
        // RECOVERED (tev.md "Water, jumbotron"): the jumbotron draws as `dif` with its diffuse slot pre-filled by the 640 x 480 EFB copy
        // of the main view (0x80280540 / 0x80369E04); waterfx / waterfx_lm: cull none, SRC_ALPHA / INV_SRC_ALPHA with alpha C0.a.
        if (cls == "jumbotron") { md.texture_names[0] = "__video_screen"; md.texture_guids[0] = 0; m.host_emissive = true; }
        const bool water = cls == "waterfx" || cls == "waterfx_lm";
        if (water) m.host_skate_it_water = ~0u; // (the ids: load_skate_it_district)
        // RECOVERED (main.dol draw functions, side-session notes skate-it/tev.md): *_bld = BlendMode(SRC_ALPHA, INV_SRC_ALPHA) without Z
        // writes, cull none; *_at* = AlphaCompare(GEQUAL 100), cull none; dif / dif_lm = SetCullMode(1): the screen-space clockwise
        // triangles removed, as Skate 1's culls_back; the sky cull none. The specular / environment / detail classes' cull is INFERRED to
        // be dif_lm's (their draw functions were not read for it).
        if (cls.find("_bld") != std::string::npos || cls == "dif_bld") m.alpha_mode = 2;
        else if (cls.find("_at") != std::string::npos) { m.alpha_mode = 1; m.alpha_cutoff = 100.f / 255.f; }
        else if (!cls.starts_with("skybox") && !water) m.skate2_culls_back = true;
        out.meshes.push_back(std::move(md));
    }
    return out;
}

static District load_district_impl(WorldArchive* world, const std::filesystem::path& skate1_data, const DistrictLoadOptions& options,
                                   const std::filesystem::path* skate_it_data = nullptr, std::string_view skate_it_stream = {}) {
    const auto began = Clock::now();
    District district;
    SkateMap& map = district.map;
    std::mutex mutex;
    std::unordered_map<std::uint64_t, ModelOut> models;
    std::unordered_map<std::uint64_t, TextureOut> textures;
    std::unordered_map<std::uint64_t, SimOut> sims;
    std::unordered_map<std::uint64_t, std::string> first_cell; // asset -> first cell file ("cSim_..._high.xsf")
    std::vector<std::string> errors;
    double read_ms = 0;
    std::vector<AtocRecord> skate1_records;
    const auto process = [&](std::span<const std::uint8_t> data, const AtocRecord& rec, bool sim, bool model, bool texture) {
        const auto layout = world ? Rx2Layout::retail : Rx2Layout::skate1;
        if (options.on_asset) options.on_asset(sim && !model ? "Sim" : "Pres", rec, data);
        // ==== skate 1 unlocks ==== this asset's objects of hidden env instances (a locked area's gates and doors)
        const auto hidden = layout == Rx2Layout::skate1 && options.skate1_hidden_instances && (sim || model)
                                ? skate1_hidden_objects(data, *options.skate1_hidden_instances) : Skate1Hidden{};
        if (hidden.instances) {
            std::lock_guard l(mutex);
            district.notes.push_back("skate 1 unlocks: asset " + hex_upper(rec.asset_id) + ": " + std::to_string(hidden.instances) + " locked-state instances left out (" +
                                     std::to_string(hidden.meshes.size()) + " meshes, " + std::to_string(hidden.collision.size()) + " collision meshes)");
        }
        if (sim) {
            std::vector<std::string> notes;
            auto r = process_sim(data, rec.asset_id, notes, layout == Rx2Layout::skate1, hidden.collision.empty() ? nullptr : &hidden.collision);
            std::lock_guard l(mutex);
            sims.emplace(rec.asset_id, std::move(r));
            district.notes.insert(district.notes.end(), notes.begin(), notes.end());
        }
        if (model) {
            auto r = process_model(data, rec.asset_id, true, layout, hidden.meshes.empty() ? nullptr : &hidden.meshes);
            std::lock_guard l(mutex);
            models.emplace(rec.asset_id, std::move(r));
        }
        if (texture) {
            TextureOut r;
            const Rx2Arena arena = parse_rx2(data, {}, layout);
            for (std::size_t ti = 0; ti < arena.textures.size(); ++ti) {
                const auto& t = arena.textures[ti];
                auto g = std::make_shared<GpuTexture>(extract_xenos_texture(data, t));
                if (options.flip_rows) flip_texture_rows(*g);
                r.dims.push_back({t.width, t.dimension == 3 ? t.height * 6 : t.height, t.dimension});
                r.textures.emplace_back(converter_texture_name(data, rec.asset_id, ti), std::move(g));
                r.guids.push_back(t.guid.value_or(0));
            }
            std::lock_guard l(mutex);
            textures.emplace(rec.asset_id, std::move(r));
        }
    };
    std::set<std::uint64_t> skate_it_dmo_splines; // ==== skate it world ==== the DMO objects' rail ids (their Sim copies are left out too)
    if (skate_it_data) { // ==== skate it world ==== (assets/skate_it_world.hpp) the Pres stream, then the Sim stream, each in CMAP order
        std::map<std::string, std::size_t> left_out;
        std::size_t dmo_instances = 0;
        std::map<std::uint64_t, std::vector<std::string>> cells;
        const auto pass = [&](std::string_view stream) {
            const bool pres = stream == "Pres";
            return visit_skate_it_stream(*skate_it_data, skate_it_stream, stream, [&](const AtocRecord& in, const std::string& cell, std::span<const std::uint8_t> bytes) {
                if (!is_skate_it_arena(bytes)) return;
                AtocRecord rec = in;
                rec.asset_type = pres ? kAtocModel : kAtocSimulation;
                if (options.on_asset) options.on_asset(stream, rec, bytes);
                skate1_records.push_back(rec);
                first_cell.emplace(rec.asset_id, cell);
                try {
                    const SkateItDmo dmo = skate_it_dmo_objects(bytes);
                    dmo_instances += dmo.instances;
                    if (options.collision) { // Pres arenas hold most of the collision (the models') and rails; Sim the rest
                        std::vector<std::string> notes;
                        auto s = process_sim(bytes, rec.asset_id, notes, false, dmo.collision.empty() ? nullptr : &dmo.collision, true);
                        std::erase_if(s.rails, [&](const RailOut& r) {
                            if (dmo.splines.contains(r.section_index)) { skate_it_dmo_splines.insert(r.spline_id); return true; }
                            return skate_it_dmo_splines.contains(r.spline_id);
                        });
                        district.notes.insert(district.notes.end(), notes.begin(), notes.end());
                        sims.emplace(rec.asset_id, std::move(s));
                    }
                    if (pres && options.models) models.emplace(rec.asset_id, skate_it_model(bytes, dmo.meshes, left_out));
                    if (pres && options.textures) {
                        TextureOut t;
                        for (auto& tex : read_skate_it_textures(bytes)) {
                            auto g = std::make_shared<GpuTexture>(std::move(tex.texture));
                            if (options.flip_rows) flip_texture_rows(*g);
                            char n[24];
                            std::snprintf(n, sizeof n, "0x%016llx", static_cast<unsigned long long>(tex.guid));
                            t.dims.push_back({g->width, g->height, 1});
                            t.textures.emplace_back(n, std::move(g));
                            t.guids.push_back(tex.guid);
                        }
                        textures.emplace(rec.asset_id, std::move(t));
                    }
                } catch (const std::exception& e) {
                    errors.push_back(hex_upper(rec.asset_id) + " (" + cell + "): " + e.what());
                }
            }, pres ? &cells : nullptr);
        };
        district.stats.pres_cells = pass("Pres");
        if (options.collision) district.stats.sim_cells = pass("Sim");
        for (auto& [id, list] : cells) district.asset_cells[id] = std::move(list);
        std::string summary = "skate it: " + std::to_string(dmo_instances) + " DMO instances (player-placed objects) left out";
        for (const auto& [cls, count] : left_out) summary += "; " + cls + " " + std::to_string(count) + " meshes not drawn";
        district.notes.push_back(summary);
    } else if (!world) {
        std::unordered_map<std::uint64_t, std::vector<std::string>> skate1_cells; // ==== skate 1 lods ==== every cell of each asset
        const auto result = visit_skate1_world(skate1_data, [&](const AtocRecord& rec, std::span<const std::uint8_t> bytes) {
            skate1_records.push_back(rec);
            const bool model = rec.asset_type == kAtocModel;
            // ==== skate 1 lods ==== a model only far ("_low") cells hold is drawn geometry only: its collision and rails would lie on
            // the near copy's (the far cells are read last, so a model any near cell holds was visited there first)
            const auto cells = options.skate1_far_cells ? skate1_cells.find(rec.asset_id) : skate1_cells.end();
            const bool far_only = model && cells != skate1_cells.end() && !cells->second.empty() &&
                                  std::all_of(cells->second.begin(), cells->second.end(), [](const std::string& c) { return c.ends_with("_low"); });
            const bool sim = options.collision && (rec.asset_type == kAtocSimulation || (model && !far_only));
            first_cell.emplace(rec.asset_id, "BAM.xsf");
            try {
                process(bytes, rec, sim, model && options.models, rec.asset_type == kAtocTexture && options.textures);
            } catch (const std::exception& e) {
                errors.push_back(hex_upper(rec.asset_id) + ": " + e.what());
            }
        }, options.skate1_far_cells, options.skate1_far_cells ? &skate1_cells : nullptr);
        if (options.skate1_far_cells) district.asset_cells = std::move(skate1_cells);
        // ==== skate 1 proxy world ==== the far city (research/SKATE1_WORLD.md "Far city"): with the BAM stream retail loads the loose
        // data\content/world/models/DIST_ProxyWorld.rx2 (gameload.cpp LooseAssetHelper; gamemodule.cpp mLoadProxyWorld) and draws it
        // beyond the stream focus tile's 5 x 5 block; its seven textures (proxyterrain, proxybuildings and five lightmaps) are in the
        // DIST_ProxyHulls stream. Each 200 m cell's piece (split_skate1_proxy_mesh) is an asset of its own whose one cell is
        // "c<x>_<z>_proxy": the viewer draws it while that cell is outside the block. Drawn geometry only (no collision, no rails).
        if (options.skate1_far_cells && options.models) try {
            if (options.textures)
                visit_skate1_world(skate1_data, [&](const AtocRecord& rec, std::span<const std::uint8_t> bytes) {
                    if (rec.asset_type != kAtocTexture || textures.contains(rec.asset_id)) return;
                    skate1_records.push_back(rec);
                    first_cell.emplace(rec.asset_id, "DIST_ProxyHulls.xsf");
                    process(bytes, rec, false, false, true);
                }, true, nullptr, "DIST_ProxyHulls");
            const auto path = skate1_data / "content" / "world" / "models" / "DIST_ProxyWorld.rx2";
            std::vector<std::uint8_t> bytes;
            {
                skate3::io::ifstream in(path, std::ios::binary);
                if (!in) fail("no " + path.string());
                bytes.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            }
            const ModelOut proxy = process_model(bytes, skate1_rw_hash64("DIST_ProxyWorld"), true, Rx2Layout::skate1);
            std::map<std::pair<int, int>, ModelOut> cells;
            for (const auto& mesh : proxy.meshes)
                for (auto& [ij, piece] : split_skate1_proxy_mesh(mesh)) cells[ij].meshes.push_back(std::move(piece));
            std::size_t triangles = 0;
            for (auto& [ij, model] : cells) {
                const std::string name = "c" + std::to_string(ij.first * 200 + 100) + "_" + std::to_string(ij.second * 200 + 100) + "_proxy";
                AtocRecord rec;
                rec.asset_id = skate1_rw_hash64("DIST_ProxyWorld|" + name);
                rec.asset_type = kAtocModel;
                for (const auto& m : model.meshes) triangles += m.faces.size() / 3;
                skate1_records.push_back(rec);
                first_cell.emplace(rec.asset_id, "DIST_ProxyWorld.rx2");
                district.asset_cells[rec.asset_id] = {name};
                models.emplace(rec.asset_id, std::move(model));
            }
            district.skate1_proxy = {proxy.meshes.size(), cells.size(), triangles};
        } catch (const std::exception& e) {
            district.notes.push_back(std::string("skate 1 proxy world not read: ") + e.what());
        }
        district.stats.pres_cells = result.cells;
        district.stats.bytes_read = result.bytes_read;
    } else {
        Pool pool(options.workers);
        const auto pass = [&](WorldArchive& world, const char* stream) -> std::size_t { // ==== skate 2 world ==== any of the streams
            const AtocTable& table = world.table(stream);
            std::unordered_map<std::uint64_t, const AtocRecord*> records;
            for (const auto& r : table.records) records.emplace(r.asset_id, &r);
            auto cells = world.cells(stream);
            std::stable_sort(cells.begin(), cells.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); }); // sorted(Path.glob) on Windows
            std::unordered_set<std::uint64_t> seen;
            for (const auto& cell : cells) {
                const auto t0 = Clock::now();
                auto bytes = std::make_shared<const std::vector<std::uint8_t>>(world.read_cell_file(cell));
                read_ms += ms_since(t0);
                district.stats.bytes_read += bytes->size();
                const SfilCell sfil = parse_sfil(*bytes);
                if (sfil.table_id != table.table_id) fail("cell " + cell + " belongs to another table");
                for (const auto& e : sfil.entries) {
                    if (std::string_view(stream) == "Pres") district.asset_cells[e.asset_id].push_back(cell + ".xsf");
                    if (!seen.insert(e.asset_id).second) continue;
                    const auto rec = records.find(e.asset_id);
                    if (rec == records.end()) fail("asset missing from the ATOC in " + cell);
                    first_cell.emplace(e.asset_id, cell + ".xsf");
                    const std::uint32_t type = rec->second->asset_type, total = rec->second->total_size;
                    const bool sim = std::string(stream) == "Sim";
                    const bool hook = static_cast<bool>(options.on_asset);
                    const bool model = type == kAtocModel && options.models, texture = type == kAtocTexture && options.textures;
                    if (!sim && !model && !texture && !hook) continue;
                    pool.push([&, bytes, e, total, sim, model, texture, rec = rec->second] {
                        try {
                            const auto data = decode_sfil_asset(*bytes, e, total);
                            process(data, *rec, sim, !sim && model, !sim && texture);
                        } catch (const std::exception& ex) {
                            std::lock_guard l(mutex);
                            errors.push_back(hex_upper(e.asset_id) + ": " + ex.what());
                        }
                    });
                }
            }
            return cells.size();
        };
        district.stats.pres_cells = pass(*world, "Pres");
        if (options.collision) district.stats.sim_cells = pass(*world, "Sim");
        for (WorldArchive* extra : options.extra_streams) { // ==== skate 2 world ==== the dynamic hulls
            pass(*extra, "Pres");
            if (options.collision) pass(*extra, "Sim");
        }
        pool.finish();
    }
    district.stats.read_ms = read_ms;
    district.stats.decode_ms = ms_since(began) - read_ms;
    if (!errors.empty()) fail(std::to_string(errors.size()) + " assets failed, first: " + errors.front());

    const auto assemble_began = Clock::now();
    // ==== skate 2 world ==== the records of a stream across the main stream and the extra streams, in that order
    const auto records_of = [&](const char* stream) {
        std::vector<const AtocRecord*> out;
        if (!world) {
            const bool sim = std::string_view(stream) == "Sim";
            for (const auto& r : skate1_records)
                if (!sim || r.asset_type != kAtocTexture) out.push_back(&r);
            return out;
        }
        for (const auto& r : world->table(stream).records) out.push_back(&r);
        for (WorldArchive* extra : options.extra_streams)
            for (const auto& r : extra->table(stream).records) out.push_back(&r);
        return out;
    };
    const auto pres_records = records_of("Pres");
    // textures: every name (the larger copy of a duplicated name), sorted; one-based ids
    std::map<std::string, std::pair<std::shared_ptr<const GpuTexture>, std::array<std::uint32_t, 3>>> named;
    for (const auto* rp : pres_records) {
        const auto& r = *rp;
        const auto it = textures.find(r.asset_id);
        if (it == textures.end()) continue;
        for (std::size_t k = 0; k < it->second.textures.size(); ++k) {
            const auto& [name, g] = it->second.textures[k];
            const auto& dims = it->second.dims[k];
            auto found = named.find(name);
            if (found == named.end() || std::uint64_t(dims[0]) * dims[1] > std::uint64_t(found->second.second[0]) * found->second.second[1]) named[name] = {g, dims};
        }
    }
    std::unordered_map<std::string, std::uint32_t> texture_id;
    std::unordered_map<std::uint64_t, std::string> guid_name; // a texture's reference GUID -> its name (the first)
    for (const auto* rp : pres_records)
        if (const auto it = textures.find(rp->asset_id); it != textures.end())
            for (std::size_t k = 0; k < it->second.guids.size(); ++k)
                if (it->second.guids[k]) guid_name.try_emplace(it->second.guids[k], it->second.textures[k].first);
    for (auto& [name, entry] : named) {
        SkateTexture t;
        t.name = name;
        t.width = entry.second[0];
        t.height = entry.second[1];
        t.colour_space = 1;
        t.original = entry.first;
        map.textures.push_back(std::move(t));
        texture_id[name] = static_cast<std::uint32_t>(map.textures.size());
        district.textures[name] = entry.first;
    }
    const auto tex = [&](const std::string& name, std::uint64_t guid, const std::string& where) -> std::uint32_t {
        if (name.empty() && !guid) return 0;
        if (const auto it = texture_id.find(name); it != texture_id.end()) return it->second;
        if (name == "__video_screen") { // ==== skate it world ==== the renderer refills it each frame (vk_renderer.cpp record_video_screen)
            SkateTexture t;
            t.name = name;
            t.width = 640; // the jumbotron's EFB copy size (RECOVERED)
            t.height = 480;
            t.rgba.assign(640u * 480u * 4u, 0);
            map.textures.push_back(std::move(t));
            return texture_id[name] = static_cast<std::uint32_t>(map.textures.size());
        }
        if (const auto g = guid ? guid_name.find(guid) : guid_name.end(); g != guid_name.end()) // by the material's texture reference
            if (const auto it = texture_id.find(g->second); it != texture_id.end()) return it->second;
        if (name.empty()) return 0;
        if (options.shared_textures) // a texture another stream holds (the proxy world's trees use the district's): shared, appended
            if (const auto s = options.shared_textures->find(name); s != options.shared_textures->end() && s->second) {
                SkateTexture t;
                t.name = name;
                t.width = s->second->width;
                t.height = s->second->faces == 6 ? s->second->height * 6 : s->second->height;
                t.colour_space = 1;
                t.original = s->second;
                map.textures.push_back(std::move(t));
                district.textures[name] = s->second;
                return texture_id[name] = static_cast<std::uint32_t>(map.textures.size());
            }
        district.notes.push_back(where + ": texture " + name + " is not in the district");
        return 0;
    };
    // geometry and materials: models in ATOC order, meshes in order
    map.version = 14;
    std::string label = world ? world->district() : skate_it_data ? std::string(skate_it_stream) : "SanVanelonaSkate1";
    for (const char* p : {"DIST_", "Dist_"}) if (label.starts_with(p)) { label = label.substr(5); break; }
    map.name = label;
    map.environment.assign(std::begin(kEnvironment), std::end(kEnvironment));
    std::size_t glass_meshes = 0, glass_odd = 0; // ==== the last effects ==== the glass normals' check (one note a district, below)
    std::string glass_first;
    for (const auto* rp : pres_records) {
        const auto& r = *rp;
        if (r.asset_type != kAtocModel) continue;
        auto it = models.find(r.asset_id);
        if (it == models.end()) continue;
        ++district.stats.models;
        district.notes.insert(district.notes.end(), it->second.notes.begin(), it->second.notes.end());
        glass_meshes += it->second.glass_meshes;
        if (it->second.glass_odd && !glass_odd) glass_first = it->second.glass_first;
        glass_odd += it->second.glass_odd;
        for (auto& md : it->second.meshes) {
            const auto material_id = static_cast<std::uint32_t>(map.materials.size() + 1);
            SkateMaterial m = std::move(md.material);
            for (std::size_t k = 0; k < 3; ++k) m.textures[k] = tex(md.texture_names[k], md.texture_guids[k], m.name);
            if (m.retail) {
                for (std::size_t b = 0; b < m.retail->bindings.size(); ++b) m.retail->bindings[b].texture = tex(md.binding_names[b], md.binding_guids[b], m.name);
                m.retail_definition = retail_bytes(*m.retail);
            }
            map.materials.push_back(std::move(m));
            district.sources.push_back({r.asset_id, md.index, first_cell[r.asset_id]});
            const auto base = static_cast<std::uint32_t>(map.geometry.vertices.size());
            for (auto& v : md.vertices) { v.material = material_id; map.geometry.vertices.push_back(v); }
            for (const auto i : md.faces) map.geometry.indices.push_back(base + i);
            ++district.stats.meshes;
        }
        models.erase(it);
    }
    if (glass_odd) district.notes.push_back("glass normals: " + std::to_string(glass_odd) + " of " + std::to_string(glass_meshes) +
                                            " glass meshes store normals that mostly face away from or lie across their triangles (first: " + glass_first + ")");
    map.frames_applied = options.models;
    if (!options.collision) {
        district.stats.textures = map.textures.size();
        district.stats.assemble_ms = ms_since(assemble_began);
        district.stats.total_ms = ms_since(began);
        return district;
    }
    // collision: Sim ClusteredMeshes sorted by (first cell file, case-folded; asset id), named "<cell>#<i>" (RWCMSET1)
    {
        std::vector<std::uint64_t> ids;
        for (const auto& [id, s] : sims) if (!s.collision.empty()) ids.push_back(id);
        std::sort(ids.begin(), ids.end(), [&](std::uint64_t a, std::uint64_t b) {
            const auto ca = lower(first_cell[a]), cb = lower(first_cell[b]);
            return ca != cb ? ca < cb : hex_upper(a) < hex_upper(b);
        });
        SkateExtension rwcm;
        rwcm.tag = {'R', 'W', 'C', 'M'};
        rwcm.schema = 1;
        auto& p = rwcm.payload;
        p.insert(p.end(), {'R', 'W', 'C', 'M', 'S', 'E', 'T', '1'});
        std::uint32_t count = 0;
        for (const auto id : ids) count += static_cast<std::uint32_t>(sims[id].collision.size());
        le32(p, count);
        for (const auto id : ids) {
            const auto& s = sims[id];
            for (std::size_t k = 0; k < s.collision.size(); ++k) {
                le_string(p, first_cell[id] + "#" + std::to_string(k));
                le32(p, static_cast<std::uint32_t>(s.collision[k].size()));
                p.insert(p.end(), s.collision[k].begin(), s.collision[k].end());
            }
        }
        district.stats.collision_meshes = count;
        map.extensions.push_back(std::move(rwcm));
    }
    // rails: Sim assets in ATOC order, sections in order; WMET = the provenance the grind provider checks (grind_world.cpp from_map)
    {
        std::string json = "{\"grind_coordinate_policy\":{\"mode\":\"world_space\"},\"grind_splines\":[";
        bool firstrec = true;
        // ==== skate it world ==== a Skate It rail is stored in several assets and in both streams (Barcelona: 485 rail records, 80
        // splines); the same spline id with the same segments is one rail
        std::set<std::pair<std::uint64_t, std::vector<std::uint8_t>>> skate_it_rails;
        for (const auto* rp : records_of("Sim")) {
            const auto& r = *rp;
            auto it = sims.find(r.asset_id);
            if (it == sims.end()) continue;
            for (auto& ro : it->second.rails) {
                if (skate_it_data && !skate_it_rails.emplace(ro.spline_id, ro.rail.native).second) continue;
                char rec[512];
                std::snprintf(rec, sizeof rec,
                              "%s{\"stream_file\":\"%s\",\"asset_id\":\"%s\",\"section_index\":%u,\"section_offset\":%u,\"rail_index\":%u,\"spline_id\":\"0x%016llX\","
                              "\"type_signature\":\"0x%016llX\",\"flags\":%u,\"trailing_word\":%u,\"closed\":%s,\"segment_count\":%u}",
                              firstrec ? "" : ",", first_cell[r.asset_id].c_str(), hex_upper(r.asset_id).c_str(), ro.section_index, ro.section_offset, ro.rail_index,
                              static_cast<unsigned long long>(ro.spline_id), static_cast<unsigned long long>(ro.type_signature), ro.flags, ro.trailing,
                              ro.rail.closed ? "true" : "false", ro.segments);
                json += rec;
                firstrec = false;
                map.rails.push_back(std::move(ro.rail));
            }
        }
        json += "]}";
        SkateExtension wmet;
        wmet.tag = {'W', 'M', 'E', 'T'};
        wmet.schema = 1;
        wmet.payload.assign(json.begin(), json.end());
        map.extensions.push_back(std::move(wmet));
        district.stats.rails = map.rails.size();
    }
    district.stats.textures = map.textures.size();
    district.stats.assemble_ms = ms_since(assemble_began);
    district.stats.total_ms = ms_since(began);
    return district;
}

District load_district(WorldArchive& world, const DistrictLoadOptions& options) {
    return load_district_impl(&world, {}, options);
}

District load_skate_it_district(const std::filesystem::path& data_dir, std::string_view stream, const DistrictLoadOptions& options) {
    District district = load_district_impl(nullptr, {}, options, &data_dir, stream); // ==== skate it world ====
    // ==== skate it world ==== the level's lightmap colour table, GX map7 (research/SKATE_IT_WORLD.md 5): one 512 x 1 RGBA8 texture
    // (the game's four rows are equal), named by every material that has a lightmap (SkateMaterial::host_lightmap_ramp)
    if (options.models) try {
        if (const auto lut = read_skate_it_lightmap_lut(data_dir, stream)) {
            SkateTexture t;
            t.name = "__skate_it_lightmap_table";
            t.width = 512;
            t.height = 1;
            t.colour_space = 0;
            for (const auto texel : lut->texels())
                for (const unsigned shift : {24u, 16u, 8u, 0u}) t.rgba.push_back(static_cast<std::uint8_t>(texel >> shift));
            district.map.textures.push_back(std::move(t));
            const auto id = static_cast<std::uint32_t>(district.map.textures.size());
            std::size_t lit = 0;
            for (auto& m : district.map.materials)
                if (!m.retail && m.textures[1]) { m.host_lightmap_ramp = id; ++lit; }
            char line[320];
            std::snprintf(line, sizeof line, "skate it lighting: %zu materials lit through collection %s's table (B %.3f %.3f %.3f, C %.3f %.3f %.3f, D %.3f %.3f %.3f, level %.3f)",
                          lit, lut->collection.c_str(), lut->b[0], lut->b[1], lut->b[2], lut->c[0], lut->c[1], lut->c[2], lut->d[0], lut->d[1], lut->d[2], lut->level);
            district.notes.push_back(line);
        } else district.notes.push_back("skate it lighting: no lightmap colour table in db/skater.vlt: the lightmap drawn as it is");
    } catch (const std::exception& e) {
        district.notes.push_back(std::string("skate it lighting: the lightmap colour table did not read: ") + e.what());
    }
    // ==== skate it world ==== the water (waterfx / waterfx_lm): common.rg2's water.Texture (GX map1) and water_light1.Texture (map0), and
    // the level's water inputs in the colour table's second row. Without them the water is left out (its material has nothing to draw).
    if (options.models && std::any_of(district.map.materials.begin(), district.map.materials.end(), [](const SkateMaterial& m) { return m.host_skate_it_water; })) {
        std::uint32_t table = 0, ids[2] = {};
        for (std::size_t t = 0; t < district.map.textures.size(); ++t) if (district.map.textures[t].name == "__skate_it_lightmap_table") table = static_cast<std::uint32_t>(t + 1);
        std::string problem;
        try {
            const auto lut = read_skate_it_lightmap_lut(data_dir, stream);
            if (!table || !lut || !lut->water) problem = "no water inputs in the level's collection";
            const char* names[2] = {"water.Texture", "water_light1.Texture"};
            for (int k = 0; k < 2 && problem.empty(); ++k) {
                auto g = read_skate_it_common_texture(data_dir, names[k]);
                if (!g) { problem = std::string("content/textures/common.rg2 has no ") + names[k]; break; }
                if (options.flip_rows) flip_texture_rows(*g);
                SkateTexture t;
                t.name = std::string("skate_it_") + names[k];
                t.width = g->width;
                t.height = g->height;
                t.colour_space = 1;
                t.original = std::make_shared<GpuTexture>(std::move(*g));
                district.map.textures.push_back(std::move(t));
                ids[k] = static_cast<std::uint32_t>(district.map.textures.size());
            }
            if (problem.empty()) {
                auto& rgba = district.map.textures[table - 1].rgba; // the second row: the water inputs (SkateItLightmapLut::water_texels)
                district.map.textures[table - 1].height = 2;
                for (const auto texel : lut->water_texels())
                    for (const unsigned shift : {24u, 16u, 8u, 0u}) rgba.push_back(static_cast<std::uint8_t>(texel >> shift));
                const auto& w = *lut->water;
                char line[320];
                std::snprintf(line, sizeof line, "skate it water: C0 %.3f %.3f %.3f C1 %.3f %.3f %.3f C2 %.3f %.3f %.3f, s %.3f, k %.1f / %.1f (collection %s)",
                              w.c0[0], w.c0[1], w.c0[2], w.c1[0], w.c1[1], w.c1[2], w.c2[0], w.c2[1], w.c2[2], w.s, w.k1, w.k2, w.collection.c_str());
                district.notes.push_back(line);
            }
        } catch (const std::exception& e) {
            problem = e.what();
        }
        std::size_t water = 0;
        for (auto& m : district.map.materials) {
            if (!m.host_skate_it_water) continue;
            ++water;
            if (!problem.empty()) { m.host_skate_it_water = 0; m.textures = {}; m.alpha_mode = 1; m.alpha_cutoff = 2.f; continue; } // (cut whole)
            m.textures[0] = ids[0];
            m.host_skate_it_water = ids[1];
            m.host_lightmap_ramp = table;
        }
        district.notes.push_back(problem.empty() ? "skate it water: " + std::to_string(water) + " materials drawn by the waterfx stages"
                                                 : "skate it water: left out (" + problem + ")");
    }
    return district;
}

District load_skate1_district(const std::filesystem::path& data_dir, const DistrictLoadOptions& options) {
    // ==== skate 1 unlocks ==== every area open (user 2026-12-05: "skate 1 ... have all the areas unlocked on the map"): the locked-state
    // env instances of every unlockable location (the Mega Park's gates, the doors of Regs's skatepark ...) are left out
    DistrictLoadOptions opened = options;
    std::vector<std::string> unlock_names;
    std::size_t locked = 0;
    if (!opened.skate1_hidden_instances)
        try {
            const auto ids = read_skate1_locked_instances(data_dir, &unlock_names);
            locked = ids.size();
            opened.skate1_hidden_instances = std::make_shared<const std::unordered_set<std::uint64_t>>(ids.begin(), ids.end());
        } catch (const std::exception&) {}
    District district = load_district_impl(nullptr, data_dir, opened);
    if (!unlock_names.empty()) {
        std::string list;
        for (const auto& n : unlock_names) list += (list.empty() ? "" : ", ") + n;
        district.notes.push_back("skate 1 unlocks: " + std::to_string(unlock_names.size()) + " unlockable locations open (" + list + "), " + std::to_string(locked) +
                                 " locked-state instances");
    }
    // ==== skate 1 world ==== what Skate 1's attribute database says about the materials (skate1_world.hpp Skate1MaterialRule): the
    // scrolling signs get their speed as `__skate1_uv_scroll` (u, v per second: viewer/src/retail_world.cpp puts it in the world bank
    // for map.vert's UV scroll), the overlay decals `__skate1_decal` and the blended pass (renderer/src/visual_map.cpp: Skate 2's
    // decal treatment, the pull toward the eye). The scroll user 2026-11-29: "pretty sure these move tho"; the decals: the Library's
    // banners z-fought with the wall they lie on.
    try {
        std::vector<std::string> shaders;
        for (const auto& m : district.map.materials)
            if (m.retail && std::find(shaders.begin(), shaders.end(), m.retail->shader) == shaders.end()) shaders.push_back(m.retail->shader);
        std::optional<Skate1LightmapRamp> ramp;
        const auto rules = read_skate1_material_rules(data_dir, shaders, &ramp);
        std::size_t scrolling = 0, decals = 0, culled = 0, two_sided = 0, cull_unknown = 0, ramped = 0, decal_wraps = 0;
        // ==== skate 1 lighting ==== (research/SKATE1_WORLD.md "Lighting") Skate 1 lights a lightmapped surface with
        // lightmapLUTTexture(lm_val) x diffuse_scale (common_lighting.h GetLightMap): the ramp of RenderMan::Update_LightmapLUTTexture as a
        // 32 x 1 texture, its alpha = diffuse_scale / 4 (the ramp's own alpha is 255 and unused: GetLightMap overwrites lm_col.a). One
        // texture per diffuse_scale value (1.7 nearly everywhere); the materials name theirs in `__skate1_ramp` (renderer/src/visual_map.cpp,
        // renderer/shaders/map.frag). User 2026-12-01: the Community Centre washed out to white with the Skate 2 stand-in (selected x 2.12).
        std::map<std::uint32_t, std::uint32_t> ramp_textures; // diffuse_scale / 4 in 1/255 -> texture id
        const auto ramp_texture = [&](float diffuse_scale) -> std::uint32_t {
            if (!ramp) return 0;
            const auto alpha = static_cast<std::uint32_t>(std::clamp(std::lround(diffuse_scale / 4.f * 255.f), 0L, 255L));
            if (const auto it = ramp_textures.find(alpha); it != ramp_textures.end()) return it->second;
            SkateTexture t;
            t.name = "__skate1_lightmap_ramp_" + std::to_string(alpha);
            t.width = 32;
            t.height = 1;
            t.colour_space = 0;
            for (const auto texel : ramp->texels())
                for (const std::uint32_t c : {texel >> 16 & 0xFFu, texel >> 8 & 0xFFu, texel & 0xFFu, alpha}) t.rgba.push_back(static_cast<std::uint8_t>(c));
            district.map.textures.push_back(std::move(t));
            return ramp_textures[alpha] = static_cast<std::uint32_t>(district.map.textures.size());
        };
        std::map<std::string, std::size_t> effects; // ==== skate 1 programs ==== the census (logged below)
        for (auto& m : district.map.materials) {
            if (!m.retail) continue;
            const auto rule = std::find_if(rules.begin(), rules.end(), [&](const auto& r) { return r.first == m.retail->shader; });
            if (rule == rules.end()) { ++cull_unknown; continue; }
            // ==== skate 1 programs ==== the effect (its pixel program's stem: research/SHADER_LEAN.md 18), for the viewer's bank rows
            if (!rule->second.effect.empty()) {
                m.retail->parameters.push_back({"__skate1_effect", {rule->second.effect}});
                ++effects[rule->second.effect];
            }
            if (rule->second.diffuse_scale[0] > 0.f && std::any_of(m.retail->parameters.begin(), m.retail->parameters.end(), [](const auto& q) { return q.name == "__skate1_lightmap"; }))
                if (const auto id = ramp_texture(rule->second.diffuse_scale[0])) {
                    m.retail->parameters.push_back({"__skate1_ramp", {std::to_string(id)}});
                    ++ramped;
                }
            // ==== skate 1 decal ==== the effect's decal sampler wraps (Skate1MaterialRule::decal_wrap): no clamp (map.frag FLAG_DECAL_CLAMP)
            if (rule->second.decal_wrap) {
                m.retail->parameters.push_back({"__skate1_decal_wrap", {"1"}});
                ++decal_wraps;
            }
            // ==== skate 1 cull ==== the effect's rasterizer state (Skate1MaterialRule::cull): "cw" = the port's culls_back
            // (renderer/src/visual_map.cpp), "none" two-sided; "ccw" (no world effect has it) and unknown stay two-sided.
            switch (rule->second.cull) {
            case Skate1MaterialRule::Cull::clockwise: m.retail->parameters.push_back({"__skate1_cull", {"cw"}}); ++culled; break;
            case Skate1MaterialRule::Cull::none: m.retail->parameters.push_back({"__skate1_cull", {"none"}}); ++two_sided; break;
            case Skate1MaterialRule::Cull::counter_clockwise: m.retail->parameters.push_back({"__skate1_cull", {"ccw"}}); ++two_sided; break;
            default: ++cull_unknown; break;
            }
            if (rule->second.uv_speed[0] != 0.f || rule->second.uv_speed[1] != 0.f) {
                m.retail->parameters.push_back({"__skate1_uv_scroll", {python_repr(double(rule->second.uv_speed[0])), python_repr(double(rule->second.uv_speed[1]))}});
                ++scrolling;
            }
            if (rule->second.decal) {
                m.retail->parameters.push_back({"__skate1_decal", {"1"}});
                m.alpha_mode = 2;
                m.depth_layer = 3u;
                m.retail->render_flags = (m.retail->render_flags & ~3u) | 2u;
                ++decals;
            }
            m.retail_definition = retail_bytes(*m.retail);
        }
        std::string note = "Skate 1 material rules (db/skater.vlt, big/render.big effects): " + std::to_string(scrolling) + " scrolling, " +
                           std::to_string(decals) + " overlay decal materials, cull " + std::to_string(culled) + " back-face culled / " +
                           std::to_string(two_sided) + " two-sided / " + std::to_string(cull_unknown) + " unknown (two-sided); " +
                           std::to_string(decal_wraps) + " wrapped-decal materials; lightmap ramp " +
                           (ramp ? "low " + std::to_string(ramp->low_level) + " med " + std::to_string(ramp->med_level) + ", " + std::to_string(ramped) +
                                       " materials in " + std::to_string(ramp_textures.size()) + " ramp texture(s);"
                                 : std::string("not in the database (the Skate 2 stand-in);"));
        for (const auto& [shader, rule] : rules)
            if (rule.decal || rule.uv_speed[0] != 0.f || rule.uv_speed[1] != 0.f)
                note += " " + shader + (rule.decal ? " decal" : "") +
                        (rule.uv_speed[0] != 0.f || rule.uv_speed[1] != 0.f ? " scroll " + python_repr(double(rule.uv_speed[0])) + "," + python_repr(double(rule.uv_speed[1])) : std::string());
        district.notes.push_back(std::move(note));
        std::string census = "SKATE1_EFFECTS"; // ==== skate 1 programs ==== materials by effect
        for (const auto& [effect, count] : effects) census += ' ' + effect + ' ' + std::to_string(count);
        district.notes.push_back(std::move(census));
    } catch (const std::exception& e) {
        district.notes.push_back(std::string("Skate 1 material rules unavailable: ") + e.what());
    }
    return district;
}

std::optional<District> load_proxy_district(const std::filesystem::path& data_dir, std::string_view district_stem, const District* full, unsigned workers,
                                            std::function<void(std::string_view, const AtocRecord&, std::span<const std::uint8_t>)> on_asset,
                                            AtocTable* pres_table) {
    std::string stem(district_stem);
    if (lower(stem).starts_with("dist_")) stem = stem.substr(5);
    std::error_code ec;
    std::filesystem::path archive;
    for (skate3::io::directory_iterator it(data_dir / "content", ec), end; !ec && it != end; it.increment(ec)) // the file's own case (proxyDowntown)
        if (lower(it->path().filename().string()) == lower("proxy" + stem + "_100_Proxy.big")) { archive = data_dir / "content" / it->path().filename(); break; }
    if (archive.empty()) return std::nullopt;
    const std::string folder = archive.stem().string().substr(5); // <D>_100_Proxy as the archive spells it
    WorldArchive world(WorldStreamLocation{archive, folder});
    DistrictLoadOptions o;
    o.workers = workers;
    o.collision = false;
    if (full) o.shared_textures = &full->textures;
    o.on_asset = std::move(on_asset);
    auto district = load_district(world, o);
    if (pres_table) *pres_table = world.table("Pres");
    return district;
}

std::optional<District> load_proxy_district(const ProxyWorldRow& row, const std::filesystem::path& data_dir, const std::vector<std::filesystem::path>& packs,
                                            const District* full, unsigned workers,
                                            std::function<void(std::string_view, const AtocRecord&, std::span<const std::uint8_t>)> on_asset,
                                            AtocTable* pres_table) {
    if (row.stream.empty()) return std::nullopt;
    std::unique_ptr<WorldArchive> world;
    if (!row.archive_name.empty()) { // sub_828A1058: mount "<archive_dir>/<archive_name>" (game:\data\... = the data folder)
        std::string dir = row.archive_dir;
        for (auto& c : dir) if (c == '\\') c = '/';
        if (lower(dir).starts_with("data/")) dir = dir.substr(5);
        else if (lower(dir) == "data") dir.clear();
        const std::filesystem::path folder = dir.empty() ? data_dir : data_dir / dir;
        std::error_code ec;
        std::filesystem::path archive;
        for (skate3::io::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) // the file's own case (proxyDowntown)
            if (lower(it->path().filename().string()) == lower(row.archive_name)) { archive = folder / it->path().filename(); break; }
        if (archive.empty()) return std::nullopt;
        world = std::make_unique<WorldArchive>(WorldStreamLocation{archive, row.stream});
    } else { // the stream in an archive already mounted: the world's packs
        for (const auto& pack : packs) {
            try { world = std::make_unique<WorldArchive>(WorldStreamLocation{pack, row.stream}); break; }
            catch (const std::exception&) {}
        }
        if (!world) return std::nullopt;
    }
    DistrictLoadOptions o;
    o.workers = workers;
    o.collision = false;
    if (full) o.shared_textures = &full->textures;
    o.on_asset = std::move(on_asset);
    auto district = load_district(*world, o);
    if (pres_table) *pres_table = world->table("Pres");
    return district;
}

std::optional<DistrictStart> resolve_district_start(const AttribDatabase& db, const std::filesystem::path& data_dir, std::string_view stream,
                                                   const std::vector<std::filesystem::path>& packs) {
    const std::uint64_t world_class = attrib_hash64("world"), fe_class = attrib_hash64("fe_locations");
    const std::uint64_t start_field = 0x3735C5C12E8E7AE1ull, stream_field = attrib_hash64("WorldStream");
    const auto text_of = [&](const AttribCollection& c, std::uint64_t field) -> std::string {
        const auto f = db.resolve_field(c, field);
        if (!f || !f->value) return {};
        return f->value->is_text() ? f->value->text() : std::string();
    };
    const auto stream_of_world = [&](std::uint64_t key) -> std::string {
        const auto* w = db.find_collection(world_class, key);
        return w ? text_of(*w, stream_field) : std::string();
    };
    const std::string want = lower(stream);
    std::string locator, source;
    // 1. the world row's start locator (parks list several rows: the one named dist_<stream minus DIST_> wins). Read for skate parks
    // only (IsSkatePark 0C54AD24155E3220): a DLC world that is no park carries a dummy (Art Gallery's z_ArtGallery at 0, 0, 0) and starts
    // at its fe_locations row (prepare_district.py's world list rule).
    const auto skate_park = [&](const AttribCollection& c) {
        const auto f = db.resolve_field(c, 0x0C54AD24155E3220ull);
        return f && f->value && std::any_of(f->value->raw.begin(), f->value->raw.end(), [](std::uint8_t b) { return b != 0; });
    };
    for (const auto& c : db.collections()) {
        if (c.class_key != world_class) continue;
        const std::string start = text_of(c, start_field), s = text_of(c, stream_field);
        if (start.empty() || lower(s) != want || !lower(s).starts_with("dist_") || !skate_park(c)) continue;
        const std::string row = lower(db.name(c.key));
        if (locator.empty() || row == "dist_" + want.substr(5)) { locator = start; source = "world " + db.name(c.key); }
    }
    // 2. the converter's chosen fe_locations row
    static const std::map<std::string, std::string> defaults{{"dist_university", "gamestart"}, {"dist_industrial", "dist_industrial_reclaimed"},
                                                             {"dist_downtown", "dist_downtown_skatepark"}, {"dist_maloofmoneycup", "dist_maloof_street"}};
    const auto location_of = [&](const AttribCollection& c) -> std::string {
        const auto f = db.resolve_field(c, attrib_hash64("location"));
        if (!f || !f->value || f->value->raw.size() < 4) return {};
        return f->value->heap_string(f->value->as_u32());
    };
    if (locator.empty())
        if (const auto d = defaults.find(want); d != defaults.end())
            if (const auto* c = db.find_collection("fe_locations", d->second)) { locator = location_of(*c); source = "fe_locations " + d->second; }
    // 3. the stream's only fe_locations location
    if (locator.empty()) {
        std::set<std::string> found;
        std::string key;
        for (const auto& c : db.collections()) {
            if (c.class_key != fe_class) continue;
            const auto w = db.resolve_field(c, attrib_hash64("World"));
            if (!w || !w->value || w->value->raw.size() < 8) continue;
            std::uint64_t world_key = 0; // the reference's first 8 bytes (map_starts: int(data[:16], 16))
            for (int k = 0; k < 8; ++k) world_key = world_key << 8 | w->value->raw[static_cast<std::size_t>(k)];
            if (lower(stream_of_world(world_key)) != want) continue;
            found.insert(location_of(c));
            key = db.name(c.key);
        }
        if (found.size() == 1 && !found.begin()->empty()) { locator = *found.begin(); source = "fe_locations " + key; }
    }
    if (locator.empty()) return std::nullopt;
    // the locator's matrix in the district's global_locators (a unique match)
    std::vector<ParkRows> matrices;
    std::error_code ec;
    const auto root = data_dir / "content" / "global_locators";
    for (auto it = skate3::io::recursive_directory_iterator(root, ec); !ec && it != skate3::io::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file() || lower(it->path().extension().string()) != ".rx2" || lower(it->path().parent_path().filename().string()) != want) continue;
        skate3::io::ifstream in(it->path(), std::ios::binary);
        const std::vector<std::uint8_t> bytes = skate3::io::read_rest(in);
        try {
            for (const auto& l : parse_arena_locations(bytes))
                if (l.name == locator && std::find(matrices.begin(), matrices.end(), l.rows) == matrices.end()) matrices.push_back(l.rows);
        } catch (const std::exception&) {}
    }
    for (const auto& pack_path : packs) { // a DLC world's locators: data/content/global_locators/**/<stream>/*.rx2 inside its pack
        if (!matrices.empty()) break;
        try {
            const BigArchive pack(pack_path);
            for (const auto& e : pack.entries()) {
                std::string path = lower(e.path);
                std::replace(path.begin(), path.end(), '\\', '/');
                const auto slash = path.rfind('/');
                if (path.find("global_locators/") == std::string::npos || !path.ends_with(".rx2") || slash == std::string::npos) continue;
                const auto dir = path.rfind('/', slash - 1);
                if (path.substr(dir + 1, slash - dir - 1) != want) continue;
                for (const auto& l : parse_arena_locations(pack.read(e)))
                    if (l.name == locator && std::find(matrices.begin(), matrices.end(), l.rows) == matrices.end()) matrices.push_back(l.rows);
            }
        } catch (const std::exception&) {}
    }
    for (const auto& pack_path : packs) { // else the pack's .loc XML tables for the stream (Zen, DownTown Night)
        if (!matrices.empty()) break;
        try {
            const BigArchive pack(pack_path);
            for (const auto& e : pack.entries()) {
                std::string path = lower(e.path);
                std::replace(path.begin(), path.end(), '\\', '/');
                const auto slash = path.rfind('/');
                if (!path.ends_with(".loc") || slash == std::string::npos || slash == 0) continue;
                const auto dir = path.rfind('/', slash - 1);
                if (path.substr(dir + 1, slash - dir - 1) != want) continue;
                const auto text = pack.read(e);
                for (const auto& l : parse_location_table_xml({reinterpret_cast<const char*>(text.data()), text.size()}))
                    if (lower(l.name) == lower(locator) && std::find(matrices.begin(), matrices.end(), l.rows) == matrices.end()) matrices.push_back(l.rows);
            }
        } catch (const std::exception&) {}
    }
    if (matrices.size() != 1) return std::nullopt;
    DistrictStart start;
    start.position = matrices[0][3];
    start.heading = std::atan2(matrices[0][2][0], matrices[0][2][2]);
    start.locator = locator;
    start.source = source;
    return start;
}

std::optional<ProxyWorldRow> resolve_proxy_world_row(const AttribDatabase& db, std::string_view stream) {
    const std::uint64_t world_class = attrib_hash64("world"), stream_field = attrib_hash64("WorldStream");
    const auto text_of = [&](const AttribCollection& c, std::uint64_t field) -> std::string {
        const auto f = db.resolve_field(c, field);
        if (!f || !f->value || !f->value->is_text()) return {};
        return f->value->text();
    };
    const std::string want = lower(stream);
    const std::string own_row = want.starts_with("dist_") ? want : "dist_" + want;
    const AttribCollection* row = nullptr;
    for (const auto& c : db.collections()) { // the stream's own row (parks list several sharing one stream)
        if (c.class_key != world_class || lower(text_of(c, stream_field)) != want) continue;
        if (!row || lower(db.name(c.key)) == own_row) row = &c;
    }
    if (!row) return std::nullopt;
    ProxyWorldRow r;
    r.row = db.name(row->key);
    r.base = text_of(*row, 0xAA19BF394C96BD07ull);
    r.stream = text_of(*row, 0xD8EC8C8C6985EC4Cull);
    r.archive_dir = text_of(*row, 0x3FB332C626AD7C24ull);
    r.archive_name = text_of(*row, 0xFAECC10508848373ull);
    return r;
}

// A world model read whole as a small map in world space (the sky's background scenery, the world's water model): every mesh but
// `skip`, its materials with their retail blocks, its textures from `texture_bytes` (the model's texture set) by name, else by the
// material's texture reference GUID. `unresolved` counts texture slots / bindings neither resolves.
static SkateMap world_model_map(const ModelOut& mesh, const std::vector<std::uint8_t>& texture_bytes, const std::string& name,
                         std::optional<std::size_t> skip, std::size_t* unresolved) {
    SkateMap out;
    out.version = 14;
    out.name = name;
    const Rx2Arena set = parse_rx2(texture_bytes);
    std::unordered_map<std::string, std::uint32_t> by_name;
    std::unordered_map<std::uint64_t, std::uint32_t> by_guid;
    for (const auto& tx : set.textures) {
        std::shared_ptr<GpuTexture> g;
        try { g = std::make_shared<GpuTexture>(extract_xenos_texture(texture_bytes, tx)); } catch (const std::exception&) { continue; }
        flip_texture_rows(*g);
        SkateTexture t;
        t.name = lower(tx.name.ends_with(".Texture") ? tx.name.substr(0, tx.name.size() - 8) : tx.name);
        t.width = tx.width;
        t.height = tx.dimension == 3 ? tx.height * 6 : tx.height;
        t.colour_space = 1;
        t.original = std::move(g);
        out.textures.push_back(std::move(t));
        const auto id = static_cast<std::uint32_t>(out.textures.size());
        by_name.try_emplace(out.textures.back().name, id);
        if (tx.guid) by_guid.try_emplace(*tx.guid, id);
    }
    const auto resolve = [&](const std::string& texture, std::uint64_t guid) -> std::uint32_t {
        if (const auto n = by_name.find(texture); !texture.empty() && n != by_name.end()) return n->second;
        if (const auto g = by_guid.find(guid); guid && g != by_guid.end()) return g->second;
        if (unresolved && (!texture.empty() || guid)) ++*unresolved;
        return 0;
    };
    for (const auto& md : mesh.meshes) {
        if (skip && md.index == *skip) continue;
        const auto material_id = static_cast<std::uint32_t>(out.materials.size() + 1);
        SkateMaterial m = md.material;
        for (std::size_t k = 0; k < 3; ++k) m.textures[k] = resolve(md.texture_names[k], md.texture_guids[k]);
        if (m.retail) {
            for (std::size_t b = 0; b < m.retail->bindings.size(); ++b) m.retail->bindings[b].texture = resolve(md.binding_names[b], md.binding_guids[b]);
            m.retail_definition = retail_bytes(*m.retail);
        }
        out.materials.push_back(std::move(m));
        const auto base = static_cast<std::uint32_t>(out.geometry.vertices.size());
        for (auto v : md.vertices) { v.material = material_id; out.geometry.vertices.push_back(v); }
        for (const auto i : md.faces) out.geometry.indices.push_back(base + i);
    }
    out.frames_applied = true;
    return out;
}

std::string world_sha256_hex(std::span<const std::uint8_t> data) { return sha256_hex(data); }
std::vector<std::uint8_t> retail_material_bytes(const RetailMaterial& r) { return retail_bytes(r); }

SkateMap load_world_model_map(std::span<const std::uint8_t> model, const std::vector<std::uint8_t>& texture_set, const std::string& name,
                              bool retail_frames, std::size_t* unresolved, std::vector<std::string>* notes) {
    const ModelOut mesh = process_model(model, 0, retail_frames);
    if (notes) *notes = mesh.notes;
    return world_model_map(mesh, texture_set, name, std::nullopt, unresolved);
}

std::optional<WorldSky> load_world_sky(const AttribDatabase& db, const std::filesystem::path& big_dir, std::string_view stream,
                                       const std::vector<std::filesystem::path>& packs) {
    const std::uint64_t world_class = attrib_hash64("world"), stream_field = attrib_hash64("WorldStream");
    constexpr std::uint64_t model_field = 0xC7A0A84F018E87BAull, textures_field = 0x2A0BF629355AFB15ull;
    const auto text_of = [&](const AttribCollection& c, std::uint64_t field) -> std::string {
        const auto f = db.resolve_field(c, field);
        if (!f || !f->value || !f->value->is_text()) return {};
        return f->value->text();
    };
    const std::string want = lower(stream);
    const std::string own_row = want.starts_with("dist_") ? want : "dist_" + want;
    const AttribCollection* row = nullptr;
    for (const auto& c : db.collections()) { // the stream's own row (parks list several sharing one stream)
        if (c.class_key != world_class || lower(text_of(c, stream_field)) != want || text_of(c, model_field).empty()) continue;
        if (!row || lower(db.name(c.key)) == own_row) row = &c;
    }
    if (!row) return std::nullopt;
    WorldSky sky;
    sky.model = text_of(*row, model_field);
    sky.texture_set = text_of(*row, textures_field);
    if (sky.texture_set.empty()) return std::nullopt;
    const auto fetch = [&](const std::string& name) {
        const std::string path = "data/content/" + name + ".rx2";
        for (const auto& pack : packs) {
            try {
                const BigArchive a(pack);
                if (const auto* e = a.find(path)) return a.read(*e);
            } catch (const std::exception&) {}
        }
        const BigArchive misc(big_dir / "miscload.big");
        if (const auto* e = misc.find(path)) return misc.read(*e);
        fail("sky: " + path + " is in neither the packs nor miscload.big");
    };
    return build_world_sky(sky.model, fetch(sky.model), sky.texture_set, fetch(sky.texture_set));
}

WorldSky build_world_sky(const std::string& model_name, const std::vector<std::uint8_t>& model_bytes, const std::string& texture_set_name,
                         const std::vector<std::uint8_t>& texture_bytes, bool skate2) {
    WorldSky sky;
    sky.model = model_name;
    sky.texture_set = texture_set_name;
    const Rx2Arena model = parse_rx2(model_bytes);
    if (model.materials.empty()) fail("sky: " + sky.model + " has no material");
    // the dome: the mesh drawn with a sky.* material (the only mesh of the base skies; DLC_DW_MegaCompund's model adds five
    // background-scenery meshes with world materials, which are not read here)
    std::size_t dome = model.meshes.size();
    for (std::size_t k = 0; k < model.meshes.size() && dome == model.meshes.size(); ++k)
        if (model.meshes[k].attributor_material.starts_with("sky.") && model.meshes[k].material_index) dome = k;
    if (dome == model.meshes.size()) fail("sky: " + sky.model + " has no sky.* mesh");
    sky.other_meshes = model.meshes.size() - 1;
    const auto& material = model.materials.at(*model.meshes[dome].material_index);
    sky.shader = material.attributor_material;
    ModelOut mesh = process_model(model_bytes, 0);
    const auto chosen = std::find_if(mesh.meshes.begin(), mesh.meshes.end(), [&](const MeshOut& m) { return m.index == dome; });
    if (chosen == mesh.meshes.end()) fail("sky: " + sky.model + "'s dome mesh was not read");
    for (const auto& v : chosen->vertices) { // position and uv (v = 1 - v), the rest zero (the sidecar's layout)
        SkateVertex o{};
        for (int k = 0; k < 3; ++k) o.position[k] = v.position[k];
        o.uv[0] = v.uv[0];
        o.uv[1] = v.uv[1];
        sky.vertices.push_back(o);
    }
    sky.indices = std::move(chosen->faces);
    // the textures by the material's GUIDs: the texture set's reference GUIDs, else its 0x00EB000B GUID -> dictionary index table
    const Rx2Arena set = parse_rx2(texture_bytes);
    const auto texture_of = [&](const char* channel) -> const Rx2Texture& {
        const auto ref = material.texture_refs.find(channel);
        if (ref == material.texture_refs.end()) fail(std::string("sky: material has no ") + channel);
        for (const auto& tx : set.textures) if (tx.guid && *tx.guid == ref->second) return tx;
        for (const auto& d : dictionary(texture_bytes)) {
            if (d.type != 0x00EB000Bu) continue;
            const std::uint32_t n = be32(texture_bytes, d.ptr), start = be32(texture_bytes, d.ptr + 4);
            for (std::uint32_t i = 0; i < n; ++i) {
                const std::size_t e = d.ptr + start + 24ull * i;
                const std::uint64_t guid = std::uint64_t(be32(texture_bytes, e + 8)) << 32 | be32(texture_bytes, e + 12);
                if (guid != ref->second) continue;
                const std::uint32_t handle = be32(texture_bytes, e + 20);
                for (const auto& tx : set.textures) if (tx.dict_index == handle) return tx;
            }
        }
        fail(std::string("sky: the ") + channel + " texture GUID does not resolve in " + sky.texture_set);
    };
    const char* channels[2] = {"diffuse", "specular"};
    for (int k = 0; k < 2; ++k) {
        const Rx2Texture& tx = texture_of(channels[k]);
        auto g = std::make_shared<GpuTexture>(extract_xenos_texture(texture_bytes, tx));
        flip_texture_rows(*g);
        SkateTexture& out = sky.textures[k];
        out.name = "__sky_" + lower(sky.texture_set) + (k ? ".sun" : "");
        out.width = tx.width;
        out.height = tx.height;
        out.original = std::move(g);
    }
    if (sky.textures[1].height != 16) fail("sky: unexpected sun gradient height " + std::to_string(sky.textures[1].height));
    // ==== skate 2 world ==== Skate 2's sky (effect `sky`, channels sky_gradient / sky_detail / sun_gradient = diffuse / detail / specular,
    // Rust environment_shading.rs SKY_PS) adds a detail (cloud) texture. Skate 3's sky materials name one as well (University's
    // DIST_skybox), but Skate 3's sky program does not read it: only a Skate 2 sky takes it (see the header).
    if (skate2 && material.texture_refs.contains("detail")) {
        const Rx2Texture& tx = texture_of("detail");
        auto g = std::make_shared<GpuTexture>(extract_xenos_texture(texture_bytes, tx));
        flip_texture_rows(*g);
        SkateTexture out;
        out.name = "__sky_" + lower(sky.texture_set) + ".detail";
        out.width = tx.width;
        out.height = tx.height;
        out.original = std::move(g);
        sky.detail = std::move(out);
    }
    // The model's other meshes (DLC_DW_MegaCompund: background trees, mist, mountains with world materials) as a small map in world
    // space, its textures from the sky's texture set by name, else by the material's texture reference GUID.
    if (mesh.meshes.size() > 1) {
        SkateMap scenery = world_model_map(mesh, texture_bytes, sky.model, dome, nullptr);
        if (!scenery.materials.empty()) sky.scenery = std::move(scenery);
    }
    return sky;
}

// ==== skate 1 world ==== Skate 1's sky (research/SKATE1_WORLD.md "Sky"): content/world/models/DIST_skybox.rx2, loose in the data
// folder: a dome drawn with `model_sky` (sky.psh: its diffuse picture, 2048 x 512, times a brightness that follows the sun) and
// a sun quad (`model_transparentincandescent`, not read here). The picture is found in DIST_skybox_Textures.rx2 by the material's
// reference GUID. The dome keeps its own size (Skate 1 places it with a world matrix at the camera; map.vert does the same).
std::optional<WorldSky> load_skate1_sky(const std::filesystem::path& data_dir) {
    const auto dir = data_dir / "content" / "world" / "models";
    const auto read = [&](const char* name) {
        std::vector<std::uint8_t> bytes;
        std::error_code ec;
        if (!skate3::io::is_regular_file(dir / name, ec)) return bytes;
        skate3::io::ifstream in(dir / name, std::ios::binary);
        bytes.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return bytes;
    };
    const auto model_bytes = read("DIST_skybox.rx2"), texture_bytes = read("DIST_skybox_Textures.rx2");
    if (model_bytes.empty() || texture_bytes.empty()) return std::nullopt;
    WorldSky sky;
    sky.skate1 = true;
    sky.model = "world/models/DIST_skybox";
    sky.texture_set = "world/models/DIST_skybox_Textures";
    const Rx2Arena model = parse_rx2(model_bytes, sky.model, Rx2Layout::skate1);
    std::size_t dome = model.meshes.size();
    for (std::size_t k = 0; k < model.meshes.size() && dome == model.meshes.size(); ++k)
        if (lower(model.meshes[k].attributor_material) == "model_sky" && model.meshes[k].material_index) dome = k;
    if (dome == model.meshes.size()) fail("Skate 1 sky: " + sky.model + " has no model_sky mesh");
    sky.other_meshes = model.meshes.size() - 1;
    const auto& material = model.materials.at(*model.meshes[dome].material_index);
    sky.shader = material.attributor_material;
    ModelOut mesh = process_model(model_bytes, 0, false, Rx2Layout::skate1);
    const auto chosen = std::find_if(mesh.meshes.begin(), mesh.meshes.end(), [&](const MeshOut& m) { return m.index == dome; });
    if (chosen == mesh.meshes.end()) fail("Skate 1 sky: the dome mesh was not read");
    for (const auto& v : chosen->vertices) {
        SkateVertex o{};
        for (int k = 0; k < 3; ++k) o.position[k] = v.position[k];
        o.uv[0] = v.uv[0];
        o.uv[1] = v.uv[1];
        sky.vertices.push_back(o);
    }
    sky.indices = std::move(chosen->faces);
    // the picture's GUID: the end of the material's diffuse value ("skybox_library_0x000004be03e3870a"), else its texture reference
    std::uint64_t guid = 0;
    for (const auto& p : material.params)
        if (p.name == "diffuse")
            if (const auto id = converter_material_texture(p.string_value); id.size() == 18) guid = std::stoull(id.substr(2), nullptr, 16);
    if (!guid)
        if (const auto ref = material.texture_refs.find("diffuse"); ref != material.texture_refs.end()) guid = ref->second;
    if (!guid) fail("Skate 1 sky: the dome material has no diffuse");
    const Rx2Arena set = parse_rx2(texture_bytes, sky.texture_set, Rx2Layout::skate1);
    const Rx2Texture* picture = nullptr;
    for (const auto& tx : set.textures) if (tx.guid && *tx.guid == guid) picture = &tx;
    if (!picture) fail("Skate 1 sky: the diffuse texture is not in " + sky.texture_set);
    auto g = std::make_shared<GpuTexture>(extract_xenos_texture(texture_bytes, *picture));
    flip_texture_rows(*g);
    sky.textures[0].name = "__sky_skate1";
    sky.textures[0].width = picture->width;
    sky.textures[0].height = picture->height;
    sky.textures[0].original = std::move(g);
    // the second slot (Skate 3's sun gradient) is not part of Skate 1's sky: one transparent texel
    sky.textures[1].name = "__sky_skate1.none";
    sky.textures[1].width = sky.textures[1].height = 1;
    sky.textures[1].rgba = {0, 0, 0, 0};
    return sky;
}

std::optional<WorldWater> load_world_water(const AttribDatabase& db, const std::filesystem::path& big_dir, std::string_view stream,
                                           const std::vector<std::filesystem::path>& packs) {
    const std::uint64_t world_class = attrib_hash64("world"), stream_field = attrib_hash64("WorldStream");
    constexpr std::uint64_t model_field = 0x951898F6C0FA6856ull, textures_field = 0xCA5A157A65E75934ull;
    const auto text_of = [&](const AttribCollection& c, std::uint64_t field) -> std::string {
        const auto f = db.resolve_field(c, field);
        if (!f || !f->value || !f->value->is_text()) return {};
        return f->value->text();
    };
    const std::string want = lower(stream);
    const std::string own_row = want.starts_with("dist_") ? want : "dist_" + want;
    const AttribCollection* row = nullptr;
    for (const auto& c : db.collections()) { // the stream's own row, as for the sky
        if (c.class_key != world_class || lower(text_of(c, stream_field)) != want || text_of(c, model_field).empty()) continue;
        if (!row || lower(db.name(c.key)) == own_row) row = &c;
    }
    if (!row) return std::nullopt;
    WorldWater water;
    water.model = text_of(*row, model_field);
    water.texture_set = text_of(*row, textures_field);
    if (water.texture_set.empty()) return std::nullopt;
    const auto fetch = [&](const std::string& name) { // sub_82476608 keeps the names; read like the sky (the packs, then miscload.big)
        const std::string path = "data/content/" + name + ".rx2";
        for (const auto& pack : packs) {
            try {
                const BigArchive a(pack);
                if (const auto* e = a.find(path)) return a.read(*e);
            } catch (const std::exception&) {}
        }
        const BigArchive misc(big_dir / "miscload.big");
        if (const auto* e = misc.find(path)) return misc.read(*e);
        fail("water: " + path + " is in neither the packs nor miscload.big");
    };
    return build_world_water(water.model, fetch(water.model), water.texture_set, fetch(water.texture_set));
}

WorldWater build_world_water(const std::string& model_name, const std::vector<std::uint8_t>& model_bytes, const std::string& texture_set_name,
                             const std::vector<std::uint8_t>& texture_bytes) {
    WorldWater water;
    water.model = model_name;
    water.texture_set = texture_set_name;
    const ModelOut mesh = process_model(model_bytes, 0);
    water.map = world_model_map(mesh, texture_bytes, water.model, std::nullopt, &water.unresolved);
    // Downtown and University store their horizon sea in the world water model
    // as a flat reflective-simple mesh. The same model can hold props and ships.
    for (std::size_t i = 0; i < mesh.meshes.size(); ++i) {
        auto& material = water.map.materials[i];
        const auto& vertices = mesh.meshes[i].vertices;
        if (!material.retail || material.retail->shader != "environment.reflective_simple" || vertices.empty()) continue;
        const auto& first = vertices.front().position;
        std::array<float, 3> low{first[0], first[1], first[2]};
        auto high = low;
        for (const auto& vertex : vertices) {
            for (std::size_t axis = 0; axis < 3; ++axis) {
                low[axis] = std::min(low[axis], vertex.position[axis]);
                high[axis] = std::max(high[axis], vertex.position[axis]);
            }
        }
        // Keep the renderer's provisional classification out of the retail definition.
        if (high[1] - low[1] <= 0.10f && high[0] - low[0] > 64.f && high[2] - low[2] > 64.f)
            material.retail->parameters.push_back({"__world_water_horizon", {}});
    }
    water.notes = mesh.notes;
    if (water.map.materials.empty()) fail("water: " + water.model + " has no mesh");
    return water;
}

} // namespace skate3::assets
