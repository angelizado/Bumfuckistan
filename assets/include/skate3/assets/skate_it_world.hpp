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

#include <array>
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

// ---------------------------------------------------------------- lighting (RECOVERED, research/SKATE_IT_WORLD.md 5)

// A level's lightmap colour table, GX map7: Skate It's lightmapped TEV programs light a pixel with clamp(map7[lightmap] x diffuse x 2).
// main.dol builds map7 on the CPU (manager 0x8027FE10: 512 x 4, four equal rows; fill 0x802810C4) from four colours and a level read from
// the level's own collection of db/skater.vlt (call sites 0x80371F24..0x80372010): B (field 0xAA30C7408E799B70), C (0x95AA1EA3A65CF682),
// D (0x88FC5B53ACF237F7), the level x (0xDBC377BE5D1B05DA); A is black unless a flag the free-skate world does not set (INFERRED). The
// collection is the one named after the level's stream, lower case (dist_sk8it_paris ...), in the class that holds those fields; the
// class's `default` collection when the level has none.
struct SkateItLightmapLut {
    std::array<float, 3> a{}, b{}, c{}, d{}; // rgb; the vec4s' w is not read by the fill
    float level = 0.f;
    std::string collection;
    // The fill as main.dol runs it (0x802810C4 / 0x802885D4, single precision): b1 = 255 - 255 x / 2, b2 = 255 + 255 x / 2 (floats);
    // texels 0..b1 A -> B, (int)b1..b2 B -> C, (int)b2..511 C -> D, each inclusive and overwriting the last; a channel byte is
    // (int)(255 c) & 0xFF (truncated, wrapping, not clamped). R << 24 | G << 16 | B << 8 | 0xFF.
    std::array<std::uint32_t, 512> texels() const;
    // The water's TEV inputs from the level's collection of the class that holds them (its `default` when the level has none: Rio and
    // Shanghai; London and Paris have their own), read by the waterfx /
    // waterfx_lm draws 0x80283C5C / 0x802830AC (side-session notes skate-it/tev.md "Water"): colour registers C0..C2 (vec4s, sent as
    // (int)(255 c) bytes), the screen-projection scale s (TEXMTX0: u = 0.5 + s NDC.x), the two scroll matrices' scales k1 / k2 and
    // their scroll per frame (TEXMTX1 / 2 = k (TEX0 + accumulated scroll)). nullopt when a field is missing.
    struct Water {
        std::array<float, 4> c0{}, c1{}, c2{};
        float s = 0.f, k1 = 0.f, k2 = 0.f;
        std::array<float, 2> scroll1{}, scroll2{};
        std::string collection; // "dist_sk8it_london" or "default"
    };
    std::optional<Water> water;
    // The table's second row for the renderer (map.frag skate_it_water): texels 0..2 C0..C2 as the game sends them, R << 24 | G << 16 |
    // B << 8 | A; texels 3..9 the floats' bits s, k1, k2, scroll1.xy, scroll2.xy; the rest 0. All 0 without water.
    std::array<std::uint32_t, 512> water_texels() const;
};
// nullopt when the database or the fields are missing; throws std::runtime_error on a damaged database.
std::optional<SkateItLightmapLut> read_skate_it_lightmap_lut(const std::filesystem::path& data_dir, std::string_view stream);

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
// +0x20. Formats: 14 CMPR, 5 RGB5A3, 6 RGBA8. Throws std::runtime_error for another format or a short object.
GpuTexture decode_skate_it_texture(std::span<const std::uint8_t> object);
// The texture an arena's reference table (0x00EB000B) names `name` (entries 24 bytes {name offset from the table, -, u64 GUID, type,
// object}): the water's water.Texture / water_light1.Texture in content/textures/common.rg2. nullopt when no entry has that name.
std::optional<GpuTexture> read_skate_it_texture_named(std::span<const std::uint8_t> arena, std::string_view name);
// common.rg2's textures by name, read from the player's data (nullopt when the file or the name is missing).
std::optional<GpuTexture> read_skate_it_common_texture(const std::filesystem::path& data_dir, std::string_view name);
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
// Material classes drawn as part of the level (the rest are left out with a note): the TEV classes of world surfaces, the sky, the water
// (waterfx / waterfx_lm) and the video screens (jumbotron: the frame before, an EFB copy of the main view). Left out: dmo (above),
// dmo_region (the invisible placement area), flash (not a class main.dol knows: the X Games mission arrows, drawn as `dif` by the
// fallback; challenge markers), invalid.
bool skate_it_class_drawn(std::string_view material_class);

// ---------------------------------------------------------------- score attacks (RECOVERED, CE notes skate-it/challenges.md)

// Skate It's score attacks, records of db/skater.vlt's `challenges` class named <level>_<kind><NN> (paris_besttrick01: the level's stream
// after its last '_', lower case): Best Trick (parent besttrick_mp_wii), Best Line (line_street_wii), Hall of Meat (hallofmeat_mp_wii).
// Their first ContestRounds record (class challenge_contest_round) has the turn's RoundTime (16-bit) and its StartLocation (a locator of
// the level's _Sim.loc; none of the 39 has a MapStartLocation or a waiting locator); the title is the record's GlobalData Title key.
// HOST: the waiting spot is the level's nearest sign-up / observer / crowd locator (a name ending _mapstartlocation or _location, or
// holding "crowd": authored ground spots off the lines) at least 4 m from the start (user 2026-12-19: the waiting players stood on the
// start, "move them out the way"); 3 to 30 m on most, down at the bottom of the megaramp decks (Library, X Games, Shanghai, Spillway).
struct SkateItScoreAttack {
    std::string id;     // paris_besttrick01
    std::string kind;   // "besttrick", "bestline", "hallofmeat"
    std::string stream; // DIST_Sk8it_Paris
    std::string title;  // the English title (fe/languages/english) in title case; empty when it has none
    std::optional<float> round_time;    // seconds
    std::optional<DistrictStart> start, wait; // heading in radians (skate2_location_start); nullopt: no such locator in the level
};
// Every score attack of the levels the data has, by level then name. Empty without db/skater.vlt; throws std::runtime_error on a damaged
// database.
std::vector<SkateItScoreAttack> read_skate_it_score_attacks(const std::filesystem::path& data_dir);

} // namespace skate3::assets
