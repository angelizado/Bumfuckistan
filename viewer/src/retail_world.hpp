#pragma once
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/world_district.hpp"
namespace skate3::viewer {
assets::SkateTexture load_retail_colour_lut(const std::filesystem::path&,std::string_view,bool allow_shipped_candidate=false);
// A 32^3 RGB colour cube in the Xbox 360's tiled volume order (98,304 bytes, the retail .rgb files) as the renderer's colour LUT
// (bloom.frag's layout: 1024 x 32, texel (g + 32 b, 1 - r)); Skate 3's and Skate 1's cubes alike. Throws when the size is wrong.
assets::SkateTexture colour_lut_from_tiled_cube(std::span<const std::uint8_t> tiled,std::string name);
// Authored Attribulator material inputs for supported original world PS programs. g_ViewDotLight (TU3 828012D0 stores it at +0xF0,
// 828018B8..C8) = (response.x + response.y * dot(camera axis, direction), view_y, view_z, 0); view_y is tree_defaultPS's lightmap floor.
struct RetailWorldLighting {std::array<float,4> direction{},response{};float view_y{},view_z{}; bool has_water=false;std::array<std::array<std::array<float,4>,7>,30> water_frames{};
  // A skate.Park world's projected lightmap (TheProjectedLightMapManager 8280FDC0): its map texture id (0 = none) and
  // g_skateparkProjectedTransform[0..1] (828101C0), for the characters' `skatepark` programs (research/SHADOWS.md 10).
  std::uint32_t projected_texture=0;std::array<std::array<float,4>,2> projected_rows{};
  // g_fAnimationTime.y: db.big rendering / tree field 0xA5EBB314832D0BBB (WorldPresentation +0x1D4, 0x82791628; research/TREE_ANIMATION.md).
  float animation_time_y=0.f;};
// `native_sky`: the world sky read from the game data (assets::load_world_sky); else private/retail-sky/<map>.s3skater when present.
RetailWorldLighting load_retail_world_materials(assets::SkateMap&,const std::filesystem::path&,std::string_view,const assets::WorldSky* native_sky=nullptr,
                                                const std::filesystem::path& water_tables={});
// ==== skate 2 world ==== Skate 2's terrain materials (effects baseterrain / decalterrain, Rust terrain_material.wgsl): their second
// layer, macro overlay and blend parameters (Skate 2's skater.vlt material_baseterrain m_params) into the material bank, so map.frag's
// Skate 2 path blends the layers by slope (research/SKATE2_WORLD.md "Terrain"). `skate2_data`: <Skate 2 data>/data. Returns how many
// materials took it; logs SKATE2_TERRAIN.
std::size_t apply_skate2_terrain(assets::SkateMap&,const std::filesystem::path& skate2_data);
// ==== skate 2 programs ==== (research/SHADER_LEAN.md 10) San Vanelona's materials whose Skate 2 effect has a translated program in
// this build (tools/generate_world_shader.py SKATE2_PROGRAMS) onto that program: their bank rows; returns how many.
// `lighting`: its g_ViewDotLight inputs (direction, response, view_y / view_z) become Skate 2's own rendering/default fields.
std::size_t apply_skate2_programs(assets::SkateMap&,const std::filesystem::path& skate2_data,RetailWorldLighting* lighting=nullptr);
// ==== skate 1 programs ==== (research/SHADER_LEAN.md 19) the same for a Skate 1 world's materials (retail_world.cpp)
std::size_t apply_skate1_programs(assets::SkateMap&,const std::filesystem::path& skate1_data);
// After the functions above: one log line, the materials that run no game's program (research/SHADER_LEAN.md 24).
void report_world_programs(assets::SkateMap&); // (not const: the SKATE3_HIDE diagnostic collapses triangles)
}
