// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== blend export ==== (research/DEMO_BLEND_EXPORT.md; user 2026-12-17: "demos can be exported to .blend file where all the camera
// settings transfer and the rendered mesh, use the frustum culling to know what meshes to transfer ... bake the position data of the
// vertex shader into the actual vertexts"). A demo render with --export-blend DIR records, for every video frame, the camera that was
// drawn and the player's posed vertices (CPU-skinned, cloth included), and the renderer marks every world triangle that passed its
// view cull. At the end the union of the drawn world, its textures, the player and the camera keys go to DIR as plain files, and
// Blender (run in the background, as for custom maps) assembles them into DIR/<name>.blend with tools/blender/demo_blend/assemble_demo.py.
//
// The files (all positions in Blender's axes: the game's (x, y, z) is Blender's (x, -z, y); metres):
//   scene.json         fps, size, frame count, camera keys, sun, materials, objects
//   world/o<N>.bin     one mesh per retail model (or 100 m cell of HOST blocks): write_mesh's layout
//   textures/t<id>.png the textures the exported materials use (rows as the game stores them; the UVs are written as 1 - v to match)
//   skater.bin / .pc2  the player's mesh (the board, then the character) at the first frame, and its positions every frame
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/skater_model.hpp"
#include "skate3/assets/xenos_texture.hpp"
#include "skate3/render/camera.hpp"
#include "skate3/render/visual_map.hpp"
#include "skate3/io/long_path.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace skate3::viewer::blend_export {

inline std::array<float, 3> to_blender(const float* p) { return {p[0], -p[2], p[1]}; }

// A PC2 point cache (Blender's Mesh Cache modifier reads it): "POINTCACHE2\0", version 1, points, start frame 1, sample rate 1,
// samples; then per sample every point's x y z as float32. The sample count is written again by close().
class Pc2Writer {
public:
    Pc2Writer(const std::filesystem::path&, std::uint32_t points);
    void add(std::span<const std::array<float, 3>> points); // one frame (Blender axes); throws when the count differs
    std::uint32_t frames() const { return frames_; }
    void close();
    ~Pc2Writer();

private:
    skate3::io::ofstream out_;
    std::uint32_t points_ = 0, frames_ = 0;
};

// One mesh file: "S3BXMSH1", u32 vertices, u32 triangles, f32 positions[3 V] (Blender axes), f32 uv0[2 V], f32 uv1[2 V] (the lightmap
// set), u32 corners[3 T], u32 material[T] (index into scene.json's materials).
struct Mesh {
    std::vector<std::array<float, 3>> positions;
    std::vector<std::array<float, 2>> uv0, uv1;
    std::vector<std::uint32_t> corners, material;
};
void write_mesh(const std::filesystem::path&, const Mesh&);
Mesh read_mesh(const std::filesystem::path&); // (tests)

// The drawn camera as Blender's: its position and its local x (right), y (up) and z (backward) axes in Blender's axes.
struct CameraKey { std::array<float, 3> position, right, up, back; float fov_y = 1.f, near_plane = .05f; };
CameraKey camera_key(const render::FreeFlyCamera&);

// A model material's colour texture (one-based, 0 none): its albedo when it has a picture, else the first input of its native bank
// that has one (the Cosmetic Builder's OBJ export uses it too). stored_copy: a texture kept only in its stored (BC) form counts too.
std::uint32_t model_albedo(const assets::SkaterModel&, const assets::SkaterMaterial&, bool stored_copy = false);
// A texture's level 0 as RGBA8 (rows as stored): `high` (a streamed copy) or its stored original decoded, else its RGBA8 copy.
// False when there is none (or it is a cube).
bool texture_pixels(const assets::SkateTexture&, const assets::GpuTexture* high, std::vector<std::uint8_t>& rgba, std::uint32_t& width,
                    std::uint32_t& height);

class Recorder {
public:
    explicit Recorder(std::filesystem::path dir) : dir_(std::move(dir)) {}
    // The world as uploaded (the CPU copies the load would free) and the map's materials (names, the diffuse binding when the
    // material's own slot is empty).
    void keep_world(render::VisualMapData, std::vector<assets::SkateTexture>, const std::vector<assets::SkateMaterial>&);
    // The player's model (the board, then the character) with its own materials and textures; posed vertices carry GPU material
    // ids = `material_offset` + the model's one-based ids.
    void keep_player(const assets::SkaterModel&, std::uint32_t material_offset);
    void saw_texture(std::uint32_t id, std::shared_ptr<const assets::GpuTexture> high); // a higher-resolution copy streamed in
    void drawn(const render::FreeFlyCamera& camera) { pending_ = camera_key(camera); }
    // The frame drawn last is a video frame: its camera, the player's posed vertices and the world's exposure (FrameParams::world_exposure x
    // user_exposure: Skate 1 / 2 meter theirs every frame) and, in Skate 2's city, its fog at the camera (FrameParams::skate2_fog_k1 xyz,
    // skate2_fog_colour rgba: map.frag s2_fog).
    void commit(std::span<const assets::SkateVertex> player, float exposure = 1.f, const std::array<float, 7>* skate2_fog = nullptr);
    struct Scene { unsigned fps = 60, width = 0, height = 0; std::string name, map; std::optional<std::array<float, 3>> sun; };
    // Writes the files (the drawn world: one byte per map triangle of the opaque / blended lists). The lines of a summary.
    std::vector<std::string> finish(const Scene&, std::span<const std::uint8_t> drawn_opaque, std::span<const std::uint8_t> drawn_blend);
    std::size_t frames() const { return cameras_.size(); }
    const std::filesystem::path& dir() const { return dir_; }

private:
    std::filesystem::path dir_;
    std::optional<render::VisualMapData> world_;
    std::vector<assets::SkateTexture> textures_;
    struct MaterialInfo { std::string name; std::uint32_t diffuse{}; };
    std::vector<MaterialInfo> map_materials_;
    std::map<std::uint32_t, std::shared_ptr<const assets::GpuTexture>> high_;
    std::optional<assets::SkaterModel> player_;
    std::uint32_t player_offset_ = 0;
    std::optional<CameraKey> pending_;
    std::vector<CameraKey> cameras_;
    std::vector<float> exposures_;
    std::vector<std::array<float, 7>> fogs_;
    bool any_fog_ = false;
    std::unique_ptr<Pc2Writer> player_cache_;
    std::vector<std::array<float, 3>> player_first_;
    std::vector<std::uint32_t> player_first_materials_;
    std::vector<std::array<float, 3>> scratch_;
    bool size_warned_ = false;
};

// Runs Blender in the background on the exported folder: assemble_demo.py (built into the exe) writes <dir>/<name>.blend. Its
// log is <dir>/blender.log. Throws with the reason when Blender is missing or the script failed.
std::filesystem::path assemble(const std::filesystem::path& dir, const std::string& name, const std::filesystem::path& blender = {});
std::string assembler_script();

} // namespace skate3::viewer::blend_export
