#pragma once
// ==== skate 2 world ==== Skate 2's colour grade for San Vanelona, read at run time from the user's own Skate 2 data
// (research/SKATE2_WORLD.md "Colour grade"). Skate 2 grades the frame through a 32^3 colour cube picked by WorldPainter: each frame
// VisualDirector::VDWriter::_PrepareWorldPainterData 0x827fd200 samples the camera's (x, z) on the layer eColorCube (11) through
// LayerMan::GetAttribData 0x82ceaf50, and the key it returns names a `colour_cube` collection of skater.vlt whose file is
// data\colourcubes\<name> in data\big\colourcubes.big; PostFX::UpdateColourCube blends the current cube to a new one over six seconds
// (BLEND_INC 0x82ff0234 = 1/360 a 60 Hz tick) in bytes. A miss (key 0, or a cube that is not shipped) keeps the current cube; the
// first cube is the painted one, else colour_cube/default. References: the Skate 2 Rust port's render_postfx.rs (cube files),
// gpu_renderer/postfx.rs update_cube (blend), crates/skate2-core/src/world/world_painter_layer.rs + world_painter_layer_asset.rs
// (layer lookup) and world/world_painter_palette.rs (the region names).
#include "skate3/assets/skate_map.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace skate3::assets {

// An original 32^3 colour cube file (32 x 32 x 32 RGB, Xbox volume tiling with alpha stripped: XGRAPHICS::TileVolume, the Rust
// port's cube_texel_index) as the renderer's 1024 x 32 RGBA atlas (texel (x + 32 z, y) = cube (x, y, z)). Throws on another size.
SkateTexture decode_colour_cube(std::span<const std::uint8_t> rgb, std::string name);

inline constexpr std::uint64_t kSkate2DefaultColourCube = 0xD7EDBD362D7D2152ull; // colour_cube/default (the Rust port's DEFAULT_CUBE)

// The WorldPainter layers the port reads (sLayerData 0x83024690: GUID = layer word << 32 | 0x03E387C2; the Rust port's LAYER_GUIDS).
// eColorCube 11, eFog 15, eSky 16, eExposure 17 (a `rendering` auto-exposure collection: research/SHADER_LEAN.md 11)
enum class Skate2Layer : std::uint32_t { colour_cube = 0x13, fog = 0x19, sky = 0x1A, exposure = 0x1B };

// One record of those layers in the world's Sim stream: its tWorldPainterQuadTreeData and tWorldPainterDictionaryData as stored.
struct Skate2CubeLayerRecord {
    std::uint64_t asset_id{};
    std::vector<std::uint8_t> tree, dictionary;
    Skate2Layer layer = Skate2Layer::colour_cube;
};
// The eColorCube / eFog / eSky records (tWorldPainterLayerData 0x00EB000F with the layer GUID) of one decoded Sim asset (an RW4
// arena), appended to `out`; nothing for another asset. The district read hands every Sim asset to it (DistrictLoadOptions::on_asset),
// so the layers cost no second pass over the stream. Throws on a malformed arena.
void collect_skate2_cube_layer(std::span<const std::uint8_t> asset, std::uint64_t asset_id, std::vector<Skate2CubeLayerRecord>& out);

// A `material_fog` collection (BlendAttribMaterialFogType: colour, far = end, max = strength, near = start, power).
struct Skate2Fog {
    std::array<float, 4> colour{};
    float power = 0.f, start = 0.f, strength = 0.f, end = 0.f;
};

class Skate2ColourGrade {
public:
    // `data`: <Skate 2 data>/data (db/db.big, big/colourcubes.big). `layer`: the world's eColorCube records (collect_skate2_cube_layer);
    // none grades with colour_cube/default everywhere. Throws when the cubes cannot be read.
    static std::shared_ptr<const Skate2ColourGrade> load(const std::filesystem::path& data, std::span<const Skate2CubeLayerRecord> layer);

    // LayerMan::GetAttribData on eColorCube at (x, z): the painted `colour_cube` collection key, 0 for a miss (no tile, no layer,
    // outside the tree, a region the palette does not name).
    std::uint64_t key_at(float x, float z) const { return layer_key(Skate2Layer::colour_cube, x, z); }
    // The same on any layer: eFog names a `material_fog` collection, eSky a `material_sky` one (StringHash64 of the region name).
    std::uint64_t layer_key(Skate2Layer layer, float x, float z) const;
    // The cube of a `colour_cube` collection key; nullptr when that collection names no shipped file.
    const SkateTexture* cube(std::uint64_t key) const;
    std::string name(std::uint64_t key) const; // the cube's file name, the region name of a fog / sky key, or the key in hex
    std::size_t cube_count() const { return cubes_.size(); }
    std::size_t tile_count(Skate2Layer layer = Skate2Layer::colour_cube) const;

    // Every `material_fog` collection of skater.vlt and every `material_sky` collection's m_params[0..1] (ChangeCollection 0x8283c038
    // reads elements 0 and 1; a missing one is Attrib's zeroes), by collection key. Both have `default` (kSkate2DefaultColourCube's key).
    const std::unordered_map<std::uint64_t, Skate2Fog>& fogs() const { return fogs_; }
    const std::unordered_map<std::uint64_t, std::array<std::array<float, 4>, 2>>& skies() const { return skies_; }

    // tWorldPainterQuadTreeData + tWorldPainterDictionaryData of one 128-unit tile of the layer (the records as stored).
    struct Tile {
        std::vector<std::uint8_t> tree, dictionary;
    };

private:
    std::unordered_map<std::uint64_t, SkateTexture> cubes_;
    std::unordered_map<std::uint64_t, Tile> tiles_; // layer word << 32 | GenTileId 0x82ceabe0 -> the tile's layer
    std::unordered_map<std::uint64_t, Skate2Fog> fogs_;
    std::unordered_map<std::uint64_t, std::array<std::array<float, 4>, 2>> skies_;
};

// RenderMan::UpdateWorldPainterAttribs 0x82848ba8's fog and sky blends (the Rust port's render_world_painter.rs): both start settled
// on the `default` collections (RenderMan::RenderMan 0x82854268, 5 s blend time); a changed key re-targets every attribute
// (ChangeCollection; a collection the vault lacks targets the defaults) and BlendAttrib::Update moves lerp by dt / 5 (fmadds, fsel
// clamp to 1), the value fmadds(1 - lerp, begin, end x lerp).
class Skate2EnvironmentBlend {
public:
    struct Frame {
        std::array<float, 4> fog_k1{};     // g_FogK1: 1 / (end - start), -start / (end - start), power, 0
        std::array<float, 4> fog_colour{}; // g_FogColour: rgb x strength, -strength
        std::array<std::array<float, 4>, 2> sky{}; // material_sky/default's m_params[0..1] as the blend writes them
    };
    Frame update(const Skate2ColourGrade& grade, std::uint64_t fog_key, std::uint64_t sky_key, float dt);
    std::uint64_t fog_key() const { return fog_key_; }
    std::uint64_t sky_key() const { return sky_key_; }

private:
    struct Value {
        std::array<float, 4> begin{}, end{}, fallback{};
        float lerp = 1.f;
        void change(const std::array<float, 4>& target);
        std::array<float, 4> update(float dt);
    };
    bool started_ = false;
    std::uint64_t fog_key_ = 0, sky_key_ = 0;
    Value fog_colour_, fog_scalars_; // fog_scalars_ lanes: far (end), max (strength), near (start), power
    Value sky_[2];
};

// PostFX::UpdateColourCube's blend (the Rust port's update_cube): the cube the frame grades with.
class ColourCubeBlend {
public:
    // One presentation update: `key` is this frame's painted key (0 = a miss), `dt` seconds since the last. Returns the atlas to
    // upload when its texels changed this update (the first call always), else nullptr.
    std::shared_ptr<const SkateTexture> update(const Skate2ColourGrade& grade, std::uint64_t key, float dt);
    std::uint64_t current() const { return current_; }
    std::uint64_t target() const { return target_; }
    float blend() const { return blend_; }

private:
    std::uint64_t current_ = 0, target_ = 0;
    const SkateTexture* current_texels_ = nullptr;
    const SkateTexture* target_texels_ = nullptr;
    float blend_ = 1.f;
    bool uploaded_ = false;
};

// Skate 2's sun (research/SKATE2_WORLD.md "Sun"). RenderMan::UpdateRenderParams 0x82852780 normalizes the world render location's
// sun vector (render_locations 0xEC763034105B866B, the GetWorldRenderLocation default 0x827d0cc8) into g_vLightDir; with the
// location's sun-map flag (and kEnableSunDirectionMap, default 1) it first replaces it with SunLightMan::GetSunPosition 0x82851f20:
// the world map texture named by rendering/0x1C70490308C534F2 (data\content\textures\globaltextures.rx2 of miscboot.big,
// LIN_A8R8G8B8, LoadWorldMapImage 0x8284e578 keeps texel bytes 1..3 as r, g, b) over the world (x, z) rectangle of the same
// collection, sampled bilinearly (SampleBilinear 0x82826fc0) at the local skater's hips (SkaterPresentation::GetHipsPos
// 0x827e3ef0), else the camera, each channel c x 2/255 - 1. Reference: the Skate 2 Rust port's apps/skate2-pc/src/
// render_environment.rs (SunDirectionMap, light_direction_at).
class Skate2Sun {
public:
    // `data`: <Skate 2 data>/data (db/db.big, big/miscboot.big). Throws when the location or its sun cannot be read (the map only
    // when the location asks for it).
    static std::shared_ptr<const Skate2Sun> load(const std::filesystem::path& data);
    // g_vLightDir at a world position (the skater's hips, else the camera): toward the sun, unit length.
    std::array<float, 3> at(float x, float y, float z) const;
    bool uses_map() const { return map_requested_; }
    std::string describe() const;

private:
    std::array<float, 3> vector_{};
    bool map_requested_ = false;
    std::string map_name_;
    std::uint32_t width_ = 0, height_ = 0;
    std::vector<std::array<std::uint8_t, 3>> pixels_; // row-major
    float scale_[2]{}, offset_[2]{}; // LoadWorldMapAsset's transform: 1 / (max - min), min / (min - max)
    float min_[2]{}, max_[2]{};
};

} // namespace skate3::assets
