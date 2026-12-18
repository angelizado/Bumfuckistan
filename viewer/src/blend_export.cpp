// SPDX-License-Identifier: GPL-3.0-only
// ==== blend export ==== (research/DEMO_BLEND_EXPORT.md) a demo render's camera, drawn world and posed player as files Blender assembles.
#include "skate3/viewer/blend_export.hpp"
#include "skate3/viewer/custom_map_world.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/render/png_writer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <execution>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace skate3::viewer {
namespace data {
extern const char* const demo_blend_assembler_lines[];
extern const unsigned demo_blend_assembler_line_count;
} // namespace data

namespace blend_export {
namespace fs = std::filesystem;
namespace io = skate3::io;

Pc2Writer::Pc2Writer(const fs::path& file, std::uint32_t points) : out_(io::long_path(file), std::ios::binary | std::ios::trunc), points_(points) {
    if (!out_) throw std::runtime_error("could not write " + file.string());
    const char signature[12] = "POINTCACHE2";
    const std::int32_t version = 1, count = static_cast<std::int32_t>(points), samples = 0;
    const float start = 1.f, rate = 1.f;
    out_.write(signature, 12);
    out_.write(reinterpret_cast<const char*>(&version), 4);
    out_.write(reinterpret_cast<const char*>(&count), 4);
    out_.write(reinterpret_cast<const char*>(&start), 4);
    out_.write(reinterpret_cast<const char*>(&rate), 4);
    out_.write(reinterpret_cast<const char*>(&samples), 4);
}
void Pc2Writer::add(std::span<const std::array<float, 3>> points) {
    if (points.size() != points_) throw std::invalid_argument("PC2: " + std::to_string(points.size()) + " points, the cache has " + std::to_string(points_));
    out_.write(reinterpret_cast<const char*>(points.data()), static_cast<std::streamsize>(points.size_bytes()));
    ++frames_;
}
void Pc2Writer::close() {
    if (!out_.is_open()) return;
    const std::int32_t samples = static_cast<std::int32_t>(frames_);
    out_.seekp(28);
    out_.write(reinterpret_cast<const char*>(&samples), 4);
    out_.close();
}
Pc2Writer::~Pc2Writer() { try { close(); } catch (...) {} }

namespace {
template <class T> void put(std::ofstream& out, const std::vector<T>& v) { out.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size() * sizeof(T))); }
template <class T> void get(std::ifstream& in, std::vector<T>& v, std::size_t n) { v.resize(n); in.read(reinterpret_cast<char*>(v.data()), static_cast<std::streamsize>(n * sizeof(T))); }

std::string json_string(std::string_view s) {
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') out += '\\', out += c;
        else if (static_cast<unsigned char>(c) < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        else out += c;
    }
    return out + '"';
}
void json_floats(std::ostream& out, std::span<const float> v) {
    out << '[';
    for (std::size_t i = 0; i < v.size(); ++i) out << (i ? "," : "") << v[i];
    out << ']';
}
} // namespace

void write_mesh(const fs::path& file, const Mesh& m) {
    if (m.uv0.size() != m.positions.size() || m.uv1.size() != m.positions.size() || m.corners.size() != m.material.size() * 3)
        throw std::invalid_argument("mesh arrays do not match");
    std::ofstream out(io::long_path(file), std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("could not write " + file.string());
    const std::uint32_t counts[2]{static_cast<std::uint32_t>(m.positions.size()), static_cast<std::uint32_t>(m.material.size())};
    out.write("S3BXMSH1", 8);
    out.write(reinterpret_cast<const char*>(counts), sizeof counts);
    put(out, m.positions); put(out, m.uv0); put(out, m.uv1); put(out, m.corners); put(out, m.material);
    if (!out) throw std::runtime_error("could not write " + file.string());
}
Mesh read_mesh(const fs::path& file) {
    std::ifstream in(io::long_path(file), std::ios::binary);
    char magic[8]{};
    std::uint32_t counts[2]{};
    in.read(magic, 8);
    in.read(reinterpret_cast<char*>(counts), sizeof counts);
    if (!in || std::memcmp(magic, "S3BXMSH1", 8) != 0) throw std::runtime_error("not a mesh file: " + file.string());
    Mesh m;
    get(in, m.positions, counts[0]); get(in, m.uv0, counts[0]); get(in, m.uv1, counts[0]); get(in, m.corners, counts[1] * 3u); get(in, m.material, counts[1]);
    if (!in) throw std::runtime_error("short mesh file: " + file.string());
    return m;
}

CameraKey camera_key(const render::FreeFlyCamera& c) {
    // FreeFlyCamera::view() is look_to_rh(position, f, up): its rows are the camera's right (s), up (u) and backward (-f) axes
    const auto v = c.view();
    const float s[3]{v[0], v[4], v[8]}, u[3]{v[1], v[5], v[9]}, b[3]{v[2], v[6], v[10]};
    const float p[3]{c.position.x, c.position.y, c.position.z};
    return {to_blender(p), to_blender(s), to_blender(u), to_blender(b), c.fov_y, c.near_plane};
}

bool texture_pixels(const assets::SkateTexture& t, const assets::GpuTexture* high, std::vector<std::uint8_t>& rgba, std::uint32_t& width,
                    std::uint32_t& height) {
    const auto* gpu = high ? high : t.original.get();
    if (gpu && gpu->faces == 1 && !gpu->levels.empty()) {
        rgba = assets::decode_texture_level(*gpu, 0);
        width = gpu->levels[0].width;
        height = gpu->levels[0].height;
    } else if (!t.rgba.empty() && t.rgba.size() == std::size_t{t.width} * t.height * 4) {
        rgba = t.rgba;
        width = t.width;
        height = t.height;
    } else return false;
    return !rgba.empty() && width && height;
}

std::uint32_t model_albedo(const assets::SkaterModel& m, const assets::SkaterMaterial& mat, bool stored_copy) {
    const auto usable = [&](std::uint32_t id) {
        if (!id || id > m.textures.size()) return false;
        const auto& x = m.textures[id - 1];
        return x.width > 1 && x.height > 1 && (x.rgba.size() >= std::size_t(x.width) * x.height * 4 || (stored_copy && x.original && x.original->faces == 1));
    };
    if (usable(mat.albedo)) return mat.albedo;
    if (mat.native_params && mat.native_params <= m.textures.size()) { // the native path's first input with a picture (its base)
        const auto& profile = m.textures[mat.native_params - 1];
        for (unsigned word = 0; word < 6 && profile.rgba.size() >= (word + 1) * 4; ++word) {
            std::uint32_t input = 0;
            for (unsigned byte = 0; byte < 4; ++byte) input |= std::uint32_t(profile.rgba[word * 4 + byte]) << (byte * 8);
            if (usable(input)) return input;
        }
    }
    return 0;
}

void Recorder::keep_world(render::VisualMapData data, std::vector<assets::SkateTexture> textures, const std::vector<assets::SkateMaterial>& materials) {
    world_ = std::move(data);
    textures_ = std::move(textures);
    map_materials_.clear();
    for (const auto& m : materials) {
        const auto* d = m.retail ? m.retail->binding("diffuse") : nullptr;
        map_materials_.push_back({m.name, d ? d->texture : 0u});
    }
}
void Recorder::keep_player(const assets::SkaterModel& model, std::uint32_t material_offset) {
    player_ = model;
    player_offset_ = material_offset;
}
void Recorder::saw_texture(std::uint32_t id, std::shared_ptr<const assets::GpuTexture> high) {
    if (!high) return;
    auto& kept = high_[id];
    if (!kept || high->width > kept->width) kept = std::move(high);
}

void Recorder::commit(std::span<const assets::SkateVertex> player, float exposure, const std::array<float, 7>* skate2_fog) {
    cameras_.push_back(pending_ ? *pending_ : cameras_.empty() ? CameraKey{} : cameras_.back());
    exposures_.push_back(exposure);
    fogs_.push_back(skate2_fog ? *skate2_fog : std::array<float, 7>{}); // (all 0: no fog)
    any_fog_ = any_fog_ || skate2_fog;
    if (player.empty() || !player_) return;
    if (!player_cache_) {
        std::error_code ec;
        io::create_directories(dir_, ec);
        player_cache_ = std::make_unique<Pc2Writer>(dir_ / "skater.pc2", static_cast<std::uint32_t>(player.size()));
        scratch_.resize(player.size());
        player_first_materials_.resize(player.size());
        for (std::size_t i = 0; i < player.size(); ++i) player_first_materials_[i] = player[i].material;
        for (std::size_t i = 0; i < player.size(); ++i) scratch_[i] = to_blender(player[i].position);
        for (std::size_t f = 1; f < cameras_.size(); ++f) player_cache_->add(scratch_); // frames before the player was in: its first shape
    }
    if (player.size() == scratch_.size()) // (another shape count: the last frame's shape again, so the frames stay in step)
        for (std::size_t i = 0; i < player.size(); ++i) scratch_[i] = to_blender(player[i].position);
    else if (!size_warned_) {
        size_warned_ = true;
        std::cout << "BLEND_EXPORT the player's vertex count changed (" << scratch_.size() << " -> " << player.size() << ") at frame " << cameras_.size()
                  << ": the last shape is kept from there\n";
    }
    if (player_first_.empty()) player_first_ = scratch_;
    player_cache_->add(scratch_);
}

std::vector<std::string> Recorder::finish(const Scene& scene, std::span<const std::uint8_t> drawn_opaque, std::span<const std::uint8_t> drawn_blend) {
    std::vector<std::string> lines;
    if (player_cache_) player_cache_->close();
    if (!world_) throw std::runtime_error("the world was not kept for the export (no visual map was loaded)");
    const auto& w = *world_;
    std::error_code ec;
    io::create_directories(dir_ / "world", ec);
    io::create_directories(dir_ / "textures", ec);

    // ---- the drawn world, one object per retail model (HOST blocks: per 100 m cell), the sky and the far (proxy) world apart ----
    std::vector<render::DrawCluster> opaque_clusters = w.opaque_clusters, blend_clusters = w.blend_clusters;
    if (opaque_clusters.empty() && blend_clusters.empty()) render::make_host_clusters(w, opaque_clusters, blend_clusters);
    const auto is_sky = [&](std::uint32_t m) { return m < w.materials.size() && (w.materials[m].family == 40u || (w.materials[m].flags & render::visual_material_flags::skate2_sky)); };
    const auto is_far = [&](std::uint32_t m) {
        if (!w.residency.active() || m >= w.residency.material_set.size()) return false;
        const auto s = w.residency.material_set[m];
        return s < w.residency.sets.size() && w.residency.sets[s].kind == render::ResidencySet::proxy;
    };
    struct Object { std::string name, collection; std::vector<std::uint32_t> corners; };
    std::map<std::string, Object> objects;
    std::size_t drawn_triangles = 0;
    const auto take = [&](std::span<const render::DrawCluster> clusters, std::span<const std::uint8_t> drawn, const std::vector<std::uint32_t>& indices, std::uint32_t list_triangles) {
        for (const auto& c : clusters) {
            const std::uint32_t first = c.first / 3, end = std::min<std::uint32_t>((c.first + c.count) / 3, list_triangles);
            for (std::uint32_t t = first; t < end && t < drawn.size(); ++t) {
                if (!drawn[t]) continue;
                const std::uint32_t* corner = &indices[std::size_t{t} * 3];
                const std::uint32_t m = w.vertices[corner[0]].material;
                std::string key, collection = "World";
                if (is_sky(m)) key = collection = "Sky";
                else {
                    if (c.group != render::DrawCluster::no_group) key = "model " + std::to_string(c.group);
                    else {
                        const auto cell = [](float a, float b) { return static_cast<long>(std::floor((a + b) * .5f / 100.f)); };
                        key = "cell " + std::to_string(cell(c.minimum.x, c.maximum.x)) + "_" + std::to_string(cell(c.minimum.z, c.maximum.z));
                    }
                    if (is_far(m)) { collection = "World (far)"; key = "far " + key; }
                }
                auto& o = objects[key];
                if (o.name.empty()) o = {key, collection, {}};
                o.corners.insert(o.corners.end(), corner, corner + 3);
                ++drawn_triangles;
            }
        }
    };
    take(opaque_clusters, drawn_opaque, w.opaque_indices, w.map_opaque_count / 3);
    take(blend_clusters, drawn_blend, w.blend_indices, w.map_blend_count / 3);

    // materials: the world's by GPU id, then the player's (by the model's own ids)
    // foreign: a Skate 1 / Skate 2 lightmap's second texture (visual_map.hpp skate2_lightmap: reserved[0] = id | ramp bit 29 | channel << 30):
    // Skate 2's chromaticity, or Skate 1's 32-texel colour ramp (map.frag host_foreign_lightmap)
    struct MaterialOut { std::string name; std::uint32_t albedo{}, lightmap{}, decal{}, foreign{}; std::string albedo_file, lightmap_file; const render::VisualMaterial* v{}; std::uint32_t alpha_mode{}; float cutoff{}; bool player{}; };
    std::vector<MaterialOut> materials;
    std::unordered_map<std::uint32_t, std::uint32_t> world_material_index;
    std::set<std::uint32_t> world_textures_used;
    const auto world_material = [&](std::uint32_t gpu) {
        const auto [it, added] = world_material_index.try_emplace(gpu, static_cast<std::uint32_t>(materials.size()));
        if (added) {
            const auto& v = w.materials[gpu];
            MaterialOut o;
            o.v = &v;
            o.name = gpu >= 1 && gpu <= map_materials_.size() ? map_materials_[gpu - 1].name : "material " + std::to_string(gpu);
            o.albedo = v.albedo ? v.albedo : gpu >= 1 && gpu <= map_materials_.size() ? map_materials_[gpu - 1].diffuse : 0u;
            o.lightmap = v.lightmap;
            o.decal = v.decal;
            if (v.flags & render::visual_material_flags::skate2_lightmap) o.foreign = v.reserved[0] & 0x1FFFFFFFu;
            o.alpha_mode = v.alpha_mode;
            o.cutoff = v.alpha_cutoff;
            for (const auto id : {o.albedo, o.lightmap, o.decal, o.foreign}) if (id) world_textures_used.insert(id);
            materials.push_back(std::move(o));
        }
        return it->second;
    };

    // ---- the objects' files ----
    std::vector<std::uint32_t> remap(w.vertices.size(), ~0u);
    std::ostringstream objects_json;
    std::size_t object_index = 0, world_vertices = 0;
    for (auto& [key, o] : objects) {
        Mesh mesh;
        std::vector<std::uint32_t> used;
        for (const auto i : o.corners) {
            if (remap[i] == ~0u) {
                remap[i] = static_cast<std::uint32_t>(used.size());
                used.push_back(i);
                const auto& v = w.vertices[i];
                mesh.positions.push_back(to_blender(v.position));
                mesh.uv0.push_back({v.uv[0], 1.f - v.uv[1]});
                mesh.uv1.push_back({std::abs(v.lightmap_uv[0]), 1.f - std::abs(v.lightmap_uv[1])});
            }
            mesh.corners.push_back(remap[i]);
        }
        for (std::size_t k = 0; k < o.corners.size(); k += 3) mesh.material.push_back(world_material(w.vertices[o.corners[k]].material));
        for (const auto i : used) remap[i] = ~0u;
        world_vertices += used.size();
        const std::string file = "world/o" + std::to_string(object_index) + ".bin";
        write_mesh(dir_ / file, mesh);
        objects_json << (object_index ? ",\n    " : "") << "{\"name\": " << json_string(o.name) << ", \"collection\": " << json_string(o.collection) << ", \"file\": "
                     << json_string(file) << "}";
        ++object_index;
    }

    // ---- the player: its shape at the first frame (the cache moves it), its materials and textures ----
    std::string player_json;
    std::vector<std::pair<std::string, const assets::SkateTexture*>> player_textures;
    if (player_ && player_cache_ && !player_first_.empty()) {
        const auto& m = *player_;
        const std::uint32_t count = static_cast<std::uint32_t>(player_first_.size());
        Mesh mesh;
        mesh.positions = player_first_;
        for (std::uint32_t i = 0; i < count; ++i) {
            const auto& v = i < m.vertices.size() ? m.vertices[i] : assets::SkateVertex{};
            mesh.uv0.push_back({v.uv[0], 1.f - v.uv[1]});
            mesh.uv1.push_back({0.f, 0.f});
        }
        std::map<std::uint32_t, std::uint32_t> player_material_index;
        for (std::size_t k = 0; k + 2 < m.indices.size(); k += 3) {
            const std::uint32_t a = m.indices[k], b = m.indices[k + 1], c = m.indices[k + 2];
            if (a >= count || b >= count || c >= count) continue; // (the extra actors' share of the model)
            const std::uint32_t gpu = player_first_materials_[a];
            const std::uint32_t local = gpu > player_offset_ ? gpu - player_offset_ : 0;
            const auto [it, added] = player_material_index.try_emplace(local, static_cast<std::uint32_t>(materials.size()));
            if (added) {
                MaterialOut o;
                o.player = true;
                if (local && local <= m.materials.size()) {
                    const auto& mat = m.materials[local - 1];
                    o.name = "skater " + mat.name;
                    o.alpha_mode = mat.alpha_mode;
                    o.cutoff = mat.alpha_cutoff;
                    if (const auto albedo = model_albedo(m, mat, true)) {
                        o.albedo_file = "textures/p" + std::to_string(albedo) + ".png";
                        player_textures.emplace_back(o.albedo_file, &m.textures[albedo - 1]);
                    }
                } else o.name = "skater material " + std::to_string(local);
                materials.push_back(std::move(o));
            }
            mesh.corners.insert(mesh.corners.end(), {a, b, c});
            mesh.material.push_back(it->second);
        }
        write_mesh(dir_ / "skater.bin", mesh);
        player_json = "{\"file\": \"skater.bin\", \"cache\": \"skater.pc2\", \"vertices\": " + std::to_string(count) + ", \"triangles\": " +
                      std::to_string(mesh.material.size()) + ", \"frames\": " + std::to_string(player_cache_->frames()) + "}";
        lines.push_back("player: " + std::to_string(count) + " vertices, " + std::to_string(mesh.material.size()) + " triangles, " +
                        std::to_string(player_cache_->frames()) + " frames of positions");
    }

    // ---- textures: the highest resolution the clip streamed in, else the copy the load kept ----
    std::vector<std::uint32_t> ids(world_textures_used.begin(), world_textures_used.end());
    std::vector<std::string> written(ids.size());
    std::vector<std::uint8_t> high_used(ids.size(), 0);
    std::for_each(std::execution::par, ids.begin(), ids.end(), [&](const std::uint32_t& id) {
        const std::size_t k = static_cast<std::size_t>(&id - ids.data());
        if (id > textures_.size()) return;
        const auto& t = textures_[id - 1];
        std::vector<std::uint8_t> rgba;
        std::uint32_t width = 0, height = 0;
        try {
            const auto high = high_.find(id);
            if (!texture_pixels(t, high != high_.end() ? high->second.get() : nullptr, rgba, width, height)) return;
            high_used[k] = high != high_.end();
            render::write_png_rgba(dir_ / ("textures/t" + std::to_string(id) + ".png"), rgba, width, height);
            written[k] = "textures/t" + std::to_string(id) + ".png";
        } catch (const std::exception& e) {
            std::cout << "BLEND_EXPORT texture " << id << " (" << t.name << ") not written: " << e.what() << '\n';
        }
    });
    std::unordered_map<std::uint32_t, std::string> texture_file;
    for (std::size_t k = 0; k < ids.size(); ++k) if (!written[k].empty()) texture_file[ids[k]] = written[k];
    for (const auto& [file, t] : player_textures) {
        std::vector<std::uint8_t> rgba;
        std::uint32_t width = 0, height = 0;
        if (texture_pixels(*t, nullptr, rgba, width, height)) render::write_png_rgba(dir_ / file, rgba, width, height);
    }

    // ---- scene.json ----
    std::ofstream json(io::long_path(dir_ / "scene.json"), std::ios::trunc);
    json << std::setprecision(7);
    json << "{\n  \"format\": 1,\n  \"made_by\": \"Skate 3 Community Edition --export-blend (research/DEMO_BLEND_EXPORT.md)\",\n  \"name\": " << json_string(scene.name)
         << ",\n  \"map\": " << json_string(scene.map) << ",\n  \"axes\": \"Blender (x, -z, y) of the game's (x, y, z), metres\",\n  \"fps\": " << scene.fps
         << ",\n  \"width\": " << scene.width << ",\n  \"height\": " << scene.height << ",\n  \"frames\": " << cameras_.size() << ",\n";
    if (scene.sun) { const float s[3]{(*scene.sun)[0], (*scene.sun)[1], (*scene.sun)[2]}; const auto b = to_blender(s); json << "  \"sun\": "; json_floats(json, b); json << ",\n"; }
    json << "  \"camera\": [";
    for (std::size_t f = 0; f < cameras_.size(); ++f) {
        const auto& c = cameras_[f];
        json << (f ? ",\n    " : "\n    ");
        const float k[14]{c.position[0], c.position[1], c.position[2], c.right[0], c.right[1], c.right[2], c.up[0], c.up[1], c.up[2], c.back[0], c.back[1], c.back[2], c.fov_y, c.near_plane};
        json_floats(json, k);
    }
    json << "],\n  \"exposure\": ";
    json_floats(json, exposures_);
    if (any_fog_) {
        json << ",\n  \"skate2_fog\": [";
        for (std::size_t f = 0; f < fogs_.size(); ++f) { json << (f ? "," : ""); json_floats(json, fogs_[f]); }
        json << ']';
    }
    json << ",\n  \"materials\": [";
    for (std::size_t i = 0; i < materials.size(); ++i) {
        auto& m = materials[i];
        if (!m.player) {
            if (const auto it = texture_file.find(m.albedo); it != texture_file.end()) m.albedo_file = it->second;
            if (const auto it = texture_file.find(m.lightmap); it != texture_file.end()) m.lightmap_file = it->second;
        }
        const auto flags = m.v ? m.v->flags : 0u;
        const auto file = [&](std::uint32_t id) { const auto it = texture_file.find(id); return it == texture_file.end() ? std::string("null") : json_string(it->second); };
        const bool sky2 = (flags & render::visual_material_flags::skate2_sky) != 0;
        const char* sky = sky2 ? (m.v->reserved[0] == 1u ? "\"skate1\"" : "\"skate2\"") : m.v && m.v->family == 40u ? "\"skate3\"" : "null";
        json << (i ? ",\n    " : "\n    ") << "{\"name\": " << json_string(m.name) << ", \"albedo\": " << (m.albedo_file.empty() ? "null" : json_string(m.albedo_file))
             << ", \"lightmap\": " << (m.lightmap_file.empty() ? "null" : json_string(m.lightmap_file)) << ", \"alpha_mode\": " << m.alpha_mode << ", \"alpha_cutoff\": " << m.cutoff
             << ", \"culls_back\": " << ((flags & render::visual_material_flags::culls_back) ? "true" : "false") << ", \"player\": " << (m.player ? "true" : "false")
             << ", \"family\": " << (m.v ? m.v->family : 0u) << ", \"flags\": " << flags
             << ", \"decal\": " << (m.player ? std::string("null") : file(m.decal)) << ", \"sky\": " << sky << ", \"foreign\": ";
        if (m.foreign) json << "{\"kind\": " << ((m.v->reserved[0] & (1u << 29)) ? "\"skate1\"" : "\"skate2\"") << ", \"channel\": " << (m.v->reserved[0] >> 30)
                            << ", \"texture\": " << file(m.foreign) << "}}";
        else json << "null}";
    }
    json << "],\n  \"objects\": [\n    " << objects_json.str() << "]";
    if (!player_json.empty()) json << ",\n  \"skater\": " << player_json;
    json << "\n}\n";
    if (!json) throw std::runtime_error("could not write " + (dir_ / "scene.json").string());

    std::size_t high_count = 0;
    for (const auto h : high_used) high_count += h;
    lines.insert(lines.begin(), "world: " + std::to_string(drawn_triangles) + " drawn triangles of " + std::to_string((w.map_opaque_count + w.map_blend_count) / 3) + " in " +
                                    std::to_string(objects.size()) + " objects (" + std::to_string(world_vertices) + " vertices), " + std::to_string(materials.size()) +
                                    " materials, " + std::to_string(texture_file.size()) + " textures (" + std::to_string(high_count) + " at the streamed high resolution)");
    lines.insert(lines.begin(), "camera: " + std::to_string(cameras_.size()) + " frames at " + std::to_string(scene.fps) + " a second");
    return lines;
}

std::string assembler_script() {
    std::string text;
    for (unsigned i = 0; i < data::demo_blend_assembler_line_count; ++i) { text += data::demo_blend_assembler_lines[i]; text += '\n'; }
    return text;
}

fs::path assemble(const fs::path& dir, const std::string& name, const fs::path& configured) {
    const auto blender = find_blender(configured);
    if (!blender) throw std::runtime_error("Blender was not found: install it from blender.org, or put the path to blender.exe in config.ini (blender = ...).");
    const fs::path script = dir / "assemble_demo.py";
    {
        std::ofstream out(io::long_path(script), std::ios::binary | std::ios::trunc);
        const std::string text = assembler_script();
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) throw std::runtime_error("could not write " + script.string());
    }
    const fs::path log = dir / "blender.log", blend = dir / (name + ".blend");
    const auto q = [](const fs::path& p) { return L"\"" + p.wstring() + L"\""; };
    std::string error;
    std::cout << "BLEND_EXPORT assembling with " << blender->string() << '\n' << std::flush;
    const auto code = run_hidden_command(q(*blender) + L" -b --factory-startup --python " + q(script) + L" -- " + q(dir) + L" " + q(fs::path(name)), log, 1800, error);
    std::string reason;
    {
        std::ifstream in(io::long_path(log));
        for (std::string line; std::getline(in, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("S3BLEND", 0) == 0) std::cout << "BLEND_EXPORT blender: " << line << '\n';
            if (line.rfind("S3BLEND ERROR: ", 0) == 0) reason = line.substr(15);
        }
    }
    std::error_code ec;
    if (!code) throw std::runtime_error(error);
    if (*code != 0 || !io::is_regular_file(blend, ec))
        throw std::runtime_error("Blender could not assemble the scene" + (reason.empty() ? " (exit " + std::to_string(*code) + ")" : ": " + reason) + "; details in " + log.string());
    return blend;
}

} // namespace blend_export
} // namespace skate3::viewer
