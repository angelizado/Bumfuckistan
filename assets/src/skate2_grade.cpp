// ==== skate 2 world ==== Skate 2's colour grade (assets/skate2_grade.hpp, research/SKATE2_WORLD.md "Colour grade").
#include "skate3/assets/skate2_grade.hpp"

#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/skate2_data.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace skate3::assets {
namespace {

std::uint16_t be16(std::span<const std::uint8_t> d, std::size_t at) {
    if (at + 2 > d.size()) throw std::runtime_error("Skate 2 grade: read outside a record");
    return static_cast<std::uint16_t>(d[at] << 8 | d[at + 1]);
}
std::uint32_t be32(std::span<const std::uint8_t> d, std::size_t at) {
    if (at + 4 > d.size()) throw std::runtime_error("Skate 2 grade: read outside a record");
    return std::uint32_t{d[at]} << 24 | std::uint32_t{d[at + 1]} << 16 | std::uint32_t{d[at + 2]} << 8 | d[at + 3];
}
float bef(std::span<const std::uint8_t> d, std::size_t at) { return std::bit_cast<float>(be32(d, at)); }

// The layer GUIDs: sLayerData 0x83024690 (the Rust port's LAYER_GUIDS[11] / [15] / [16]); RegisterStreamedTile 0x82ceb770
// compares the record's whole 64-bit GUID (+8): layer word << 32 | 0x03E387C2.
constexpr std::uint32_t kLayerGuidLow = 0x03E387C2u;
constexpr std::uint32_t kLayerRecord = 0x00EB000F; // tWorldPainterLayerData (Rust world_painter_layer_asset.rs)

// WorldPainter::Palette::kaTOC 0x82312480 (debug sk82_na_m.xex; the Rust port's world_painter_palette.rs PALETTE_TOC): the colour
// cube, fog and sky regions, (GUID high word, region name). GetTOCEntry scans all 0x16B entries for the first matching high word;
// these words are each the first of their value in the table (checked over the Rust port's whole table). PROVISIONAL: typed in from
// the Rust port's decode of the executable, not read from the user's own Skate 2 executable.
struct PaletteEntry { std::uint32_t word; std::string_view name; };
constexpr PaletteEntry kPaletteRegions[] = {
    {0x87, "cc_waterfront"}, {0x88, "cc_soho"}, {0x89, "cc_oldtown"}, {0x8a, "cc_financial"}, {0x8b, "cc_urbanrez"},
    {0x8c, "cc_slappy"}, {0x96, "cc_svm"}, {0x97, "cc_bigevent"}, {0x99, "cc_projects"}, {0x163, "cc_petes"},
    {0x184, "cc_bkup1"}, {0x185, "cc_bkup2"}, {0x186, "cc_bkup3"}, {0x187, "cc_bkup4"}, {0x19c, "cc_slappy_warehouse"},
    {0x19d, "cc_soho_skatepark"}, {0x1af, "cc_danny"}, {0x1b0, "cc_pure"}, {0x1b1, "cc_70s"}, {0x1b4, "cc_creature"},
    {0x159, "fog_default"}, {0x166, "fog_light"}, {0x167, "fog_dark"}, {0x169, "fog_haze"}, {0x170, "fog_def_far"},
    {0x17a, "fog_slappy"}, {0x17b, "fog_slappywarehouse"}, {0x182, "fog_inside"}, {0x183, "fog_warm"}, {0x188, "fog_waterfront"},
    {0x189, "fog_soho"}, {0x18a, "fog_oldtown"}, {0x18b, "fog_financial"}, {0x18c, "fog_rez"}, {0x18d, "fog_projects"},
    {0x1a8, "fog_femain"},
    {0x15a, "sky_default"}, {0x16a, "sky_waterfront"}, {0x16b, "sky_oldtown"}, {0x16c, "sky_rez"}, {0x16d, "sky_projects"},
    {0x16e, "sky_svm"}, {0x16f, "sky_soho"}, {0x171, "sky_festart"}, {0x172, "sky_femain"}, {0x17c, "sky_slappy"},
    {0x18e, "sky_financial"}, {0x18f, "sky_bkup1"}, {0x190, "sky_bkup2"}, {0x191, "sky_bkup3"}, {0x1a6, "sky_feship"},
    {0x1a9, "sky_danny"}, {0x1aa, "sky_pure"}, {0x1ab, "sky_70s"}, {0x1b2, "sky_creature"},
    // the exposure regions (the same table, the Rust port's world_painter_palette.rs)
    {0x15e, "exp_default"}, {0x164, "exp_bright"}, {0x165, "exp_dark"}, {0x173, "exp_lessbright"}, {0x174, "exp_oldtown"},
    {0x17d, "exp_slappy"}, {0x181, "exp_dark_area"}, {0x192, "exp_bkup1"}, {0x193, "exp_bkup2"}, {0x19e, "exp_festart"},
    {0x19f, "exp_femain"}, {0x1a0, "exp_fefreeskate"}, {0x1a1, "exp_feparty"}, {0x1a2, "exp_feship"}, {0x1b3, "exp_creature"},
    {0x1b5, "exp_matrix"}, {0x1b6, "exp_slappy_warehouse"}, {0x1b7, "exp_soho"},
};

std::uint64_t layer_tile(Skate2Layer layer, std::uint32_t tile) { return std::uint64_t{static_cast<std::uint32_t>(layer)} << 32 | tile; }

// GenTileId 0x82ceabe0 (the Rust port's tile_id): rounded divisions, floor, width products, (x + 1) x -100000, the 64-bit
// conversions and the low-word subtraction, all in single precision.
std::uint32_t tile_id(float x, float z, float width_x, float width_z) {
    if (std::isnan(x) || std::isnan(z)) throw std::runtime_error("Skate 2 grade: NaN tile position");
    const float xf = std::floor(x / width_x), zf = std::floor(z / width_z);
    const float xs = width_x * xf, zs = width_z * zf;
    const float x_scaled = (xs + 1.0f) * -100000.0f;
    const auto low = [](float v) {
        if (!std::isfinite(v) || std::fabs(static_cast<double>(v)) >= 9.2233720368547758e18) throw std::runtime_error("Skate 2 grade: tile id overflow");
        return static_cast<std::uint32_t>(static_cast<std::int64_t>(v));
    };
    return low(zs) - low(x_scaled);
}

// vcmpbfp. all in bounds: -b <= a <= b in both lanes (NaN fails).
bool in_bounds(float dx, float dz, float hx, float hz) { return dx <= hx && dx >= -hx && dz <= hz && dz >= -hz; }

// WorldPainter::DoQuadTreeLookup 0x82cea8b8 (the Rust port's quad_tree_lookup): root centre +0, half width +16, node count +32,
// root offset +36 (relative to the tree); a node is four signed child indices then the dictionary index (10 bytes); a first child
// of 0xFFFF is a leaf. Child centres = half x quad[i] + centre with quad (-1,-1) (-1,1) (1,-1) (1,1); the first child holding the
// point wins. -1 (no value) for a point outside the tree.
std::optional<std::uint16_t> quad_tree_lookup(std::span<const std::uint8_t> tree, float x, float z) {
    if (be32(tree, 32) == 0) return std::nullopt;
    const std::size_t root = be32(tree, 36);
    float cx = bef(tree, 0), cz = bef(tree, 4), hx = bef(tree, 16), hz = bef(tree, 20);
    static constexpr float quad[4][2]{{-1.f, -1.f}, {-1.f, 1.f}, {1.f, -1.f}, {1.f, 1.f}};
    std::int16_t index = 0;
    for (int guard = 0; guard < 64; ++guard) {
        if (!in_bounds(x - cx, z - cz, hx, hz)) return std::nullopt;
        const std::size_t node = root + static_cast<std::size_t>(static_cast<std::int32_t>(index) * 10);
        std::uint16_t children[4];
        for (int c = 0; c < 4; ++c) children[c] = be16(tree, node + 2 * c);
        if (children[0] == 0xFFFF) return be16(tree, node + 8);
        hx *= 0.5f, hz *= 0.5f;
        int chosen = -1;
        float ncx = 0.f, ncz = 0.f;
        for (int c = 0; c < 4 && chosen < 0; ++c) {
            const float ccx = std::fma(hx, quad[c][0], cx), ccz = std::fma(hz, quad[c][1], cz);
            if (in_bounds(x - ccx, z - ccz, hx, hz)) chosen = c, ncx = ccx, ncz = ccz;
        }
        if (chosen < 0) return std::nullopt;
        index = std::bit_cast<std::int16_t>(children[chosen]);
        cx = ncx, cz = ncz;
    }
    throw std::runtime_error("Skate 2 grade: quad tree deeper than 64 levels");
}

// The region word of a dictionary index (the Rust port's dictionary_region_word): entry count +0, entry table +12 (8-byte slots
// whose first word is the entry's offset, both relative to the dictionary); the entry's first word is the region.
std::optional<std::uint32_t> dictionary_region(std::span<const std::uint8_t> dictionary, std::uint16_t index) {
    // HOST: native asserts and reads on for an index past the entries (the 0xFFFF of an unpainted leaf included); a miss here.
    if (index >= be32(dictionary, 0)) return std::nullopt;
    const std::size_t table = be32(dictionary, 12);
    const std::size_t entry = be32(dictionary, table + std::size_t{index} * 8);
    return be32(dictionary, entry);
}

} // namespace

SkateTexture decode_colour_cube(std::span<const std::uint8_t> bytes, std::string name) {
    if (bytes.size() != 32 * 32 * 32 * 3) throw std::runtime_error("colour cube " + name + ": not 32^3 RGB (" + std::to_string(bytes.size()) + " bytes)");
    SkateTexture out;
    out.name = std::move(name);
    out.width = 1024;
    out.height = 32;
    out.rgba.resize(1024 * 32 * 4);
    std::vector<bool> seen(32 * 32 * 32);
    for (std::uint32_t z = 0; z < 32; ++z)
        for (std::uint32_t y = 0; y < 32; ++y)
            for (std::uint32_t x = 0; x < 32; ++x) {
                // XGRAPHICS::TileVolume 0x82c30c48 for the 32^3 ARGB cube (the Rust port's cube_texel_index).
                const auto micro = ((x & 7) + ((4 * y) & 24)) * 4, macro = (y >> 4) + 2 * (z >> 2), bank = ((y >> 3) + (z >> 2)) & 1;
                const auto offset = 2 * (2 * ((x >> 5) + macro) * 256 + (micro & ~15u)) + (micro & 15) + (z & 3) * 256 + ((16 * y) & 16);
                const auto swizzle = ((2 * ((x >> 3) + 2 * bank)) & 6) + bank;
                const auto index = (256 * ((8 * swizzle) & 8) + 256 * ((offset >> 6) & 7) + 32 * (swizzle & ~1u) + 8 * (offset & ~511u) + (offset & 63)) / 4;
                if (index >= seen.size() || seen[index]) throw std::runtime_error("colour cube: invalid tiled volume permutation");
                seen[index] = true;
                auto* dest = out.rgba.data() + 4 * (y * 1024 + z * 32 + x);
                for (unsigned c = 0; c < 3; ++c) dest[c] = bytes[index * 3 + c];
                dest[3] = 255;
            }
    return out;
}

std::shared_ptr<const Skate2ColourGrade> Skate2ColourGrade::load(const std::filesystem::path& data, std::span<const Skate2CubeLayerRecord> layer) {
    const auto began = std::chrono::steady_clock::now();
    auto out = std::make_shared<Skate2ColourGrade>();

    // ---- the cubes: every colour_cube collection of skater.vlt that names a file (ASyncLoad 0x8284dad4 refuses an empty name)
    const auto vault_shared = skate2_vault(data);
    const auto& vault = *vault_shared;
    const Skate2Big cube_big(data / "big" / "colourcubes.big");
    const auto cube_class = attrib_hash64("colour_cube");
    constexpr std::uint64_t kFileName = 0xBE88128A30BE926Eull; // colour_cube's file name (the Rust port's CUBE_FILE_KEY)
    std::size_t unshipped = 0;
    for (const auto& c : vault.collections()) {
        if (c.class_key != cube_class) continue;
        const auto file = vault.resolve_field(c, kFileName);
        if (!file || !file->value || !file->value->is_text()) continue;
        const auto name = file->value->text();
        if (name.empty()) continue;
        const auto bytes = cube_big.read("data/colourcubes/" + name);
        if (!bytes) { ++unshipped; continue; } // the vault names unreleased cubes; UpdateColourCube keeps the current one
        out->cubes_.emplace(c.key, decode_colour_cube(*bytes, name));
    }

    // Diagnostic: Skate 2's normal grade matrix (post_fx 0x2d9c5e5c45ce93dc, the PostFX constructor 0x8283980c; ApplyFX_NEW 0x82823f08
    // of contrast, midpoint, saturation, add, multiply), which Skate 2 applies before the cube and this port does not yet.
    if (const auto* matrix = vault.find_collection(attrib_hash64("post_fx"), 0x2D9C5E5C45CE93DCull)) {
        std::cout << "SKATE2_GRADE post_fx colour matrix:";
        for (const auto field : {0x297A6D21445AE451ull, 0xF50A2257B30758CAull, 0xEB1A6826B18E44A3ull, 0x04394C39632A1F2Dull, 0x5F75DF46F653CE96ull}) {
            const auto v = vault.resolve_field(*matrix, field);
            std::cout << ' ';
            if (!v || !v->value) { std::cout << '-'; continue; }
            for (std::size_t at = 0; at + 4 <= v->value->raw.size() && at < 12; at += 4)
                std::cout << (at ? "," : "") << bef(v->value->raw, at);
        }
        std::cout << " (contrast midpoint saturation add multiply)\n";
    }

    // ---- the fog and sky collections (the Rust port's EnvironmentLighting::load: every material_fog collection's colour, power,
    // start, strength, end; every material_sky collection's m_params elements 0 and 1)
    {
        const auto fog_class = attrib_hash64("material_fog"), sky_class = attrib_hash64("material_sky");
        constexpr std::uint64_t kFogColour = 0x6168551A6D8B1750ull, kFogPower = 0x98075C22D130B9B1ull, kFogStart = 0xFF6A0D91F34FF75Aull,
                                kFogStrength = 0xF493615B931ED5B5ull, kFogEnd = 0x23CFEFFD80979581ull;
        std::size_t unreadable_fogs = 0;
        for (const auto& c : vault.collections()) {
            if (c.class_key == fog_class) {
                const auto number = [&](std::uint64_t key, std::size_t lanes) -> std::optional<std::array<float, 4>> {
                    const auto f = vault.resolve_field(c, key);
                    if (!f || !f->value || f->value->raw.size() < 4 * lanes) return std::nullopt;
                    std::array<float, 4> v{};
                    for (std::size_t k = 0; k < lanes; ++k) v[k] = bef(f->value->raw, 4 * k);
                    return v;
                };
                const auto colour = number(kFogColour, 4), power = number(kFogPower, 1), start = number(kFogStart, 1),
                           strength = number(kFogStrength, 1), end = number(kFogEnd, 1);
                if (!colour || !power || !start || !strength || !end) { ++unreadable_fogs; continue; }
                out->fogs_.emplace(c.key, Skate2Fog{*colour, (*power)[0], (*start)[0], (*strength)[0], (*end)[0]});
            } else if (c.class_key == sky_class) {
                std::array<std::array<float, 4>, 2> params{};
                if (const auto f = vault.resolve_field(c, "m_params"); f && f->value && f->value->array) {
                    const auto rows = f->value->vector4_array();
                    for (std::size_t k = 0; k < 2 && k < rows.size(); ++k) params[k] = rows[k];
                }
                out->skies_.emplace(c.key, params);
            }
        }
        const auto fog_default = out->fogs_.find(kSkate2DefaultColourCube);
        const auto sky_default = out->skies_.find(kSkate2DefaultColourCube);
        if (fog_default == out->fogs_.end() || sky_default == out->skies_.end())
            throw std::runtime_error("Skate 2 environment: material_fog / material_sky default collections absent");
        const auto& f = fog_default->second;
        const auto& s = sky_default->second;
        std::printf("SKATE2_ENV %zu fogs (%zu unreadable), %zu skies; fog/default colour %g,%g,%g power %g near %g max %g far %g; "
                    "sky/default %g,%g,%g,%g | %g,%g,%g,%g\n", out->fogs_.size(), unreadable_fogs, out->skies_.size(), f.colour[0], f.colour[1],
                    f.colour[2], f.power, f.start, f.strength, f.end, s[0][0], s[0][1], s[0][2], s[0][3], s[1][0], s[1][1], s[1][2], s[1][3]);
        std::fflush(stdout);
    }

    // ---- the painted layers: one tile per record and layer (RegisterStreamedTile 0x82ceb770: the tree's centre - half width and
    // its full width, registration_coordinates, then GenTileId). Records in asset id order; a tile painted twice keeps the first.
    std::vector<const Skate2CubeLayerRecord*> ordered;
    for (const auto& r : layer) ordered.push_back(&r);
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto* a, const auto* b) { return a->asset_id < b->asset_id; });
    std::size_t duplicates = 0, unreadable = 0;
    for (const auto* r : ordered) {
        try {
            const float cx = bef(r->tree, 0), cz = bef(r->tree, 4), hx = bef(r->tree, 16), hz = bef(r->tree, 20);
            const auto id = tile_id(cx - hx, cz - hz, hx * 2.f, hz * 2.f);
            if (!out->tiles_.emplace(layer_tile(r->layer, id), Tile{r->tree, r->dictionary}).second) ++duplicates;
        } catch (const std::exception&) { ++unreadable; }
    }
    std::cout << "SKATE2_GRADE " << out->cubes_.size() << " colour cubes (" << unshipped << " not shipped), layer tiles: eColorCube "
              << out->tile_count(Skate2Layer::colour_cube) << ", eFog " << out->tile_count(Skate2Layer::fog) << ", eSky "
              << out->tile_count(Skate2Layer::sky) << ", eExposure " << out->tile_count(Skate2Layer::exposure) << " (" << layer.size() << " records, " << duplicates << " repeated, " << unreadable
              << " unreadable), default " << out->name(kSkate2DefaultColourCube) << ", "
              << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
    return out;
}

std::size_t Skate2ColourGrade::tile_count(Skate2Layer layer) const {
    std::size_t n = 0;
    for (const auto& [key, tile] : tiles_) n += (key >> 32) == static_cast<std::uint32_t>(layer);
    return n;
}

void collect_skate2_cube_layer(std::span<const std::uint8_t> a, std::uint64_t asset_id, std::vector<Skate2CubeLayerRecord>& out) {
    if (a.size() < 0x40 || a[0] != 0x89 || a[1] != 'R' || a[2] != 'W' || a[3] != '4') return;
    // RW4 arena: record count +0x20, directory +0x30, 24-byte entries (offset, ?, size, ?, ?, type) (tools/livingworld/arena_streams.py).
    const auto count = be32(a, 0x20), directory = be32(a, 0x30);
    struct Dir { std::uint32_t offset, size, type; };
    std::vector<Dir> dir(count);
    for (std::uint32_t i = 0; i < count; ++i) dir[i] = {be32(a, directory + 24 * i), be32(a, directory + 24 * i + 8), be32(a, directory + 24 * i + 20)};
    // tWorldPainterLayerData: the quad tree (+0) and the dictionary (+4) as arena object ids (Fixup 0x829c7858), the GUID (+8).
    const auto object = [&](std::uint32_t index) {
        if (index >= count || std::size_t{dir[index].offset} + dir[index].size > a.size()) throw std::runtime_error("Skate 2 grade: layer object outside its arena");
        return std::vector<std::uint8_t>(a.begin() + dir[index].offset, a.begin() + dir[index].offset + dir[index].size);
    };
    for (const auto& d : dir) {
        if (d.type != kLayerRecord || d.size < 16) continue;
        if (be32(a, d.offset + 12) != kLayerGuidLow) continue;
        const auto word = be32(a, d.offset + 8);
        for (const auto layer : {Skate2Layer::colour_cube, Skate2Layer::fog, Skate2Layer::sky, Skate2Layer::exposure})
            if (word == static_cast<std::uint32_t>(layer)) out.push_back({asset_id, object(be32(a, d.offset)), object(be32(a, d.offset + 4)), layer});
    }
}

std::uint64_t Skate2ColourGrade::layer_key(Skate2Layer layer, float x, float z) const {
    // LayerMan::GetAttribData 0x82ceaf50: the 128-unit tile, the layer, DoQuadTreeLookup, the dictionary region word, the first
    // palette entry with that GUID high word, Attrib::StringToKey (StringHash64) of its name (these layers are not lower-cased).
    // Every miss is key 0.
    const auto found = tiles_.find(layer_tile(layer, tile_id(x, z, 128.f, 128.f)));
    if (found == tiles_.end()) return 0;
    try {
        const auto index = quad_tree_lookup(found->second.tree, x, z);
        if (!index) return 0;
        const auto region = dictionary_region(found->second.dictionary, *index);
        if (!region) return 0;
        for (const auto& p : kPaletteRegions)
            if (p.word == *region) return attrib_hash64(p.name);
    } catch (const std::exception&) {
    }
    return 0;
}

const SkateTexture* Skate2ColourGrade::cube(std::uint64_t key) const {
    const auto found = cubes_.find(key);
    return found == cubes_.end() ? nullptr : &found->second;
}

std::string Skate2ColourGrade::name(std::uint64_t key) const {
    if (const auto* c = cube(key)) return c->name;
    for (const auto& p : kPaletteRegions)
        if (attrib_hash64(p.name) == key) return std::string(p.name);
    if (key == kSkate2DefaultColourCube) return "default";
    char text[24];
    std::snprintf(text, sizeof text, "%016llX", static_cast<unsigned long long>(key));
    return text;
}

std::shared_ptr<const SkateTexture> ColourCubeBlend::update(const Skate2ColourGrade& grade, std::uint64_t frame_key, float dt) {
    // The painted cube when it is shipped, else the current one, else colour_cube/default (the Rust port's update_cube).
    const std::uint64_t key = grade.cube(frame_key) ? frame_key : current_ != 0 ? current_ : kSkate2DefaultColourCube;
    if (current_ == 0) {
        const auto* texels = grade.cube(key);
        if (!texels) return nullptr;
        current_ = target_ = key;
        current_texels_ = target_texels_ = texels;
        blend_ = 1.f;
    } else if (blend_ >= 1.f && key != current_) {
        target_texels_ = grade.cube(key);
        target_ = key;
        blend_ = 0.f;
    } else if (blend_ >= 1.f && uploaded_) {
        return nullptr;
    }
    // BLEND_INC 0x82ff0234 = 1/360 a 60 Hz presentation tick: six seconds whatever the frame rate. VMXBlend2 blends the bytes as
    // floats (vcuxwfp8), multiply + fmadd, then truncates back to bytes (vcfpuxws8) before the trilinear lookup samples them.
    const float t = std::min(blend_ + dt / 6.f, 1.f);
    auto out = std::make_shared<SkateTexture>();
    out->name = t >= 1.f ? target_texels_->name : current_texels_->name + " -> " + target_texels_->name;
    out->width = 1024;
    out->height = 32;
    out->rgba.resize(current_texels_->rgba.size());
    const auto& a = target_texels_->rgba;
    const auto& b = current_texels_->rgba;
    for (std::size_t i = 0; i < out->rgba.size(); ++i) {
        if (i % 4 == 3) { out->rgba[i] = 255; continue; }
        const float v = std::fma(static_cast<float>(b[i]) / 256.f, 1.f - t, static_cast<float>(a[i]) / 256.f * t) * 256.f;
        out->rgba[i] = static_cast<std::uint8_t>(std::clamp(v, 0.f, 255.f));
    }
    blend_ = t;
    if (blend_ >= 1.f) {
        current_ = target_;
        current_texels_ = target_texels_;
    }
    uploaded_ = true;
    return out;
}

void Skate2EnvironmentBlend::Value::change(const std::array<float, 4>& target) {
    // BlendAttrib::Change 0x8283bcf0: begin = the current value, end = the target, lerp 0
    const float remaining = 1.f - lerp;
    for (int k = 0; k < 4; ++k) begin[k] = std::fma(begin[k], remaining, end[k] * lerp);
    end = target;
    lerp = 0.f;
}

std::array<float, 4> Skate2EnvironmentBlend::Value::update(float dt) {
    // BlendAttrib::Update 0x8283bc48: lerp' = fmadds(1 / 5 s, dt, lerp), fsel to exactly 1 at the end; fmadds(1 - lerp, begin, end x lerp)
    const float next = std::fma(1.f / 5.f, dt, lerp);
    lerp = next - 1.f >= 0.f ? 1.f : next;
    const float remaining = 1.f - lerp;
    std::array<float, 4> v{};
    for (int k = 0; k < 4; ++k) v[k] = std::fma(begin[k], remaining, end[k] * lerp);
    return v;
}

Skate2EnvironmentBlend::Frame Skate2EnvironmentBlend::update(const Skate2ColourGrade& grade, std::uint64_t fog_key, std::uint64_t sky_key, float dt) {
    const auto fog_lanes = [](const Skate2Fog& f) { return std::array<float, 4>{f.end, f.strength, f.start, f.power}; };
    if (!started_) { // RenderMan::RenderMan: both settled on `default`
        const auto& f = grade.fogs().at(kSkate2DefaultColourCube);
        const auto& s = grade.skies().at(kSkate2DefaultColourCube);
        fog_colour_.begin = fog_colour_.end = fog_colour_.fallback = f.colour;
        fog_scalars_.begin = fog_scalars_.end = fog_scalars_.fallback = fog_lanes(f);
        for (int k = 0; k < 2; ++k) sky_[k].begin = sky_[k].end = sky_[k].fallback = s[k];
        fog_key_ = sky_key_ = kSkate2DefaultColourCube;
        started_ = true;
    }
    if (fog_key != fog_key_) { // ChangeCollection 0x8283d7b8: the collection's values, else the defaults
        fog_key_ = fog_key;
        const auto found = grade.fogs().find(fog_key);
        fog_colour_.change(found != grade.fogs().end() ? found->second.colour : fog_colour_.fallback);
        fog_scalars_.change(found != grade.fogs().end() ? fog_lanes(found->second) : fog_scalars_.fallback);
    }
    if (sky_key != sky_key_) { // ChangeCollection 0x8283c038
        sky_key_ = sky_key;
        const auto found = grade.skies().find(sky_key);
        for (int k = 0; k < 2; ++k) sky_[k].change(found != grade.skies().end() ? found->second[k] : sky_[k].fallback);
    }
    const auto colour = fog_colour_.update(dt);
    const auto lanes = fog_scalars_.update(dt);
    const float end = lanes[0], strength = lanes[1], start = lanes[2], power = lanes[3];
    // UpdateRenderParams 0x82852780's packing (the Rust port's FogAttributes::constants)
    Frame out;
    const float range = end - start;
    out.fog_k1 = {1.f / range, (-1.f / range) * start, power, 0.f};
    out.fog_colour = {colour[0] * strength, colour[1] * strength, colour[2] * strength, -strength};
    out.sky = {sky_[0].update(dt), sky_[1].update(dt)};
    return out;
}

namespace {
// RwHash64String (the Rust port's rw_hash64_string): FNV-1, multiply then xor.
std::uint64_t rw_hash64_string(std::string_view text) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (const char c : text) h = (h * 0x100000001B3ull) ^ static_cast<std::uint8_t>(c);
    return h;
}
} // namespace

std::shared_ptr<const Skate2Sun> Skate2Sun::load(const std::filesystem::path& data) {
    constexpr std::uint64_t kWorldLocation = 0xEC763034105B866Bull; // GetWorldRenderLocation's default (no explicit location)
    constexpr std::uint64_t kSunVector = 0x1C70490308C534F2ull;     // render_locations sun vector (float3)
    constexpr std::uint64_t kSunMapFlag = 0x9B497535FEAFC4B5ull;    // render_locations layout byte 3: ask SunLightMan
    constexpr std::uint64_t kSunMapCollection = 0x1C70490308C534F2ull; // rendering collection SetTexturePointers 0x8284e3f0 reads
    constexpr std::uint64_t kSunMapTexture = 0xE1D4C5C744E84DD8ull, kSunMapMin = 0xFB5B9BFEA84B1155ull, kSunMapMax = 0x71B0A3A189B8BD3Full;
    const auto vault_shared = skate2_vault(data);
    const auto& vault = *vault_shared;
    const auto value = [&](std::string_view cls, std::uint64_t collection, std::uint64_t key) -> const AttribValue& {
        const auto* c = vault.find_collection(attrib_hash64(cls), collection);
        if (!c) throw std::runtime_error("Skate 2 sun: " + std::string(cls) + " collection missing");
        const auto f = vault.resolve_field(*c, key);
        if (!f || !f->value) throw std::runtime_error("Skate 2 sun: " + std::string(cls) + " field missing");
        return *f->value;
    };
    auto out = std::make_shared<Skate2Sun>();
    const auto& vector = value("render_locations", kWorldLocation, kSunVector).raw;
    out->vector_ = {bef(vector, 0), bef(vector, 4), bef(vector, 8)};
    const auto& flag = value("render_locations", kWorldLocation, kSunMapFlag).raw;
    out->map_requested_ = !flag.empty() && flag.front() != 0;
    if (!out->map_requested_) return out;

    const auto& name = value("rendering", kSunMapCollection, kSunMapTexture);
    if (!name.is_text()) throw std::runtime_error("Skate 2 sun: the map's texture name is not text");
    out->map_name_ = name.text();
    const auto& min = value("rendering", kSunMapCollection, kSunMapMin).raw;
    const auto& max = value("rendering", kSunMapCollection, kSunMapMax).raw;
    out->min_[0] = bef(min, 0), out->min_[1] = bef(min, 4), out->max_[0] = bef(max, 0), out->max_[1] = bef(max, 4);
    for (int k = 0; k < 2; ++k) {
        out->scale_[k] = 1.f / (out->max_[k] - out->min_[k]);
        out->offset_[k] = out->min_[k] / (out->min_[k] - out->max_[k]);
    }

    // LoadWorldMapAsset 0x82851d10: the texture "<name>.Texture" of the boot arena; the A8R8G8B8 LoadWorldMapImage reads the locked
    // (untiled) surface's bytes 1, 2, 3 of each texel at the fetch constant's pitch (dword 0 bits 22..30, in 32-texel units).
    const Skate2Big boot(data / "big" / "miscboot.big");
    const auto rx2 = boot.read("data/content/textures/globaltextures.rx2");
    if (!rx2) throw std::runtime_error("Skate 2 sun: globaltextures.rx2 missing from miscboot.big");
    const auto arena = parse_rx2(*rx2, "globaltextures.rx2");
    const std::string want = out->map_name_ + ".Texture";
    const auto guid = rw_hash64_string(want);
    const Rx2Texture* texture = nullptr;
    for (const auto& t : arena.textures)
        if (t.name == want || (t.guid && *t.guid == guid)) { texture = &t; break; }
    if (!texture) throw std::runtime_error("Skate 2 sun: " + want + " missing from globaltextures.rx2");
    if (texture->format != 6 || texture->tiled) throw std::runtime_error("Skate 2 sun: " + want + " is not LIN_A8R8G8B8 (format " + std::to_string(texture->format) + ")");
    out->width_ = std::max(texture->width, 1u);
    out->height_ = std::max(texture->height, 1u);
    const std::size_t pitch = std::size_t{(texture->fetch[0] >> 22) & 0x1FFu} * 32u * 4u;
    const std::size_t row_bytes = std::size_t{out->width_} * 4u;
    if (texture->data_offset > rx2->size() || texture->data_size > rx2->size() - texture->data_offset)
        throw std::runtime_error("Skate 2 sun: the map's texels lie outside globaltextures.rx2");
    const std::span<const std::uint8_t> payload(rx2->data() + texture->data_offset, texture->data_size);
    out->pixels_.reserve(std::size_t{out->width_} * out->height_);
    for (std::size_t row = 0; row < out->height_; ++row) {
        const std::size_t start = row * pitch;
        if (start + row_bytes > payload.size()) throw std::runtime_error("Skate 2 sun: the map's payload is shorter than its surface");
        for (std::size_t x = 0; x < out->width_; ++x) {
            const auto* texel = payload.data() + start + 4 * x;
            out->pixels_.push_back({texel[1], texel[2], texel[3]});
        }
    }
    return out;
}

std::array<float, 3> Skate2Sun::at(float x, float, float z) const {
    std::array<float, 3> v = vector_;
    if (map_requested_ && !pixels_.empty()) {
        // GetSunPosition after its map checks: (x, z) through the transform, SampleBilinear, then c x 2/255 - 1 fused (fmsubs
        // operand 0x3c008081).
        const float s = scale_[0] * x + offset_[0], t = scale_[1] * z + offset_[1];
        // SampleBilinear 0x82826fc0: fsel clamps (<= 0 gives 0, > 1 or NaN gives 1), fctiwz truncation, the lower corner clamped to
        // the last texel and the upper one to min(corner + 1, last); the blue lane is summed in the other order (the Rust port's
        // register order).
        const auto clamp01 = [](float value) {
            value = -value >= 0.f ? 0.f : value;
            return 1.f - value >= 0.f ? value : 1.f;
        };
        const int width = static_cast<int>(width_), height = static_cast<int>(height_);
        const float fx = clamp01(s) * static_cast<float>(width_), fy = clamp01(t) * static_cast<float>(height_);
        const int x0 = std::min(static_cast<int>(fx), width - 1), y0 = std::min(static_cast<int>(fy), height - 1);
        const int x1 = x0 + 1 < width - 1 ? x0 + 1 : width - 1, y1 = y0 + 1 < height - 1 ? y0 + 1 : height - 1;
        const float frac_x = fx - static_cast<float>(x0), frac_y = fy - static_cast<float>(y0);
        const float inverse_x = 1.f - frac_x, inverse_y = 1.f - frac_y;
        const auto texel = [&](int tx, int ty, int c) { return static_cast<float>(pixels_[static_cast<std::size_t>(ty * width + tx)][c]); };
        float lane[3];
        for (int c = 0; c < 2; ++c)
            lane[c] = std::fma(std::fma(texel(x1, y0, c), frac_x, texel(x0, y0, c) * inverse_x), inverse_y,
                               std::fma(texel(x1, y1, c), frac_x, texel(x0, y1, c) * inverse_x) * frac_y);
        lane[2] = std::fma(std::fma(texel(x1, y1, 2), frac_x, texel(x0, y1, 2) * inverse_x), frac_y,
                           std::fma(texel(x0, y0, 2), inverse_x, texel(x1, y0, 2) * frac_x) * inverse_y);
        const float two_over_255 = std::bit_cast<float>(0x3C008081u);
        for (int c = 0; c < 3; ++c) v[c] = std::fma(lane[c], two_over_255, -1.f);
    }
    // the sun vector normalized (the Rust port's normalized_light)
    const float inverse_length = 1.f / std::sqrt(std::fma(v[2], v[2], std::fma(v[1], v[1], v[0] * v[0])));
    return {v[0] * inverse_length, v[1] * inverse_length, v[2] * inverse_length};
}

std::string Skate2Sun::describe() const {
    char text[256];
    if (!map_requested_)
        std::snprintf(text, sizeof text, "vector (%g, %g, %g), no sun map", vector_[0], vector_[1], vector_[2]);
    else
        std::snprintf(text, sizeof text, "vector (%g, %g, %g), sun map %s %ux%u over x %g..%g z %g..%g", vector_[0], vector_[1], vector_[2],
                      map_name_.c_str(), width_, height_, min_[0], max_[0], min_[1], max_[1]);
    return text;
}

} // namespace skate3::assets
