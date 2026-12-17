// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== Custom Cosmetics (HOST, Community Edition) ==== your own textures on the game's clothes and boards, as new items in Edit
// Skater. A cosmetics pack is a folder (local/cosmetics/<pack>/, which the launcher fills from its installed `cosmetics_texture`
// .sce mods, or a folder put there by hand) holding an info.json and its images:
//
//   { "id": "my_decks", "name": "My Decks", "version": "1.0.0", "type": "cosmetics_texture",
//     "cosmetic_data": [ { "image_file": "deck.png", "model": "skateboard", "name": "Skull Deck",
//                          "cosmetic_category": "skateboard", "thumbnail": "deck_thumb.png" } ] }
//
// Each entry is one item. `model` is the game's model the image goes on: an alias (custom_cosmetic_aliases(), e.g. "skateboard"
// = the stock deck, "longsleeve_male", "hoodie_female", "cap_male"), a cas_db model name ("windbreaker_closed_male"), or its
// 64-bit model id ("0x9ca4448c26d404ce"). The item is that model with the image as its diffuse texture; everything else (the
// normal / specular maps, the shader, the fit) comes from one of the model's own retail variants (`material`: an id to pick
// which, else the first one the shop lists, preferring a plain colour one). `cosmetic_category` (also spelled
// `comsetic_category`, the launcher example's original spelling) is optional: it only checks the model is that kind of item.
// Images and thumbnails are PNG or JPEG files under the pack's mod/ folder (or the pack folder itself).
//
// ==== meshes ==== (HOST, user 2026-11-29: "were gonna add new clothing today like skirts and a different style of shirt") an
// item may bring its own shape: "mesh_file": a glTF binary (.glb, Blender's glTF export) skinned to the game's skeleton (bones by
// the game's joint names; tools/blender/cosmetic_garments.py models against your game's body). `model` is then the base the
// garment stands in for: its slot, gender, menu and the arms / legs Edit Skater wears with it (a skirt on short shorts shows
// the legs from the thigh; a crop top on the short tank top shows the tummy). The mesh is drawn with the PBR shading (the
// image as its base colour; the retail maps belong to the retail model's layout), takes the base model's body-shape morphs from
// its nearest base vertex, and a top shows the body's skin wherever it does not cover the torso (build_custom_cosmetic_skin):
// the game's bare torso, or the item's "skin_mesh_file" (a torso mesh UV-mapped on the game's torso texture, which the game draws
// in the skater's own skin tone with the bra taken off). "base_under": true draws the base model's own shape too, under the mesh
// and in the item's colour (a skirt on retro_shorts_female wears the game's short shorts under it); "base_under_material" picks
// which of the base model's variants (default: the item's base variant).
//
// ==== mesh wear styles ==== (HOST, user 2026-11-29: "crop top is done have it has a option on the normal shirt as, it uses the
// same uv as") an entry with "wear_style": true and a "mesh_file" is not an item of its own: it is another wear style of `model`,
// for every one of that model's variants (each drawn with its own retail textures and the game's shading, since the mesh keeps the
// model's UV layout) and every pack item made on it. It becomes a new model (id 0xCE5E..., a copy of `model` listing the same
// variants) in each variant's wear-style group, so Edit Clothing's wear style row offers it beside the game's own styles of that
// item. A vertex without weights takes its nearest base vertex's (the model's own skin, so it moves as the model does); its normal
// map frames come from the base vertex at its UV. "skin_mesh_file" works as for an item. No "image_file" (ignored if given).
//
// How it joins the game: apply_custom_cosmetics adds each item's material to the cas_db (a copy of the retail variant with the
// diffuse swapped for a texture id of its own), add_custom_cosmetic_parts adds an Edit Skater part for it (a copy of that
// variant's part: same slot, gender, menu and fit; its own name, thumbnail and wear-style group, never tinted, never locked).
// The ids are stable (FNV-1a of pack id + item) and marked (top 16 bits 0xCE5C material, 0xCE5D texture), so a saved skater
// wearing one finds it again; without the pack the slot takes its default part (CasSession::ensure_loaded).
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/full_character.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

struct CasDb;
namespace cac { class PartDb; }

// ==== PBR maps ==== an item's own surface maps, the files a PBR texture set comes with (Substance / Blender / Unreal exports):
// "normal_file" / "roughness_file" / "metallic_file" / "ao_file" / "emissive_file" in info.json, else found beside the image by
// name: <base>_normal (also _normal_dx, _nrm; _normal_gl / _normal_ogl: OpenGL green), _roughness (_rough), _metallic (_metalness,
// _metal), _ao (_occlusion, _ambientocclusion), _emissive (_emission), where <base> is the image's name without a colour suffix
// (_basecolor, _base_color, _albedo, _diffuse, _color, _col). Normal maps are DirectX style (green = down) unless
// "normal_format": "opengl" or an _gl name says otherwise. Any map present (or "shading": "pbr") draws the item with the host
// PBR shading instead of the retail character program; "shading": "game" keeps the retail program with the image as its diffuse.
struct CustomCosmeticMaps {
    std::filesystem::path normal, roughness, metallic, ao, emissive;
    bool normal_opengl = false;
    bool any() const { return !normal.empty() || !roughness.empty() || !metallic.empty() || !ao.empty() || !emissive.empty(); }
};
struct CustomCosmeticItem {
    std::string name, model, material, category, key; // as written (key: the item's "id", else its image_file)
    std::filesystem::path image, thumbnail;           // resolved files (thumbnail: the item's own, else a one-item pack's thumb.png;
                                                      // empty: the image is the thumbnail)
    std::filesystem::path mesh;                       // ==== meshes ==== "mesh_file" (empty: the base model's own shape)
    std::filesystem::path skin_mesh;                  // "skin_mesh_file": a top's own torso skin (empty: the game's bare torso)
    float cloth = 0.f;                                // "cloth": the mesh sways (its hem up to this far, metres; 0 rigid)
    bool base_under = false;                          // "base_under": the base model's own shape drawn too, under the mesh
    std::string base_under_material;                  // "base_under_material": its variant (empty: the item's base variant)
    CustomCosmeticMaps maps;
    bool pbr = false;                                 // drawn with the host PBR shading (maps present, or "shading": "pbr")
    bool wear_style = false;                          // ==== mesh wear styles ==== "wear_style": the mesh is a style of `model`
    // ==== props ==== (HOST, user 2026-12-04: "got alot of props added, make these work" - headphones, earbuds, a wallet chain,
    // gloves, piercings) an item with its own mesh may go in another Edit Skater list than its model's: "slot" (a list word or slot
    // name: props / Equipment, belt / Belt, piercing / Piercings, wrist / WristItem, ring / Accessory, necklace / Jewellery, glasses /
    // Glasses), the model then only its skeleton, body shape and gender (the list has no model of the game to stand on: Skate 3 has
    // no belts or piercings, the props are marquee characters'); "location" a piercing's place (ear_left ... lip: its row under
    // Piercings); "style_of" the "id" of another entry of the pack this one is a wear style of (user: variants as "One item, wear
    // styles": one grid entry, Edit Clothing's wear style row switches); "rope": its cloth moves as a chain or a wire (each point its own
    // particle, the pieces held together; see attach_custom_cosmetic_cloth)
    std::string slot, location, style_of;
    bool rope = false;
    bool over_clothes = false; // ==== props ==== "over_clothes": drawn over the worn top and trousers (drape_custom_cosmetic_over)
};
// ==== props ==== the cas_db slot a "slot" word names among the lists an item may move to ("" when it names none of them)
std::string custom_cosmetic_target_slot(std::string_view word);
// ==== props ==== a piercing's "location" is one of these (Edit Skater's rows under Piercings)
bool custom_cosmetic_piercing_location(std::string_view location);
// The maps found beside `image` by name (the rules above), for a pack whose info.json names none.
CustomCosmeticMaps find_custom_cosmetic_maps(const std::filesystem::path& image);
struct CustomCosmeticPack {
    std::string id, name, version, author;
    std::filesystem::path root;
    std::vector<CustomCosmeticItem> items;
    std::vector<FullCharacterEntry> characters; // ==== full characters ==== its "character": true entries (full_character.hpp)
};
// One info.json (root: its folder). Throws std::runtime_error naming the problem (not JSON, not a cosmetics_texture pack, no
// items, a missing image ...). A bad entry fails the whole pack, so a pack never half loads.
CustomCosmeticPack parse_custom_cosmetic_pack(std::string_view info_json, const std::filesystem::path& root);
// Every pack folder under `dir` (sorted by folder name); a pack that fails is left out and its reason added to `log`.
std::vector<CustomCosmeticPack> read_custom_cosmetic_packs(const std::filesystem::path& dir, std::vector<std::string>* log = nullptr);

// The model aliases: a name, its cas_db slot and the retail model names it stands for (the first one the game data has wins).
struct CustomCosmeticAlias {
    std::string_view alias, slot, description;
    std::span<const std::string_view> models;
};
std::span<const CustomCosmeticAlias> custom_cosmetic_aliases();
// `category` -> the cas_db slots it allows (empty: unknown category).
std::vector<std::string_view> custom_cosmetic_category_slots(std::string_view category);

// An item resolved against the game's part data.
struct CustomCosmetic {
    std::string pack, pack_name, name, slot; // slot: cas_db slot name (SkateBoard, OuterTorso, ...)
    std::filesystem::path image, thumbnail;
    std::uint64_t model = 0, base_material = 0, material = 0, texture = 0;
    std::string model_name;                  // the cas_db model name
    CustomCosmeticMaps maps;
    bool pbr = false;
    std::filesystem::path mesh; // ==== meshes ==== the item's own shape (a .glb), empty: the base model's
    std::filesystem::path skin_mesh; // the torso skin it shows where it leaves the body bare (a .glb), empty: the game's bare torso
    // ==== meshes ==== (HOST, user 2026-11-29: "could you add the short shorts that skate 3 already has otherwise lowcam is just
    // getting flashed") the retail variant of the base model drawn under the mesh, in the item's colour (0: none): a skirt over the
    // game's short shorts, which also cover the hips between the torso and the thigh-down legs
    std::uint64_t under_material = 0;
    float cloth = 0.f; // ==== cloth ==== its mesh's sway (metres at the hem; 0: rigid)
    // ==== wear styles ==== (HOST) the base variant's wear-style group on other models (a tee's hems, rolled-cuff jeans, a cap
    // worn backwards): each the same image on that model's variant of the group, Edit Clothing's styles of this item
    struct Style { std::uint64_t model = 0, base_material = 0, material = 0; std::string model_name; };
    std::vector<Style> styles;
    // ==== props ==== (HOST) `slot` is the list's ("slot", else the model's); a piercing's place; the item a "style_of" entry is a wear
    // style of (its material id; 0: an item of its own); the entry's id; its cloth moves as a rope
    std::string location, key;
    std::uint64_t style_parent = 0;
    bool rope = false, over_clothes = false;
};
// ==== mesh wear styles ==== a pack's "wear_style" entry resolved: the new model (a copy of the base model in the cas_db, the same
// variants listed) whose parts are the base model's parts in their own wear-style groups, drawn with the pack's mesh.
struct CustomCosmeticModel {
    std::string pack, name, slot;          // name: the entry's name (logs)
    std::uint64_t model = 0, base_model = 0;
    std::string model_name, base_name;     // cas_db names: "<base>__<entry id>", the base model's
    std::filesystem::path mesh, skin_mesh; // the .glb shape; a top's own torso skin (empty: the game's bare torso)
    std::size_t variants = 0;              // the base model's variants it lists
    float cloth = 0.f;                     // ==== cloth ==== its mesh's sway (metres at the hem; 0: rigid)
    std::string key;                       // ==== online ==== the entry's id (its model id is made of pack id, key and base model)
};

// The packs folder: off (empty) until the game turns it on (main.cpp: local/cosmetics), so tools and tests that open the CAS
// data see the retail data only.
void set_custom_cosmetics_dir(std::filesystem::path dir);
std::filesystem::path custom_cosmetics_dir();

// Reads the packs (custom_cosmetics_dir) and adds every item that resolves to `db` (apply: materials; then, once the part table
// is loaded, the parts). Items that do not resolve are logged (CUSTOM_COSMETICS ...) and skipped. Returns how many were added.
// Calling it again replaces the registry (a new db).
std::size_t apply_custom_cosmetics(CasDb& db);
// The same from given packs (tests).
std::size_t apply_custom_cosmetics(CasDb& db, std::span<const CustomCosmeticPack> packs, std::vector<std::string>* log = nullptr);
// The registered items as Edit Skater parts (after PartDb::load_recipe). Returns how many were added.
std::size_t add_custom_cosmetic_parts(cac::PartDb& parts);
// ==== online ==== (HOST, user 2026-12-04: custom items between players, research/ONLINE.md "Custom items between players") items another
// player wears that this game has no pack for, received and written out as packs of one item (tools/deck_viewer/online_items.hpp):
// added to `db` (the caller's copy of the CAS database, used for that player's skater only) and to a registry of their own that the
// lookups below read after this game's own. Never in Edit Skater's lists (add_custom_cosmetic_parts reads this game's packs only),
// never replacing one of this game's items (an id already in `db` is skipped). Kept for the process: nothing is removed, so a
// pointer the lookups gave stays good.
std::size_t apply_streamed_custom_cosmetics(CasDb& db, std::span<const CustomCosmeticPack> packs, std::vector<std::string>* log = nullptr);
std::span<const CustomCosmetic> custom_cosmetics();

constexpr std::uint64_t custom_cosmetic_material_tag = 0xCE5Cull << 48, custom_cosmetic_texture_tag = 0xCE5Dull << 48;
constexpr bool is_custom_cosmetic_material(std::uint64_t id) { return (id >> 48) == 0xCE5Cu; }
constexpr bool is_custom_cosmetic_texture(std::uint64_t id) { return (id >> 48) == 0xCE5Du; }
// The material id of pack `pack`'s item `key` (its "id", else its image_file) on model `model`: what a saved skater wearing it holds.
std::uint64_t custom_cosmetic_material_id(std::string_view pack, std::string_view key, std::uint64_t model);
const CustomCosmetic* custom_cosmetic_by_material(std::uint64_t material);
const CustomCosmetic* custom_cosmetic_by_material(std::string_view material_hex); // a Part::material
// ==== mesh wear styles ==== model ids marked 0xCE5E (FNV-1a of pack id + entry + base model)
constexpr std::uint64_t custom_cosmetic_model_tag = 0xCE5Eull << 48;
constexpr bool is_custom_cosmetic_model(std::uint64_t id) { return (id >> 48) == 0xCE5Eu; }
const CustomCosmeticModel* custom_cosmetic_model(std::uint64_t model);
const CustomCosmeticModel* custom_cosmetic_model(std::string_view model_hex); // a Part::model
std::span<const CustomCosmeticModel> custom_cosmetic_models();
// The shape a part is drawn with when it is not its model's own (an item's "mesh_file", a mesh wear style's model): the .glb and
// the torso skin a top shows; nothing for a part with the game's shape.
struct CustomCosmeticShape {
    std::filesystem::path mesh, skin_mesh;
    std::string name;
    float cloth = 0.f;          // ==== cloth ==== the sway at the hem (metres), 0: rigid
    std::uint64_t cloth_key = 0; // its effect's key (ropa::host_cloth_key_tag | the item's / style model's low 48 bits)
    bool rope = false;           // ==== props ==== its cloth is a chain or a wire (attach_custom_cosmetic_cloth's rope)
    bool over_clothes = false;   // ==== props ==== moved out over the worn top and trousers (drape_custom_cosmetic_over)
};
std::optional<CustomCosmeticShape> custom_cosmetic_shape(std::uint64_t model, std::uint64_t material);
// The item's image as the part's diffuse texture (RGBA8, top-down; scaled to powers of two, at most 2048 a side). nullopt when
// the id is not a registered item's texture or its file cannot be read.
std::optional<SkateTexture> load_custom_cosmetic_texture(std::uint64_t texture);
const CustomCosmetic* custom_cosmetic_by_texture(std::uint64_t texture);
// The game's own shading (an item without PBR maps) reads its diffuse map's alpha as gloss: retail decks and clothes keep it low
// (about 16..32 of 255) with the surface's detail in it (grip grain, bolt holes, wear, fabric folds), never their graphic. A pack
// image's alpha is not that (an image without alpha reads 255: full gloss), so the item takes the alpha of the retail variant it is
// built on (`retail_diffuse`), resampled (bilinear) to the image's size; its colour stays the image's.
void copy_custom_cosmetic_gloss(SkateTexture& image, const SkateTexture& retail_diffuse);
// ==== cached builds ==== a built skater (<stem>.s3skater) with custom items keeps <stem>.cosmetics.txt beside it: per item its
// base variant, its shading and its files' sizes and times, under the version of the rules that build an item. A pack that changes
// (a new image, a map added, the pack removed) or new rules make that build out of date, so its cache rebuilds it.
// `materials`: the build's part materials and models (other ids than pack items' and mesh wear styles' are left out). save_...: writes the stamp, or removes it when the build has
// no custom item. ..._current: the stamp still matches; without one, true unless <stem>.profile.txt (the text the skater was built
// from) names a custom item (built before the stamps).
std::string custom_cosmetics_build_stamp(std::span<const std::uint64_t> materials);
void save_custom_cosmetics_build_stamp(const std::filesystem::path& skater, std::span<const std::uint64_t> materials);
bool custom_cosmetics_build_current(const std::filesystem::path& skater);
// Edit Skater thumbnails: the part's thumbnail name ("cosmetic-<material hex>"), and its picture fitted in w x h.
inline constexpr std::string_view custom_cosmetic_thumbnail_prefix = "cosmetic-";
bool is_custom_cosmetic_thumbnail(std::string_view name);
std::optional<SkateTexture> load_custom_cosmetic_thumbnail(std::string_view name, std::uint32_t width, std::uint32_t height);

// ==== PBR maps ==== the material maps of a PBR item (its `pbr`), for the part "Retail_<slot>": kind 11 the PBR strip (magic,
// flags, the emissive map's id and its own, patched by attach_material_maps; the emissive strength), 12 the base colour, 13 the
// normal map (when it has one), 14 occlusion / roughness / metallic packed in R / G / B at the base colour's size (a missing map:
// occlusion 1, roughness 0.8, metallic 0; a map's red channel is its value), 15 the emissive map (when it has one). `albedo` is
// the base colour too. Every image is scaled to powers of two of at most 2048 a side. Throws when the base colour cannot be read;
// a map that cannot be read is left out (logged).
struct CasPartMaterial;
CasPartMaterial build_custom_cosmetic_pbr_material(const CustomCosmetic& item, std::string_view slot);
// ==== meshes ==== the part geometry of an item with its own mesh (CustomCosmetic::mesh): the .glb's triangles in the game's model
// space (glTF's y up is the game's), one material "Retail_<slot>" with native frames from its normals and UVs (the game's v runs
// down the image, as glTF's), wound as `base` is; its skin by joint name with the game's inverse binds (the base model's, else
// the first of `bones` that has the joint; a vertex with none takes its nearest base vertex's), and the base model's morph targets
// (body shape) carried to each vertex from its nearest base vertex. Throws std::runtime_error naming the problem.
struct CasPartGeometry;
// ==== online ==== a pack mesh as build_custom_cosmetic_geometry reads it, before it meets the game's joints: the triangles of every
// primitive of the first skinned mesh node (else the first mesh node, placed by its nodes), their normals (smooth ones from the faces
// when a primitive had none), each vertex's skin joints as indices into `joints` (-1: none) with their weights. Throws.
struct CustomCosmeticMesh {
    std::vector<std::array<float, 3>> positions, normals;
    std::vector<std::array<float, 2>> uvs;
    std::vector<std::string> joints;              // the skin's joints by name (empty: not skinned)
    std::vector<std::array<int, 4>> joint_index;  // per vertex
    std::vector<std::array<float, 4>> weights;    // per vertex
    std::vector<std::uint32_t> indices;
    bool has_normals = true;                      // every primitive had its own
};
CustomCosmeticMesh read_custom_cosmetic_mesh(const std::filesystem::path& mesh_file);
CasPartGeometry build_custom_cosmetic_geometry(const CustomCosmetic& item, const CasPartGeometry& base,
                                               std::span<const CasPartGeometry* const> bones);
// The same for any .glb (`what` names it in errors): a top's own torso skin (CustomCosmetic::skin_mesh) on the game's bare torso,
// a mesh wear style on its base model. base_frames (a mesh on the base's UV layout, drawn with the base's own maps): each vertex's
// normal-map frame follows the base vertex at its UV (the nearest within 3 cm of those within 0.004 in UV), so the retail normal
// map reads as on the base; a vertex with none keeps its frame from its own UVs. A mesh placed a little off its base (its same-UV
// vertices within a millimetre of the base's once scaled by under 5 % and shifted by under 3 cm) is put back on it first.
CasPartGeometry build_custom_cosmetic_geometry(const std::filesystem::path& mesh_file, const std::string& what, const CasPartGeometry& base,
                                               std::span<const CasPartGeometry* const> bones, bool base_frames = false);
// ==== cloth ==== (HOST, user 2026-11-29: "it also needs the wiggle physics the shirts have") the game's ROPA cloth for a pack's own
// mesh, which has no r2b: its points welded within 2 mm into particles (the inside layer moves with the outside), the mesh's edges
// kept at their length (stretching is pulled back, folding is free as in the game's own effects), each particle tethered to where
// the skeleton puts it within `sway` metres at the hem, less up the garment, and the top 3.5 cm fixed (a waistband, a neckline);
// registered in ropa::Store::process() under `key` and named on the geometry (model_key, coord_index, authored_normal) so
// compose_cas_skater gives it a cloth part when its material counts as cloth. False (nothing attached) past 32767 particles.
// ==== props ==== (HOST, user 2026-12-04: "for the chain and the headphone wires add stiff physics shi thats on the hair but like
// stiffer as its a chain and the wire") `rope`: a chain of links or a thin wire. Only points at the same place are one particle (a 1 mm
// wire's ring would be welded into one point, the wire gone), so every point keeps its place in its link or its wire's round, each
// edge at its length; and each piece (a link, a wire, a pod) is held to the pieces it touches by links between their nearest points
// within 4 mm, so the chain never comes apart. Its sway is small (2-3 cm: stiff), the top 3.5 cm fixed (the chain's belt loops, the
// pods in the ears).
bool attach_custom_cosmetic_cloth(CasPartGeometry& geometry, std::uint64_t key, float sway, bool rope = false);
// ==== props ==== (HOST, 2026-12-04: the earbud wire modelled on a bare chest went in under a T-shirt) an item's points that the worn
// `clothes` (the top, the trousers) cover moved out through them by `clearance`, along a ray out from the body's axis, the moves
// spread along the item (a wire bends over the collar) up to 6 cm above the highest covered point (what hangs from higher up, the
// pods in the ears, stays put) and a loose piece under 3 cm moved whole. Bind-pose geometry; returns how many
// points moved (its skin, morphs and frames stay: a cloth effect is attached after).
std::size_t drape_custom_cosmetic_over(CasPartGeometry& item, std::span<const CasPartGeometry* const> clothes, float clearance = 0.004f);
// ==== props ==== the lowest and highest y of a pack mesh's points (the game's space; nullopt: not readable)
std::optional<std::array<float, 2>> custom_cosmetic_mesh_heights(const std::filesystem::path& mesh_file);
// ==== meshes ==== the body's skin a top with its own shape leaves bare (an off-shoulder neckline, a cropped hem): the triangles of
// `bare` (the bare torso in the skater's skin tone) that `garment` or another part does not cover (a ray out along the skin's
// normal meets it within 1.5 cm, or the skin is out through one running along it by up to 1 cm; a garment's inside faces do not
// cover; other parts: the arms', the head's, the trousers', not hair, glasses or eyes), as the
// part "<slot>Skin" with one material "Retail_<slot>Skin" (bare's own skin, joints and body-shape targets).
CasPartGeometry build_custom_cosmetic_skin(const CasPartGeometry& bare, const CasPartGeometry& garment,
                                           std::span<const CasPartGeometry* const> others, std::string_view slot);
// ==== meshes ==== (HOST, user 2026-11-29, a line on the off-shoulder's bare shoulder: "its the fact the head is different mesh
// completly so no matter the weighting it will always differ, when switcing to that shirt have the shoulder edge actually be tied to
// the neck") that skin tied to the head where they meet. The head's lower edge and the bare torso share their points at rest, but
// each part moves on its own weights and body / face shapes, and in a pose they came 4-5 mm apart: a gap along the head's edge.
// Each point on the skin's own open edge within 2 mm of the head's open edge takes the head's there (the two edge points blended
// along it): its place, its weights (the head's joints added to the skin's table when missing), its shape targets (a target only the
// skin has does not move it, one only the head has is added) and its shading normal (the skin keeps its own tangent along its UVs).
// Open edges: edges with one face once the points are welded (UV seams are not edges). Returns how many points it tied.
std::size_t tie_custom_cosmetic_skin(CasPartGeometry& skin, const CasPartGeometry& head);
// ==== meshes ==== (HOST, 2026-11-29: specks of skin through the user's off-shoulder on the upper chest: the game's arm model, which
// comes with a tee, reaches across the front of the shoulder) a part of the body drawn with a top that has its own mesh (the arms),
// without its triangles the top covers: every corner and the centre under the top's outside (within 1.5 cm out along the part's
// face) or just out through it (within 1 cm, the top's face running along). Same slot and material; only the indices change.
// ==== foreign cosmetics ==== `over`: how far out the top may be and still cover (a Skate 2 / Skate 1 top: 5 cm, its loose sleeve hangs off
// the arm, and the arm under it came through it in the hanging pose)
CasPartGeometry trim_custom_cosmetic_covered(const CasPartGeometry& part, const CasPartGeometry& garment, float over = 0.015f);
// ==== meshes ==== an item's "base_under" shape (the base model as the part "<slot>Under") without its triangles that come within
// `reach` of the item's mesh (the corners or the centre): under a skirt the game's short shorts keep the seat and the leg openings
// a low camera sees, and lose the hips that the skirt hugs (in a pose and a body shape they would come out through it).
CasPartGeometry trim_custom_cosmetic_under(const CasPartGeometry& under, const CasPartGeometry& garment, float reach = 0.02f);
// That skin's textures (by cas_db channel) with what is painted on the bare torso taken off: the female one has a bra and the top
// of the briefs drawn on its skin. Texels well darker than the skin (under 70 % of the texture's median brightness) or well less warm (its grey /
// white outline, bow and straps: (red - blue) / red under half the skin's median), grown 4 texels,
// take the skin above and below them in their column, blended across; the normal and specular maps the same places. In memory only.
void clean_custom_cosmetic_skin(std::vector<std::pair<std::string, SkateTexture>>& textures);
// PNG / JPEG decode (WIC) of a whole image scaled to width x height (0 x 0: its own size, at most 4096 a side). RGBA8, top-down.
std::optional<SkateTexture> decode_image_file(const std::filesystem::path& path, std::uint32_t width = 0, std::uint32_t height = 0);
// ==== foreign cosmetics ==== the same of an image built into the exe: its RCDATA resource `name` (a resource script the build writes);
// nullopt when the exe has no such resource (a test, a tool) or it does not decode.
std::optional<SkateTexture> decode_image_resource(std::string_view name, std::uint32_t width = 0, std::uint32_t height = 0);
// Whether the exe has that RCDATA resource (nothing decoded).
bool has_image_resource(std::string_view name);
// The same from the bytes of a PNG / JPEG held in memory (art built into the game).
std::optional<SkateTexture> decode_image_memory(std::span<const unsigned char> bytes, std::uint32_t width = 0, std::uint32_t height = 0);
// PNG encode (WIC) of an RGBA8 top-down image (the cosmetics tool's templates). False when it cannot be written.
bool write_png_file(const std::filesystem::path& path, const SkateTexture& image);

} // namespace skate3::assets
