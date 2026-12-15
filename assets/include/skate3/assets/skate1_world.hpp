// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/skate_map.hpp" // SkateVertex
#include "skate3/assets/skate2_world.hpp" // Skate2Location: BAM.loc is the same <LocationTable> XML

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace skate3::assets {

inline constexpr std::string_view kSkate1WorldStem = "SanVanelonaSkate1";
// The Skate 1 data folder a path stands for: the player's Skate 1 disc image (mounted and read in place, its files are
// "<iso>/data/..."; Skate 1 has no DLC), or a folder holding content/world/stream/BAM.xst, .xsm and .xsf (that folder or its
// data/ subfolder, e.g. the August 2007 preview). nullopt when the path holds no San Vanelona stream.
std::optional<std::filesystem::path> resolve_skate1_data(const std::filesystem::path& path);
// resolve_skate1_data of the environment variable SKATE1_DATA (the deck viewer sets it from config.ini skate1_data).
std::optional<std::filesystem::path> find_skate1_data();

// Loose BAM stream of Skate 1 (the retail disc's data/content/world/stream, or the Xbox 360 Skate (2007) preview's).
struct Skate1WorldStats {
    std::size_t cells{};
    std::size_t slots{};
    std::size_t unique_assets{};         // visited
    std::uint64_t bytes_read{};
    std::size_t far_cells{};             // cells that are the far (level 1) copy of a near cell's box (BAM.xss)
    std::size_t far_models_skipped{};    // models / textures only a far cell holds: not visited
    std::size_t far_textures_skipped{};
};

// data_dir contains content/world/stream. The visitor receives the first copy
// of each asset in CMAP order and owns no bytes beyond the callback.
// stem: the stream's file name ("BAM"; "DIST_ProxyHulls" is the proxy stream of the same format).
// The world holds every 200 m cell twice (BAM.xss: level 0 the near copy, level 1 the far copy of the same ground). Only the near
// copy is visited: the far copies' own models and textures are left out, or both would be drawn on top of each other
// (research/SKATE1_WORLD.md "Detail levels"). far_detail = true visits them too (diagnostics).
// asset_cells (optional): every cell holding each asset (all its slots, not only the visited copy), by the cell's collection name
// ("c<x>_<z>_high" / "c<x>_<z>_low" as Skate 1 names it, Skate1StreamLods; "BAM_Global" for a cell BAM.xss does not name), for the
// per-cell levels of detail (far_detail true: both copies are in the map and the draw picks one per cell).
Skate1WorldStats visit_skate1_world(const std::filesystem::path& data_dir,
    const std::function<void(const AtocRecord&, std::span<const std::uint8_t>)>& visit, bool far_detail = false,
    std::unordered_map<std::uint64_t, std::vector<std::string>>* asset_cells = nullptr, std::string_view stem = "BAM");

// ==== skate 1 lods ==== Skate 1's own level-of-detail rule (research/SKATE1_WORLD.md "Detail levels", RECOVERED from the disc and the
// Skate 1 source's cAssetStreamSystem, sk8/code/assets/assetstreamsystem.cpp). Every 200 m cell is two collections: "c<x>_<z>_high" (the
// near copy, BAM.xss level 0) and "c<x>_<z>_low" (the far copy, level 1); the collection id is RwHash64String of the name.
// data\stream\BAM.xml (data/big/miscload.big, RefPack) is the hand-made table LoadWorldStreamFile 0x828B6Dxx reads: per <StreamTile>
// its <Center> (the high cell the stream focus stands in) and its <Collections> (up to 9 high and 25 low names, Characters 0x828AAB98).
// FindCollections takes the focus tile's lists (the focus box is the focus +- 5 m in x / z, +- 1000 m in y, and it keeps the current
// tile while that box still touches its cell); LoadComplete activates a low collection only while its cell's high one is not active
// and deactivates the low one when the high one activates: a cell draws its high copy when it is in the focus tile's high list, else
// its low copy.
struct Skate1StreamLods {
    struct Cell {
        std::string name;     // "c<x>_<z>_high" / "c<x>_<z>_low"
        std::uint64_t id{};   // RwHash64String(name) = the CMAP / BAM.xss cell id
        int x{}, z{};         // the name's coordinates (the box centre)
        bool high = true;     // BAM.xss level 0
        float min_x{}, min_z{}, max_x{}, max_z{}; // BAM.xss outer box
        int pair = -1;        // the other level's cell of the same box, -1 when it has none
    };
    struct Tile { int centre = -1; std::vector<int> high, low; }; // cell indices (centre = the high cell of <Center>)
    std::vector<Cell> cells;   // BAM.xss order
    std::vector<Tile> tiles;   // BAM.xml order
    std::unordered_map<int, int> tile_of_high; // high cell index -> its tile
    std::size_t unresolved_names{}; // XML names no cell has (skipped)
};
// BAM.xss + miscload.big data\stream\BAM.xml of the data folder. nullopt when either is missing; throws when one is malformed.
std::optional<Skate1StreamLods> read_skate1_stream_lods(const std::filesystem::path& data_dir);
// The 64-bit name hash Skate 1's asset system keys collections by (rw::RwHash64String: FNV-1 64, multiply then xor).
std::uint64_t skate1_rw_hash64(std::string_view text);

// ==== skate 1 proxy world ==== a triangle list cut along Skate 1's 200 m collection grid (research/SKATE1_WORLD.md "Far city"), so the
// far city (DIST_ProxyWorld) can be left out cell by cell: the pieces by cell (floor(x / 200), floor(z / 200); the cell named c<x>_<z>
// spans x - 100 .. x + 100), each a list of whole triangles (three vertices each, nothing shared) lying in its cell. A cut vertex
// interpolates every attribute (the normal renormalised, the tangent frame of the nearer end); zero-area pieces are dropped, and so
// are triangles whose indices are out of range.
struct Skate1CellPiece { std::vector<SkateVertex> vertices; std::vector<std::uint32_t> faces; };
std::map<std::pair<int, int>, Skate1CellPiece> split_skate1_by_cell(std::span<const SkateVertex> vertices, std::span<const std::uint32_t> faces);

// ==== skate 1 world ==== the colour grade (research/SKATE1_WORLD.md "Colour grade"). Skate 1 grades the picture with nine 32^3
// colour cubes (data\colourcubes\cc_<name>.rgb in big/miscboot.big) and picks one by the camera's position from the world-painter
// layer 19 ("ColourCube"): per 128 m tile of the Sim arenas a quadtree (leaves down to 2 m) whose key is the region id of a cube.
// The nine region ids that name a cube (WorldPainter::LayerType::ColourCube's static data in the Skate 1 source: financial,
// suburbs, old town, park, urban res, danny, x games, plan b, outskirts).
inline constexpr std::array<std::uint32_t, 9> kSkate1ColourRegions{0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x96, 0x97, 0x99};
// The cube file name of a region id (cc_financial.rgb ...), empty for an id that is not a cube's.
std::string_view skate1_colour_cube_name(std::uint32_t region);
// A cube's raw bytes (Xbox 360 tiled volume, 32 x 32 x 32 x RGB = 98,304 bytes, RefPack-decoded) from the data folder's
// data/big/miscboot.big; empty when the archive or the cube is missing.
std::vector<std::uint8_t> read_skate1_colour_cube(const std::filesystem::path& data_dir, std::uint32_t region);

class Skate1ColourLayer {
public:
    // Takes the colour-cube tiles of one Sim arena (type 0x00EB000F records of layer 19: a quadtree 0x00EB0010 and a key table
    // 0x00EB0011). Any asset's bytes may be given (others are skipped); safe to call from several threads.
    void add_arena(std::span<const std::uint8_t> arena);
    // The region id painted at world (x, z), nullopt outside every painted tile (quadtree child order -x-z, -x+z, +x-z, +x+z).
    std::optional<std::uint32_t> region_at(float x, float z) const;
    std::size_t tile_count() const;
private:
    struct Tile {
        float x{}, z{}, half_x{}, half_z{};
        std::vector<std::array<std::uint16_t, 5>> nodes; // four children, then the key index (0xFFFF = none; children 0xFFFF = a leaf)
        std::vector<std::uint32_t> keys;
    };
    mutable std::mutex mutex_;
    std::vector<Tile> tiles_;
};

// ==== skate 1 world ==== BAM.loc of the data folder: the stream's <LocationTable> of named 4x4 transforms with the DIST_ zone
// category (the same XML as Skate 2's BAM_Sim.loc). Empty when the folder has none; throws when the file is not a location table.
std::vector<Skate2Location> read_skate1_locations(const std::filesystem::path& data_dir);

// Skate 1's free-roam teleports (research/SKATE1_WORLD.md "Teleports"): the named places of San Vanelona, each at a locator of
// BAM.loc. Three groups, in this order: Spots (the Z_<name> zone locators), Subway Stations (each station's *_subway100N_spawn)
// and Skate Shops (*_skateshop1001_spawn, old_town_punkshop_spawn). Places whose locator the stream lacks are left out, a group
// without places is dropped. HOST: the group and place titles (typed from the locator names; Skate 1's language table is not read).
// photo: the place's picture in Skate 1's own front end, "" when it has none: the file name (no extension) under
// source/images/locations of data/fe/screens.big, from the game's Free Skate location table (skate1_world.cpp).
struct Skate1TeleportGroup {
    std::string title; // "Spots", "Subway Stations", "Skate Shops"
    struct Place { std::string name, locator, title, photo; };
    std::vector<Place> places;
};
std::vector<Skate1TeleportGroup> skate1_teleport_groups(const std::vector<Skate2Location>& locations);
// The photo of a place by its name (the lower-case locator, Skate1TeleportGroup::Place::name); "" for none / an unknown place.
std::string_view skate1_place_photo(std::string_view place);
// A file of Skate 1's front-end archive data/fe/screens.big (BIG4, read in place): `path` under data/fe/, e.g.
// "source/images/locations/34_location_photo_library.rx2". Empty when the archive or the entry is missing.
std::vector<std::uint8_t> read_skate1_fe_file(const std::filesystem::path& data_dir, std::string_view path);
// A Skate 1 front-end picture as one RGBA image, rows top-down. The pictures are cut into DXT5 pieces (a location photo: 256 x 256
// and 128 x 256, "<n>.Texture" of the .rx2) that the picture's .geo places side by side (which piece is left differs by photo):
// joined here as the .geo's shapes lay them out. Without a readable .geo the first piece alone. nullopt when the .rx2 holds no
// texture; throws when a piece does not decode.
std::optional<SkateTexture> decode_skate1_photo(std::span<const std::uint8_t> rx2, std::span<const std::uint8_t> geo, std::string name = {});
// A location photo by name (skate1_place_photo): source/images/locations/<photo>.rx2 + .geo of the data folder's fe/screens.big.
std::optional<SkateTexture> read_skate1_photo(const std::filesystem::path& data_dir, std::string_view photo);

// What Skate 1's attribute database (data/db/skater.vlt + .bin, read in place; class `material_model`, the collection named by a
// world mesh's shader without its "model_" prefix: diffuseanimmap, decalmap, ...) says about a world material beyond its textures.
// RECOVERED from the database and Skate 1's shader source (research/SKATE1_WORLD.md "Scrolling signs" / "Wall decals"):
//  - uv_speed: `waterspeed`.xy of a material whose technique runs the effect `diffuseanimmap` (diffuseanimmap.psh samples the
//    diffuse at uv + waterspeed.xy x animationTime.x; animationTime.x = the world's seconds, WorldPresentation's update): the stock
//    tickers (0.1 and -0.1), the Matrix ticker, the X Games banner.
//  - decal: the technique's effect is `decalmap` or `decalincandescentmap`, the overlays drawn in their own pass after the world
//    (signs, banners and posters laid exactly on a wall); decal.vsh / decalincandescent.vsh pull the vertex toward the eye
//    (Out.Pos.z -= 0.0001 * Out.Pos.z) and the pixel's alpha is the diffuse texture's.
//  - cull: the rasterizer state of the effect's technique "default", pass 0, in data\render\<effect>.fxml (data/big/render.big):
//    RasterizerState_CullMode_Front = receffects' kStateRasterizerCullMode_Front (1), which stateman.cpp's cullModeTranslation turns
//    into renderengine CULLMODE_BACK (2) on the default GPUCULL_BACK_FRONTFACE_CCW parameters (stateparams.h): GPUCULL 2, front faces
//    counter-clockwise, the clockwise (window space) triangles removed: the triangles TU3's cullmode 5 removes (research/CULLING.md),
//    the port's culls_back. RasterizerState_Solid culls nothing (tree, decalparallaxmap, glare, ...); RasterizerState_CullMode_Back
//    removes the counter-clockwise ones (only the ribbon effects' first pass, no world material).
//  - decal_wrap: the effect's pass gives its `decal` texture a WRAP sampler state (`<SamplerState value="BilinearAniso8FilteredWrap"
//    texture="decal"/>`: decaldetailspeclightmap, decalground, decalgroundlayereddiffuse, decalspecmap, decalterrain, decal2ground,
//    decal2specmap and the stencil* ones): the decal tiles past its 0..1 coordinate. An effect that names no decal sampler
//    (decallightmap, decalmap, decalenvironmentmap ...) leaves the port's clamp. User 2026-12-01: the Community Centre's mural mound
//    (CCD_rampConcreteART, decal coordinate -0.15..1.15 x -1.06..2.06) drew its mural as smeared stripes with the clamp.
//  - diffuse_scale: material_model `diffuse_scale` (1.7 for nearly every world material, through the inheritance chain): the factor
//    of the lightmap ramp's colour in GetLightMap (common_lighting.h: lm_col = lightmapLUTTexture(lm_val) x diffuse_scale).
struct Skate1MaterialRule {
    std::array<float, 2> uv_speed{};
    bool decal = false;
    bool decal_wrap = false;
    std::array<float, 4> diffuse_scale{};
    std::string effect; // the first technique's effect name
    enum class Cull : std::uint8_t { unknown, none, clockwise, counter_clockwise };
    Cull cull = Cull::unknown;
    // ==== skate 1 programs ==== pass 0 of the effect's default technique (its .fxml): the vertex and pixel program stems and the
    // blend state. `constants`: the collection's fields the caller named (read_skate1_material_rules `constants`, the same order;
    // Vector4 each, through the collection's parents; zeros for a field it has not): a Skate 1 pixel program's constants are its
    // material's attribute fields of the same name.
    std::string vertex_program, pixel_program, blend_state;
    std::vector<std::array<float, 4>> constants;
};
// ==== skate 1 lighting ==== Skate 1's lightmap colour ramp (RECOVERED: RenderMan::CreateLightmapLUTTexture 0x82EE7D90 makes a 32 x 4
// A8R8G8B8 texture, RenderMan::Update_LightmapLUTTexture 0x82EE7550 fills each row from the `rendering` attribute collection: texels
// [0, low) base -> low, [low, med) low -> med, [med, 32) med -> top, each colour x 255 truncated, alpha 255; the pixel programs sample it at
// (lm_val, 0.5) where lm_val = the selected lightmap grey, common_lighting.h GetLightMap). The disc's one collection: low 6, med 24, base
// (0, 0, 0), low (0.165, 0.22, 0.3), med (0.9, 0.875, 0.81), top (1, 0.974, 0.897).
struct Skate1LightmapRamp {
    int low_level = 0, med_level = 0;
    std::array<float, 4> base{}, low{}, med{}, top{};
    // the ramp's 32 texels as 0xAARRGGBB, Update_LightmapLUTTexture's fill
    std::array<std::uint32_t, 32> texels() const;
};
// The rules of the given shader names ("model_<collection>"); a shader without a collection, or with no rule, is left out.
// Empty when the database is missing. Throws on a malformed database. `ramp` (optional) receives the lightmap ramp when the database
// holds it.
std::vector<std::pair<std::string, Skate1MaterialRule>> read_skate1_material_rules(const std::filesystem::path& data_dir, std::span<const std::string> shaders,
                                                                                   std::optional<Skate1LightmapRamp>* ramp = nullptr,
                                                                                   std::span<const std::string_view> constants = {});

// ==== skate 1 unlocks ==== (research/SKATE1_WORLD.md "Locked areas") The env instances Skate 1 shows only while an area is locked: every
// collection under the challenges class's `unlock` template (0xBC5F68B2AE65F212: he_u5_regspark01 (Regs's skatepark), fp_pe_megacompound01
// (the Mega Park), he_p5_artgallery01, ah_u4_diypark01, he_p3_mansionpool01 ...) lists them in field 0xB01EFFDE4F11CFDB (tUnlockableInstanceID,
// 16 bytes: the pegasus::tInstance::m_uiGuidLocal at +8), the open state's in 0x3AC9E4662B467541. RECOVERED (Skate 1 source,
// UnlockableLocationMan.cpp / SimUnlockableLocationMan.cpp): an instance of the first list is in the world only while its location is locked,
// one of the second only once it is open. The port shows every area open: the first lists' GUIDs, to leave out. `names` (optional) gets
// the locations' collection names. Empty when the database is missing.
std::vector<std::uint64_t> read_skate1_locked_instances(const std::filesystem::path& data_dir, std::vector<std::string>* names = nullptr);

// ==== skate 1 lighting ==== Skate 1's sun, the unit vector toward it (RECOVERED: RenderMan's render-params update, Skate 1 source
// sk8/code/render/renderman.cpp, normalizes the `rendering` collection's LightPosition (generated Attrib::Gen::rendering: float[3]) into
// vLightDir, which the world, character and sky programs light with). The disc's `default` collection: (0.798, 0.444, 0.408), 26 degrees
// up; it agrees with the baked shadows (the Cathedral plaza's fall away from +x +z). The port's world axes are Skate 1's (as Skate 2's
// sun vector, research/SKATE2_WORLD.md 3e). nullopt when the database or the field is missing or zero.
std::optional<std::array<float, 3>> read_skate1_sun(const std::filesystem::path& data_dir);

// ==== skate 1 exposure ==== (research/SHADER_LEAN.md 21) Skate 1's auto exposure tuning: tonemap_desiredluminance, tonemap_MinExposure,
// tonemap_MaxExposure, tonemap_damping of the `rendering` collection its PostProcessor holds as m_ToneMap (0x8D222C04395B48CC on the
// disc: 0.3, 0.89, 1.31, 0.2; the class's other tone map collection, 0x5133EA95720CD990, is the X Games one: 0.29 .. 0.9). nullopt when
// the database or a field is missing, or the values are no range.
std::optional<std::array<float, 4>> read_skate1_tonemap(const std::filesystem::path& data_dir);

// ==== skate 1 programs ==== (research/SHADER_LEAN.md 23) Skate 1's missing texture: `missingtexture.Texture` of
// data/content/textures/missingtexture.rx2 (256 x 256), which its scopeman.cpp binds to a material's shader input whose texture is
// not loaded (TextureMan's mMissingTextureAssetID; sk8appman.cpp names it). RGBA8, rows as decoded. nullopt when the file is
// missing or does not decode.
std::optional<SkateTexture> read_skate1_missing_texture(const std::filesystem::path& data_dir);

} // namespace skate3::assets
