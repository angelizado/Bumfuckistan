// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== skate it world ==== Skate It's (Wii, 2008) worlds read at run time from the player's own disc (research/SKATE_IT_WORLD.md).
//
// The data: config.ini `skate_it_data` (the deck viewer sets the environment variable SKATE_IT_DATA from it) = a DECRYPTED Wii disc
// image (mounted in place by game_volume, its files "<iso>\data\...") or the folder Dolphin's "Extract Entire Disc" writes
// (DATA\files\data\..., also files\data or data). CE holds no Wii key and decrypts nothing: an encrypted image is refused with a message.
// Each world is its own stream: data/level/DIST_Sk8it_<World>/ with the Pres / Sim tables (.wst ATOC, .wsm CMAP) and loose cell files
// (.wsf SFIL), and its locators (_Sim.loc). The arenas are RW4 "rev" (Wii) with Skate 1's object set; the GPU-facing objects are GX
// formats (vertex declarations, index lists, CMPR / RGB5A3 textures), decoded here. Read only; nothing converted or written.
#include "skate3/assets/rx2_world.hpp"      // AtocRecord
#include "skate3/assets/skate2_world.hpp"   // Skate2Location: _Sim.loc is the same <LocationTable> XML
#include "skate3/assets/skate_map.hpp"      // SkateVertex
#include "skate3/assets/world_district.hpp" // DistrictStart
#include "skate3/assets/xenos_texture.hpp"  // GpuTexture

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

// The folder holding level/ and content/ for a path: a decrypted Wii disc image of Skate It (mounted; "<iso>/data"), else the path,
// its data/, files/data/ or DATA/files/data/ when one holds a Skate It world stream. nullopt otherwise (an encrypted image too:
// skate_it_data_problem says why).
std::optional<std::filesystem::path> resolve_skate_it_data(const std::filesystem::path& path);
// resolve_skate_it_data of the environment variable SKATE_IT_DATA. Cached per value.
std::optional<std::filesystem::path> find_skate_it_data();
// Why a path is not Skate It data, for the launcher / log ("" when resolve_skate_it_data takes it).
std::string skate_it_data_problem(const std::filesystem::path& path);

// HOST table: the 14 worlds (the disc's data/level folders; DIST_Sk8it_Rio.old and PlayGround, which has no level, are left out) with
// the names Skate It's English language tables give them (fe/languages/english/LANGUAGE_English_{Global,InGame}.BIN).
struct SkateItWorld {
    std::string_view stream; // the level folder and stream name, e.g. "DIST_Sk8it_Xgames" (London is "DIST_sk8it_London")
    std::string_view title;  // e.g. "X Games"
    std::string stem() const { return std::string(stream.substr(5)); } // the map stem: "DIST_" dropped ("Sk8it_Xgames")
};
std::span<const SkateItWorld> skate_it_world_table();
// A table row by stream or map stem (any case); nullptr when none.
const SkateItWorld* find_skate_it_world(std::string_view stream_or_stem);
// The table rows whose stream the data folder holds, in table order.
std::vector<SkateItWorld> skate_it_worlds(const std::filesystem::path& data_dir);
// skate_it_worlds of find_skate_it_data (empty without data).
std::vector<SkateItWorld> available_skate_it_worlds();

// The world's locators: data/level/<stream>/<stream>_Sim.loc. Empty when the file is missing.
std::vector<Skate2Location> read_skate_it_locations(const std::filesystem::path& data_dir, std::string_view stream);
// The free-skate start: Skate It's own `freeskate_spawn_locator` (every world has one); nullopt when it is missing.
std::optional<DistrictStart> skate_it_world_start(const std::vector<Skate2Location>& locations);

// ---------------------------------------------------------------- stream (RECOVERED, research/SKATE_IT_WORLD.md 3)

// Every asset of one stream ("Pres" or "Sim") of a world, its first copy in CMAP cell order (each cell file is read once, sequentially),
// decoded (RefPack). `cell` is the cell file ("cPres_0_0_high.wsf"). The record's asset_type is 0 (the Wii ATOC has none).
// Returns the cell files read. Throws std::runtime_error("Skate It stream: ...") on a structural error.
std::size_t visit_skate_it_stream(const std::filesystem::path& data_dir, std::string_view world_stream, std::string_view stream,
                                  const std::function<void(const AtocRecord&, const std::string& cell, std::span<const std::uint8_t>)>& visit,
                                  std::map<std::uint64_t, std::vector<std::string>>* asset_cells = nullptr);

// ---------------------------------------------------------------- arena objects

struct SkateItMaterial {
    std::string name;            // the Name value up to its first "_0x" (the rest is the exporter's id chain)
    std::string material_class;  // AttribulatorMaterialName: dif_lm, dif_spc_lm, dif_lm_bld, dif_at_lm, skybox, ...
    std::map<std::string, std::uint64_t> textures; // role (diffuse, lightmap, specular, transparent, detail, ...) -> texture GUID
    std::map<std::string, float> floats;            // float parameters (ReceiveShadows, SpecularPower)
};

struct SkateItMesh {
    std::uint32_t dict_index{};
    std::vector<SkateVertex> vertices; // material 0; uv / lightmap_uv / decal_uv with v = 1 - v (CE's flipped texture rows)
    std::vector<std::uint32_t> faces;  // triangles, the stored order (front = (p1 - p0) x (p2 - p0) along the normal)
    SkateItMaterial material;
    bool stored_normals = false;       // the declaration has NRM; else face-averaged
};

struct SkateItTexture {
    std::uint64_t guid{};  // the reference GUID (type 0xAC462E4A) the materials name
    GpuTexture texture;    // CMPR -> BC1, RGB5A3 -> B8G8R8A8; every stored mip; rows top-down as stored
};

// True when `arena` is a Wii RW4 arena (magic "\x89RW4rev").
bool is_skate_it_arena(std::span<const std::uint8_t> arena);
// The meshes of an arena (Skate 1 binding: scene node 0x00EB0001 -> subreference -> material table entry). Meshes whose primitive is
// not GX_DRAW_TRIANGLES (none on the disc) or whose index points outside its vertices are left out with a note.
std::vector<SkateItMesh> read_skate_it_meshes(std::span<const std::uint8_t> arena, std::vector<std::string>* notes = nullptr);
// The textures of an arena that a reference names (Pres assets and the world's content/textures/<stream>.rg2).
std::vector<SkateItTexture> read_skate_it_textures(std::span<const std::uint8_t> arena);
// One GX texture object (0x000200E8): {u32 1, u32 (bits per texel << 8) | GX format, u16 width, u16 height, u8 mips, ...}, texels at
// +0x20. Formats: 14 CMPR, 5 RGB5A3. Throws std::runtime_error for another format or a short object.
GpuTexture decode_skate_it_texture(std::span<const std::uint8_t> object);
// A Wii ClusteredMesh (0x00080006) with its header moved to Skate 3's places, so CE's collision decoder reads it unchanged (its clusters
// are Skate 3's format): triangle count -> +40, cluster table -> +52, granularity -> +56, flags / id widths -> +60..63, cluster count ->
// +64, size -> +80. Throws std::runtime_error on a header that does not hold.
std::vector<std::uint8_t> skate_it_clustered_mesh(std::span<const std::uint8_t> object);
// A Wii rail segment is 132 bytes (Skate 3: 144); its first 30 words are Skate 3's.
inline constexpr std::uint32_t kSkateItRailSegmentBytes = 132;

// The arena objects of its DMO instances: Skate It's moveable objects (benches, ramps, boxes), models stored around the origin that only
// the player places (no locator or instance of the level puts them anywhere: every instance transform is identity). Instance records
// (0x00EB000D: count +4, records +12, 144 bytes {packed 3x4 matrix, bounds, ids, +112 render model, +116 collision model, ...}) whose
// render model (0x00EB0001) holds a `dmo` material: that model's meshes, the clustered meshes its collision model's volumes name (volume
// word 13; RECOVERED), and the tSplineData in its dictionary run from the render model to the collision model (INFERRED from the layout:
// 107 of the disc's 111 DMO instances hold one there, the other 4 none). Every mesh belongs to exactly one instance (all 2,933 checked).
struct SkateItDmo {
    std::set<std::uint32_t> meshes, collision, splines; // dictionary indices
    std::size_t instances = 0;
};
SkateItDmo skate_it_dmo_objects(std::span<const std::uint8_t> arena);
// Material classes drawn as part of the level (the rest are left out with a note): the TEV classes of world surfaces and the sky. Left
// out: dmo (above), dmo_region (the invisible placement area), flash (the X Games camera flashes), jumbotron (a video screen, no
// texture), waterfx / waterfx_lm (water effects without a diffuse texture), invalid. PROVISIONAL until their TEV setups are read.
bool skate_it_class_drawn(std::string_view material_class);

} // namespace skate3::assets
