#pragma once
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/skater_model.hpp"
#include "skate3/render/collision_mesh.hpp"
#include "skate3/render/camera.hpp"
#include "skate3/render/visibility.hpp"
#include "skate3/assets/world_cull.hpp"
#include <filesystem>
#include <optional>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

// CPU-side preparation of visual map geometry for the GPU. Positions, UVs and
// indices are passed through untouched (authored space, see COORDINATES.md).
namespace skate3::render {

// One entry per material, index = the vertex's one-based material id; entry 0
// is an unused default. Texture ids are the package's one-based ids, which the
// renderer uses directly as descriptor indices (slot 0 = 1x1 white).
struct VisualMaterial {
    std::uint32_t albedo{};
    std::uint32_t lightmap{};    // "indirect" slot, sampled with abs(lightmap_uv)
    std::uint32_t alpha_mode{};  // 0 opaque, 1 alpha test, 2 alpha blend
    float alpha_cutoff = 0.5f;
    // From the retail block's original role bindings (0 = absent).
    std::uint32_t decal{};       // sampled with the vertex decal UV set
    std::uint32_t normal{};
    std::uint32_t specular{};
    std::uint32_t flags{};       // VisualMaterialFlags
    // Glass response (docs/rendering/GLASS.md). family is the retail block's
    // INFERRED classification; 16 also covers exact legacy environment.transparent.
    std::uint32_t family{};
    std::uint32_t environment{}; // one-based index into environment_textures, 0 absent
    std::uint32_t reserved[2]{};
};
static_assert(sizeof(VisualMaterial) == 48);
// HOST families of the retail glow cards (map.frag draws them blended, unlit; not retail family numbers): glare.default (glare effect:
// the diffuse texel added ONE / ONE) and godray.spotlight (godrayspotlight: diffuse^2 x |dot(normal, view)| added). visual_map.cpp.
inline constexpr std::uint32_t host_family_glare = 41u;
inline constexpr std::uint32_t host_family_godray = 42u;
// ==== skate 2 programs ==== a material whose Skate 2 effect blends ONE / ONE (SkateMaterial::skate2_additive: zbiasincandescent,
// transparentincandescent): drawn with the glow cards' pipeline after the sorted blend list; shaded by its own program
inline constexpr std::uint32_t host_family_additive = 43u;
// ==== skate it world ==== a Skate It water material (SkateMaterial::host_skate_it_water): map.frag skate_it_water draws its TEV stages;
// decal = water_light1 (GX map0), albedo = water.Texture (map1), reserved[0]'s table (low 29 bits) holds the water inputs in row 1
inline constexpr std::uint32_t host_family_skate_it_water = 44u;
// ==== skate it world ==== a Skate It video screen (a material whose albedo is "__video_screen": the jumbotron): map.frag takes the post
// gain back from the frame before, so it shows as the Wii's EFB copy does
inline constexpr std::uint32_t host_family_skate_it_screen = 45u;

namespace visual_material_flags {
inline constexpr std::uint32_t decal_clamp = 1u << 0;   // INFERRED by the Rust writer (non-tileable decals)
inline constexpr std::uint32_t decal_shader = 1u << 1;  // Attribulator name starts with "environment.decal"
inline constexpr std::uint32_t two_sided = 1u << 2;     // retail render flag 4 (INFERRED by the Rust writer)
inline constexpr std::uint32_t dynamic_lit = 1u << 3;   // HOST: skater/board sun + ambient + normal map path (map.frag)
inline constexpr std::uint32_t host_emissive = 1u << 26; // HOST (custom maps): an emissive material keeps its own light (SkateMaterial::host_emissive)
// HOST (neon at night): a retail sign page with neon tubes drawn by a lit (non-incandescent) world program; map.frag lets its saturated
// texels show at their own colour whatever the night does. Bit 23 is in the look-slot byte (16..23), which only colorize materials
// (actors) use, so it is set only on world materials without colorize.
inline constexpr std::uint32_t host_neon_page = 1u << 23;
// An environment.decal2 world material (SkateMaterial::host_decal2_uv, research/WORLD_MATERIALS_DECAL2.md): its vertices carry both
// decal coordinates as packed halves in decal_uv's bits; map.vert unpacks them (decal_uv = i_decal's, decal2_uv = i_decal2's).
// Bit 22 is in the look-slot byte too, which only colorize materials (actors) use: set only on world materials, as host_neon_page.
inline constexpr std::uint32_t decal2_uv = 1u << 22;
inline constexpr std::uint32_t host_sun_lit = 1u << 25; // HOST (custom maps): a world receiver lit live by the sun and sky (SkateMaterial::host_sun_lit); bit 25 since the online merge (14 is skate2_sky)
inline constexpr std::uint32_t hair_passes = 1u << 4;   // strand alpha blend, never a fixed alpha cutoff
inline constexpr std::uint32_t native_world = 1u << 6; // original world PS input bank
inline constexpr std::uint32_t native_frame = 1u << 5; // full-float authored T/B packed in S3SKTR05/06 vertex
// Living world actors (map.frag): the material takes the i_colorize_red / i_colorize_blue mask of livingworld_stamp /
// vehicle _defaultPS; bits 16..23 hold its look slot (FrameParams::actor_looks, 1-based; 0 none).
inline constexpr std::uint32_t colorize = 1u << 9;
// TU3 draws the material's effect with back faces culled (RECOVERED, research/CULLING.md: Xenos cullmode raw 5 in its default
// technique = VK_CULL_MODE_BACK_BIT here). Opaque ranges are drawn in cull runs; the sorted blend draw drops those back faces in map.frag.
inline constexpr std::uint32_t culls_back = 1u << 10;
// The material's effect scrolls its first UV set in the vertex shader (TU3 scrollincandescent_defaultVS: uv + g_fAnimationTime.x x
// (i_uAnimationSpeed.x, i_vAnimationSpeed.x)); reserved[1] = the world bank holding the speeds (words 28 / 29), map.vert.
// research/UV_SCROLL_TICKER.md.
inline constexpr std::uint32_t uv_scroll = 1u << 11;
// TU3 treeanimate_defaultVS's sway (research/TREE_ANIMATION.md): map.vert moves the vertex by the three sine terms of m_params[0..2] (world
// bank words 0, 48, 52), g_fAnimationTime and the TEXCOORD1.zw weights the vertex carries in decal_uv; o2 (the noise uv) goes to map.frag.
inline constexpr std::uint32_t tree_animate = 1u << 12;
// ==== skate 2 world ==== A Skate 2 environment material (research/SKATE2_WORLD.md): its light = the selected lightmap channel
// squared x the chromaticity texture x 4.5 (Rust simple_materials.wgsl / building_material.wgsl, Skate 2's environment programs'
// (4.5, 4.5, 4.5, 1.5) constant); reserved[0] = the chromaticity texture id | channel << 30. Drawn on map.frag's own path.
inline constexpr std::uint32_t skate2_lightmap = 1u << 13;
// ==== skate 2 world ==== Skate 2's sky dome (effect `sky`): map.vert centres it on the eye (SkyPresEntity::Update 0x827d4480 re-centres on
// g_vViewPos), map.frag draws Skate 2's sky formula; decal = the detail (clouds) texture; reserved[1] stays the bank (sun direction).
inline constexpr std::uint32_t skate2_sky = 1u << 14;
// ==== skate 2 world ==== Skate 2's decal.default (decalzbias): blended, alpha test 16 / 255, pulled toward the camera (DEPTHBIAS -0.0001).
inline constexpr std::uint32_t skate2_decal = 1u << 15;
// ==== skate 1 world ==== with skate2_decal: Skate 1's own decal pull (decal.vsh Out.Pos.z -= 0.0001 * Out.Pos.z at its camera near
// 0.11 m, camera NearClipMin / Max of Skate 1's skater.vlt), map.vert; Skate 2's decals keep their small bias. Bit 29 (free in the map flags).
inline constexpr std::uint32_t skate1_decal = 1u << 29;
// TU3 cac_alpha (the Create-A-Skater Glasses): its default pass blends SrcAlpha / InvSrcAlpha (8307DE98) with depth test and WRITE
// (8307DDAC), unlike every other blend the actor range holds (hair, vehicle glass: 8307DDD8, no write). Those triangles lead the
// actor blend range (actor_blend_depth_count) and draw with the char blend pipeline that writes depth (research/CHARACTER_BLEND.md).
// Bit 24 since the online merge of 2026-11-18 (main had 13, which the Skate 2 world flags hold; a CPU-only flag).
// ==== skate 2 programs ==== on a world material (SkateMaterial::skate2_blend_depth): the sorted blend draw's leading run, drawn with
// the blend pipeline that writes depth; map.frag takes the effect's alpha test from it (FLAG_BLEND_DEPTH, the material's cutoff).
inline constexpr std::uint32_t blend_depth_write = 1u << 24;
inline constexpr std::uint32_t water_surface = 1u << 27; // HOST ripple shading on retail water and ocean surfaces
// HOST street-light response, keyed by the actual retail CAS slot. The two
// bits encode deck, truck and wheel so the harder surfaces keep their sheen.
inline constexpr std::uint32_t board_deck = 1u << 28;
inline constexpr std::uint32_t board_truck = 2u << 28;
inline constexpr std::uint32_t board_wheel = 3u << 28;
// HOST (Custom Cosmetics, assets/custom_cosmetics.hpp): a pack item with its own PBR maps (SkaterMaterial::host_pbr), drawn by
// map.frag's PBR branch: reserved[0] is its PBR strip, specular its occlusion / roughness / metallic map.
inline constexpr std::uint32_t host_pbr = 1u << 30;
// HOST (custom maps' surface detail, SkateMaterial::host_detail_*), bit 31 since the merges with main of 2026-11-26 (27 is
// water_surface, 28..29 the board parts, 30 host_pbr): drawn with the Graphics Overhaul's Surface Detail on (map.frag host_detail):
// `normal` a tangent-space normal map, `specular` a mask map, reserved[0] the height map's id (bits 0..15), its depth in
// millimetres (bits 16..30) for parallax occlusion and host_detail_graph_mask (bit 31): the mask is Skater XL's graph layout
// (R roughness, G metallic, B occlusion), else HDRP's (R metallic, G occlusion, A smoothness).
inline constexpr std::uint32_t host_detail = 1u << 31;
inline constexpr std::uint32_t host_detail_graph_mask = 1u << 31; // in reserved[0], not in flags
// HOST world water drawn as the sea backdrop (the live cube): only together with water_surface, so it shares bit 28 with the
// board parts (skater materials, never water; map.frag reads board_part only without water_surface). Bit 30 in Drifty's
// feature/ce-mods-nov26; 28 since its merge into main (30 is host_pbr, 31 host_detail: no free bit left).
inline constexpr std::uint32_t water_horizon = 1u << 28;
// HOST (Graphics Overhaul water, research/WATER.md "The ocean"): the sea (ocean.default, the horizon backdrop), with water_surface
// only (bit 29 is a board part otherwise): map.frag shades it with host_ocean_colour instead of the pools' host_water_colour.
inline constexpr std::uint32_t water_ocean = 1u << 29;
inline constexpr std::uint32_t actor_slot_shift = 16;
} // namespace visual_material_flags

// One draw of an opaque index range: [first, first + count) of the uploaded index buffer, all with the same culls_back flag.
struct CullRun { std::uint32_t first{}, count{}; bool cull_back{}; };

struct VisualMapData {
    std::vector<assets::SkateVertex> vertices;
    std::vector<std::uint32_t> opaque_indices;     // alpha modes 0 and 1, original order
    std::vector<std::uint32_t> blend_indices;      // alpha mode 2, original order
    std::vector<std::uint32_t> hair_indices;       // kept in mesh order for the two opposite-cull passes
    std::vector<VisualMaterial> materials;
    // ==== performance ==== per material (index as materials; shorter: 0): assets::SkateMaterial::native_diffuse_alpha
    std::vector<std::uint8_t> native_diffuse_alpha;
    // ==== per-game programs ==== the map has materials on Skate 1's / Skate 2's own programs (SkateMaterial::skate2_program, the
    // skies): vk_renderer.cpp map_frame_off leaves the other games' programs out of the frame's shader variants
    bool skate1_programs = false, skate2_programs = false;
    std::vector<std::uint32_t> environment_textures; // original texture ids; complete six-face cubes only
    Bounds bounds;
    std::uint32_t map_opaque_count{}, map_blend_count{};
    std::uint32_t actor_opaque_first{}, actor_opaque_count{};
    std::uint32_t actor_blend_first{}, actor_blend_count{};
    std::uint32_t actor_blend_depth_count{}; // the leading part of the actor blend range drawn with depth write (blend_depth_write)
    // The leading part of each actor range that casts dynamic shadows: the hat (Retail_Hat) is drawn last and casts none, as TU3
    // never submits the Create-A-Skater hat to its shadow passes (a casting brim paints a hard band across the face).
    std::uint32_t actor_opaque_caster_count{}, actor_blend_caster_count{};
    std::uint32_t actor_hair_first{}, actor_hair_count{};
    std::uint32_t board_opaque_first{}, board_opaque_count{};
    std::uint32_t board_blend_first{}, board_blend_count{};
    std::uint32_t model_vertex_first{}, model_vertex_count{};
    std::uint32_t model_material_first{}, model_texture_first{}; // the model's first material / texture id (one-based; 0: no model)
    // Map vertices at or after this index belong to skate.Park objects merged after the district (assets::SkateMap::
    // unmerged_geometry; HOST bookkeeping). In TU3 they are TerrianPresEntity / DMO entities (type 0x42) of the shadow view
    // (research/SHADOWS.md 9). UINT32_MAX: none.
    std::uint32_t park_vertex_first = 0xFFFFFFFFu;
    // Where each source triangle of the map (SkateMap::geometry.indices / 3) went: its triangle position in opaque_indices
    // (tag 0 << 30) or in blend_indices (tag 2 << 30). attach_island_clusters reads it, then frees it.
    std::vector<std::uint32_t> source_triangle_slot;
    // Frustum-cull clusters over the map's opaque range (positions in opaque_indices) and blended range (positions in blend_indices),
    // in index order. Filled by attach_island_clusters (TU3 islands + HOST blocks for what no island covers); empty: the renderer
    // makes HOST blocks of the whole map at upload.
    std::vector<DrawCluster> opaque_clusters, blend_clusters;
    std::uint32_t island_clusters{};
    // HOST (custom maps): the islands are a map pack's levels of detail, not TU3's: drawn nearest first, one level per cell by the eye's
    // distance (ClusterCullOptions::lod_select); lod_hidden[t / 3]: an opaque triangle of a simplified level (never a shadow caster).
    bool host_islands = false;
    std::vector<std::uint8_t> lod_hidden;
    // The district's anti-frustum quads (TU3 viz curtains; from the island sidecar), culled against each frame.
    std::vector<CurtainQuad> curtains;
    // Per skater-model source triangle (skater->indices / 3), the position of its first index in the uploaded index buffer (opaque, then
    // blended, then hair lists). attach_actor_instances reads it, then frees it.
    std::vector<std::uint32_t> skater_triangle_position;
    // Per extra actor instance (the living world's pedestrians, vehicles, AI skaters and their boards, in instance order): its index runs
    // in the uploaded buffer (sorted, merged), across the actor / hat / board / blended / hair lists. The renderer leaves out the runs of
    // instances that are hidden or outside a view (TU3's per-entity cull: the scene view 827FA630, the CSM cascades 827FC0E0).
    std::vector<std::vector<IndexRun>> actor_instances;
    // ==== proxy world ==== the map's Pres cell residency (visibility.hpp, research/RENDER_CULL_LOD.md 1.6): per material its set of
    // full-detail cells (or the proxy cell it belongs to). Empty (not active): every material is always drawn.
    MapResidency residency;
    // ==== live looks ==== (HOST) room the upload keeps after its buffers for VulkanRenderer::update_visual_model: indices after the
    // uploaded lists, vertices after the model's, materials after the model's. 0: none (an update is then refused).
    std::uint32_t reserve_model_indices{}, reserve_model_vertices{}, reserve_model_materials{};
    // One serial per model texture, in order (0 or missing: unknown): the caller's name for a texture's pixels.
    // update_visual_model keeps the image of a texture whose serial the new model names again.
    std::vector<std::uint64_t> model_texture_serials;
};

VisualMapData build_visual_map(const assets::SkateMap&, const assets::SkaterModel* = nullptr);

// ==== live looks ==== (HOST; user 2026-12-06: "when joining a game or someone else join while your playing the game essentially
// freezes for a sec") The skater model's part of an uploaded visual map alone (the board, the character, the extra actors: what
// build_visual_map appends after the map), for VulkanRenderer::update_visual_model. A swapped skater used to rebuild and re-upload the
// whole map (University, measured: 540 ms on the game thread; research/ONLINE.md "The join freeze"); every draw of the model takes
// its index range by first / count, so the new model's lists go into the room kept after the uploaded index lists and nothing of the
// map is touched.
struct VisualModelBase {
    std::uint32_t vertices{};  // the map's vertex count (the model's first vertex)
    std::uint32_t materials{}; // the map's material count
    std::uint32_t textures{};  // the map's texture count
    std::uint32_t indices{};   // where the model's lists go in the uploaded index buffer (after the opaque, blended and hair lists)
};
struct VisualModelUpdate {
    std::vector<assets::SkateVertex> vertices; // the model's vertices (GPU material ids); vertex id = vertex_first + its index here
    std::vector<VisualMaterial> materials;     // the model's materials: GPU ids material_first ...
    // The model's lists as uploaded: opaque (actors, hats, board), blended (depth-writing, actors, hats, board), hair; GPU vertex ids.
    std::vector<std::uint32_t> indices;
    std::uint32_t vertex_first{}, material_first{}, texture_first{}, index_first{}; // texture_first: the model's first texture id (one-based)
    // As VisualMapData's fields of the same names: positions in the uploaded index buffer.
    std::uint32_t actor_opaque_first{}, actor_opaque_count{}, actor_opaque_caster_count{};
    std::uint32_t actor_blend_first{}, actor_blend_count{}, actor_blend_depth_count{}, actor_blend_caster_count{};
    std::uint32_t actor_hair_first{}, actor_hair_count{};
    std::uint32_t board_opaque_first{}, board_opaque_count{};
    std::uint32_t board_blend_first{}, board_blend_count{};
    std::vector<CullRun> actor_opaque_runs, board_opaque_runs; // cull_runs of the two opaque ranges
    std::vector<std::uint32_t> skater_triangle_position;       // as VisualMapData's; attach_actor_instances reads it, then frees it
    std::vector<std::vector<IndexRun>> actor_instances;
};
VisualModelUpdate build_visual_model(const VisualModelBase&, const assets::SkaterModel&);

// One TU3 Optimesh island of a district (research/RENDER_CULL_LOD.md): a contiguous run of the converted map's source triangles with
// the retail island box (tRModelData +0x38) and area float4 (+0x3C), from the sidecar tools/maps/prepare_world_islands.py writes.
struct RetailIsland {
    std::uint32_t first_triangle{}, triangle_count{};
    std::uint32_t model{}; // the retail model asset (WorldPresEntityOptimesh) in stream order
    // TU3 runs the island area test on this island: DoFrustumCulling 82817034 skips it for a group of 4 islands whose area.w are all 0,
    // and retail area.w is 0 everywhere, so only a model's last, padded group can be tested (its padding lanes read the bytes after the
    // area array; assets::parse_world_cull_asset works out which). False: frustum test only.
    bool area_tested = false;
    Vec3 minimum{}, maximum{};
    std::array<float, 4> area{};
    // HOST (custom maps' levels of detail, map packs' LODS): drawn while the eye is lod_near .. lod_far metres from its group's box
    // (the cell's). lod_far 0: always (a retail island).
    float lod_near = 0.f, lod_far = 0.f;
};
// A map's TU3 cull data in the converted package's terms: its islands as runs of the map's source triangles, its anti-frustum quads.
struct MapCullData {
    std::vector<RetailIsland> islands; // by first_triangle
    std::vector<CurtainQuad> curtains;
    std::size_t meshes_matched{}, meshes_unmatched{}; // retail meshes found / not usable in the package (diagnostics)
};
// Maps the retail cull data (assets::read_world_cull_data, read from the district's Pres stream at load) onto `map`: each .skate material
// carries its retail mesh as provenance {asset_id, mesh_index} and holds that mesh's whole index buffer in order as one run of triangles
// (tools/vendor/utt map_writer.py), so island i of the mesh is triangles [run + start / 3, run + (start + count) / 3). A mesh whose
// material is missing, split into several runs, or whose run length differs from the converter's index count / 3 (a dropped triangle)
// keeps no islands (HOST blocks). Geometry appended after the district (the retail sky, merged skate.Park objects) has no provenance in
// this stream and stays unmatched.
MapCullData map_cull_from_world(const assets::SkateMap&, const assets::WorldCullData&);
// Fills data.opaque_clusters / blend_clusters: one cluster per island (has_area, its retail box and area), HOST blocks
// (host_draw_clusters, 256 triangles / 32 m) for the triangles no island covers (the sky, merged skate.Park objects). Returns the island
// count; throws when an island is not one run of a list or its box misses one of its vertices (data that does not fit the package).
std::uint32_t attach_island_clusters(VisualMapData&, std::span<const RetailIsland>);
// Fills data.actor_instances: instance i owns the skater-model vertices [vertex_first[i], vertex_first[i] + vertex_count[i]) and every
// triangle whose first corner is among them. Frees skater_triangle_position.
void attach_actor_instances(VisualMapData&, const assets::SkaterModel&, std::span<const std::uint32_t> vertex_first,
                            std::span<const std::uint32_t> vertex_count);
void attach_actor_instances(VisualModelUpdate&, const assets::SkaterModel&, std::span<const std::uint32_t> vertex_first,
                            std::span<const std::uint32_t> vertex_count); // ==== live looks ====
// HOST blocks for the whole map (what the renderer uses without island data): opaque / blended map ranges.
void make_host_clusters(const VisualMapData&, std::vector<DrawCluster>& opaque, std::vector<DrawCluster>& blend);
// ==== optimize ==== HOST: for a map without TU3 islands (data.opaque_clusters empty: Skate 1 / Skate 2 worlds, custom maps without
// levels of detail), each run of consecutive opaque map triangles of one material is put in spatial (Morton) order of the triangle
// centres, so the HOST cull blocks (<= 256 triangles, <= 32 m) come out full instead of being cut every few triangles where a mesh's
// own order jumps around the map (Skate 1: ~490k blocks of ~10 triangles). Only the order within one material changes (same
// triangles, same material, same cull mode); the blended list keeps its order. Call before the upload. Returns the runs sorted.
std::size_t sort_host_runs_spatially(VisualMapData&);
// ==== proxy world ==== Each cluster's residency = its first triangle's material set (VisualMapData::residency.material_set); clusters
// are one material each (islands: one retail mesh; HOST blocks cut at material changes). No-op without an active residency.
void tag_cluster_residency(const VisualMapData&, std::span<DrawCluster> opaque, std::span<DrawCluster> blend);
// RECOVERED (research/CULLING.md): whether TU3 culls back faces for this Attribulator material ("environment.default"), i.e. whether
// its effect's default technique, pass 0 uses the cull-CW rasterizer state. False for the two-sided effects (tree, treeanimate,
// vertexanimate, trafficlight, park / dynamic-object alpha test, glare, godray) and for names with no recovered effect (model_default).
bool retail_material_culls_back(std::string_view attribulator_material);
// Splits opaque_indices[first, first + count) into runs where the triangles' culls_back flag changes; draw order is unchanged.
// vertex_base: the vertex id of data.vertices[0] (0 for a whole map; build_visual_model's part holds the model's vertices only).
std::vector<CullRun> cull_runs(const VisualMapData&, std::uint32_t first, std::uint32_t count, std::uint32_t vertex_base = 0);
// Presentation-only rigid skinning. Transforms map board-root bind space into
// world space. Normals follow rotations; original UVs/topology/materials survive.
std::vector<assets::SkateVertex> skin_rigid_vertices(const assets::SkaterModel&, std::span<const Mat4>);
// S3SKTR04 linear blend skinning: one bind-space -> world matrix per skin joint.
// hand_curl_radians is a HOST presentation fallback for the current CAS export,
// whose hand geometry has no finger joints. Zero preserves the authored mesh.
std::vector<assets::SkateVertex> skin_character_vertices(const assets::SkaterModel&, std::span<const Mat4> joints,
                                                         float hand_curl_radians = 0.f);
// The same two skinnings written into `out` (out.size() == model.vertices.size()), no allocation; bit-identical to the vector
// versions (the same IEEE operations in the same order per component; SSE lanes only run the four matrix rows side by side).
// research/PERFORMANCE.md.
void skin_rigid_vertices_into(const assets::SkaterModel&, std::span<const Mat4>, std::span<assets::SkateVertex> out);
void skin_character_vertices_into(const assets::SkaterModel&, std::span<const Mat4> joints, std::span<assets::SkateVertex> out,
                                  float hand_curl_radians = 0.f);
// Only vertices [first, first + count) of `out` (still the whole model's span): independent vertices, so ranges can run in parallel.
void skin_rigid_vertices_range(const assets::SkaterModel&, std::span<const Mat4>, std::span<assets::SkateVertex> out, std::size_t first,
                               std::size_t count);
void skin_character_vertices_range(const assets::SkaterModel&, std::span<const Mat4> joints, std::span<assets::SkateVertex> out,
                                   std::size_t first, std::size_t count, float hand_curl_radians = 0.f);
// Board-only pose adapter based on TU3 worker 82DB993C..A55C. Uses the native
// common -X axle reference with opposite front/rear wheel subtraction order.
// Host float policy; full animated carrier/wobble controller remains separate.
// at_rest (HOST, 2026-12-07): the trucks as built (no lean from the wheel bodies, no compression): a board held in a hand
// (the skater sets: Edit Skater, Swap Skater, the Free Play / Call Skater pickers), whose wheel bodies are a physics snapshot.
std::array<Mat4, 7> board_skin_poses(const assets::SkaterModel::BoardRig&,
    const std::array<Mat4, 7>& bodies, const std::array<Mat4, 2>& truck_frames,
    float truck_rest_height, std::array<float, 2> steering,
    float wobble_tilt = 0.f, float wobble_squish = 0.f, bool at_rest = false);

// Map (not actor) blended triangles with their centres, for per-frame sorting.
// additive: a glow card (host_family_glare / host_family_godray), drawn ONE / ONE as Skate 2 does (vk_renderer.cpp: after the rest).
struct BlendTriangle { std::array<std::uint32_t, 3> indices; Vec3 centre; bool additive = false, depth_write = false; };
std::vector<BlendTriangle> build_blend_triangles(const VisualMapData&);
// Presentation approximation: stable far-to-near clip-W order, never a native scheduler claim. The additive triangles go last (their
// order does not matter); *additive_first (when given) receives the index count before them. The triangles that write depth (a
// world material's visual_material_flags::blend_depth_write: Skate 2's alpha-tested blends) go first, far to near among themselves;
// *depth_write_end receives their index count.
std::vector<std::uint32_t> sort_blend_triangles(std::span<const BlendTriangle>, const std::array<float, 16>& view_projection,
                                                std::size_t* additive_first = nullptr, std::size_t* depth_write_end = nullptr);

} // namespace skate3::render
