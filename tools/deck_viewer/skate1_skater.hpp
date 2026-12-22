#pragma once
// ==== Free Play characters ==== A Skate 1 marquee skater, built from Skate 1's own game data at run time
// (research/CREATE_A_SKATER.md "Items from Skate 2 and Skate 1"). The recipe is Skate 1's binary v4 format (the same field
// layout as Skate 2's v7, parsed by recipe_components(); online/remote_look.hpp). Part meshes are read by
// read_cas_part_geometry()'s Skate 1 branch (0x00EB0000 tRMeshData; assets/cas_part_geometry.cpp), textures by
// decode_cas_texture(). Material classes are Skate 1's own (normalMapSpecClothROPAClass ...): PROVISIONAL shading through
// Skate 3's effect for the variant, as skate2_skater.hpp does for Skate 2 parts.
// Skate 1's maps are put in Skate 3's terms as cas_live_skater.hpp does for foreign CAS parts (foreign_cosmetics.hpp):
// its RGB normal map repacked as Skate 3's .ag (skate1_normal_to_skate3); its cloth gloss, the specular map's red, made
// the diffuse alpha Skate 3's cloth reads as gloss (Skate 1's diffuse alpha is 255: read as gloss it made every part
// shiny); its hair diffuse alpha cut out into an alpha map (Skate 3 cuts hair at a threshold; the marquee path keeps the
// authored colour, having no tint mechanism).
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/skate1_data.hpp"
#include "skate3/online/remote_look.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace skate3::viewer::host {

struct Skate1Skater {
    assets::SkaterModel model;
    std::vector<assets::MaterialMap> maps;
    std::size_t parts = 0, banks = 0;
    std::vector<std::string> notes;
};

// Throws when the data lacks the category's archive or no part could be read.
// `look` carries category="marquee", the schema name and the components from recipe_components(). Marquee skaters have no
// morphs, colours or customizations, so those Skate 2 paths (skate2_skater.hpp) are not needed here.
// `skate3_binds`: Skate 3's inverse binds by upper-case joint name (CasLiveSkater::skate3_joint_binds). A Skate 1 part's own
// inverse binds orient its arm/forearm twist joints up to 180 degrees apart (foreign_cosmetics_tests "INFO BIND"); each
// joint present in the map gets Skate 3's inverse bind instead, as CasLiveSkater does for Skate 1 CAS parts. nullptr keeps
// the part's own binds (diagnostic builds).
// `material_classes`: the recipe XML's material asset id -> Attribulator class name (skate1_marquee_skater.hpp parses it).
// A component whose material class names a board (normalSpecMapBoardMaterialClass) is the pro's own skateboard, which
// Skate 3 draws as its own model: baking it into the skater drew two boards z-clipping (user 2026-12-22). nullptr skips
// the class-based checks (diagnostic builds).
inline Skate1Skater build_skate1_skater(const skate3::online::Skate2Look& look, const assets::Skate1Characters& data, const assets::CasBankContext& banks,
                                        const std::unordered_map<std::string, std::array<float, 16>>* skate3_binds = nullptr,
                                        const std::unordered_map<std::uint64_t, std::string>* material_classes = nullptr) {
    if (!data.has(look.category)) throw std::runtime_error("the Skate 1 data has no " + look.category + ".big");
    const auto id_file = [](std::uint64_t id) {
        char hex[24];
        std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(id));
        return std::string(hex) + ".rx2";
    };
    Skate1Skater out;
    const auto read_part = [&](const std::string& path) -> std::optional<std::vector<std::uint8_t>> {
        return data.read(look.category, path);
    };
    std::vector<assets::CasPartGeometry> parts;
    std::vector<std::pair<std::string, assets::SkateTexture>> albedo;
    std::vector<std::string> masked;
    std::unordered_set<std::string> used_slots; // base slot names already built (a second component of the slot is left out)
    std::vector<const skate3::online::Skate2Look::Component*> order;
    for (const auto& component : look.components) order.push_back(&component);
    std::stable_sort(order.begin(), order.end(), [](const auto* a, const auto* b) { return a->name < b->name; });
    for (const auto* component : order) {
        const std::string& slot = component->name;
        if (slot.starts_with("Skate")) continue; // SkateBoard / SkateTruck / SkateWheel
        if (!used_slots.insert(slot).second) { out.notes.push_back(slot + ": a second part of the slot left out"); continue; }
        if (component->models.empty()) continue;
        const auto& model = component->models.front();
        const skate3::online::Skate2Look::Lod* lod = nullptr;
        for (const auto& candidate : model.lods)
            if (!lod || candidate.level < lod->level) lod = &candidate;
        if (!lod) continue;
        // ==== the recipe's own skateboard ==== a marquee recipe carries the pro's board as a component ("Equipment" on most
        // pros, "SkateBoard" on some; probe 2026-12-22: terry_kennedy's Equipment is a deck at z +-0.45 m with
        // normalSpecMapBoardMaterialClass). Skate 3 draws the board as its own model, so baking it into the skater drew two
        // boards z-clipping in the picker and in game (user 2026-12-22). The class name is the reliable signal: one pro's
        // Equipment is cloth (wrist items), not a board. Their own boards are not built yet: the stock board is ridden.
        if (material_classes) {
            bool board = false;
            for (const auto& instance : lod->instances)
                for (const auto& mat : instance) {
                    const auto it = material_classes->find(mat.asset);
                    if (it == material_classes->end()) continue;
                    std::string cls = it->second;
                    for (auto& c : cls) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (cls.find("board") != std::string::npos) { board = true; break; }
                }
            if (board) { out.notes.push_back(slot + ": the recipe's own skateboard, left out (Skate 3 draws the board as its own model)"); continue; }
        }
        const std::string mesh = "data\\content\\" + look.category + "\\model\\" + look.schema + "\\" + slot + "\\" + id_file(lod->arena);
        const auto bytes = read_part(mesh);
        if (!bytes) { out.notes.push_back(slot + ": not in the Skate 1 data (" + mesh + ")"); continue; }
        // ==== every mesh descriptor, each drawn with its vertex buffer's material instance ==== a recipe's material
        // instances map to the part's DISTINCT vertex buffers, not to its mesh descriptors (probe 2026-12-22: all 184
        // components of the 42 Skate 1 marquee recipes carry exactly as many instances as distinct vertex buffers, no
        // exception). Descriptors that share a vertex buffer are ONE geometry split into several draw calls by Skate 1's
        // bone-palette limit — dem_bones' Torso carries 68 joints over palettes of 60 + 12, and the second draw's 2859
        // triangles (his lower legs, feet, right thumb) appear in no other descriptor — so every descriptor is read and
        // a buffer's descriptors take that buffer's instance material. The old rule read only min(descriptors,
        // instances) descriptors, on the theory that extra descriptors re-drew the same vertices (ip_eric's Leg:
        // identical position hashes) — but position hashes compare vertices, not triangles: ip_eric's and ip_mike1's
        // second draws are their shoes (~1000 triangles each, in no other descriptor) and dem_bones lost his legs and
        // feet (user 2026-12-22). hair_uv2=false: Skate 1 hair has no TEXCOORD_1.
        const std::size_t mesh_count = assets::cas_part_mesh_count(*bytes);
        if (mesh_count == 0) { out.notes.push_back(slot + ": no readable mesh descriptor"); continue; }
        std::vector<std::uint64_t> buffer_keys; // the part's distinct vertex buffers, first-appearance order
        for (std::size_t m = 0; m < mesh_count; ++m) {
            const std::string part_slot = m == 0 ? slot : slot + "_" + std::to_string(m);
            assets::CasPartGeometry g;
            try {
                g = assets::read_cas_part_geometry(*bytes, slot, false, m);
            } catch (const std::exception& e) { out.notes.push_back(part_slot + ": " + e.what()); continue; }
            // the material instance of the vertex buffer this descriptor draws (instances map to buffers, not descriptors)
            std::size_t group = 0;
            while (group < buffer_keys.size() && buffer_keys[group] != g.vertex_buffer_key) ++group;
            if (group == buffer_keys.size()) buffer_keys.push_back(g.vertex_buffer_key);
            g.slot = part_slot;
            if (!g.model.materials.empty()) g.model.materials.front().name = "Retail_" + part_slot;
            // ==== bind onto Skate 3's skeleton ==== replace this part's inverse binds with Skate 3's by upper-case joint
            // name (CasLiveSkater does the same for Skate 1 CAS parts; a Skate 1 part's own binds twist its arm joints).
            if (skate3_binds && g.model.skin) {
                std::size_t rebound = 0;
                auto& skin = *g.model.skin;
                for (std::size_t j = 0; j < skin.joint_names.size() && j < skin.inverse_bind.size(); ++j) {
                    std::string n = skin.joint_names[j];
                    for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                    if (const auto it = skate3_binds->find(n); it != skate3_binds->end()) { skin.inverse_bind[j] = it->second; ++rebound; }
                }
                if (rebound < skin.joint_names.size())
                    out.notes.push_back(part_slot + ": " + std::to_string(skin.joint_names.size() - rebound) + " joints without a Skate 3 bind (kept their own)");
            }
            g.morphs.clear(); // Skate 1's blend shapes are left out (cas_part_geometry.cpp)
            const skate3::online::Skate2Look::Material* material = nullptr;
            if (!lod->instances.empty()) {
                // PROVISIONAL clamp to the last instance: unobserved — every recipe carries exactly as many instances as
                // distinct vertex buffers, so the group index always names its own instance
                const std::size_t i = group < lod->instances.size() ? group : lod->instances.size() - 1;
                if (!lod->instances[i].empty()) material = &lod->instances[i].front();
            }
            if (material) {
                assets::CasPartMaterialInput in;
                in.slot = part_slot;
                in.shader_variant = g.shader_variant;
                for (const auto& parameter : material->parameters) {
                    const std::string& channel = parameter.channel;
                    if (channel != "diffuse" && channel != "normal" && channel != "specular" && channel != "alpha" && channel != "decal" && channel != "decal2" && channel != "transparency") continue;
                    if (std::any_of(in.textures.begin(), in.textures.end(), [&](const auto& t) { return t.first == channel; })) continue;
                    try {
                        const auto tex = read_part("data\\content\\" + look.category + "\\texture\\" + id_file(parameter.texture));
                        if (!tex) throw std::runtime_error("texture not in the Skate 1 data");
                        in.textures.emplace_back(channel, assets::decode_cas_texture(*tex, "Retail_" + part_slot + "_" + channel));
                    } catch (const std::exception& e) { out.notes.push_back(part_slot + " " + channel + ": " + e.what()); }
                }
                // ==== Skate 1's maps in Skate 3's terms (cas_live_skater.hpp's foreign-parts path) ====
                // Normal maps: Skate 1 stores plain RGB (alpha 255); Skate 3 reads .ag (y in green, x in alpha).
                for (auto& [channel, t] : in.textures)
                    if (channel == "normal") assets::skate1_normal_to_skate3(t);
                const auto spec_it = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "specular"; });
                const std::optional<assets::SkateTexture> gloss = spec_it != in.textures.end() ? std::optional<assets::SkateTexture>(spec_it->second) : std::nullopt;
                if (slot == "Hair") {
                    // Skate 1's marquee hair material names no "diffuse" channel: its "transparency" map is the strand
                    // cards' map — the colour where the map carries one (gonzales, slappy) and always the alpha cut-out
                    // (probe 2026-12-22: Big_black's and terry_kennedy's maps are RGB 0, the cut-out in alpha; the recipe
                    // XML's FE.hairColor is the same boilerplate on every recipe, so an RGB-0 map's colour source is not
                    // identified yet — PROVISIONAL, those hairs render dark). Skate 3 cuts hair with an alpha map at a
                    // threshold; the CAS path greys its diffuse for the Color row's tint, which a marquee recipe has none
                    // of, so the authored colour stays here.
                    const auto tr = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "transparency"; });
                    const auto df = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "diffuse"; });
                    if (df == in.textures.end() && tr != in.textures.end())
                        in.textures.emplace_back("diffuse", tr->second); // the transparency map doubled as the diffuse
                    std::erase_if(in.textures, [](const auto& t) { return t.first == "transparency" || t.first == "alpha"; });
                    const auto d = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "diffuse"; });
                    if (d != in.textures.end()) {
                        auto& diffuse = d->second;
                        assets::SkateTexture mask;
                        mask.name = diffuse.name + "_cutout";
                        mask.width = diffuse.width;
                        mask.height = diffuse.height;
                        mask.rgba.resize(diffuse.rgba.size());
                        std::vector<std::uint8_t> cut_out(diffuse.rgba.size() / 4);
                        for (std::size_t i = 0; i + 3 < diffuse.rgba.size(); i += 4) {
                            const auto a = diffuse.rgba[i + 3];
                            cut_out[i / 4] = a;
                            // Soft edges strengthened (x2.5) so a fringe stays hair (Skate 3 cuts at a threshold).
                            const auto cut = static_cast<std::uint8_t>(std::min(255u, a * 5u / 2u));
                            mask.rgba[i] = mask.rgba[i + 1] = mask.rgba[i + 2] = cut;
                            mask.rgba[i + 3] = 255;
                            // The diffuse alpha is the shine Skate 3's hair reads (0..111), scaled by the cut-out.
                            diffuse.rgba[i + 3] = static_cast<std::uint8_t>(a * 111u / 255u);
                        }
                        if (gloss) {
                            assets::skate1_gloss_to_diffuse_alpha(diffuse, *gloss);
                            for (std::size_t i = 0; i + 3 < diffuse.rgba.size(); i += 4)
                                diffuse.rgba[i + 3] = static_cast<std::uint8_t>(diffuse.rgba[i + 3] * cut_out[i / 4] / 255u);
                        }
                        in.textures.emplace_back("alpha", std::move(mask));
                        masked.push_back("Retail_" + part_slot);
                    }
                } else {
                    // Cloth gloss: Skate 1's specular mask (its red) into the diffuse alpha Skate 3's cloth reads as gloss.
                    // No specular map: Skate 3's cloth average, 34 of 255 (Skate 1's own 255 read as maximum gloss = shiny).
                    for (auto& [channel, t] : in.textures)
                        if (channel == "diffuse") {
                            if (gloss) assets::skate1_gloss_to_diffuse_alpha(t, *gloss);
                            else for (std::size_t i = 3; i < t.rgba.size(); i += 4) t.rgba[i] = 34;
                        }
                }
                // Flat stand-ins for maps Skate 3's effect samples and Skate 1's material lacks (skate2_skater.hpp pattern).
                // cas_part_missing_channels only checks normal/specular/alpha (roles 1-3); diffuse (role 0) is exempt from
                // the builder's check but its bit is still set in the bank's required-texture mask, and attach_maps throws
                // "Missing native character texture" when no kind-5 map backs it. So diffuse gets an explicit fallback here.
                for (const auto& channel : assets::cas_part_missing_channels(in, banks)) {
                    assets::SkateTexture flat;
                    flat.name = "Retail_" + part_slot + "_" + channel;
                    flat.width = flat.height = 1;
                    if (channel == "normal") flat.rgba = {128, 128, 255, 128};
                    else if (channel == "alpha") flat.rgba = {255, 255, 255, 255};
                    else flat.rgba = {38, 38, 38, 255};
                    in.textures.emplace_back(channel, std::move(flat));
                    out.notes.push_back(part_slot + ": no " + channel + " map in Skate 1's material (a flat one stands in)");
                }
                if (std::none_of(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "diffuse"; })) {
                    assets::SkateTexture flat;
                    flat.name = "Retail_" + part_slot + "_diffuse";
                    flat.width = flat.height = 1;
                    flat.rgba = {128, 128, 128, 255};
                    in.textures.emplace_back("diffuse", std::move(flat));
                    out.notes.push_back(part_slot + ": no diffuse map in Skate 1's material (a flat one stands in)");
                }
                const assets::SkateTexture* diffuse = nullptr;
                for (const auto& [channel, texture] : in.textures)
                    if (channel == "diffuse") diffuse = &texture;
                try {
                    auto built = assets::build_cas_part_material(in, banks);
                    out.maps.insert(out.maps.end(), built.maps.begin(), built.maps.end());
                    albedo.emplace_back("Retail_" + part_slot, std::move(built.albedo));
                    ++out.banks;
                } catch (const std::exception& e) {
                    out.notes.push_back(part_slot + " (" + g.shader_variant + "): " + e.what() + " (approximate shading)");
                    if (diffuse) albedo.emplace_back("Retail_" + part_slot, *diffuse);
                }
            } else out.notes.push_back(part_slot + ": no material");
            parts.push_back(std::move(g));
        }
        if (!buffer_keys.empty() && buffer_keys.size() < mesh_count)
            out.notes.push_back(slot + ": " + std::to_string(mesh_count) + " mesh descriptors share " +
                                std::to_string(buffer_keys.size()) + " vertex buffers (a bone-palette split): every descriptor drawn");
    }
    if (parts.empty()) throw std::runtime_error("no part of the Skate 1 character could be read");
    std::vector<const assets::CasPartGeometry*> raw;
    for (const auto& p : parts) raw.push_back(&p);
    const std::vector<std::uint8_t> rigid(parts.size(), std::uint8_t{0});
    out.model = assets::compose_cas_skater(raw, assets::CasMorphValues{}, {}, rigid);
    out.parts = parts.size();
    for (auto& mat : out.model.materials)
        if (std::find(masked.begin(), masked.end(), mat.name) != masked.end()) { mat.alpha_mode = 1; mat.alpha_cutoff = .5f; }
    for (auto& [name, texture] : albedo)
        for (auto& mat : out.model.materials)
            if (mat.name == name && texture.width) { out.model.textures.push_back(texture); mat.albedo = static_cast<std::uint32_t>(out.model.textures.size()); }
    return out;
}

} // namespace skate3::viewer::host
