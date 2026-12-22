#pragma once
// ==== Create-A-Skater ==== the skater's parts read straight from the game data (data/content/createacharacter.big), the way
// TU3's CAS character is built from components (CharacterEntity::CreateCopyFromComponents 0x82C25AE0): the cas_db recipe
// (part models, their LOD 0 arenas, material variants and their textures), each part model's RX2 (a bind-space skinned mesh,
// its bones, its dense morph targets) and each material's textures and native shader bank. Assembled in place in C++; this
// replaces the old project's Python worker -> glTF -> tools/glb_to_skater.py path (tools/cas/cas_build.py).
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/skater_model.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace skate3::assets {

// ------------------------------------------------------------------ recipe (cas_db_*.xml)
// data/content/recipe/createacharacter/cas_db_*.xml: <comp n=slot> <mod id=asset> <lod idx=0 arenaid=...> <matinst>
// <matvar id=material/> (one <matinst> per material loop of the model); <mat id=material type=shader> <sp id=texture chn=channel/>.
struct CasDbModel {
    std::string slot;
    std::uint64_t asset_id{};
    std::uint64_t lod0_arena{};                              // the model RX2: cas_model_path
    std::vector<std::vector<std::uint64_t>> material_loops;  // per <matinst>, the variants it allows
    // ==== saves ==== what the save recipe (save_cac_recipe.hpp) also needs: the <ud n="cas"> attributes (cas.X -> X), and
    // every <lod> in file order: {idx, id, arenaid, per <matinst> its {matvar id, n}}
    std::string name;
    std::unordered_map<std::string, std::string> attributes;
    struct Lod {
        int index = 0;
        std::uint64_t id = 0, arena = 0;
        std::vector<std::vector<std::pair<std::uint64_t, std::string>>> instances;
    };
    std::vector<Lod> lods;
    // ==== foreign cosmetics ==== (HOST, foreign_cosmetics.hpp) the model's folder under data/content/createacharacter/model/ when it is
    // not "cas_db/<slot>": Skate 1's parts sit in "big_cac/<component>" (its component names are not Skate 3's slot names).
    std::string path_dir;
    std::string attribute(std::string_view key) const { const auto a = attributes.find(std::string(key)); return a == attributes.end() ? std::string() : a->second; }
};
struct CasDbMaterial {
    std::string shader;                                       // <mat type=...>, e.g. cac_skinstamp_light
    std::vector<std::pair<std::string, std::uint64_t>> textures; // channel (diffuse, normal, specular, alpha, decal, decal2,
                                                                 // blurmask, ...) -> texture id, in authored order
    std::unordered_map<std::string, std::string> attributes;  // ==== saves ==== <ud n="cas"> (IsUsedInGame, AlternateMaterialName, SockStyle ...)
    std::string attribute(std::string_view key) const { const auto a = attributes.find(std::string(key)); return a == attributes.end() ? std::string() : a->second; }
};
struct CasDb {
    std::unordered_map<std::uint64_t, CasDbModel> models;      // by asset id
    std::unordered_map<std::uint64_t, CasDbMaterial> materials; // by material id
    std::vector<std::uint64_t> model_order;                    // asset ids in file order
};
// A <ud n="FE"> block (Skate 1's cas_db, schema 5.5: <FE.Name value="..."/>) is read into the same attribute maps as "FE.Name" beside the
// <ud n="cas"> ones ("Name"); Skate 3's own files have none.
CasDb parse_cas_db(std::string_view xml);
std::string cas_model_path(const CasDbModel&);  // data/content/createacharacter/model/cas_db/<slot>/0x<arena>.rx2 (or <path_dir>/...)
std::string cas_texture_path(std::uint64_t id); // data/content/createacharacter/texture/0x<id>.rx2

// ------------------------------------------------------------------ geometry (cas_part_geometry.cpp)
// One part model read from its RX2 exactly as the old pipeline exported it (rx2_skeleton.parse_rx2, retail_character
// SkeletonSet.renderable_meshes + decode_dense_morphs, glb_to_skater.py --skinned-character --native-frames): one material
// named "Retail_<slot>" (albedo 0, no textures), vertices in the S3SKTR06 layout (position, authored tangent in `normal`,
// uv, the secondary UV stream in `lightmap_uv`, binormal in decal_uv + tangent_frame), and a skin over this part's own RX2
// bones (names as the RX2 gives them, parents, inverse bind pose).
struct CasMorphTarget {
    std::string name;                               // as the RX2 names it (fat*, thin*, local_*, global_*)
    std::vector<std::array<float, 3>> position;     // per vertex, added to the exported position times its weight
};
struct CasPartGeometry {
    std::string slot;
    SkaterModel model;
    std::vector<CasMorphTarget> morphs;
    std::string shader_variant;                     // the RX2's "character.<variant>" (VLT material_character key)
    // ==== cloth / hair ==== (skate3/assets/ropa.hpp) what TU3's ROPA takes from the part model: its id (RW4 0x00EB000D +0x80,
    // the r2b key), each vertex's particle (the short4 position's w, ClothInit 0x827829B8) and authored normal (the 11:11:10 normal
    // element the skinning job skins for the drivers; empty when the model has none).
    std::uint64_t model_key = 0;
    std::vector<std::int16_t> coord_index;
    std::vector<std::array<float, 3>> authored_normal;
    // ==== foreign cosmetics ==== the raw vertex buffer section this mesh descriptor draws (its file offset). Descriptors
    // that share a key draw ONE geometry split into several draw calls (Skate 1's bone-palette limit: dem_bones' Torso
    // carries 68 joints over palettes of 60 + 12), and a recipe's material instances map to the distinct buffers, not to
    // the descriptors (probe 2026-12-22: all 184 Skate 1 marquee components have exactly as many instances as distinct
    // vertex buffers). 0 when the buffer was not resolved.
    std::uint64_t vertex_buffer_key = 0;
    bool ropa() const { return shader_variant.size() > 5 && shader_variant.ends_with("_ropa"); } // a *_ropa material_character
};
// hair_uv2: a Hair part must carry TEXCOORD_1 (the CAS hair's secondary UVs, glb_to_skater); a marquee character's "Hair" slot may
// be anything (the Deerman's head has none: it gets zero secondary UVs like every other slot without the stream).
// ==== classic worlds ==== mesh_index: read that one of the part's meshes (a Skate 1 car body is two), without morphs; unset: the part
// must have exactly one. normals_only: a mesh with normals but no tangent frame (Hall of Meat's bones) gets one made from them, for
// normals alone (T x B = the normal, no use for a normal map); unset: such a mesh is an error. cas_part_mesh_count: how many it has (0 when it cannot be read).
CasPartGeometry read_cas_part_geometry(std::span<const std::uint8_t> rx2, std::string_view slot, bool hair_uv2 = true,
                                       std::optional<std::size_t> mesh_index = std::nullopt, bool normals_only = false);
std::size_t cas_part_mesh_count(std::span<const std::uint8_t> rx2);

// ==== online ==== what a Skate 2 game's skinning tables take from a part model (its pegasus::tRModelData, as the Rust port's
// render.rs RenderModelData::parse reads it): the bone names and inverse bind matrices as stored (row vectors), the model's packed
// skin matrix count (+48, m_iTotalNumBones) and its bounding box (+0 min, +16 max). Throws on a file that is not a part model.
struct Rx2ModelSkin {
    std::vector<std::string> bones;
    std::vector<std::array<float, 16>> inverse_bind;
    std::uint16_t total_bone_count = 0;
    std::array<float, 3> minimum{}, maximum{};
};
Rx2ModelSkin read_rx2_model_skin(std::span<const std::uint8_t> rx2);

// The record's morph values (Record::morphs by cac_morph_params name, fat / thin from Body Shape) and the weight a target gets
// (retail_character.morph_weight; HOST: TU3's own CASMorph blend is not traced).
struct CasMorphValues {
    float fat = 0.f, thin = 0.f;
    std::unordered_map<std::string, float> targets; // local_* names
};
float cas_morph_weight(std::string_view target, const CasMorphValues&);

// The skater from its parts (board slots excluded, as glb_to_skater skips Retail_Skate*): parts concatenated in the given
// order with their material ids renumbered, joints merged by upper-case name (first appearance keeps its parent and inverse
// bind), morph targets applied to the positions. ==== cloth / hair ==== `ropa_material` (optional, one per part): nonzero when the
// part's chosen material is a *_ropa effect (TU3 InitCloth 0x82781DE0 tests the part's material, and every cloth model also has
// plain cac_cloth / cac_hair materials); empty: the model's own character.<variant> (ropa()). Those parts are listed in
// SkaterModel::cloth, in part order. `joint_order` (optional): an existing joint table to keep, new joints are
// appended after it, so a live skater's joint indices never move.
SkaterModel compose_cas_skater(std::span<const CasPartGeometry* const> parts, const CasMorphValues&,
                               std::span<const std::string> joint_order = {}, std::span<const std::uint8_t> ropa_material = {});
// The composed skater's positions for new morph values (same parts, same order): what compose_cas_skater would give.
void apply_cas_morphs(SkaterModel& composed, std::span<const CasPartGeometry* const> parts, const CasMorphValues&);
// S3SKTR06 writer (the format load_skater_model reads), for the player's skater outside the set.
void save_skater_model(const SkaterModel&, const std::filesystem::path&);

// ------------------------------------------------------------------ materials (cas_part_material.cpp)
// A material's texture decoded from its RX2 (createacharacter texture arenas), RGBA8 top-down, as the old pipeline's
// extract_default_skater.decode_texture wrote it.
SkateTexture decode_cas_texture(std::span<const std::uint8_t> rx2, std::string name = {});

// What the native bank builder needs that does not come from the part (tools/generate_character_shader.py make_bank inputs:
// the translated program bindings, g_charattributes / SH / sun / fog, VLT material_character effect + m_params).
struct CasBankContext;
struct CasBankContextDeleter { void operator()(CasBankContext*) const; };
using CasBankContextPtr = std::unique_ptr<CasBankContext, CasBankContextDeleter>;
// game_data: the raw game's data folder (db.big etc.); repo_private: the checkout's private/ folder (program metadata).
CasBankContextPtr load_cas_bank_context(const std::filesystem::path& game_data, const std::filesystem::path& repo_private);

// A stamp on this part (CAS graphic / tattoo): the stamp material's decal texture, its placement {Rotate, Scale, TranslateX,
// TranslateY} and its zone (tools/cas/cas_build.py custom_graphic; FrameParams::cas_graphics).
struct CasStamp {
    SkateTexture decal;
    std::array<float, 4> placement{};
    int zone = 0;
    bool local_png = false;
};
// Square PNG canvases use equal scaling on both axes. The twofold V multiplier
// is part of the retail transform for the built-in stamp sheets.
inline constexpr float cas_stamp_v_gain(bool local_png) { return local_png ? 1.f : 2.f; }
// The stamp's i_customGraphic rows: (U, V) on its sheet = (m0 u + m1 v + m2, m3 u + m4 v + m5) for the part's second UV (u, v).
std::array<double, 6> cas_stamp_map(const CasStamp&);
// ==== tattoos ==== (HOST, user 2026-12-03: "allow multi tattoo") a part's other tattoos (all but its zone's own, which the program
// draws through the bank's stamp words and the adjust screens move live) on pictures of its stamp chart: the second-UV square, row
// v * height as the shader samples it, each tattoo through its own placement map (cas_stamp_map). The size follows the sharpest tattoo
// (its sheet's texels across the chart), 256..2048.
// ink: cacstamp_skin multiplies the skin by lerp(1, decal.rgb, decal.a) (research/CREATE_A_SKATER.md "Stamps"): the product of every
//      tattoo's lerp(1, rgb, a), opaque, white where none is. map.frag's i_decal fetch (s3_decal_grad) multiplies the zone's own by it.
// colour: the player's own pictures among them (local_png) over one another, straight alpha: map.frag lays their colours over the lit
//      result at its brightness, as it does for the zone's own picture (bank word 13). Empty without such a picture.
struct CasTattooChart { SkateTexture ink, colour; };
CasTattooChart cas_tattoo_chart(std::span<const CasStamp> tattoos);
// ==== tattoos ==== native bank words 15 / 19: the part's tattoo ink / colour chart (material map kinds 16 / 17), 0 for none
// (attach_material_maps).
inline constexpr std::uint32_t native_bank_tattoo_word = 15, native_bank_tattoo_colour_word = 19;
struct CasPartMaterialInput {
    std::string slot;
    std::string shader_variant;                                    // CasPartGeometry::shader_variant
    std::vector<std::pair<std::string, SkateTexture>> textures;    // decoded, by cas_db channel
    std::optional<std::array<std::array<float, 3>, 2>> tint;       // CorrectColours base / highlight RGB, none = white
    // ==== hex colours ==== (HOST) the tint's base multiplies the whole item (bank word 14, native_bank_tint_word) instead of the
    // program's i_modulateColor1 / 2 (which stay white): a part without a colour mask of its own (a pack item, a retail part that
    // is not IsColourizable)
    bool whole_tint = false;
    std::optional<CasStamp> stamp;
    // ==== face hair ==== (HOST, face_hair.hpp) cac_face's i_decal: laid over the tinted diffuse by its alpha, in linear RGB (i_params.z on)
    std::optional<SkateTexture> face_overlay;
    std::vector<CasStamp> tattoos; // ==== tattoos ==== (HOST) the part's other tattoos: its tattoo chart (cas_tattoo_chart, map kind 16)
};
// ==== hex colours ==== (HOST) the bank words a tint sets on a part of this shader variant: i_modulateColor1 / 2 (the tint, or white
// for none or a whole tint) and the whole-item tint word (0 unless whole). What build_cas_part_material writes for them, so the
// shown skater can be recoloured in place (CasLiveSkater::retinted). Empty when the variant or its program is unknown.
std::vector<std::pair<std::uint32_t, std::uint32_t>> cas_part_tint_words(std::string_view shader_variant,
    const std::optional<std::array<std::array<float, 3>, 2>>& tint, bool whole_tint, const CasBankContext& ctx);
// The approximate path's base colour times a tint's base (glb_to_skater's baseColorFactor bake, as build_cas_part_material does).
void tint_cas_albedo(SkateTexture& albedo, const std::array<float, 3>& base);
// The part's material maps keyed "Retail_<slot>" as tools/cas/cas_build.py part_profiles wrote them (kind 4 native bank,
// 5..8 diffuse / normal / specular / alpha, 9 decal (stamp sheet or blank), 10 decal2 (blank)), and the albedo texture the
// approximate path samples. Throws when the part's program / inputs cannot be built (caller falls back).
// ==== online ==== the maps (of "normal", "specular", "alpha") the part's program samples that `in` does not bind:
// build_cas_part_material throws for one. Empty when the variant or its program is unknown.
std::vector<std::string> cas_part_missing_channels(const CasPartMaterialInput& in, const CasBankContext& ctx);
struct CasPartMaterial {
    std::vector<MaterialMap> maps;
    SkateTexture albedo;
};
CasPartMaterial build_cas_part_material(const CasPartMaterialInput&, const CasBankContext&);
// S3MATX01 writer (the format load_material_maps reads).
void save_material_maps(std::span<const MaterialMap>, const std::filesystem::path&);

} // namespace skate3::assets
