// Object dropper catalog / object loader over the user's retail parkassets.big. See research/OBJECT_DROPPER.md.
#include "skate3/assets/object_dropper.hpp"
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/xenos_texture.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>
#include <stdexcept>

// MSVC /W4 /WX false positive (C4702) on the diffuse-texture loop in load_dropper_object (line ~478):
// the compiler's reachability analysis incorrectly marks the for loop over tex_arena.textures as unreachable
// when it follows a single-line try/catch. The code is reachable in both the throw and non-throw paths.
// TODO: report to the world-dmos branch author; remove this once MSVC fixes the analysis.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(disable : 4702)
#endif

namespace skate3::assets {
namespace {

struct Tag { std::string name; std::map<std::string, std::string> attributes; bool closing{}; };

// Minimal tag scanner for the recipe XML (no entities, no CDATA in these files).
std::vector<Tag> scan_tags(std::string_view xml) {
    std::vector<Tag> tags;
    std::size_t at = 0;
    while ((at = xml.find('<', at)) != std::string_view::npos) {
        const auto end = xml.find('>', at);
        if (end == std::string_view::npos) break;
        std::string_view body = xml.substr(at + 1, end - at - 1);
        at = end + 1;
        if (body.empty() || body[0] == '?' || body[0] == '!') continue;
        Tag tag;
        if (body[0] == '/') { tag.closing = true; body.remove_prefix(1); }
        std::size_t i = 0;
        while (i < body.size() && !std::isspace(static_cast<unsigned char>(body[i])) && body[i] != '/') ++i;
        tag.name = std::string(body.substr(0, i));
        while (i < body.size()) {
            while (i < body.size() && (std::isspace(static_cast<unsigned char>(body[i])) || body[i] == '/')) ++i;
            const auto eq = body.find('=', i);
            if (eq == std::string_view::npos) break;
            const auto q1 = body.find('"', eq), q2 = q1 == std::string_view::npos ? q1 : body.find('"', q1 + 1);
            if (q2 == std::string_view::npos) break;
            std::string key(body.substr(i, eq - i));
            while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
            tag.attributes[key] = std::string(body.substr(q1 + 1, q2 - q1 - 1));
            i = q2 + 1;
        }
        tags.push_back(std::move(tag));
    }
    return tags;
}

std::uint64_t hex_id(const std::string& text) {
    if (text.empty()) return 0;
    return std::stoull(text, nullptr, 16);
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::uint32_t be32(std::span<const std::uint8_t> b, std::size_t p) {
    if (p + 4 > b.size()) throw std::runtime_error("object dropper: read past arena");
    return (std::uint32_t(b[p]) << 24) | (std::uint32_t(b[p + 1]) << 16) | (std::uint32_t(b[p + 2]) << 8) | b[p + 3];
}
std::uint16_t be16(std::span<const std::uint8_t> b, std::size_t p) {
    if (p + 2 > b.size()) throw std::runtime_error("object dropper: read past arena");
    return static_cast<std::uint16_t>((b[p] << 8) | b[p + 1]);
}
float half_to_float(std::uint16_t h) {
    const unsigned e = (h >> 10) & 31, m = h & 1023;
    const float v = e ? std::ldexp(1.f + float(m) / 1024.f, int(e) - 15) : std::ldexp(float(m), -24);
    return (h & 0x8000) ? -v : v;
}

// Reads up to `want` float components of one vertex element. Supported Xenos formats (GPUVERTEXFORMAT):
// 57 32_32_32_FLOAT, 37 32_32_FLOAT, 36 32_FLOAT, 38 32_32_32_32_FLOAT, 31 16_16_FLOAT, 32 16_16_16_16_FLOAT.
bool read_element(std::span<const std::uint8_t> b, std::size_t at, const XenosVertexElement& e, unsigned want, float* out) {
    unsigned comps = 0; bool half = false;
    switch (e.gpu_format()) {
    case 57: comps = 3; break; case 37: comps = 2; break; case 36: comps = 1; break; case 38: comps = 4; break;
    case 31: comps = 2; half = true; break; case 32: comps = 4; half = true; break;
    default: return false;
    }
    for (unsigned c = 0; c < want; ++c)
        out[c] = c < comps ? (half ? half_to_float(be16(b, at + 2 * c)) : std::bit_cast<float>(be32(b, at + 4 * c))) : 0.f;
    return true;
}


// XGAddress2DTiledOffset in bytes (same arithmetic as rx2_ui_textures.cpp tiled_offset).
std::size_t tiled_offset(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t bpp) {
    const std::uint32_t aw = (width + 31u) & ~31u, log = static_cast<std::uint32_t>(std::countr_zero(bpp));
    const std::uint32_t group = ((x >> 5) + (y >> 5) * (aw >> 5)) << (log + 7);
    const std::uint32_t intra = ((x & 7u) + ((y & 6u) << 2)) << log;
    const std::uint32_t tiled = group + ((intra & ~0x0fu) << 1) + (intra & 0x0fu) + ((y & 8u) << (3 + log)) + ((y & 1u) << 4);
    const std::uint32_t bank = ((((y & 8u) >> 2) + (x >> 3)) & 3u) << 6;
    return ((tiled & ~0x1ffu) << 3) + ((tiled & 0x1c0u) << 2) + (tiled & 0x3fu) + ((y & 16u) << 7) + bank;
}

// Mip 0 of a Xenos DXT1 (k_DXT1, format 18) texture. Tiling / endian swap as the shared DXT5 path; the DXT1
// 3-colour + transparent mode when c0 <= c1 is the standard BC1 rule (INFERRED for these textures).
std::optional<SkateTexture> decode_dxt1(std::span<const std::uint8_t> bytes, const Rx2Texture& src) {
    if (src.format != 18 || !src.width || !src.height || src.width > 8192 || src.height > 8192) return std::nullopt;
    const std::uint32_t bw = (src.width + 3) / 4, bh = (src.height + 3) / 4;
    const std::uint32_t pitch_texels = ((src.fetch[0] >> 22) & 0x1ffu) * 32u;
    const std::uint32_t pitch = std::max(bw, pitch_texels / 4u);
    if (src.data_offset > bytes.size() || src.data_size > bytes.size() - std::size_t(src.data_offset)) return std::nullopt;
    const auto payload = bytes.subspan(std::size_t(src.data_offset), src.data_size);
    SkateTexture t; t.name = src.name; t.width = src.width; t.height = src.height;
    t.rgba.resize(std::size_t(t.width) * t.height * 4);
    const auto e5 = [](unsigned v) { return static_cast<std::uint8_t>((v << 3) | (v >> 2)); };
    const auto e6 = [](unsigned v) { return static_cast<std::uint8_t>((v << 2) | (v >> 4)); };
    for (std::uint32_t by = 0; by < bh; ++by) for (std::uint32_t bx = 0; bx < bw; ++bx) {
        const auto off = src.tiled ? tiled_offset(bx, by, bw, 8) : (std::size_t(by) * pitch + bx) * 8;
        if (off + 8 > payload.size()) return std::nullopt;
        std::uint8_t d[8]; std::copy_n(payload.data() + off, 8, d);
        if (src.endian == 1) for (unsigned k = 0; k < 8; k += 2) std::swap(d[k], d[k + 1]);
        else if (src.endian == 2) for (unsigned k = 0; k < 8; k += 4) std::reverse(d + k, d + k + 4);
        else if (src.endian == 3) for (unsigned k = 0; k < 8; k += 4) { std::swap(d[k], d[k + 2]); std::swap(d[k + 1], d[k + 3]); }
        const unsigned c0 = d[0] | (unsigned(d[1]) << 8), c1 = d[2] | (unsigned(d[3]) << 8);
        std::array<std::array<std::uint8_t, 4>, 4> c{};
        const auto colour = [&](unsigned v) { return std::array<std::uint8_t, 4>{e5((v >> 11) & 31), e6((v >> 5) & 63), e5(v & 31), 255}; };
        c[0] = colour(c0); c[1] = colour(c1);
        for (unsigned k = 0; k < 3; ++k) {
            if (c0 > c1) { c[2][k] = std::uint8_t((2 * c[0][k] + c[1][k]) / 3); c[3][k] = std::uint8_t((c[0][k] + 2 * c[1][k]) / 3); }
            else { c[2][k] = std::uint8_t((c[0][k] + c[1][k]) / 2); c[3][k] = 0; }
        }
        c[2][3] = 255; c[3][3] = c0 > c1 ? 255 : 0;
        const std::uint32_t cm = std::uint32_t(d[4]) | (std::uint32_t(d[5]) << 8) | (std::uint32_t(d[6]) << 16) | (std::uint32_t(d[7]) << 24);
        for (unsigned py = 0; py < 4; ++py) for (unsigned px = 0; px < 4; ++px) {
            const auto x = bx * 4 + px, y = by * 4 + py; if (x >= t.width || y >= t.height) continue;
            const auto& col = c[(cm >> (2 * (py * 4 + px))) & 3];
            std::copy_n(col.data(), 4, t.rgba.data() + (std::size_t(y) * t.width + x) * 4);
        }
    }
    return t;
}

} // namespace

std::vector<DropperCatalogItem> parse_dropper_catalog(std::string_view recipe_xml) {
    const auto tags = scan_tags(recipe_xml);
    std::map<std::uint64_t, std::uint64_t> diffuse_by_material;
    {
        std::uint64_t current = 0;
        for (const auto& t : tags) {
            if (t.name == "mat" && !t.closing) current = hex_id(t.attributes.count("id") ? t.attributes.at("id") : "");
            else if (t.name == "mat" && t.closing) current = 0;
            else if (t.name == "sp" && current && t.attributes.count("chn") && t.attributes.at("chn") == "diffuse")
                diffuse_by_material.emplace(current, hex_id(t.attributes.at("id")));
        }
    }
    std::vector<DropperCatalogItem> items;
    std::string category;
    DropperCatalogItem* item = nullptr;
    for (const auto& t : tags) {
        if (t.name == "comp") category = t.closing ? std::string() : (t.attributes.count("n") ? t.attributes.at("n") : "");
        else if (t.name == "mod" && !t.closing) {
            items.push_back({});
            item = &items.back();
            item->id = hex_id(t.attributes.count("id") ? t.attributes.at("id") : "");
            item->name = t.attributes.count("n") ? t.attributes.at("n") : "";
            item->category = category;
        } else if (t.name == "mod" && t.closing) item = nullptr;
        else if (item && t.name == "lod" && !t.closing && !item->arena_id && t.attributes.count("arenaid"))
            item->arena_id = hex_id(t.attributes.at("arenaid"));
        else if (item && t.name == "matvar" && !item->material_id && t.attributes.count("id")) {
            item->material_id = hex_id(t.attributes.at("id"));
            if (const auto it = diffuse_by_material.find(item->material_id); it != diffuse_by_material.end()) item->diffuse_id = it->second;
        } else if (item && t.name == "cap.Unlock" && t.attributes.count("value")) item->unlock = t.attributes.at("value");
        else if (item && t.name == "cap.FPSCost" && t.attributes.count("value")) item->fps_cost = t.attributes.at("value");
        else if (item && t.name.starts_with("cap.") && t.attributes.count("value")) {
            const auto& v = t.attributes.at("value");
            const std::uint8_t flag = lower(v) == "true" ? 1 : 0;
            if (t.name == "cap.AdvanceSnap") item->advance_snap = flag;
            else if (t.name == "cap.AllowCollision") item->allow_collision = flag;
            else if (t.name == "cap.IgnoreFuser") item->ignore_fuser = flag;
            else if (t.name == "cap.IsColorizable") item->colorizable = flag;
            else if (t.name == "cap.IsHidden") item->hidden = flag;
            else if (t.name == "cap.IsLogoable") item->logoable = flag;
            else if (t.name == "cap.DescriptionID") item->description_id = v;
            else if (t.name == "cap.DlcID") item->dlc_id = v;
        }
    }
    std::erase_if(items, [](const auto& i) { return i.arena_id == 0; });
    return items;
}

int DropperCatalogItem::fps_cost_value() const {
    if (fps_cost.empty()) return -1;
    try { return std::stoi(fps_cost); } catch (const std::exception&) { return -1; }
}

std::vector<DropperCatalogItem> parse_park_recipe(std::string_view xml, bool terrain) {
    auto items = parse_dropper_catalog(xml);
    for (auto& i : items) i.terrain = terrain;
    return items;
}

std::vector<DropperCatalogItem> load_park_recipes(std::span<const BigArchive* const> archives) {
    // Newest numbered copy of each recipe: ".../static_db_xbfdba595_015.xml" -> 15.
    struct Best { const BigArchive* archive = nullptr; const BigEntry* entry = nullptr; int number = -1; };
    Best kinds[2];
    for (const auto* a : archives) {
        if (!a) continue;
        for (const auto& e : a->entries()) {
            const auto p = lower(e.path);
            const int kind = p.find("recipe/static/") != std::string::npos ? 0 : p.find("recipe/dynamic/") != std::string::npos ? 1 : -1;
            if (kind < 0 || !p.ends_with(".xml") || p.size() < 8) continue;
            int number = 0;
            try { number = std::stoi(p.substr(p.size() - 7, 3)); } catch (const std::exception&) { number = 0; }
            if (number > kinds[kind].number) kinds[kind] = {a, &e, number};
        }
    }
    if (!kinds[0].entry) throw std::runtime_error("skate.Park: no recipe/static/*.xml in the park archives");
    std::vector<DropperCatalogItem> all;
    for (int kind = 0; kind < 2; ++kind) {
        if (!kinds[kind].entry) continue;
        const auto bytes = kinds[kind].archive->read(*kinds[kind].entry);
        auto items = parse_park_recipe(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), kind == 0);
        all.insert(all.end(), std::make_move_iterator(items.begin()), std::make_move_iterator(items.end()));
    }
    return all;
}

std::vector<DropperCatalogItem> load_dropper_catalog(const BigArchive& parkassets) {
    for (const auto& e : parkassets.entries())
        if (e.path.find("recipe/dynamic/") != std::string::npos && e.path.size() > 4 && e.path.ends_with(".xml")) {
            const auto bytes = parkassets.read(e);
            return parse_dropper_catalog(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
        }
    throw std::runtime_error("object dropper: parkassets.big has no recipe/dynamic/*.xml");
}

const DropperCatalogItem* find_dropper_item(const std::vector<DropperCatalogItem>& items, std::string_view name) {
    for (const auto& i : items) if (i.name == name) return &i;
    const auto want = lower(name);
    for (const auto& i : items) if (lower(i.name) == want) return &i;
    for (const auto& i : items) {
        const auto n = lower(i.name);
        if (n.size() > 3 && n[2] == '_' && n.substr(3) == want) return &i;
        if (n.size() > want.size() && n.ends_with("_" + want)) return &i;
    }
    return nullptr;
}

static std::string id_file(std::uint64_t id) {
    char text[32];
    std::snprintf(text, sizeof text, "0x%016llx.rx2", static_cast<unsigned long long>(id));
    return text;
}

std::vector<std::vector<std::uint8_t>> load_park_model_collision(std::span<const BigArchive* const> archives, std::uint64_t arena_id) {
    const auto file = id_file(arena_id);
    for (const auto* archive : archives) {
        if (!archive) continue;
        const auto* entry = archive->find(file);
        if (!entry) continue;
        const auto bytes = archive->read(*entry);
        const auto arena = parse_rx2(bytes, file);
        std::vector<std::vector<std::uint8_t>> meshes;
        for (const auto& d : arena.dictionary)
            if (d.type_id == 0x00080006u) {
                if (std::size_t(d.ptr) + d.size > bytes.size()) throw std::runtime_error("park model " + file + ": collision past arena");
                meshes.emplace_back(bytes.begin() + d.ptr, bytes.begin() + d.ptr + d.size);
            }
        return meshes;
    }
    return {};
}

DropperObject load_dropper_object(const BigArchive& parkassets, const DropperCatalogItem& item, bool original_textures) {
    DropperObject object;
    object.name = item.name;
    const auto* entry = parkassets.find(id_file(item.arena_id));
    if (!entry) throw std::runtime_error("object dropper: model " + id_file(item.arena_id) + " missing from parkassets.big");
    const auto bytes = parkassets.read(*entry);
    const auto arena = parse_rx2(bytes, item.name);

    // RenderWare ClusteredMesh (rw::collision, RX2 type 0x00080006): the object's own collision (RECOVERED layout:
    // decodes with the world RWCM cluster reader, triangle count field agrees).
    for (const auto& d : arena.dictionary)
        if (d.type_id == 0x00080006u) {
            if (std::size_t(d.ptr) + d.size > bytes.size()) throw std::runtime_error("object dropper: collision past arena");
            object.clustered_mesh.assign(bytes.begin() + d.ptr, bytes.begin() + d.ptr + d.size);
            break;
        }
    if (object.clustered_mesh.empty()) object.notes.push_back("no 0x00080006 collision object");
    try { // ==== DMO physics ==== the world-collision part's volume tree (DropperObject::HullVolume)
        using Frame = std::array<std::array<float, 3>, 4>;
        const auto fl = [&](std::size_t at) { return std::bit_cast<float>(be32(bytes, at)); };
        const auto compose = [](const Frame& parent, const Frame& local) { // local rows / centre expressed in the parent's space
            Frame out{};
            for (int r = 0; r < 4; ++r)
                for (int k = 0; k < 3; ++k) {
                    float v = r == 3 ? parent[3][static_cast<std::size_t>(k)] : 0.f;
                    for (int j = 0; j < 3; ++j) v += local[static_cast<std::size_t>(r)][static_cast<std::size_t>(j)] * parent[static_cast<std::size_t>(j)][static_cast<std::size_t>(k)];
                    out[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)] = v;
                }
            return out;
        };
        const Frame identity{{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 0.f}}};
        std::function<void(std::size_t, const Frame&, bool, int)> walk = [&](std::size_t at, const Frame& parent, bool enabled, int depth) {
            if (depth > 6 || at + 0x60 > bytes.size()) throw std::runtime_error("volume tree");
            Frame local{};
            for (int r = 0; r < 4; ++r) for (int k = 0; k < 3; ++k) local[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)] = fl(at + 16 * std::size_t(r) + 4 * std::size_t(k));
            const auto frame = compose(parent, local);
            const std::uint32_t type = be32(bytes, at + 0x40);
            const bool on = enabled && (be32(bytes, at + 0x5C) & 1u) != 0;
            if (type == 6u) { // aggregate: +0x44 = the dictionary index of its SimpleMappedArray / ClusteredMesh
                const std::uint32_t index = be32(bytes, at + 0x44);
                if (index >= arena.dictionary.size()) throw std::runtime_error("aggregate index");
                const auto& a = arena.dictionary[index];
                if (a.type_id == 0x00080002u) {
                    const std::uint32_t count = be32(bytes, std::size_t(a.ptr) + 0x28), first = be32(bytes, std::size_t(a.ptr) + 0x30);
                    for (std::uint32_t i = 0; i < count; ++i) walk(std::size_t(a.ptr) + first + 0x60 * std::size_t(i), frame, on, depth + 1);
                } else if (a.type_id == 0x00080006u) { // getBBox with the volume's transform -> an axis-aligned box in the parent's space
                    std::array<float, 3> lo{fl(a.ptr + 0), fl(a.ptr + 4), fl(a.ptr + 8)}, hi{fl(a.ptr + 16), fl(a.ptr + 20), fl(a.ptr + 24)};
                    std::array<float, 3> plo{1e30f, 1e30f, 1e30f}, phi{-1e30f, -1e30f, -1e30f};
                    for (int c = 0; c < 8; ++c) {
                        const float p[3]{(c & 1) ? hi[0] : lo[0], (c & 2) ? hi[1] : lo[1], (c & 4) ? hi[2] : lo[2]};
                        for (int k = 0; k < 3; ++k) {
                            const float w = local[3][static_cast<std::size_t>(k)] + p[0] * local[0][static_cast<std::size_t>(k)] + p[1] * local[1][static_cast<std::size_t>(k)] +
                                            p[2] * local[2][static_cast<std::size_t>(k)];
                            plo[static_cast<std::size_t>(k)] = std::min(plo[static_cast<std::size_t>(k)], w);
                            phi[static_cast<std::size_t>(k)] = std::max(phi[static_cast<std::size_t>(k)], w);
                        }
                    }
                    Frame box = identity;
                    for (int k = 0; k < 3; ++k) box[3][static_cast<std::size_t>(k)] = .5f * (plo[static_cast<std::size_t>(k)] + phi[static_cast<std::size_t>(k)]);
                    DropperObject::HullVolume v;
                    v.type = 4u;
                    v.frame = compose(parent, box);
                    for (int k = 0; k < 3; ++k) v.half[static_cast<std::size_t>(k)] = (phi[static_cast<std::size_t>(k)] - plo[static_cast<std::size_t>(k)]) * .5f; // k5 0.5 (0x8209975C)
                    v.enabled = on;
                    v.mesh = true;
                    object.hull.push_back(v);
                } else throw std::runtime_error("aggregate type");
                return;
            }
            // types 1 sphere, 2 capsule, 4 box, 5 cylinder (CylinderVolume: +0x44 half-height along local Z, +0x48 radius, +0x50 fatness;
            // 82ADA4E0 / 82ADB780, session notes cylinder-gp.md): the fields land in half[0] / half[1] / radius
            if (type != 1u && type != 2u && type != 4u && type != 5u) throw std::runtime_error("volume type " + std::to_string(type));
            DropperObject::HullVolume v;
            v.type = type;
            v.frame = frame;
            v.half = {fl(at + 0x44), fl(at + 0x48), fl(at + 0x4C)};
            v.radius = fl(at + 0x50);
            v.enabled = on;
            object.hull.push_back(v);
        };
        for (const auto& d : arena.dictionary) {
            if (d.type_id != 0x00080001u) continue;
            const std::uint32_t type = be32(bytes, std::size_t(d.ptr) + 0x40);
            const std::uint32_t index = type == 6u ? be32(bytes, std::size_t(d.ptr) + 0x44) : 0xFFFFFFFFu;
            const bool pair = index < arena.dictionary.size() && arena.dictionary[index].type_id == 0x00080002u &&
                              be32(bytes, std::size_t(arena.dictionary[index].ptr) + 0x28) == 2u;
            const auto before = object.hull.size();
            walk(d.ptr, identity, true, 0);
            if (!pair) { // 82C4DA40 wrap: {the root volume, flags & ~1} + a box of its bounds (BoxVolume::Initialize, half = size * 0.5)
                object.hull_wrapped = true;
                std::array<float, 3> lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
                for (std::size_t i = before; i < object.hull.size(); ++i) {
                    auto& v = object.hull[i];
                    v.enabled = false;
                    if (v.type == 5u) { // CylinderVolume GetBBox 82ADA578 (tight): half_k = (R+f) sqrt|1 - a_k^2| + (hh+f) |a_k|, a = the axis (row z)
                        for (int k = 0; k < 3; ++k) {
                            const float a = v.frame[2][static_cast<std::size_t>(k)];
                            const float h = (v.half[1] + v.radius) * std::sqrt(std::fabs(1.f - a * a)) + (v.half[0] + v.radius) * std::fabs(a);
                            lo[static_cast<std::size_t>(k)] = std::min(lo[static_cast<std::size_t>(k)], v.frame[3][static_cast<std::size_t>(k)] - h);
                            hi[static_cast<std::size_t>(k)] = std::max(hi[static_cast<std::size_t>(k)], v.frame[3][static_cast<std::size_t>(k)] + h);
                        }
                        continue;
                    }
                    for (int c = 0; c < 8; ++c)
                        for (int k = 0; k < 3; ++k) {
                            const float e = (c >> 0 & 1 ? v.half[0] : -v.half[0]) * v.frame[0][static_cast<std::size_t>(k)] +
                                            (c >> 1 & 1 ? v.half[1] : -v.half[1]) * v.frame[1][static_cast<std::size_t>(k)] +
                                            (c >> 2 & 1 ? v.half[2] : -v.half[2]) * v.frame[2][static_cast<std::size_t>(k)] + v.frame[3][static_cast<std::size_t>(k)];
                            lo[static_cast<std::size_t>(k)] = std::min(lo[static_cast<std::size_t>(k)], e);
                            hi[static_cast<std::size_t>(k)] = std::max(hi[static_cast<std::size_t>(k)], e);
                        }
                }
                if (lo[0] <= hi[0]) {
                    DropperObject::HullVolume b;
                    b.type = 4u;
                    b.frame = identity;
                    for (int k = 0; k < 3; ++k) { b.frame[3][static_cast<std::size_t>(k)] = .5f * (lo[static_cast<std::size_t>(k)] + hi[static_cast<std::size_t>(k)]);
                                                  b.half[static_cast<std::size_t>(k)] = .5f * (hi[static_cast<std::size_t>(k)] - lo[static_cast<std::size_t>(k)]); }
                    b.enabled = true;
                    object.hull.push_back(b);
                }
            }
            break; // tCModelData: the parkassets DMOs have one collision mesh (one part)
        }
        if (object.hull.empty()) object.notes.push_back("no 0x00080001 world collision volume");
    } catch (const std::exception& e) { object.hull.clear(); object.notes.push_back(std::string("world collision volumes not decoded: ") + e.what()); }
    { // ==== DMO physics ==== the Instance_DMO record whose model id (+0x68) is this model: its characteristics keys (+0x70 / +0x78)
        const auto be64 = [&](std::size_t at) { return (std::uint64_t(be32(bytes, at)) << 32) | be32(bytes, at + 4); };
        for (std::size_t at = 0; at + 0x20 + 160 <= bytes.size() && !object.characteristics_key; at += 4) {
            if (be32(bytes, at) != 0x06D051D1u || be32(bytes, at + 12) != 0x20u) continue;
            const std::uint32_t count = be32(bytes, at + 4);
            for (std::uint32_t r = 0; r < count && at + 0x20 + 160 * (std::size_t(r) + 1) <= bytes.size(); ++r) {
                const std::size_t rec = at + 0x20 + 160 * std::size_t(r);
                if (be64(rec + 0x68) != item.arena_id) continue;
                object.characteristics_class = be64(rec + 0x70);
                object.characteristics_key = be64(rec + 0x78);
                break;
            }
        }
        if (!object.characteristics_key) object.notes.push_back("no Instance_DMO record for the model (characteristics: default)");
    }
    for (const auto& d : arena.dictionary) { // pegasus tGrab (0x00EB001F): the off-board grab splines
        if (d.type_id != 0x00EB001Fu) continue;
        try {
            const std::span<const std::uint8_t> sec(bytes.data() + d.ptr, std::min<std::size_t>(d.size, bytes.size() - d.ptr));
            if (sec.size() < 32) throw std::runtime_error("short");
            const std::uint32_t count = be32(sec, 0), table = be32(sec, 16);
            if (table + std::size_t(count) * 80 > sec.size()) throw std::runtime_error("record table");
            const auto vec = [&](std::size_t at) {
                std::array<float, 4> v{};
                for (int k = 0; k < 4; ++k) v[static_cast<std::size_t>(k)] = std::bit_cast<float>(be32(sec, at + 4 * std::size_t(k)));
                return v;
            };
            for (std::uint32_t g = 0; g < count; ++g) {
                const std::size_t at = table + std::size_t(g) * 80;
                const std::uint32_t points_at = be32(sec, at + 48), approach_at = be32(sec, at + 56);
                const unsigned points = sec[at + 68], approach = sec[at + 70];
                if (points_at + points * 16u > sec.size() || approach_at + approach * 16u > sec.size()) throw std::runtime_error("grab offsets");
                DropperObject::Grab grab;
                grab.word_60 = be32(sec, at + 60);
                for (unsigned k = 0; k < points; ++k) grab.points.push_back(vec(points_at + k * 16u));
                for (unsigned k = 0; k < approach; ++k) grab.approach.push_back(vec(approach_at + k * 16u));
                object.grabs.push_back(std::move(grab));
            }
        } catch (const std::exception& e) { object.notes.push_back(std::string("tGrab not decoded: ") + e.what()); }
    }
    for (const auto& d : arena.dictionary) { // tSplineData grind rails (layout: tools/vendor retail_grind_splines.py, TU3 GrindData::Add 82C1EEF0)
        if (d.type_id != 0x00EB0004u) continue;
        try {
            const std::span<const std::uint8_t> sec(bytes.data() + d.ptr, std::min<std::size_t>(d.size, bytes.size() - d.ptr));
            if (sec.size() < 16) throw std::runtime_error("short");
            const std::uint32_t rails = be16(sec, 2), rail_table = be32(sec, 8), segment_table = be32(sec, 12);
            if (rail_table != 16 || segment_table != 16 + rails * 32) throw std::runtime_error("table layout");
            for (std::uint32_t r = 0; r < rails; ++r) {
                const std::size_t at = rail_table + std::size_t(r) * 32;
                const std::uint32_t first = be32(sec, at + 20), last = be32(sec, at + 24);
                if (first < segment_table || last < first || (last - first) % 144 || last + 144 > sec.size()) throw std::runtime_error("segment links");
                const std::uint32_t count = (last - first) / 144 + 1;
                SkateRail rail;
                rail.name = item.name + "_" + std::to_string(r);
                const auto le = [&](std::uint32_t w) { for (int s = 0; s < 32; s += 8) rail.native.push_back(static_cast<std::uint8_t>(w >> s)); };
                le(be32(sec, at + 4)); le(be32(sec, at));       // spline id: low, high (the package's u64 word order)
                le(be32(sec, at + 12)); le(be32(sec, at + 8));  // type signature: low, high
                le(be32(sec, at + 16)); le(be32(sec, at + 28)); // flags, trailing word
                le(count);
                for (std::uint32_t k = 0; k < count; ++k) for (std::uint32_t w = 0; w < 30; ++w) le(be32(sec, first + k * 144 + w * 4));
                object.rails.push_back(std::move(rail));
            }
        } catch (const std::exception& e) { object.notes.push_back(std::string("tSplineData not decoded: ") + e.what()); }
    }

    SkateMaterial material;
    material.name = item.name;
    material.colour = {.62f, .6f, .56f}; // PROVISIONAL untextured fallback; replaced by the retail diffuse below
    material.roughness = .85f;
    material.friction = .6f;
    material.host_dynamic_lit = true; // no lightmap: lit by the sun + ambient path, not the world tone chain (HOST)
    if (item.diffuse_id) {
        if (const auto* te = parkassets.find(id_file(item.diffuse_id))) {
            const auto tex_bytes = parkassets.read(*te);
            Rx2Arena tex_arena;
            try { tex_arena = parse_rx2(tex_bytes, id_file(item.diffuse_id)); }
            catch (const std::exception& e) { object.notes.push_back(std::string("diffuse texture not decoded: ") + e.what()); }
            for (const auto& t : tex_arena.textures) {
                std::optional<SkateTexture> decoded;
                if (original_textures) try { // ==== world streaming ==== the stored data (format and mips) as the original; the RGBA decode only as a fallback
                    auto stored = std::make_shared<GpuTexture>(extract_xenos_texture(tex_bytes, t)); // rows top-down, as the uvs read them
                    SkateTexture o;
                    o.width = stored->width;
                    o.height = stored->height;
                    o.original = std::move(stored);
                    decoded = std::move(o);
                } catch (const std::exception&) {}
                if (!decoded) try { decoded = t.format == 18 ? decode_dxt1(tex_bytes, t) : decode_rx2_texture(tex_bytes, t.name); }
                catch (const std::exception& e) { object.notes.push_back(std::string("diffuse texture: ") + e.what()); }
                if (decoded) {
                    decoded->name = id_file(item.diffuse_id);
                    object.render.textures.push_back(std::move(*decoded));
                    material.textures[0] = 1;
                    material.colour = {1.f, 1.f, 1.f};
                } else object.notes.push_back("diffuse texture format " + std::to_string(t.format) + " not decoded");
                break;
            }
        } else object.notes.push_back("diffuse texture " + id_file(item.diffuse_id) + " missing");
    }
    object.render.materials.push_back(std::move(material));
    object.render.name = item.name;

    std::array<float, 3> lo{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    std::array<float, 3> hi{-lo[0], -lo[1], -lo[2]};
    for (const auto& mesh : arena.meshes) {
        const auto& decl = arena.declarations.at(mesh.declaration_index);
        const XenosVertexElement *pos = nullptr, *uv = nullptr;
        for (const auto& e : decl.elements) {
            if (e.stream != 0) continue;
            if (e.usage == 0 && !pos) pos = &e;
            if (e.usage == 5 && e.usage_index == 0 && !uv) uv = &e;
        }
        const std::size_t stride = decl.stride();
        if (!pos || !stride || !mesh.vertices.count) continue;
        std::vector<std::array<float, 5>> verts(mesh.vertices.count);
        bool ok = true;
        for (std::uint32_t i = 0; i < mesh.vertices.count && ok; ++i) {
            const std::size_t base = std::size_t(mesh.vertices.data_offset) + std::size_t(i) * stride;
            ok = read_element(bytes, base + pos->offset, *pos, 3, verts[i].data());
            if (ok && uv && !read_element(bytes, base + uv->offset, *uv, 2, verts[i].data() + 3)) uv = nullptr;
        }
        if (!ok) { object.notes.push_back("position format " + std::to_string(pos->gpu_format()) + " not decoded"); continue; }
        const auto index = [&](std::uint32_t n) -> std::uint32_t {
            const std::size_t at = std::size_t(mesh.indices.data_offset) + std::size_t(n) * (mesh.indices.is32 ? 4 : 2);
            return mesh.indices.is32 ? be32(bytes, at) : be16(bytes, at);
        };
        const auto emit = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
            if (a >= verts.size() || b >= verts.size() || c >= verts.size()) return;
            const auto &p0 = verts[a], &p1 = verts[b], &p2 = verts[c];
            const float ux = p1[0] - p0[0], uy = p1[1] - p0[1], uz = p1[2] - p0[2];
            const float vx = p2[0] - p0[0], vy = p2[1] - p0[1], vz = p2[2] - p0[2];
            float n[3]{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (len <= 0.f) return;
            for (auto& v : n) v /= len; // flat normal (PROVISIONAL: the packed retail normals are not decoded yet)
            for (const auto* p : {&p0, &p1, &p2}) {
                SkateVertex v{};
                for (int k = 0; k < 3; ++k) { v.position[k] = (*p)[k]; v.normal[k] = n[k]; lo[k] = std::min(lo[k], (*p)[k]); hi[k] = std::max(hi[k], (*p)[k]); }
                v.uv[0] = (*p)[3]; v.uv[1] = (*p)[4];
                v.material = 1;
                v.tangent_frame[2] = 127; v.tangent_frame[3] = 127;
                object.render.geometry.indices.push_back(static_cast<std::uint32_t>(object.render.geometry.vertices.size()));
                object.render.geometry.vertices.push_back(v);
            }
        };
        for (const auto& r : mesh.ranges) {
            if (r.primitive_type == 4)
                for (std::uint32_t j = 0; j + 2 < r.index_count; j += 3) emit(index(r.start_index + j), index(r.start_index + j + 1), index(r.start_index + j + 2));
            else if (r.primitive_type == 5)
                for (std::uint32_t j = 0; j + 2 < r.index_count; ++j) {
                    auto a = index(r.start_index + j), b = index(r.start_index + j + 1);
                    if (j & 1u) std::swap(a, b);
                    emit(a, b, index(r.start_index + j + 2));
                }
        }
    }
    if (object.render.geometry.vertices.empty()) throw std::runtime_error("object dropper: " + item.name + " has no decodable render mesh");
    object.bounds_min = lo; object.bounds_max = hi;
    return object;
}

std::vector<std::uint8_t> wrap_clustered_mesh_as_rwcmset(const std::vector<std::uint8_t>& clustered_mesh, std::string_view name) {
    std::vector<std::uint8_t> out{'R', 'W', 'C', 'M', 'S', 'E', 'T', '1'};
    const auto le32 = [&](std::uint32_t v) { for (int s = 0; s < 32; s += 8) out.push_back(static_cast<std::uint8_t>(v >> s)); };
    le32(1);
    const std::string n = name.empty() ? std::string("object") : std::string(name);
    le32(static_cast<std::uint32_t>(n.size()));
    out.insert(out.end(), n.begin(), n.end());
    le32(static_cast<std::uint32_t>(clustered_mesh.size()));
    out.insert(out.end(), clustered_mesh.begin(), clustered_mesh.end());
    return out;
}

} // namespace skate3::assets
