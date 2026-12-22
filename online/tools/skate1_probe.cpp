// SPDX-License-Identifier: GPL-3.0-only
// skate3_skate1_probe [recipe ...] - dump a Skate 1 marquee recipe's components, each part model's mesh descriptor
// count and per-mesh size, and the material texture channels. Diagnostic for the Free Play Skate 1 skaters.
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/skate1_data.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/online/remote_look.hpp"

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
// Dump one mesh's vertex declaration (the RW4 section walk of assets/src/cas_part_geometry.cpp): does the mesh carry a
// colour stream (Skate 1 marquee hair's colour)? usage: 0 position, 1 blend_weight, 2 blend_indices, 3 normal, 5 texcoord,
// 6 tangent, 7 binormal; anything else printed by number.
void dump_vdecl(std::span<const std::uint8_t> rx2, std::size_t want_mesh) {
    const auto u32 = [&](std::uint64_t o) {
        return (std::uint32_t(rx2[o]) << 24) | (std::uint32_t(rx2[o + 1]) << 16) | (std::uint32_t(rx2[o + 2]) << 8) | std::uint32_t(rx2[o + 3]);
    };
    const auto u16 = [&](std::uint64_t o) { return std::uint16_t((std::uint32_t(rx2[o]) << 8) | std::uint32_t(rx2[o + 1])); };
    const auto section_count = u32(0x20), index = u32(0x30), gpu_arena = u32(0x44);
    struct Section { std::uint32_t offset, size, type; std::uint64_t file_offset; };
    std::vector<Section> sections(section_count);
    for (std::uint32_t i = 0; i < section_count; ++i) {
        const auto o = index + 24ull * i;
        auto& s = sections[i];
        s.offset = u32(o); s.size = u32(o + 8); s.type = u32(o + 0x14);
        s.file_offset = s.type == 0x00010031 ? std::uint64_t(gpu_arena) + s.offset : s.offset;
    }
    std::vector<const Section*> meshes;
    for (const auto& s : sections) if (s.type == 0x00EB0023) meshes.push_back(&s);
    if (meshes.empty()) for (const auto& s : sections) if (s.type == 0x00EB0000) meshes.push_back(&s);
    if (want_mesh >= meshes.size()) return;
    const auto mesh = meshes[want_mesh]->file_offset;
    const bool skate1 = meshes[want_mesh]->type == 0x00EB0000;
    const auto vdesc_id = u32(mesh + (skate1 ? 0x20 : 0x28));
    if (vdesc_id >= sections.size() || sections[vdesc_id].type != 0x000200E9) {
        std::printf("      vdecl: descriptor id %u not a vertex declaration\n", vdesc_id);
        return;
    }
    const auto base = sections[vdesc_id].file_offset;
    const auto size = sections[vdesc_id].size;
    const auto n = u16(base + 0x08);
    std::printf("      vdecl: %u elements:", n);
    for (std::uint32_t i = 0; i < n; ++i) {
        const auto o = base + 0x10 + 16ull * i;
        std::printf(" [off %u fmt 0x%08x usage %u/%u]", u16(o + 2), u32(o + 4), rx2[o + 9], rx2[o + 10]);
    }
    const auto tail = base + 0x10 + 16ull * n;
    if (n && tail + n <= base + size) std::printf(" stride %u", rx2[tail]);
    std::printf("\n");
}

// ==== dem_bones missing legs ==== per-descriptor buffer layout and triangle-set comparison: do two descriptors that share
// their vertices also share their triangles (a re-draw pass), or does the second draw triangles the first never draws?
void dump_tri_compare(std::span<const std::uint8_t> rx2, const std::string& slot) {
    const auto u32 = [&](std::uint64_t o) {
        return (std::uint32_t(rx2[o]) << 24) | (std::uint32_t(rx2[o + 1]) << 16) | (std::uint32_t(rx2[o + 2]) << 8) | std::uint32_t(rx2[o + 3]);
    };
    const auto section_count = u32(0x20), index = u32(0x30), gpu_arena = u32(0x44);
    struct Section { std::uint32_t offset, size, type; std::uint64_t file_offset; };
    std::vector<Section> sections(section_count);
    for (std::uint32_t i = 0; i < section_count; ++i) {
        const auto o = index + 24ull * i;
        auto& s = sections[i];
        s.offset = u32(o); s.size = u32(o + 8); s.type = u32(o + 0x14);
        s.file_offset = s.type == 0x00010031 ? std::uint64_t(gpu_arena) + s.offset : s.offset;
    }
    std::vector<std::size_t> meshes;
    for (std::size_t i = 0; i < sections.size(); ++i) if (sections[i].type == 0x00EB0000) meshes.push_back(i);
    std::printf("    [tri] %zu skate1 mesh descriptors, %zu sections\n", meshes.size(), sections.size());
    for (std::size_t i = 0; i < sections.size(); ++i)
        std::printf("    [tri]   section #%zu type 0x%08x off 0x%x size 0x%x\n", i, sections[i].type, sections[i].offset, sections[i].size);
    for (std::size_t m = 0; m < meshes.size(); ++m) {
        const auto mesh = sections[meshes[m]].file_offset;
        const auto vdesc_id = u32(mesh + 0x20), ibd_id = u32(mesh + 0x28), vbd_id = u32(mesh + 0x2C), pal_id = u32(mesh + 0x38);
        const auto raw_before = [&](std::uint32_t id) -> std::string {
            if (id >= 1 && id < sections.size() && sections[id - 1].type == 0x00010031) {
                char b[96];
                std::snprintf(b, sizeof b, "raw #%u off 0x%x size 0x%x", id - 1, sections[id - 1].offset, sections[id - 1].size);
                return b;
            }
            return "no raw before";
        };
        std::printf("    [tri] mesh %zu (section #%zu): vdesc #%u ibd #%u (%s) vbd #%u (%s) palette #%u (%s)\n", m, meshes[m],
                    vdesc_id, ibd_id, raw_before(ibd_id).c_str(), vbd_id, raw_before(vbd_id).c_str(), pal_id, raw_before(pal_id).c_str());
        if (ibd_id < sections.size())
            std::printf("    [tri]   ibd: ib_bytes 0x%x index_count %u (descriptor +0x00..0x2C:", u32(sections[ibd_id].file_offset + 0x1C),
                        u32(sections[ibd_id].file_offset + 0x20));
        if (ibd_id < sections.size()) {
            for (unsigned k = 0; k < 0x30; k += 4) std::printf(" %08x", u32(sections[ibd_id].file_offset + k));
            std::printf(")\n");
        }
        if (vbd_id < sections.size()) {
            std::printf("    [tri]   vbd: vb_bytes 0x%x (descriptor +0x00..0x2C:", u32(sections[vbd_id].file_offset + 0x20));
            for (unsigned k = 0; k < 0x30; k += 4) std::printf(" %08x", u32(sections[vbd_id].file_offset + k));
            std::printf(")\n");
        }
        std::printf("    [tri]   mesh descriptor +0x00..0x50:");
        for (unsigned k = 0; k < 0x50; k += 4) std::printf(" %08x", u32(mesh + k));
        std::printf("\n");
        // the 0x00020081 section the descriptor points at (+0x24): per-draw state? dump its bytes and any text near it
        const auto s81 = u32(mesh + 0x24);
        if (s81 < sections.size()) {
            std::printf("    [tri]   +0x24 section #%u type 0x%08x bytes:", s81, sections[s81].type);
            for (unsigned k = 0; k < sections[s81].size && k < 32; ++k) std::printf(" %02x", rx2[sections[s81].file_offset + k]);
            std::printf("\n");
        }
    }
    // triangle sets per descriptor, as read by read_cas_part_geometry; only descriptors that share a vertex buffer
    // (the same vbd section) draw from one vertex space, so only those are compared
    std::vector<skate3::assets::CasPartGeometry> geoms;
    std::vector<std::uint32_t> vbd_of(meshes.size(), 0);
    for (std::size_t m = 0; m < meshes.size(); ++m) {
        vbd_of[m] = u32(sections[meshes[m]].file_offset + 0x2C);
        try {
            geoms.push_back(skate3::assets::read_cas_part_geometry(rx2, slot, false, m));
        } catch (const std::exception& e) {
            std::printf("    [tri] mesh %zu read failed: %s\n", m, e.what());
            geoms.emplace_back();
        }
    }
    const auto tris = [](const skate3::assets::CasPartGeometry& g) {
        std::vector<std::array<std::uint32_t, 3>> out;
        for (std::size_t i = 0; i + 2 < g.model.indices.size(); i += 3) {
            std::array<std::uint32_t, 3> t{g.model.indices[i], g.model.indices[i + 1], g.model.indices[i + 2]};
            std::sort(t.begin(), t.end());
            out.push_back(t);
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    };
    std::vector<std::vector<std::array<std::uint32_t, 3>>> sets;
    for (const auto& g : geoms) sets.push_back(tris(g));
    for (std::size_t m = 1; m < sets.size(); ++m) {
        if (sets[m].empty() || sets[0].empty() || vbd_of[m] != vbd_of[0]) continue;
        std::size_t unique = 0;
        std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
        std::vector<char> used_by_m_only(geoms[m].model.vertices.size(), 0), used_by_0(geoms[0].model.vertices.size(), 0);
        for (const auto& t : sets[0]) for (auto v : t) if (v < used_by_0.size()) used_by_0[v] = 1;
        std::size_t i = 0, j = 0;
        while (i < sets[m].size()) {
            while (j < sets[0].size() && sets[0][j] < sets[m][i]) ++j;
            if (j < sets[0].size() && sets[0][j] == sets[m][i]) { ++i; continue; }
            ++unique;
            for (auto v : sets[m][i]) {
                if (v < used_by_m_only.size()) used_by_m_only[v] = 1;
                if (v < geoms[m].model.vertices.size() && v < used_by_0.size() && !used_by_0[v]) {
                    const auto& p = geoms[m].model.vertices[v].position;
                    for (unsigned k = 0; k < 3; ++k) lo[k] = std::min(lo[k], p[k]), hi[k] = std::max(hi[k], p[k]);
                }
            }
            ++i;
        }
        std::printf("    [tri] mesh %zu vs mesh 0 (shared vbd #%u): %zu triangles, %zu NOT in mesh 0; positions only mesh %zu's unique triangles use: x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f\n",
                    m, vbd_of[m], sets[m].size(), unique, m, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
    }
}
} // namespace

int main(int argc, char** argv) {
    using namespace skate3::assets;
    const auto data_path = find_skate1_data();
    if (!data_path) { std::fprintf(stderr, "No Skate 1 data found.\n"); return 2; }
    const auto chars = Skate1Characters::open(*data_path);
    if (!chars) { std::fprintf(stderr, "No Skate 1 character archives.\n"); return 1; }
    const Skate1Big* marquee = chars->big("marquee");
    if (!marquee) { std::fprintf(stderr, "No marquee.big.\n"); return 1; }

    std::vector<std::string> recipes;
    for (int i = 1; i < argc; ++i) recipes.emplace_back(argv[i]);
    if (recipes.empty()) recipes = {"Big_black", "terry_kennedy", "ip_eric"};

    if (recipes.front() == "--tri") {
        // per-descriptor buffer layout + triangle-set comparison, for the recipes named after the flag
        recipes.erase(recipes.begin());
        if (recipes.empty()) recipes = {"dem_bones"};
        const auto id_file = [](std::uint64_t id) {
            char hex[24];
            std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(id));
            return std::string(hex) + ".rx2";
        };
        for (const auto& recipe : recipes) {
            std::printf("=== %s (tri) ===\n", recipe.c_str());
            const auto bytes = marquee->read("data/content/recipe/marquee/" + recipe + ".recipe");
            if (!bytes) { std::printf("  recipe not found\n"); continue; }
            skate3::online::Skate2Look look;
            look.category = "marquee";
            try {
                look.components = skate3::online::recipe_components(*bytes, &look.schema);
            } catch (const std::exception& e) {
                std::printf("  recipe parse failed: %s\n", e.what());
                continue;
            }
            for (const auto& component : look.components) {
                if (component.models.empty()) continue;
                const auto& model = component.models.front();
                const skate3::online::Skate2Look::Lod* lod = nullptr;
                for (const auto& candidate : model.lods)
                    if (!lod || candidate.level < lod->level) lod = &candidate;
                if (!lod) continue;
                const std::string mesh = "data\\content\\marquee\\model\\" + look.schema + "\\" + component.name + "\\" + id_file(lod->arena);
                const auto mesh_bytes = chars->read("marquee", mesh);
                if (!mesh_bytes) { std::printf("  [%s] NOT IN ARCHIVE\n", component.name.c_str()); continue; }
                std::printf("  [%s] %s (descriptors %zu, instances %zu)\n", component.name.c_str(), mesh.c_str(),
                            cas_part_mesh_count(*mesh_bytes), lod->instances.size());
                dump_tri_compare(*mesh_bytes, component.name);
            }
        }
        return 0;
    }

    if (recipes.front() == "--all-xml") {
        // every marquee recipe's FE colour indices (the hair/beard palette range)
        std::printf("recipe skintone hairStyle hairColor beardStyle beardColor\n");
        for (const auto& entry : marquee->entries_with_prefix("data/content/recipe/marquee/")) {
            if (!entry.ends_with(".xml")) continue;
            const auto xml = marquee->read(entry);
            if (!xml) continue;
            const std::string text(xml->begin(), xml->end());
            const auto fe = [&](const char* key) {
                const std::string k = std::string("FE.") + key + " value=\"";
                const auto at = text.find(k);
                if (at == std::string::npos) return std::string("-");
                const auto end = text.find('"', at + k.size());
                return text.substr(at + k.size(), end - at - k.size());
            };
            std::string name = entry.substr(std::string("data/content/recipe/marquee/").size());
            name.resize(name.size() - 4);
            std::printf("%-24s %s %s %s %s %s\n", name.c_str(), fe("skintone").c_str(), fe("hairStyle").c_str(),
                        fe("hairColor").c_str(), fe("beardStyle").c_str(), fe("beardColor").c_str());
        }
        return 0;
    }

    const auto id_file = [](std::uint64_t id) {
        char hex[24];
        std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(id));
        return std::string(hex) + ".rx2";
    };

    for (const auto& recipe : recipes) {
        std::printf("=== %s ===\n", recipe.c_str());
        const auto bytes = marquee->read("data/content/recipe/marquee/" + recipe + ".recipe");
        if (!bytes) { std::printf("  recipe not found\n"); continue; }
        skate3::online::Skate2Look look;
        look.category = "marquee";
        try {
            look.components = skate3::online::recipe_components(*bytes, &look.schema);
        } catch (const std::exception& e) {
            std::printf("  recipe parse failed: %s\n", e.what());
            continue;
        }
        std::printf("  schema: %s, components: %zu\n", look.schema.c_str(), look.components.size());
        // the recipe's own .xml (schema 5.5): material classes and FE constants (a hair's colour index)
        std::unordered_map<std::uint64_t, std::string> mat_class;
        std::string xml_text;
        for (const char* ext : {".xml", ".XML"}) {
            const auto xml = marquee->read("data/content/recipe/marquee/" + recipe + ext);
            if (xml) {
                xml_text.assign(xml->begin(), xml->end());
                std::printf("  --- %s ---\n", (std::string("data/content/recipe/marquee/") + recipe + ext).c_str());
                break;
            }
        }
        if (!xml_text.empty()) {
            for (std::size_t at = xml_text.find("<mat "); at != std::string::npos; at = xml_text.find("<mat ", at + 1)) {
                const auto id_at = xml_text.find("id=\"", at);
                const auto type_at = xml_text.find("type=\"", at);
                if (id_at == std::string::npos || type_at == std::string::npos) break;
                const auto id_end = xml_text.find('"', id_at + 4);
                const auto type_end = xml_text.find('"', type_at + 6);
                if (id_end == std::string::npos || type_end == std::string::npos) break;
                mat_class[std::stoull(xml_text.substr(id_at + 4, id_end - id_at - 4), nullptr, 16)] =
                    xml_text.substr(type_at + 6, type_end - type_at - 6);
            }
            // the FE constants of the hair material (hairColor / beardColor are palette indices)
            for (const char* key : {"hairColor", "beardColor", "hairStyle", "beardStyle", "skintone"}) {
                const auto at = xml_text.find(std::string("FE.") + key + " value=\"");
                if (at != std::string::npos) {
                    const auto end = xml_text.find('"', at + std::string("FE.").size() + std::strlen(key) + 9);
                    std::printf("  FE.%s = %s\n", key, xml_text.substr(at + std::string("FE.").size() + std::strlen(key) + 9, end - at).c_str());
                }
            }
        }
        for (const auto& component : look.components) {
            std::printf("  [%s] models=%zu\n", component.name.c_str(), component.models.size());
            if (component.models.empty()) continue;
            const auto& model = component.models.front();
            const skate3::online::Skate2Look::Lod* lod = nullptr;
            for (const auto& candidate : model.lods)
                if (!lod || candidate.level < lod->level) lod = &candidate;
            if (!lod) { std::printf("    no lod\n"); continue; }
            const std::string mesh = "data\\content\\marquee\\model\\" + look.schema + "\\" + component.name + "\\" + id_file(lod->arena);
            std::printf("    mesh: %s\n", mesh.c_str());
            const auto mesh_bytes = chars->read("marquee", mesh);
            if (!mesh_bytes) { std::printf("    NOT IN ARCHIVE\n"); continue; }
            const std::size_t mesh_count = cas_part_mesh_count(*mesh_bytes);
            std::printf("    mesh descriptors: %zu, material instances: %zu\n", mesh_count, lod->instances.size());
            for (std::size_t i = 0; i < lod->instances.size(); ++i) {
                std::printf("      instance %zu: %zu materials:", i, lod->instances[i].size());
                for (const auto& m : lod->instances[i])
                    std::printf(" 0x%llx", static_cast<unsigned long long>(m.asset));
                std::printf("\n");
            }
            for (std::size_t m = 0; m < mesh_count; ++m) {
                dump_vdecl(*mesh_bytes, m);
                try {
                    const auto g = read_cas_part_geometry(*mesh_bytes, component.name, false, m);
                    std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
                    std::uint64_t hash = 1469598103934665603ull;
                    for (const auto& v : g.model.vertices) {
                        for (unsigned k = 0; k < 3; ++k) lo[k] = std::min(lo[k], v.position[k]), hi[k] = std::max(hi[k], v.position[k]);
                        for (unsigned k = 0; k < 3; ++k) { std::uint32_t u; std::memcpy(&u, &v.position[k], 4); hash = (hash ^ u) * 1099511628211ull; }
                    }
                    std::printf("      mesh %zu: %zu vertices, %zu indices, %zu joints, variant '%s' bounds x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f poshash %016llx\n", m,
                                g.model.vertices.size(), g.model.indices.size(),
                                g.model.skin ? g.model.skin->joint_names.size() : 0, g.shader_variant.c_str(),
                                lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], static_cast<unsigned long long>(hash));
                } catch (const std::exception& e) {
                    std::printf("      mesh %zu: READ FAILED: %s\n", m, e.what());
                }
            }
            for (const auto& instance : lod->instances)
                for (const auto& material : instance) {
                    std::printf("    material asset 0x%llx class %s channels:", static_cast<unsigned long long>(material.asset),
                                mat_class.count(material.asset) ? mat_class[material.asset].c_str() : "?");
                    for (const auto& p : material.parameters)
                        std::printf(" %s=0x%llx", p.channel.c_str(), static_cast<unsigned long long>(p.texture));
                    std::printf("\n");
                    // decode each channel's texture and print channel statistics (is a hair cut-out in the alpha?)
                    for (const auto& p : material.parameters) {
                        char hex[24];
                        std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(p.texture));
                        const auto tex_bytes = chars->read("marquee", std::string("data\\content\\marquee\\texture\\") + hex + ".rx2");
                        if (!tex_bytes) { std::printf("      %s: NOT IN ARCHIVE\n", p.channel.c_str()); continue; }
                        try {
                            const auto t = decode_cas_texture(*tex_bytes, p.channel);
                            std::uint64_t r = 0, g = 0, b = 0, a = 0, a0 = 0, a255 = 0;
                            std::uint8_t amin = 255, amax = 0;
                            const std::size_t n = t.rgba.size() / 4;
                            for (std::size_t i = 0; i + 3 < t.rgba.size(); i += 4) {
                                r += t.rgba[i]; g += t.rgba[i + 1]; b += t.rgba[i + 2]; a += t.rgba[i + 3];
                                a0 += t.rgba[i + 3] == 0; a255 += t.rgba[i + 3] == 255;
                                amin = std::min(amin, t.rgba[i + 3]); amax = std::max(amax, t.rgba[i + 3]);
                            }
                            std::printf("      %s: %ux%u mean rgba %.0f/%.0f/%.0f/%.0f alpha==0: %.0f%% alpha==255: %.0f%% alpha min/max %u/%u\n",
                                        p.channel.c_str(), t.width, t.height,
                                        n ? double(r) / n : 0, n ? double(g) / n : 0, n ? double(b) / n : 0, n ? double(a) / n : 0,
                                        n ? 100.0 * double(a0) / n : 0, n ? 100.0 * double(a255) / n : 0, amin, amax);
                        } catch (const std::exception& e) {
                            std::printf("      %s: DECODE FAILED: %s\n", p.channel.c_str(), e.what());
                        }
                    }
                }
        }
    }
    return 0;
}
