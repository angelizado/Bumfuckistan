// SPDX-License-Identifier: GPL-3.0-only
// A district read straight from the retail world stream archive (content/worldDIST_<D>.big or a DLC pack), at run time, in the shape
// the viewer already consumes (SkateMap): no converted .skate, no offline step.
//
// The SkateMap is built by the rules of the reference converter that made the .skate packages (install.py convert_map ->
// prepare_hawaiian_dream.prepare -> map_writer.write; tools read only, specs in research/WORLD_STREAMING_TEXTURES.md "Native
// district"), so everything downstream (materials, native world shaders, collision, grinds) behaves as with the package:
//  - Pres stream: model assets (type 4) in ATOC record order; per mesh (0x00EB0023 order) one material, its vertices and its whole
//    index buffer; texture list = every texture asset's name, sorted; the textures' original data (GpuTexture) for the renderer.
//  - Sim stream: the raw ClusteredMesh sections (0x00080006) as the RWCMSET1 collision archive (sorted by first cell file, then asset
//    id), tSplineData (0x00EB0004) rails in ATOC order with their provenance as a minimal WMET record list.
// Converter rules that are the converter's own choices (not TU3 behaviour) are kept for parity and labelled HOST in the source.
#pragma once
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/xenos_texture.hpp"

#include <array>
#include <filesystem>
#include <functional>
#include <span>
#include <string_view>
#include <memory>
#include <optional>
#include <unordered_set>
#include <string>
#include <unordered_map>
#include <vector>

namespace skate3::assets {

struct DistrictLoadOptions {
    unsigned workers = 4;        // decode threads (cells are read sequentially on the calling thread)
    bool textures = true;        // decode the resident texture copies (Pres; the larger of Pres / Tex is not known without the Tex stream)
    bool flip_rows = true;       // map_writer's row flip on the texture copies (the converted UVs expect it)
    bool models = true;          // the Pres models (geometry, materials); false: the textures only
    bool collision = true;       // the Sim stream (collision, rails)
    // Called on a decode thread for every unique Pres / Sim asset (its first copy) with the decoded bytes, so other readers (cull data,
    // DMOs) take their part from the same read instead of indexing the archive again. `stream` is "Pres" or "Sim". Must be thread-safe.
    std::function<void(std::string_view stream, const AtocRecord&, std::span<const std::uint8_t>)> on_asset;
    // Texture names this stream's materials use but does not hold, resolved from another stream (the proxy world's trees and
    // alpha-tested models use the full district's textures: pass that District::textures). Appended to the map, shared.
    const std::unordered_map<std::string, std::shared_ptr<const GpuTexture>>* shared_textures = nullptr;
    // ==== skate 2 world ==== more stream directories read into the same district (Skate 2's dynamic hulls: mission streams of
    // missions.big that complete the world, skate2_world.hpp skate2_free_roam_hulls): their Pres / Sim assets after the main stream's,
    // each stream in its own ATOC order; geometry, collision and rails assemble with the district's. Hull arenas are in world space.
    std::vector<WorldArchive*> extra_streams;
    // ==== skate 1 lods ==== Skate 1 only: read both copies of every cell (the near "_high" and the far "_low" models and textures,
    // skate1_world.hpp Skate1StreamLods) and list every cell of each asset in District::asset_cells, so the draw shows one copy per cell
    // by Skate 1's own rule. false: the near copies only (both drawn together would fight for every pixel).
    bool skate1_far_cells = false;
    // ==== skate 1 unlocks ==== Skate 1 only: env instances (pegasus::tInstance::m_uiGuidLocal) left out of the drawn geometry and the
    // collision: the locked state of every unlockable location (skate1_world.hpp read_skate1_locked_instances), so every area is open.
    // Null: load_skate1_district reads them from the disc's database itself; an empty set keeps every instance.
    std::shared_ptr<const std::unordered_set<std::uint64_t>> skate1_hidden_instances;
};

struct DistrictReadStats {
    std::size_t pres_cells{}, sim_cells{}, models{}, meshes{}, textures{}, collision_meshes{}, rails{};
    std::uint64_t bytes_read{};
    double read_ms{}, decode_ms{}, assemble_ms{}, total_ms{};
};

struct District {
    SkateMap map; // textures: name, width, height (rgba empty; `original` set when decoded)
    // Every texture copy decoded (by package name): the Pres copy, the larger Tex copy for cube maps when given. Shared with `map`.
    std::unordered_map<std::string, std::shared_ptr<const GpuTexture>> textures;
    // Per material (package order): the source model asset and mesh index, and the first cell file that held the model.
    struct Source { std::uint64_t asset{}; std::uint32_t mesh{}; std::string cell; };
    std::vector<Source> sources;
    // Every Pres cell file that holds each Pres asset ("cPres_<x>_<z>_high.xsf", "cPres_Global.xsf"), in read order. A cell carries its
    // own copy of every asset it needs, so a model shared by cells is resident while any of them is (the draw side's cell residency,
    // research/RENDER_CULL_LOD.md 1.6).
    std::unordered_map<std::uint64_t, std::vector<std::string>> asset_cells;
    std::vector<std::string> notes; // non-fatal: unread formats, unresolved bindings (the converter would have stopped)
    DistrictReadStats stats;
    // ==== skate 1 proxy world ==== DIST_ProxyWorld as read (load_skate1_district with skate1_far_cells): its meshes, the 200 m cells
    // its pieces lie in (asset cells "c<x>_<z>_proxy") and their triangles; all zero when it was not read.
    struct Skate1Proxy { std::size_t meshes{}, cells{}, triangles{}; } skate1_proxy;
};

// Reads the district. Throws std::runtime_error on structural errors in the stream.
District load_district(WorldArchive&, const DistrictLoadOptions& = {});
District load_skate1_district(const std::filesystem::path& data_dir, const DistrictLoadOptions& = {});
// ==== skate it world ==== one Skate It world (assets/skate_it_world.hpp; data_dir = resolve_skate_it_data's folder, stream =
// "DIST_Sk8it_<World>"): its Pres stream (models, textures, model collision, rails), then its Sim stream (collision, rails), assembled
// like a district. Materials carry no retail block: albedo = the diffuse, indirect = the lightmap, alpha from the class (_bld blend,
// _at mask); the player-placed DMO objects and the classes skate_it_class_drawn leaves out are not drawn, their collision and rails not
// read. Rails repeated across assets and streams (the same spline and segments) are kept once.
District load_skate_it_district(const std::filesystem::path& data_dir, std::string_view stream, const DistrictLoadOptions& = {});

// The district's proxy world: content/proxy<D>_100_Proxy.big, stream directory <D>_100_Proxy (University, Downtown, Industrial; one
// low-detail model per 100 m Pres cell, cPres_<x>_<z>_high_proxy.xsf, materials proxyworld.default + tree / alpha-tested models).
// TU3 draws it beyond the 5 x 5 full-detail Pres cells around the skater (cProxyWorldManager sub_8247E3D8 / sub_8247E520,
// research/WORLD_STREAMING_TEXTURES.md 3); read here like the district (Pres only, no collision), with the textures it shares with
// the district taken from `full` (its District::textures) when given. `District::sources` gives each proxy mesh its cell.
// nullopt when the district has no proxy archive. `on_asset` (DistrictLoadOptions::on_asset) sees the proxy stream's decoded assets
// (the frustum cull's islands, assets/world_cull.hpp); `pres_table` receives the proxy stream's Pres ATOC (their order).
std::optional<District> load_proxy_district(const std::filesystem::path& data_dir, std::string_view district_stem, const District* full = nullptr,
                                            unsigned workers = 4,
                                            std::function<void(std::string_view, const AtocRecord&, std::span<const std::uint8_t>)> on_asset = {},
                                            AtocTable* pres_table = nullptr);

class AttribDatabase;
// ==== proxy world ==== The world row's proxy stream, as TU3's world-load stage sub_828A1058 reads it (RECOVERED, research/
// RENDER_CULL_LOD.md 1.6): the `world` collection (class 0xBC69C54E6E102D88) of the district's stream, fields 0xAA19BF394C96BD07
// (stream base path, -> loader +272 / +784), 0xD8EC8C8C6985EC4C (the proxy stream's file name, +528; empty: no proxy world),
// 0x3FB332C626AD7C24 and 0xFAECC10508848373 (the archive to mount first, "%s/%s" -> BigHandler +1044, when the second is set); then
// AssetPaths::BuildStreamPath(Pres, base, name) and cAssetStreamManager::LoadStream. nullopt: no world row for the stream.
// Base game: dist_university / dist_downtown / dist_industrial name `<D>_100_Proxy` in data/content/proxy<D>_100_Proxy.big; every
// other world row (parks, DLC worlds) names none.
struct ProxyWorldRow { std::string row, base, stream, archive_dir, archive_name; };
std::optional<ProxyWorldRow> resolve_proxy_world_row(const AttribDatabase&, std::string_view stream);
// Reads the proxy stream a world row names, like load_proxy_district: the archive <data_dir>/<archive_dir without its leading "data/">/
// <archive_name> (the file's own case) when the row names one, else the stream directory in one of `packs`; the stream directory is the
// row's stream name. nullopt when the row names no proxy stream or it is not there.
std::optional<District> load_proxy_district(const ProxyWorldRow&, const std::filesystem::path& data_dir, const std::vector<std::filesystem::path>& packs,
                                            const District* full = nullptr, unsigned workers = 4,
                                            std::function<void(std::string_view, const AtocRecord&, std::span<const std::uint8_t>)> on_asset = {},
                                            AtocTable* pres_table = nullptr);
// The district's start, as the converter's map_starts.prepare chose it (HOST choices kept for parity; the data is retail): the
// stream's `world` row start locator (field 3735C5C12E8E7AE1, the parks), else the converter's DEFAULT_LOCATIONS fe_locations row
// (University gamestart, Industrial dist_industrial_reclaimed, DownTown dist_downtown_skatepark, MaloofMoneyCup dist_maloof_street),
// else the stream's only fe_locations location; the locator's matrix from <data>/content/global_locators/**/<stream>/*.rx2 (0x00EB0009
// records, a unique match). Position = matrix row 3, heading = atan2(row2.x, row2.z). nullopt when nothing resolves.
struct DistrictStart { std::array<float, 3> position{}; float heading{}; std::string locator, source; };
// `packs`: DLC packs whose data/content/global_locators/**/<stream>/*.rx2 are searched too (a DLC world; give the database with the
// packs' vaults, load_attrib_database_with_dlc).
std::optional<DistrictStart> resolve_district_start(const AttribDatabase&, const std::filesystem::path& data_dir, std::string_view stream,
                                                   const std::vector<std::filesystem::path>& packs = {});

// The world's sky dome, read as TU3 reads it (sub_828A1460: the `world` row's sky model / texture set fields C7A0A84F018E87BA /
// 2A0BF629355AFB15, e.g. world/models/DIST_skybox): data/content/<name>.rx2 from the given DLC packs, else <big_dir>/miscload.big.
// One mesh (positions, uv with v = 1 - v like the district), the material's diffuse and specular (the 16-row sun gradient) textures
// by GUID, rows flipped: what tools/prepare_retail_sky.py packed into private/retail-sky/<map>.s3skater. nullopt when the stream
// has no world row with a sky; throws std::runtime_error when the sky data does not resolve.
struct WorldSky {
    std::vector<SkateVertex> vertices;   // material 0, normal / lightmap / decal / frame zero
    std::vector<std::uint32_t> indices;
    std::array<SkateTexture, 2> textures; // diffuse, sun gradient (originals, rgba empty)
    // ==== skate 2 world ==== Skate 2's sky.default also binds `detail` (the sky_detail clouds; Skate 3's sky has none)
    std::optional<SkateTexture> detail;
    // ==== skate 1 world ==== Skate 1's sky (load_skate1_sky): the dome's own picture is textures[0], textures[1] is an empty texel;
    // drawn as sky.psh draws it (the picture, no gradient / sun table).
    bool skate1 = false;
    std::string model, texture_set, shader;
    std::size_t other_meshes = 0;          // meshes of the sky model besides the dome (background scenery)
    // Those meshes as world geometry (world space, world materials with their retail blocks, textures from the texture set by name
    // or texture-reference GUID): DLC_DW_MegaCompund's background trees, mist and mountains. The viewer merges it into the district.
    std::optional<SkateMap> scenery;
};
std::optional<WorldSky> load_world_sky(const AttribDatabase&, const std::filesystem::path& big_dir, std::string_view stream,
                                       const std::vector<std::filesystem::path>& packs = {});
// ==== skate 1 world ==== Skate 1's sky dome and its picture: content/world/models/DIST_skybox(_Textures).rx2 of the Skate 1 data
// folder (assets/skate1_world.hpp resolve_skate1_data). nullopt when the folder has no sky model; throws when it does not read.
std::optional<WorldSky> load_skate1_sky(const std::filesystem::path& skate1_data_dir);

// The world's water model: the `world` row's fields 951898F6C0FA6856 (model) / CA5A157A65E75934 (texture set), which TU3's world-info
// builder sub_82476608 keeps at +1644 / +1900 (RECOVERED): world/models/DIST_Water (Industrial: the ocean.default sea, the
// ocean.reflection building reflections and the props on the water), DIST_Water_DownTown / DIST_Water_University (a far
// environment.reflective_simple sea plane, signs, tree walls). data/content/<name>.rx2 from the packs, else miscload.big, read whole
// as world geometry like the sky's scenery (world space, retail materials, textures by name else by reference GUID). Drawn with the
// district as part of the world: INFERRED (the draw path after +1644 is not traced). nullopt when the row names no water model.
struct WorldWater {
    SkateMap map;
    std::string model, texture_set;
    std::size_t unresolved = 0; // texture slots / bindings the texture set does not resolve
    std::vector<std::string> notes;
};
std::optional<WorldWater> load_world_water(const AttribDatabase&, const std::filesystem::path& big_dir, std::string_view stream,
                                           const std::vector<std::filesystem::path>& packs = {});

// ==== skate 2 world ==== The sky / water builders behind load_world_sky / load_world_water, from the model and texture-set RX2
// bytes already read (Skate 2's DIST_skybox / DIST_Water in its miscboot.big, research/SKATE2_WORLD.md). Throw like the loaders.
// `skate2`: the sky is Skate 2's, whose `detail` (cloud) texture its own sky formula draws (WorldSky::detail). Skate 3's sky
// materials carry a `detail` reference too (University's DIST_skybox does), which Skate 3's sky program does not use: it is
// left out for them, else map.frag would draw a Skate 3 sky with Skate 2's formula (a washed-out, near-white sky).
WorldSky build_world_sky(const std::string& model_name, const std::vector<std::uint8_t>& model_bytes, const std::string& texture_set_name,
                         const std::vector<std::uint8_t>& texture_bytes, bool skate2 = false);
WorldWater build_world_water(const std::string& model_name, const std::vector<std::uint8_t>& model_bytes, const std::string& texture_set_name,
                             const std::vector<std::uint8_t>& texture_bytes);

// A world model (RX2 model + its texture set RX2) read whole as a small map in world space, as the water model is: every mesh with
// triangles, the district's per-mesh rules (process_model: vertices, retail material block, frames) and the textures of the set
// (originals, rows flipped) by name, else by the material's texture reference GUID. retail_frames false: face-averaged normals and
// zero frames for every mesh (the converter path that did not decode frames). `unresolved` counts texture slots neither resolves.
// The character-creator set uses it (cas_set.hpp).
SkateMap load_world_model_map(std::span<const std::uint8_t> model, const std::vector<std::uint8_t>& texture_set, const std::string& name,
                              bool retail_frames = true, std::size_t* unresolved = nullptr, std::vector<std::string>* notes = nullptr);
std::string world_sha256_hex(std::span<const std::uint8_t> data); // lower-case hex SHA-256 (the converters' asset ids)
std::vector<std::uint8_t> retail_material_bytes(const RetailMaterial&); // map_writer's retail block (SkateMaterial::retail_definition)

// The package's texture name for texture `index` of an RX2 texture asset (prepare_hawaiian_dream._texture_id): the last
// "0x<16 hex>.Texture" in the asset (lower case), else a layerpage_ / chromo_ symbolic id, else asset_<id>; later textures of one
// asset get "_<index>".
std::string converter_texture_name(std::span<const std::uint8_t> asset, std::uint64_t asset_id, std::size_t index);
// _material_texture_id: a channel value ending in 0x<16 hex> (lower case), or a layerpage_ / chromo_ symbolic id, else "".
std::string converter_material_texture(std::string_view value);

} // namespace skate3::assets
