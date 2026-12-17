// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/game_volume.hpp"
#include "skate3/assets/park_models.hpp" // decode_named_rx2_texture
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <set>
#include <stdexcept>
#include <charconv>
#include <cstdio>
#include <memory>
#include <unordered_map>
#include <unordered_set>

namespace skate3::assets {
namespace {

constexpr std::uint32_t version = 2;
constexpr std::uint32_t slot_header_size = 128;

[[noreturn]] void fail(const char* message) {
    throw std::runtime_error(std::string("Skate 1 BAM: ") + message);
}

std::uint32_t be32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 |
           std::uint32_t(p[2]) << 8 | p[3];
}

void read_exact(skate3::io::ifstream& stream, std::span<std::uint8_t> bytes) {
    if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
        fail("short read");
}

std::vector<std::uint8_t> read_table(const std::filesystem::path& path) {
    constexpr auto max_table_size = 64u * 1024 * 1024;
    const auto size = skate3::io::file_size(path);
    if (size < 24 || size > max_table_size) fail("invalid table size");
    skate3::io::ifstream in(path, std::ios::binary);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    read_exact(in, bytes);
    return bytes;
}

} // namespace

std::optional<std::filesystem::path> resolve_skate1_data(const std::filesystem::path& path) {
    std::error_code ec;
    // ==== Skate 1 ISO ==== the player's Skate 1 disc image (Xbox 360), read in place as Skate 3's and Skate 2's are
    // (game_volume.hpp): its files are <iso>\data\... to skate3::io. Skate 1 has no DLC or title update, the disc is all there is.
    if (skate3::io::is_regular_file(path, ec) && identify_container(path) == ContainerKind::disc_image) {
        try {
            mount_container(path);
        } catch (const std::exception&) {
            return std::nullopt;
        }
    }
    for (const auto& data : {path, path / "data"}) {
        const auto dir = data / "content" / "world" / "stream";
        if (skate3::io::is_regular_file(dir / "BAM.xst", ec) &&
            skate3::io::is_regular_file(dir / "BAM.xsm", ec) &&
            skate3::io::is_regular_file(dir / "BAM.xsf", ec))
            return data;
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> find_skate1_data() {
#ifdef _WIN32
    wchar_t* setting_buffer = nullptr;
    if (_wdupenv_s(&setting_buffer, nullptr, L"SKATE1_DATA") != 0) return std::nullopt;
    const std::unique_ptr<wchar_t, decltype(&std::free)> owned(setting_buffer, &std::free);
    const wchar_t* setting = owned.get();
#else
    const char* setting = std::getenv("SKATE1_DATA");
#endif
    if (!setting || !*setting) return std::nullopt;
    return resolve_skate1_data(std::filesystem::path(setting));
}

Skate1WorldStats visit_skate1_world(const std::filesystem::path& data_dir,
    const std::function<void(const AtocRecord&, std::span<const std::uint8_t>)>& visit, bool far_detail,
    std::unordered_map<std::uint64_t, std::vector<std::string>>* asset_cells, std::string_view stem) {
    const std::string s(stem);
    const auto dir = data_dir / "content" / "world" / "stream";
    const auto atoc = read_table(dir / (s + ".xst"));
    const auto table = parse_atoc(atoc);
    if (table.version != version) fail("expected a version 2 ATOC");

    const auto cmap = read_table(dir / (s + ".xsm"));
    constexpr std::size_t cmap_header = 32, cmap_entry = 40;
    if (cmap.size() < cmap_header || std::memcmp(cmap.data(), "CMAP", 4) != 0 ||
        be32(cmap.data() + 4) != version || be32(cmap.data() + 12) != table.table_id)
        fail("invalid CMAP header");
    Skate1WorldStats stats;
    stats.bytes_read = atoc.size() + cmap.size() + slot_header_size;
    stats.cells = be32(cmap.data() + 16);
    if (cmap_header + std::uint64_t(stats.cells) * cmap_entry != cmap.size())
        fail("CMAP cell count does not match table size");

    const auto sfil_path = dir / (s + ".xsf");
    const auto sfil_size = skate3::io::file_size(sfil_path);
    skate3::io::ifstream in(sfil_path, std::ios::binary);
    std::array<std::uint8_t, slot_header_size> header{};
    read_exact(in, header);
    if (std::memcmp(header.data(), "SFIL", 4) != 0 || be32(header.data() + 4) != version ||
        be32(header.data() + 12) != table.table_id || be32(header.data() + 16) != slot_header_size ||
        be32(header.data() + 20) != stats.cells)
        fail("invalid SFIL header");

    std::unordered_map<std::uint64_t, const AtocRecord*> records;
    records.reserve(table.records.size());
    for (const auto& record : table.records)
        if (!records.emplace(record.asset_id, &record).second) fail("duplicate ATOC asset ID");

    // ==== skate 1 world ==== The detail levels (research/SKATE1_WORLD.md "Detail levels"): BAM.xss (CSPA) gives every 200 m cell a
    // level byte, 0 = the near copy, 1 = the far copy of the SAME ground (lower-detail models and textures of their own). The game
    // shows one of the two; drawn together they are coplanar and fight for every pixel (walls and ground flicker). So the far cells
    // are read after the others, and a model or texture that only a far cell holds is left out when a near cell covers that cell's
    // box. Without BAM.xss every cell is read as before.
    std::vector<std::uint8_t> far_cell(stats.cells, 0);
    std::unordered_map<std::uint64_t, std::string> cell_names; // ==== skate 1 lods ==== BAM.xss cell id -> "c<x>_<z>_high|low"
    {
        std::error_code ec;
        const auto cspa_path = dir / (s + ".xss");
        if (skate3::io::is_regular_file(cspa_path, ec)) {
            const auto cspa = read_table(cspa_path);
            constexpr std::size_t cspa_header = 24, cspa_entry = 80;
            if (std::memcmp(cspa.data(), "CSPA", 4) != 0 || be32(cspa.data() + 4) != version || be32(cspa.data() + 12) != table.table_id ||
                cspa_header + std::uint64_t(be32(cspa.data() + 16)) * cspa_entry != cspa.size())
                fail("invalid CSPA table");
            struct Level { std::uint8_t level; std::array<std::uint32_t, 4> box; }; // the outer box: min x, min z, max x, max z (raw floats)
            std::unordered_map<std::uint64_t, Level> levels;
            std::set<std::array<std::uint32_t, 4>> near_boxes;
            for (std::size_t i = 0; i < be32(cspa.data() + 16); ++i) {
                const auto* e = cspa.data() + cspa_header + i * cspa_entry;
                const Level l{e[8], {be32(e + 16), be32(e + 24), be32(e + 32), be32(e + 40)}};
                levels.emplace(std::uint64_t(be32(e)) << 32 | be32(e + 4), l);
                if (l.level == 0) near_boxes.insert(l.box);
                if (asset_cells) {
                    const auto f = [&](std::size_t at) { return std::bit_cast<float>(be32(e + at)); };
                    const int x = static_cast<int>(std::lround((f(16) + f(32)) * 0.5f)), z = static_cast<int>(std::lround((f(24) + f(40)) * 0.5f));
                    cell_names.emplace(std::uint64_t(be32(e)) << 32 | be32(e + 4),
                                       "c" + std::to_string(x) + "_" + std::to_string(z) + (l.level == 0 ? "_high" : "_low"));
                }
            }
            for (std::size_t cell = 0; cell < stats.cells; ++cell) {
                const auto* entry = cmap.data() + cmap_header + cell * cmap_entry;
                const auto found = levels.find(std::uint64_t(be32(entry)) << 32 | be32(entry + 4));
                if (found != levels.end() && found->second.level != 0 && near_boxes.contains(found->second.box)) far_cell[cell] = 1;
            }
            stats.far_cells = static_cast<std::size_t>(std::count(far_cell.begin(), far_cell.end(), std::uint8_t{1}));
        }
    }
    std::unordered_set<std::uint64_t> seen;
    seen.reserve(records.size());
    std::vector<std::uint8_t> compressed;
    { // the cells' ranges, checked once in file order
        std::uint64_t previous_end = slot_header_size;
        for (std::size_t cell = 0; cell < stats.cells; ++cell) {
            const auto* entry = cmap.data() + cmap_header + cell * cmap_entry;
            const std::uint64_t cursor = be32(entry + 16), end = cursor + be32(entry + 20);
            if (cursor < previous_end || end > sfil_size || be32(entry + 24) > (end - cursor) / slot_header_size) fail("invalid CMAP cell range");
            previous_end = end;
        }
    }
    for (std::uint8_t pass = 0; pass < 2; ++pass) // 0: the global, near and unpaired cells; 1: the far copies
    for (std::size_t cell = 0; cell < stats.cells; ++cell) {
        if (far_cell[cell] != pass) continue;
        const auto* entry = cmap.data() + cmap_header + cell * cmap_entry;
        std::uint64_t cursor = be32(entry + 16);
        const std::uint64_t end = cursor + be32(entry + 20);
        const auto slots = be32(entry + 24);
        const std::string* cell_name = nullptr;
        static const std::string global_cell = "BAM_Global";
        if (asset_cells) {
            const auto found = cell_names.find(std::uint64_t(be32(entry)) << 32 | be32(entry + 4));
            cell_name = found != cell_names.end() ? &found->second : &global_cell;
        }
        for (std::uint32_t slot = 0; slot < slots; ++slot) {
            if (end - cursor < header.size()) fail("truncated asset slot");
            in.seekg(static_cast<std::streamoff>(cursor));
            read_exact(in, header);
            stats.bytes_read += header.size();
            const auto asset_id = std::uint64_t(be32(header.data())) << 32 | be32(header.data() + 4);
            const auto stored = be32(header.data() + 8);
            const auto stride = be32(header.data() + 16);
            const auto record = records.find(asset_id);
            if (record == records.end()) fail("SFIL asset ID is absent from ATOC");
            if (be32(header.data() + 12) != slot_header_size || stride % slot_header_size != 0 ||
                stride > end - cursor || stride < slot_header_size || stored > stride - slot_header_size)
                fail("invalid SFIL slot size");
            cursor += stride;
            ++stats.slots;
            if (cell_name) (*asset_cells)[asset_id].push_back(*cell_name);
            if (seen.insert(asset_id).second) {
                const auto& metadata = *record->second;
                if (pass == 1 && !far_detail && (metadata.asset_type == kAtocModel || metadata.asset_type == kAtocTexture)) {
                    ++(metadata.asset_type == kAtocModel ? stats.far_models_skipped : stats.far_textures_skipped);
                    continue; // only the far copy has it: not drawn while the near copy is
                }
                compressed.resize(stored);
                read_exact(in, compressed);
                stats.bytes_read += compressed.size();
                const auto compression = be32(metadata.raw.data() + 28);
                if (compression == 1) {
                    const auto bytes = refpack_decompress(compressed, metadata.total_size);
                    visit(metadata, bytes);
                } else if (compression == 0 && stored == metadata.total_size) {
                    visit(metadata, compressed);
                } else {
                    fail("unsupported ATOC compression");
                }
            }
        }
        if (cursor != end) fail("SFIL slots do not cover their CMAP cell");
    }
    stats.unique_assets = seen.size() - stats.far_models_skipped - stats.far_textures_skipped;
    return stats;
}

std::string_view skate1_colour_cube_name(std::uint32_t region) {
    switch (region) {
    case 0x87: return "cc_financial.rgb";
    case 0x88: return "cc_suburbs.rgb";
    case 0x89: return "cc_oldtown.rgb";
    case 0x8A: return "cc_park.rgb";
    case 0x8B: return "cc_urbanrez.rgb";
    case 0x8C: return "cc_danny.rgb";
    case 0x96: return "cc_xgames.rgb";
    case 0x97: return "cc_planb.rgb";
    case 0x99: return "cc_outskirts.rgb";
    default: return {};
    }
}

std::vector<std::uint8_t> read_skate1_colour_cube(const std::filesystem::path& data_dir, std::uint32_t region) {
    const auto name = skate1_colour_cube_name(region);
    std::error_code ec;
    const auto path = data_dir / "big" / "miscboot.big";
    if (name.empty() || !skate3::io::is_regular_file(path, ec)) return {};
    const BigArchive archive(path);
    const auto* entry = archive.find("data/colourcubes/" + std::string(name));
    return entry ? archive.read(*entry) : std::vector<std::uint8_t>{};
}

void Skate1ColourLayer::add_arena(std::span<const std::uint8_t> arena) {
    constexpr std::uint32_t kLayerRecord = 0x00EB000F, kColourLayer = 19;
    if (arena.size() < 0x34 || std::memcmp(arena.data() + 1, "RW4", 3) != 0) return;
    const auto u32 = [&](std::uint64_t at) -> std::uint32_t {
        if (at + 4 > arena.size()) fail("world painter record outside its arena");
        return be32(arena.data() + at);
    };
    const auto f32 = [&](std::uint64_t at) { return std::bit_cast<float>(u32(at)); };
    const auto u16 = [&](std::uint64_t at) -> std::uint16_t {
        if (at + 2 > arena.size()) fail("world painter node outside its arena");
        return static_cast<std::uint16_t>(arena[at] << 8 | arena[at + 1]);
    };
    const auto count = u32(0x20), directory = u32(0x30);
    std::vector<Tile> found;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (u32(directory + 24ull * i + 20) != kLayerRecord) continue;
        const auto record = u32(directory + 24ull * i), size = u32(directory + 24ull * i + 8);
        if (size < 16 || u32(std::uint64_t{record} + 8) != kColourLayer) continue;
        const auto tree_index = u32(std::uint64_t{record}), table_index = u32(std::uint64_t{record} + 4);
        if (tree_index >= count || table_index >= count) fail("world painter layer names a record outside its arena");
        const std::uint64_t tree = u32(directory + 24ull * tree_index), table = u32(directory + 24ull * table_index);
        Tile tile;
        tile.x = f32(tree), tile.z = f32(tree + 4), tile.half_x = f32(tree + 16), tile.half_z = f32(tree + 20);
        const auto nodes = u32(tree + 32);
        const std::uint64_t nodes_at = tree + u32(tree + 36);
        if (nodes > 4096) fail("world painter quadtree too large");
        for (std::uint32_t n = 0; n < nodes; ++n) {
            std::array<std::uint16_t, 5> node{};
            for (unsigned k = 0; k < 5; ++k) node[k] = u16(nodes_at + 10ull * n + 2 * k);
            tile.nodes.push_back(node);
        }
        const auto keys = u32(table + 4);
        const std::uint64_t keys_at = table + u32(table + 12);
        if (keys > 4096) fail("world painter key table too large");
        for (std::uint32_t k = 0; k < keys; ++k) tile.keys.push_back(u32(table + u32(keys_at + 8ull * k))); // a u32 region id
        found.push_back(std::move(tile));
    }
    if (found.empty()) return;
    const std::lock_guard lock(mutex_);
    for (auto& tile : found) tiles_.push_back(std::move(tile));
}

std::size_t Skate1ColourLayer::tile_count() const {
    const std::lock_guard lock(mutex_);
    return tiles_.size();
}

std::optional<std::uint32_t> Skate1ColourLayer::region_at(float x, float z) const {
    const std::lock_guard lock(mutex_);
    for (const auto& tile : tiles_) {
        if (std::abs(x - tile.x) > tile.half_x || std::abs(z - tile.z) > tile.half_z || tile.nodes.empty()) continue;
        float cx = tile.x, cz = tile.z, hx = tile.half_x, hz = tile.half_z;
        std::uint16_t node = 0;
        for (int depth = 0; depth < 16; ++depth) { // a leaf has no children (0xFFFF), the key index is the fifth word
            const auto& n = tile.nodes[node];
            if (n[0] == 0xFFFF) return n[4] != 0xFFFF && n[4] < tile.keys.size() ? std::optional<std::uint32_t>(tile.keys[n[4]]) : std::nullopt;
            hx *= .5f, hz *= .5f;
            // DoQuadTreeLookup tests the children in order, lower first on a tie: quad[] = (-1,-1), (-1,+1), (+1,-1), (+1,+1) in (x, z)
            const bool east = x > cx, north = z > cz;
            const unsigned child = (east ? 2u : 0u) | (north ? 1u : 0u); // 0 = -x-z, 1 = -x+z, 2 = +x-z, 3 = +x+z
            cx += east ? hx : -hx;
            cz += north ? hz : -hz;
            node = n[child];
            if (node >= tile.nodes.size()) return std::nullopt;
        }
        return std::nullopt;
    }
    return std::nullopt;
}

std::vector<Skate2Location> read_skate1_locations(const std::filesystem::path& data_dir) {
    const auto path = data_dir / "content" / "world" / "stream" / "BAM.loc";
    std::error_code ec;
    if (!skate3::io::is_regular_file(path, ec)) return {};
    skate3::io::ifstream in(path, std::ios::binary);
    const std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse_skate2_location_table(xml);
}

namespace {
struct Skate1PlaceRow { const char* locator; const char* title; const char* photo; };
// BAM.loc's Z_<name> zone locators: the named places of the city (22 in the retail disc and the 2007 preview). The photos are the
// game's own: Skate 1's Free Skate menu table (BackEndState_FreeSkateOption::mFreeSkateLocations in its source: mNameID = the Z_
// locator, mFlashImage = source/images/locations/<photo>.swf) names nine of them; Mega Park's is the picture its Party Play row
// uses (mp_spotbattle_outskirts_megapark) and the DIY park's the one named after it. The others have none.
constexpr Skate1PlaceRow kSkate1Spots[] = {
    {"Z_ArtGallery", "Art Gallery", "07_location_photo_artGallery"}, {"Z_Cathedral", "Cathedral", ""}, {"Z_CityHall", "City Hall", ""},
    {"Z_Community", "Community Center", "08_location_photo_communitycenter"}, {"Z_DIYPark", "DIY Skate Park", "location_photo_DIY"},
    {"Z_Dyrdek", "Dyrdek", ""}, {"Z_Joel", "Joel", ""}, {"Z_Library", "Library", "34_location_photo_library"},
    {"Z_Matrix", "Matrix Plaza", "01_location_photo_matrixplaza"}, {"Z_MegaPark", "Mega Park", "14_location_photo_megacompound"},
    {"Z_Monument", "Monument", ""}, {"Z_Parkade", "Parkade", "03_location_photo_parkade"},
    {"Z_PJMansion", "PJ Mansion", "11_location_photo_pjmansion"}, {"Z_PlanB", "Plan B", ""}, {"Z_Regs", "Regs", ""},
    {"Z_School", "School", "10_location_photo_elementaryschool"}, {"Z_SkatePlaza", "Skate Plaza", "05_location_photo_loweroldtown"},
    {"Z_Slappys", "Slappy's", ""}, {"Z_UrbanResTop", "Urban Res Top", ""}, {"Z_Warehouse", "Warehouse", ""},
    {"Z_XGames", "X Games", "13_location_photo_xgames"}, {"Z_Zen", "Zen", ""}};
// each subway station's / skate shop's spawn (its *_maploc is where the map draws the icon)
constexpr Skate1PlaceRow kSkate1Subways[] = {
    {"Financial_subway1001_spawn", "Financial 1", ""}, {"Financial_subway1002_spawn", "Financial 2", ""},
    {"Old_Town_subway1001_spawn", "Old Town 1", ""}, {"Old_Town_subway1002_spawn", "Old Town 2", ""},
    {"Old_Town_subway1003_spawn", "Old Town 3", ""}, {"suburbs_subway1001_spawn", "Suburbs 1", ""},
    {"suburbs_subway1002_spawn", "Suburbs 2", ""}, {"suburbs_subway1003_spawn", "Suburbs 3", ""},
    {"Urban_Res_ArtGallery_subway_spawn", "Art Gallery", ""}};
constexpr Skate1PlaceRow kSkate1Shops[] = {
    {"Financial_skateshop1001_spawn", "Financial", ""}, {"Urban_Res_skateshop1001_spawn", "Urban Res", ""},
    {"old_town_punkshop_spawn", "Old Town Punk Shop", ""}};
std::string lower_ascii(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
} // namespace

std::vector<Skate1TeleportGroup> skate1_teleport_groups(const std::vector<Skate2Location>& locations) {
    const auto group = [&](const char* title, const auto& rows) {
        Skate1TeleportGroup g;
        g.title = title;
        for (const auto& row : rows)
            if (find_skate2_location(locations, row.locator)) g.places.push_back({lower_ascii(row.locator), row.locator, row.title, row.photo});
        return g;
    };
    std::vector<Skate1TeleportGroup> out;
    for (auto g : {group("Spots", kSkate1Spots), group("Subway Stations", kSkate1Subways), group("Skate Shops", kSkate1Shops)})
        if (!g.places.empty()) out.push_back(std::move(g));
    return out;
}

std::string_view skate1_place_photo(std::string_view place) {
    const auto wanted = lower_ascii(place);
    for (const auto rows : {std::span<const Skate1PlaceRow>(kSkate1Spots), std::span<const Skate1PlaceRow>(kSkate1Subways), std::span<const Skate1PlaceRow>(kSkate1Shops)})
        for (const auto& row : rows)
            if (lower_ascii(row.locator) == wanted) return row.photo;
    return {};
}

std::optional<SkateTexture> decode_skate1_photo(std::span<const std::uint8_t> rx2, std::span<const std::uint8_t> geo, std::string name) {
    auto pieces = decode_rx2_ui_textures(rx2, name);
    if (pieces.empty()) return std::nullopt;
    // The picture's shapes (.geo, big-endian): "Sk8\0", ..., shape count at +16, shape offsets from +20; a shape = u32, a colour
    // (4 floats), the texture number (+20, as in the texture's name "<n>.Texture"), a 2 x 2 matrix and a translation (+24..+47:
    // vertex -> that texture's texel), u32 triangle count (+48), then the triangles' corners (x, y; y down).
    struct Piece { const SkateTexture* texture; float x0, y0, x1, y1, tx, ty; };
    std::vector<Piece> placed;
    const auto u32 = [&](std::size_t at) { return be32(geo.data() + at); };
    const auto f32 = [&](std::size_t at) { return std::bit_cast<float>(be32(geo.data() + at)); };
    if (geo.size() >= 24 && std::memcmp(geo.data(), "Sk8", 4) == 0 && u32(16) <= 16 && 20 + 4ull * u32(16) <= geo.size())
        for (std::uint32_t s = 0; s < u32(16); ++s) {
            const std::size_t at = u32(20 + 4ull * s);
            if (at + 52 > geo.size()) { placed.clear(); break; }
            const auto number = u32(at + 20), triangles = u32(at + 48);
            if (f32(at + 24) != 1.f || f32(at + 28) != 0.f || f32(at + 32) != 0.f || f32(at + 36) != 1.f || !triangles || triangles > 64 ||
                at + 52 + 24ull * triangles > geo.size()) { placed.clear(); break; }
            const SkateTexture* texture = nullptr;
            const std::string suffix = "\\" + std::to_string(number) + ".Texture";
            for (const auto& p : pieces) if (p.name.ends_with(suffix)) texture = &p;
            if (!texture) { placed.clear(); break; }
            Piece piece{texture, 1e30f, 1e30f, -1e30f, -1e30f, f32(at + 40), f32(at + 44)};
            for (std::uint32_t v = 0; v < 3 * triangles; ++v) {
                const float x = f32(at + 52 + 8ull * v), y = f32(at + 56 + 8ull * v);
                piece.x0 = std::min(piece.x0, x), piece.y0 = std::min(piece.y0, y), piece.x1 = std::max(piece.x1, x), piece.y1 = std::max(piece.y1, y);
            }
            placed.push_back(piece);
        }
    if (placed.empty()) return std::move(pieces.front()); // no readable layout: the first piece alone
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (const auto& p : placed) x0 = std::min(x0, p.x0), y0 = std::min(y0, p.y0), x1 = std::max(x1, p.x1), y1 = std::max(y1, p.y1);
    const auto width = static_cast<std::uint32_t>(std::lround(x1 - x0)), height = static_cast<std::uint32_t>(std::lround(y1 - y0));
    if (!width || !height || width > 4096 || height > 4096) return std::move(pieces.front());
    SkateTexture out;
    out.name = std::move(name);
    out.width = width;
    out.height = height;
    out.rgba.assign(std::size_t{width} * height * 4, 0);
    for (const auto& p : placed) {
        const auto px0 = static_cast<long>(std::lround(p.x0 - x0)), py0 = static_cast<long>(std::lround(p.y0 - y0));
        const auto w = static_cast<long>(std::lround(p.x1 - p.x0)), h = static_cast<long>(std::lround(p.y1 - p.y0));
        const auto sx0 = static_cast<long>(std::lround(p.x0 + p.tx)), sy0 = static_cast<long>(std::lround(p.y0 + p.ty)); // the texel of the shape's corner
        for (long y = 0; y < h; ++y)
            for (long x = 0; x < w; ++x) {
                const long sx = sx0 + x, sy = sy0 + y;
                if (sx < 0 || sy < 0 || sx >= static_cast<long>(p.texture->width) || sy >= static_cast<long>(p.texture->height)) continue;
                std::memcpy(out.rgba.data() + (static_cast<std::size_t>(py0 + y) * width + static_cast<std::size_t>(px0 + x)) * 4,
                            p.texture->rgba.data() + (static_cast<std::size_t>(sy) * p.texture->width + static_cast<std::size_t>(sx)) * 4, 4);
            }
    }
    return out;
}

std::optional<SkateTexture> read_skate1_photo(const std::filesystem::path& data_dir, std::string_view photo) {
    const auto base = "source/images/locations/" + std::string(photo);
    const auto rx2 = read_skate1_fe_file(data_dir, base + ".rx2");
    if (rx2.empty()) return std::nullopt;
    return decode_skate1_photo(rx2, read_skate1_fe_file(data_dir, base + ".geo"), std::string(photo));
}

std::vector<std::uint8_t> read_skate1_fe_file(const std::filesystem::path& data_dir, std::string_view path) {
    std::error_code ec;
    const auto archive_path = data_dir / "fe" / "screens.big";
    if (!skate3::io::is_regular_file(archive_path, ec)) return {};
    const BigArchive archive(archive_path);
    const auto* entry = archive.find("data/fe/" + std::string(path));
    return entry ? archive.read(*entry) : std::vector<std::uint8_t>{};
}

std::array<std::uint32_t, 32> Skate1LightmapRamp::texels() const {
    // RenderMan::Update_LightmapLUTTexture 0x82EE7550 (RECOVERED): the levels clamped (med < width, low <= med), then three linear runs,
    // each colour channel x 255 and truncated to an integer, alpha 0xFF. The last run divides by (width - med - 1), so texel 31 is `top`.
    constexpr int width = 32;
    int med_at = std::max(std::min(med_level, width - 1), 0), low_at = std::max(std::min(low_level, med_at), 0);
    std::array<std::uint32_t, 32> out{};
    const auto pack = [](const std::array<float, 4>& a, const std::array<float, 4>& b, float t) {
        std::uint32_t c = 0xFF000000u;
        for (int k = 0; k < 3; ++k) {
            const float v = (t * b[static_cast<std::size_t>(k)] + (1.f - t) * a[static_cast<std::size_t>(k)]) * 255.f;
            c |= static_cast<std::uint32_t>(std::clamp(static_cast<int>(v), 0, 255)) << (16 - 8 * k);
        }
        return c;
    };
    int i = 0;
    for (; i < low_at; ++i) out[static_cast<std::size_t>(i)] = pack(base, low, static_cast<float>(i) / static_cast<float>(low_at));
    for (; i < med_at; ++i) out[static_cast<std::size_t>(i)] = pack(low, med, static_cast<float>(i - low_at) / static_cast<float>(med_at - low_at));
    for (; i < width; ++i)
        out[static_cast<std::size_t>(i)] = pack(med, top, width - med_at - 1 > 0 ? static_cast<float>(i - med_at) / static_cast<float>(width - med_at - 1) : 1.f);
    return out;
}

std::vector<std::uint64_t> read_skate1_locked_instances(const std::filesystem::path& data_dir, std::vector<std::string>* names) {
    const auto slurp = [&](const char* name) {
        std::error_code ec;
        const auto path = data_dir / "db" / name;
        if (!skate3::io::is_regular_file(path, ec)) return std::vector<std::uint8_t>{};
        skate3::io::ifstream in(path, std::ios::binary);
        return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    const auto vlt = slurp("skater.vlt"), bin = slurp("skater.bin");
    if (vlt.empty() || bin.empty()) return {};
    const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
    constexpr std::uint64_t kUnlockTemplate = 0xBC5F68B2AE65F212ull, kLockedInstances = 0xB01EFFDE4F11CFDBull;
    std::vector<std::uint64_t> out;
    for (const auto& c : db.collections()) {
        // a location: a collection whose parent chain reaches the `unlock` template (UnlockableLocationMan's GetLeafCollections)
        bool under = false;
        for (std::uint64_t p = c.parent; p && !under; ) {
            if (p == kUnlockTemplate) { under = true; break; }
            const auto* parent = db.find_collection(c.class_key, p);
            if (!parent || parent->parent == p) break;
            p = parent->parent;
        }
        if (!under) continue;
        const auto* v = c.own(kLockedInstances);
        if (!v || !v->array) continue;
        for (const auto& item : v->array->items) {
            if (item.size() < 16) continue;
            std::uint64_t guid = 0;
            for (std::size_t k = 8; k < 16; ++k) guid = guid << 8 | item[k];
            if (guid) out.push_back(guid);
        }
        if (names) names->push_back(db.name(c.key));
    }
    return out;
}

std::vector<std::pair<std::string, Skate1MaterialRule>> read_skate1_material_rules(const std::filesystem::path& data_dir, std::span<const std::string> shaders,
                                                                                   std::optional<Skate1LightmapRamp>* ramp,
                                                                                   std::span<const std::string_view> constants) {
    std::vector<std::pair<std::string, Skate1MaterialRule>> out;
    const auto slurp = [&](const char* name) {
        std::error_code ec;
        const auto path = data_dir / "db" / name;
        if (!skate3::io::is_regular_file(path, ec)) return std::vector<std::uint8_t>{};
        skate3::io::ifstream in(path, std::ios::binary);
        return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    const auto vlt = slurp("skater.vlt"), bin = slurp("skater.bin");
    if (vlt.empty() || bin.empty()) return out;
    // ==== skate 1 cull ==== the effects' rasterizer states: data\render\<effect>.fxml of data/big/render.big, technique "default", pass 0
    std::unique_ptr<BigArchive> render_big;
    {
        std::error_code ec;
        const auto path = data_dir / "big" / "render.big";
        if (skate3::io::is_regular_file(path, ec)) render_big = std::make_unique<BigArchive>(path);
    }
    struct EffectStates { Skate1MaterialRule::Cull cull = Skate1MaterialRule::Cull::unknown; bool decal_wrap = false;
                          std::string vertex_program, pixel_program, blend_state; }; // ==== skate 1 programs ====
    std::unordered_map<std::string, EffectStates> effect_states;
    const auto states_of = [&](const std::string& effect) {
        using Cull = Skate1MaterialRule::Cull;
        if (effect.empty() || !render_big) return EffectStates{};
        if (const auto it = effect_states.find(effect); it != effect_states.end()) return it->second;
        EffectStates states;
        if (const auto* entry = render_big->find("data/render/" + effect + ".fxml")) {
            const auto bytes = render_big->read(*entry);
            const std::string_view xml(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            // the first pass of <Technique Name="default"> (every world effect has one technique and one pass)
            auto at = xml.find("<Technique Name=\"default\"");
            if (at == std::string_view::npos) at = 0;
            const auto pass_end = xml.find("</Pass>", at);
            const auto in_pass = [&](std::size_t where) { return where != std::string_view::npos && (pass_end == std::string_view::npos || where < pass_end); };
            // ==== skate 1 programs ==== <VertexShader name=".."/> <PixelShader name=".."/> <BlendState value=".."/>
            const auto attribute = [&](std::string_view tag) -> std::string {
                const auto found = xml.find(tag, at);
                if (!in_pass(found)) return {};
                const auto begin = found + tag.size(), end = xml.find('"', begin);
                return end == std::string_view::npos ? std::string() : std::string(xml.substr(begin, end - begin));
            };
            states.vertex_program = attribute("<VertexShader name=\"");
            states.pixel_program = attribute("<PixelShader name=\"");
            states.blend_state = attribute("<BlendState value=\"");
            constexpr std::string_view key = "<RasterizerState value=\"";
            const auto state = xml.find(key, at);
            if (in_pass(state)) {
                const auto begin = state + key.size(), end = xml.find('"', begin);
                const auto value = xml.substr(begin, end == std::string_view::npos ? 0 : end - begin);
                if (value == "RasterizerState_CullMode_Front") states.cull = Cull::clockwise;
                else if (value == "RasterizerState_CullMode_Back") states.cull = Cull::counter_clockwise;
                else if (value == "RasterizerState_Solid" || value == "RasterizerState_Wireframe") states.cull = Cull::none;
            }
            // the decal texture's sampler state: <SamplerState value="BilinearAniso8FilteredWrap" texture="decal"/>
            constexpr std::string_view sampler = "<SamplerState value=\"";
            for (auto s = xml.find(sampler, at); in_pass(s); s = xml.find(sampler, s + 1)) {
                const auto begin = s + sampler.size(), end = xml.find('"', begin);
                if (end == std::string_view::npos) break;
                const auto value = xml.substr(begin, end - begin);
                const auto close = xml.find("/>", end);
                const auto tag = xml.substr(end, close == std::string_view::npos ? 0 : close - end);
                if (tag.find("texture=\"decal\"") != std::string_view::npos) states.decal_wrap = value.ends_with("Wrap");
            }
        }
        effect_states.emplace(effect, states);
        return states;
    };
    // Skate 1's one vault holds its classes and its collections (as Skate 2's skater.vlt: skate2_data.cpp)
    const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
    const std::uint64_t material_class = attrib_hash64("material_model");
    constexpr std::uint64_t techniques = 0xE77B90B74BFA03A5ull; // Sk8::Render::tTechniqueData[]: RefSpec technique, RefSpec drawOrder, const char* effectName
    for (const auto& shader : shaders) {
        // Skate 1's scopeman.cpp (CreateEffectListFromMaterialName): the collection is material_model's of the name past its
        // first six characters ("model_"), else material_model's `default` (one world material is named default_default).
        // HOST: a name with a dot is one of the port's own Skate 3 objects in this map, not Skate 1's.
        if (shader.size() <= 6 || shader.find('.') != std::string::npos) continue;
        const auto* collection = db.find_collection(material_class, attrib_hash64(std::string_view(shader).substr(6)));
        if (!collection) collection = db.find_collection(material_class, attrib_hash64(std::string_view("default")));
        if (!collection) continue;
        Skate1MaterialRule rule;
        if (const auto f = db.resolve_field(*collection, techniques); f && f->value && f->value->array)
            for (const auto& item : f->value->array->items)
                if (item.size() >= 52) { rule.effect = f->value->heap_string(be32(item.data() + 48)); break; }
        if (rule.effect == "diffuseanimmap")
            if (const auto f = db.resolve_field(*collection, std::string_view("waterspeed")); f && f->value && f->value->raw.size() >= 8)
                rule.uv_speed = {std::bit_cast<float>(be32(f->value->raw.data())), std::bit_cast<float>(be32(f->value->raw.data() + 4))};
        rule.decal = rule.effect == "decalmap" || rule.effect == "decalincandescentmap";
        if (!std::isfinite(rule.uv_speed[0]) || !std::isfinite(rule.uv_speed[1])) rule.uv_speed = {};
        const auto states = states_of(rule.effect);
        rule.cull = states.cull;
        rule.decal_wrap = states.decal_wrap;
        rule.vertex_program = states.vertex_program; rule.pixel_program = states.pixel_program; rule.blend_state = states.blend_state;
        rule.constants.resize(constants.size());
        for (std::size_t n = 0; n < constants.size(); ++n)
            if (const auto f = db.resolve_field(*collection, constants[n]); f && f->value && f->value->raw.size() >= 16)
                for (std::size_t k = 0; k < 4; ++k) {
                    const float v = std::bit_cast<float>(be32(f->value->raw.data() + 4 * k));
                    rule.constants[n][k] = std::isfinite(v) ? v : 0.f;
                }
        if (const auto f = db.resolve_field(*collection, std::string_view("diffuse_scale")); f && f->value && f->value->raw.size() >= 16)
            for (std::size_t k = 0; k < 4; ++k) {
                const float v = std::bit_cast<float>(be32(f->value->raw.data() + 4 * k));
                rule.diffuse_scale[k] = std::isfinite(v) ? v : 0.f;
            }
        if (rule.decal || rule.decal_wrap || rule.uv_speed[0] != 0.f || rule.uv_speed[1] != 0.f || rule.cull != Skate1MaterialRule::Cull::unknown ||
            rule.diffuse_scale[0] != 0.f || !rule.pixel_program.empty())
            out.emplace_back(shader, std::move(rule));
    }
    if (ramp) {
        // ==== skate 1 lighting ==== the `rendering` collection that holds the lightmap ramp (RenderMan's m_lightMapLUTAttrib; the disc has
        // one such collection of the class's 14)
        ramp->reset();
        const std::uint64_t rendering_class = attrib_hash64("rendering");
        const auto vec4 = [&](const AttribCollection& c, std::string_view field) -> std::optional<std::array<float, 4>> {
            const auto f = db.resolve_field(c, field);
            if (!f || !f->value || f->value->raw.size() < 16) return std::nullopt;
            std::array<float, 4> v{};
            for (std::size_t k = 0; k < 4; ++k) v[k] = std::bit_cast<float>(be32(f->value->raw.data() + 4 * k));
            return v;
        };
        const auto integer = [&](const AttribCollection& c, std::string_view field) -> std::optional<int> {
            const auto f = db.resolve_field(c, field);
            if (!f || !f->value || f->value->raw.size() < 4) return std::nullopt;
            return static_cast<int>(be32(f->value->raw.data()));
        };
        for (const auto& c : db.collections()) {
            if (c.class_key != rendering_class) continue;
            const auto base = vec4(c, "lightmaplut_colour_base"), low = vec4(c, "lightmaplut_colour_low"), med = vec4(c, "lightmaplut_colour_med"),
                       top = vec4(c, "lightmaplut_colour_top");
            const auto low_level = integer(c, "lightmap_low_level"), med_level = integer(c, "lightmaplut_med_level");
            if (!base || !low || !med || !top || !low_level || !med_level) continue;
            *ramp = Skate1LightmapRamp{*low_level, *med_level, *base, *low, *med, *top};
            break;
        }
    }
    return out;
}

namespace {
// db/skater.vlt or db/skater.bin of Skate 1's data folder (empty when missing)
std::vector<std::uint8_t> slurp_skate1_db(const std::filesystem::path& data_dir, const char* name) {
    std::error_code ec;
    const auto path = data_dir / "db" / name;
    if (!skate3::io::is_regular_file(path, ec)) return {};
    skate3::io::ifstream in(path, std::ios::binary);
    return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
} // namespace

std::optional<SkateTexture> read_skate1_missing_texture(const std::filesystem::path& data_dir) {
    std::error_code ec;
    const auto path = data_dir / "content" / "textures" / "missingtexture.rx2";
    if (!skate3::io::is_regular_file(path, ec)) return std::nullopt;
    skate3::io::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return decode_named_rx2_texture(bytes, "missingtexture.Texture");
}

std::optional<std::array<float, 4>> read_skate1_tonemap(const std::filesystem::path& data_dir) {
    const auto vlt = slurp_skate1_db(data_dir, "skater.vlt"), bin = slurp_skate1_db(data_dir, "skater.bin");
    if (vlt.empty() || bin.empty()) return std::nullopt;
    const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
    const auto* c = db.find_collection(attrib_hash64("rendering"), 0x8D222C04395B48CCull);
    if (!c) return std::nullopt;
    std::array<float, 4> v{};
    const std::string_view fields[4]{"tonemap_desiredluminance", "tonemap_MinExposure", "tonemap_MaxExposure", "tonemap_damping"};
    for (std::size_t k = 0; k < 4; ++k) {
        const auto f = db.resolve_field(*c, fields[k]);
        if (!f || !f->value || f->value->raw.size() < 4) return std::nullopt;
        v[k] = f->value->as_float();
        if (!std::isfinite(v[k])) return std::nullopt;
    }
    if (!(v[0] > 0.f) || !(v[1] > 0.f) || !(v[2] >= v[1]) || !(v[3] >= 0.f)) return std::nullopt;
    return v;
}

std::optional<std::array<float, 3>> read_skate1_sun(const std::filesystem::path& data_dir) {
    const auto vlt = slurp_skate1_db(data_dir, "skater.vlt"), bin = slurp_skate1_db(data_dir, "skater.bin");
    if (vlt.empty() || bin.empty()) return std::nullopt;
    const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
    const auto* c = db.find_collection(attrib_hash64("rendering"), attrib_hash64("default"));
    if (!c) return std::nullopt;
    const auto f = db.resolve_field(*c, std::string_view("LightPosition"));
    if (!f || !f->value || !f->value->array || f->value->array->items.size() < 3) return std::nullopt;
    std::array<float, 3> v{};
    for (std::size_t k = 0; k < 3; ++k) {
        const auto& item = f->value->array->items[k];
        if (item.size() < 4) return std::nullopt;
        v[k] = std::bit_cast<float>(be32(item.data()));
    }
    const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!std::isfinite(length) || length < 1e-6f) return std::nullopt;
    return std::array<float, 3>{v[0] / length, v[1] / length, v[2] / length};
}

std::uint64_t skate1_rw_hash64(std::string_view text) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (const char c : text) h = (h * 0x100000001B3ull) ^ static_cast<std::uint8_t>(c);
    return h;
}

namespace {
// "x, z" of a BAM.xml <Center>
bool parse_centre(std::string_view t, int& x, int& z) {
    const auto skip = [&](const char* p) { while (p < t.data() + t.size() && (*p == ' ' || *p == ',' || *p == '	')) ++p; return p; };
    const char* end = t.data() + t.size();
    auto r = std::from_chars(skip(t.data()), end, x);
    if (r.ec != std::errc{}) return false;
    return std::from_chars(skip(r.ptr), end, z).ec == std::errc{};
}
} // namespace

std::optional<Skate1StreamLods> read_skate1_stream_lods(const std::filesystem::path& data_dir) {
    std::error_code ec;
    const auto xss_path = data_dir / "content" / "world" / "stream" / "BAM.xss";
    const auto big_path = data_dir / "big" / "miscload.big";
    if (!skate3::io::is_regular_file(xss_path, ec) || !skate3::io::is_regular_file(big_path, ec)) return std::nullopt;
    const BigArchive big(big_path);
    const auto* entry = big.find("data/stream/BAM.xml");
    if (!entry) return std::nullopt;
    const auto xml_bytes = big.read(*entry);
    const std::string_view xml(reinterpret_cast<const char*>(xml_bytes.data()), xml_bytes.size());

    Skate1StreamLods out;
    // BAM.xss (CSPA): 24-byte header, count at +16, 80-byte records: u64 cell id, level byte at +8, outer box min / max (vec4 at +16 /
    // +32), inner box min / max. The name is the outer box's centre, checked against the id (RwHash64String of the name): all 429
    // retail cells agree.
    const auto cspa = read_table(xss_path);
    constexpr std::size_t cspa_header = 24, cspa_entry = 80;
    if (std::memcmp(cspa.data(), "CSPA", 4) != 0 || be32(cspa.data() + 4) != version ||
        cspa_header + std::uint64_t(be32(cspa.data() + 16)) * cspa_entry != cspa.size())
        fail("invalid CSPA table");
    std::unordered_map<std::string, int> by_name;
    for (std::size_t i = 0; i < be32(cspa.data() + 16); ++i) {
        const auto* e = cspa.data() + cspa_header + i * cspa_entry;
        const auto f = [&](std::size_t at) { return std::bit_cast<float>(be32(e + at)); };
        Skate1StreamLods::Cell c;
        c.id = std::uint64_t(be32(e)) << 32 | be32(e + 4);
        c.high = e[8] == 0;
        c.min_x = f(16); c.min_z = f(24); c.max_x = f(32); c.max_z = f(40);
        c.x = static_cast<int>(std::lround((c.min_x + c.max_x) * 0.5f));
        c.z = static_cast<int>(std::lround((c.min_z + c.max_z) * 0.5f));
        c.name = "c" + std::to_string(c.x) + "_" + std::to_string(c.z) + (c.high ? "_high" : "_low");
        if (skate1_rw_hash64(c.name) != c.id) fail("BAM.xss cell id is not the hash of its box's name");
        by_name.emplace(c.name, static_cast<int>(out.cells.size()));
        out.cells.push_back(std::move(c));
    }
    for (auto& c : out.cells) {
        const auto other = by_name.find("c" + std::to_string(c.x) + "_" + std::to_string(c.z) + (c.high ? "_low" : "_high"));
        if (other != by_name.end()) c.pair = other->second;
    }
    // BAM.xml: <StreamTile><Center>x, z</Center><Collections>name, name, ...</Collections></StreamTile> (cAssetStreamSystem::
    // StartElement / Characters: the centre names "c%d_%d_high"; a name ending "low" is a low collection; at most 9 high and 25 low).
    const auto text_of = [&](std::string_view tag, std::size_t from, std::size_t until) -> std::optional<std::string_view> {
        const std::string open = "<" + std::string(tag) + ">", close = "</" + std::string(tag) + ">";
        const auto a = xml.find(open, from);
        if (a == std::string_view::npos || a >= until) return std::nullopt;
        const auto b = xml.find(close, a);
        if (b == std::string_view::npos || b > until) fail("unterminated element in BAM.xml");
        return xml.substr(a + open.size(), b - a - open.size());
    };
    const auto separator = [](char c) { return c == ',' || std::isspace(static_cast<unsigned char>(c)); };
    for (std::size_t at = xml.find("<StreamTile>"); at != std::string_view::npos; at = xml.find("<StreamTile>", at + 1)) {
        const auto end = xml.find("</StreamTile>", at);
        if (end == std::string_view::npos) fail("unterminated StreamTile in BAM.xml");
        const auto centre = text_of("Center", at, end);
        const auto names = text_of("Collections", at, end);
        if (!centre || !names) continue;
        int x = 0, z = 0;
        if (!parse_centre(*centre, x, z)) fail("bad StreamTile Center in BAM.xml");
        Skate1StreamLods::Tile tile;
        const auto c = by_name.find("c" + std::to_string(x) + "_" + std::to_string(z) + "_high");
        if (c == by_name.end()) { ++out.unresolved_names; continue; }
        tile.centre = c->second;
        std::size_t p = 0;
        while (p < names->size()) {
            while (p < names->size() && separator((*names)[p])) ++p;
            std::size_t q = p;
            while (q < names->size() && !separator((*names)[q])) ++q;
            if (q > p) {
                const std::string name(names->substr(p, q - p));
                const auto cell = by_name.find(name);
                if (cell == by_name.end()) ++out.unresolved_names;
                else if (name.ends_with("low")) { if (tile.low.size() < 25) tile.low.push_back(cell->second); }
                else if (tile.high.size() < 9) tile.high.push_back(cell->second);
            }
            p = q;
        }
        out.tile_of_high.emplace(tile.centre, static_cast<int>(out.tiles.size()));
        out.tiles.push_back(std::move(tile));
    }
    if (out.tiles.empty()) fail("BAM.xml has no stream tiles");
    return out;
}

// ==== skate 1 proxy world ==== (research/SKATE1_WORLD.md "Far city") Retail draws DIST_ProxyWorld whole and discards its pixels inside
// proxyClipXZ (diffusezclip.psh), the stream focus tile's centre +- 500 m (cAssetStreamSystem::UpdateProxyMap); that square's edges are
// lines of the 200 m collection grid, so the pieces of the cells outside it are the same picture with no shader of its own.
std::map<std::pair<int, int>, Skate1CellPiece> split_skate1_by_cell(std::span<const SkateVertex> vertices, std::span<const std::uint32_t> faces) {
    constexpr float kCell = 200.f; // kCollectionBoxSize (assetstreamsystem.cpp)
    std::map<std::pair<int, int>, Skate1CellPiece> out;
    const auto lerp = [](const SkateVertex& a, const SkateVertex& b, float t) {
        SkateVertex v = t > 0.5f ? b : a;
        const auto mix = [t](float x, float y) { return x + (y - x) * t; };
        for (int k = 0; k < 3; ++k) v.position[k] = mix(a.position[k], b.position[k]), v.normal[k] = mix(a.normal[k], b.normal[k]);
        for (int k = 0; k < 2; ++k)
            v.uv[k] = mix(a.uv[k], b.uv[k]), v.lightmap_uv[k] = mix(a.lightmap_uv[k], b.lightmap_uv[k]), v.decal_uv[k] = mix(a.decal_uv[k], b.decal_uv[k]);
        const float n = std::sqrt(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2]);
        if (n > 1e-6f) for (float& c : v.normal) c /= n;
        return v;
    };
    const auto area2 = [](const SkateVertex& a, const SkateVertex& b, const SkateVertex& c) { // |cross|^2 = (2 * area)^2
        const float u[3]{b.position[0] - a.position[0], b.position[1] - a.position[1], b.position[2] - a.position[2]};
        const float w[3]{c.position[0] - a.position[0], c.position[1] - a.position[1], c.position[2] - a.position[2]};
        const float x = u[1] * w[2] - u[2] * w[1], y = u[2] * w[0] - u[0] * w[2], z = u[0] * w[1] - u[1] * w[0];
        return x * x + y * y + z * z;
    };
    std::vector<SkateVertex> poly, next;
    const auto clip = [&](int axis, float bound, float sign) { // Sutherland-Hodgman: keeps sign * (p - bound) >= 0
        next.clear();
        for (std::size_t k = 0; k < poly.size(); ++k) {
            const SkateVertex& a = poly[k];
            const SkateVertex& b = poly[(k + 1) % poly.size()];
            const float da = sign * (a.position[axis] - bound), db = sign * (b.position[axis] - bound);
            if (da >= 0.f) next.push_back(a);
            if ((da >= 0.f) != (db >= 0.f)) next.push_back(lerp(a, b, da / (da - db)));
        }
        poly.swap(next);
    };
    for (std::size_t f = 0; f + 2 < faces.size(); f += 3) {
        if (faces[f] >= vertices.size() || faces[f + 1] >= vertices.size() || faces[f + 2] >= vertices.size()) continue;
        const SkateVertex* t[3]{&vertices[faces[f]], &vertices[faces[f + 1]], &vertices[faces[f + 2]]};
        float x0 = t[0]->position[0], x1 = x0, z0 = t[0]->position[2], z1 = z0;
        for (const auto* v : t) x0 = std::min(x0, v->position[0]), x1 = std::max(x1, v->position[0]), z0 = std::min(z0, v->position[2]), z1 = std::max(z1, v->position[2]);
        const int i0 = static_cast<int>(std::floor(x0 / kCell)), i1 = static_cast<int>(std::floor(x1 / kCell));
        const int j0 = static_cast<int>(std::floor(z0 / kCell)), j1 = static_cast<int>(std::floor(z1 / kCell));
        for (int i = i0; i <= i1; ++i)
            for (int j = j0; j <= j1; ++j) {
                poly.assign({*t[0], *t[1], *t[2]});
                if (i0 != i1 || j0 != j1) {
                    clip(0, static_cast<float>(i) * kCell, 1.f);
                    if (poly.size() >= 3) clip(0, static_cast<float>(i + 1) * kCell, -1.f);
                    if (poly.size() >= 3) clip(2, static_cast<float>(j) * kCell, 1.f);
                    if (poly.size() >= 3) clip(2, static_cast<float>(j + 1) * kCell, -1.f);
                }
                if (poly.size() < 3) continue;
                Skate1CellPiece* p = nullptr;
                for (std::size_t k = 1; k + 1 < poly.size(); ++k) { // a fan over the clipped (convex) polygon
                    if (area2(poly[0], poly[k], poly[k + 1]) < 1e-8f) continue;
                    if (!p) p = &out[{i, j}];
                    const auto base = static_cast<std::uint32_t>(p->vertices.size());
                    p->vertices.push_back(poly[0]);
                    p->vertices.push_back(poly[k]);
                    p->vertices.push_back(poly[k + 1]);
                    p->faces.insert(p->faces.end(), {base, base + 1, base + 2});
                }
            }
    }
    return out;
}

} // namespace skate3::assets
