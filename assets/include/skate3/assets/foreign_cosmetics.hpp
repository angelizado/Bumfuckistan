// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== foreign cosmetics ==== (HOST, Community Edition; user 2026-11-30: "make it implement all of the skate 2 and skate 1 [cosmetics]")
// The clothes and wearables of the player's own Skate 2 and Skate 1, read at run time from their data folder / disc image
// (config.ini skate2_data / skate1_data, the same inputs as the worlds), offered in Edit Skater beside Skate 3's. Nothing is converted
// or copied: the part files are read from the other game's createacharacter.big when a skater is built.
//
// RECOVERED: Skate 2's data/content/createacharacter.big holds the SAME cas_db (data/content/recipe/createacharacter/cas_db_000.xml,
// schema 6.0, <ud n="cas"> attributes, models data/content/createacharacter/model/cas_db/<slot>/0x<arena>.rx2, textures
// .../texture/0x<id>.rx2, thumbnails in data/fe/cas.big under the same names as Skate 3's). Skate 1's holds big_cac.xml (schema 5.5,
// <ud n="FE"> attributes, models model/big_cac/<component>/..., material classes of its own, no thumbnails). Both are EA BIG archives
// (Skate2Big). A model's hashed id is the hash of its name, so a model both games have is the same id in both: the models merged
// into Skate 3's CasDb get the source's marker in their top 16 bits (foreign_model_id).
// PROVISIONAL: what a Skate 1 attribute means for Skate 3's lists (top types, arm / leg models) is read from its names; the body
// skin parts (arms, legs, heads) are never offered: Skate 3's own body is worn under another game's clothes.
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cosmetic_source.hpp"
#include "skate3/assets/skate2_data.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

// A model of another game as the merged CasDb names it: the original id with the source's marker (0x5332 Skate 2, 0x5331 Skate 1,
// ==== marquee items ==== 0x534D Skate 3's marquee characters) in its top 16 bits. The same-named model of each game stays its own model.
constexpr std::uint64_t foreign_model_id(CosmeticSource source, std::uint64_t original) {
    const std::uint64_t marker = source == CosmeticSource::skate1 ? 0x5331u : source == CosmeticSource::marquee ? 0x534Du : 0x5332u;
    return (original & 0x0000FFFFFFFFFFFFull) | (marker << 48);
}
// The source a merged model id belongs to (skate3 for any other id: a hashed Skate 3 id can look like a marker, 1 in 32768)
constexpr CosmeticSource foreign_model_source(std::uint64_t id) {
    const auto marker = id >> 48;
    return marker == 0x5332u ? CosmeticSource::skate2 : marker == 0x5331u ? CosmeticSource::skate1 : marker == 0x534Du ? CosmeticSource::marquee : CosmeticSource::skate3;
}

// A source as one bit of a set (online: the games a player's parts come from, the games a receiver lacks): 1 Skate 2, 2 Skate 1,
// 4 the marquee items (every player of this port has them; a Skate 2 game does not)
constexpr unsigned foreign_source_bit(CosmeticSource source) {
    return source == CosmeticSource::skate2 ? 1u : source == CosmeticSource::skate1 ? 2u : source == CosmeticSource::marquee ? 4u : 0u;
}

// One other game's character data, merged into the CasDb.
struct ForeignCas {
    CosmeticSource source = CosmeticSource::skate2;
    std::string game;                            // "Skate 2"
    std::filesystem::path path;                  // its createacharacter.big
    std::shared_ptr<const Skate2Big> big;        // read through this
    // ==== marquee items ==== Skate 3's own data/content/marquee.big (the marquee source): its parts are under data/content/marquee/model/
    // <recipe>/<slot>/ (the model's path_dir), its textures data/content/marquee/texture/ (CasSources::read looks there for a texture
    // Skate 3's createacharacter.big does not hold)
    std::shared_ptr<const BigArchive> archive;
    std::shared_ptr<const Skate2Big> thumbnails; // Skate 2's data/fe/cas.big (item pictures); none for Skate 1
    std::vector<std::uint64_t> models;           // the models offered as parts, merged ids, file order
    std::string summary;                         // one log line
};

// What a merge left out (for the log and the tests).
struct ForeignMergeStats {
    std::size_t models = 0, materials = 0;
    std::size_t body = 0;         // ==== body base ==== of `models`, the body skins (heads, arms, legs, eyes, bare torsos): never listed
    std::size_t other_slot = 0;   // a model of a slot Edit Skater does not offer from this game (belts of Skate 2 ...)
    std::size_t no_file = 0;      // a model whose part file Skate 3's data already holds under that path
    std::size_t colliding = 0;    // a material or texture id Skate 3's data already holds
};

// Normalises `from` (an other game's parsed cas_db) as `source` and merges the models it offers into `into`: Skate 1's FE attributes
// become the cas ones, a model gets its marked id, a colliding material id is skipped. `taken(path)` says whether a data path
// (lower case, '/') is already served by Skate 3's own archives. Returns the merged model ids in file order.
std::vector<std::uint64_t> merge_foreign_cas(CasDb& into, CasDb from, CosmeticSource source,
                                             const std::function<bool(const std::string&)>& taken, ForeignMergeStats* stats = nullptr);

// Skate 1's attributes in Skate 3's words (the part table's columns): applied by merge_foreign_cas to every Skate 1 model and material.
// Exposed for the tests.
std::string skate1_top_type(std::string_view model_name);               // tshirt / ls_tshirt / buttonshirt / hoody / jacket / sweater
std::string skate1_arm_type(std::string_view skin_model);               // "male_wrist_LOD" -> "wrist", "male_bicep_LOD" -> "bicept"
std::string skate1_leg_type(std::string_view skin_model, int pant_type);

// The data folders of the games (empty: look as the worlds do: SKATE2_DATA / SKATE1_DATA, then beside the game).
struct ForeignCasPaths { std::filesystem::path skate2_data, skate1_data; };
// Opens the character data of the configured Skate 2 / Skate 1 (a game that is not set up is left out; a failure is logged and the game
// left out) and merges it into `into`.
std::vector<ForeignCas> open_foreign_cas(CasDb& into, const std::function<bool(const std::string&)>& taken, const ForeignCasPaths& = {});

// The name an item shows when the game's text has none ("shoes_osiris_forte" + "shoes_osiris_forte_wh01_material" -> "Osiris Forte Wh01")
std::string foreign_item_name(std::string_view model, std::string_view variant);

// ==== marquee items ==== (HOST, user 2026-12-02: "add all of marquee from skate 3 too ... this will include rendering the photos for
// these, we will be adding the custom shi like the cigerettes and backpacks") What Skate 3's marquee characters wear, offered in Edit
// Skater beside its own items. RECOVERED: data/content/marquee.big holds one recipe per character, data/content/recipe/marquee/<name>.xml
// (the cas_db schema, no <ud> attributes), its parts data/content/marquee/model/<name>/<Slot>/0x<arena>.rx2 and textures data/content/
// marquee/texture/0x<id>.rx2 (a texture Skate 3's createacharacter.big holds too is the same file); a "<name>_prop" recipe is the same
// character holding a prop (the cutscene version). Every body skeleton binds as Skate 3's male (foreign_cosmetics_tests SKATE3_MARQUEE_
// SURVEY: body joints within 1 cm; the face rigs differ).
// Each wearable part is merged once (by its slot and diffuse texture: a pro's "_prop" recipe repeats his clothes, a prop is shared), in
// Skate 3's words: a "Torso" is an OuterTorso (its top type from its name, ArmModelRequired the Skate 3 arm cut whose top is nearest the
// character's own arm part, read from both archives), pants of a character with a Leg part are shorts (LegModelRequired likewise from
// the legs), hats ask for the hat hair, its rings (marquee "Jewellery") are Skate 3's rings (Accessory), a pendant a necklace (Jewellery),
// and every held / worn prop (cigarette, phone, cameras, pop can, coffee, water bottle, bullhorn, pen, bag, backpack, crowbar, bolt
// cutter, piercing) goes to the Equipment slot, Edit Skater's Props list. A part whose material Skate 3's part data already has is that
// item (a pro in stock jeans): left out. Body skins (heads, arms, legs, eyes, eye shadow), the skeleton character and the scene props of
// the z_ recipes are not offered. A part's model name becomes "<character>_<part>" (the picture's name; marquee_item_name its words).
// `read_skate3`: a file of Skate 3's own archives (the arm / leg cuts measured). Not set up (no marquee.big): nullopt, logged.
std::optional<ForeignCas> open_marquee_cas(CasDb& into, const std::filesystem::path& marquee_big,
                                           const std::function<std::optional<std::vector<std::uint8_t>>(const std::string&)>& read_skate3);
// "eric_koston_eric_koston_shirt" -> "Eric Koston Shirt", "cuz_can_popcan" -> "Cuz Pop Can", "ai_skater_03_shirt" -> "Skater 3 Shirt"
std::string marquee_item_name(std::string_view model_name);
// A marquee board's map laid out for Skate 3's deck. A marquee board is one mesh (deck, trucks, wheels) on one atlas (grip, graphic, ply,
// trucks, wheels); the skater's board is Skate 3's deck mesh (the map's top half the grip, the bottom half the graphic, a ply strip at the
// right), to which Edit Skater gives the picked deck's maps (the stock board's UVs read the atlas as a jumble). Each texel of `deck`
// (Skate 3's deck part) takes the atlas at the same spot of the marquee deck (`board`'s points on SKATEBOARD_ROOT): the same face (grip,
// graphic or edge, by the face's normal), the same place along and across the deck. `size`: the map's side.
SkateTexture marquee_deck_texture(const SkateTexture& atlas, const CasPartGeometry& board, const CasPartGeometry& deck, std::uint32_t size = 512);

// ==== thumbnails ==== An item's picture in the Edit Skater grid. The key is the part's thumbnail as the movie names it after
// "fe\cas\": "<skate2|skate1>/<material id, 16 hex>/<gender>/<slot>/<model>_<variant>" lower case ('/' for '\\'). Skate 2's is its own
// picture (data/fe/cas/<gender>/<slot>/<model>_<variant>.rx2 of data/fe/cas.big), Skate 1's (and a Skate 2 item without one) the item's
// diffuse map fitted into the square. `width` x `height`: the grid slot's size. nullopt when the key is not a foreign item's.
bool is_foreign_thumbnail(std::string_view key);
std::optional<SkateTexture> load_foreign_cosmetic_thumbnail(std::string_view key, std::uint32_t width, std::uint32_t height);

// ---- Skate 1's parts on Skate 3's skater (the live builder, tools/deck_viewer/cas_live_skater.hpp)
// Skate 1's hair and hats were made for Skate 1's head. Skate 3's skull is taller and wider at the crown (bind pose, the top 10 cm:
// Skate 3 x +-0.084, top y 1.758; Skate 1 x -0.078..0.076, top 1.744; the same depth: foreign_cosmetics_tests "INFO SIZE"), so Skate 3's
// head showed through the front of a Skate 1 cut as patches of forehead. The part's bind-pose positions are widened (x 1.09) and
// stretched up from the brow (y 1.60) so the top meets Skate 3's, the hairline staying where Skate 1 put it.
void fit_skate1_headwear(CasPartGeometry& geometry);
// ==== body base ==== the other way round: Skate 3's (and Skate 2's) hair and hats made for its skull, worn on a Skate 1 body's head
// (narrowed x 1 / 1.09, the crown brought down to Skate 1's 1.744 from the brow), so they sit on it instead of floating over it.
void fit_headwear_to_skate1(CasPartGeometry& geometry);
// ==== body base ==== Skate 1's body skins (head, arms, legs, bare torso) carry no targets Skate 3 drives: `part` takes every target of
// `reference` (Skate 3's counterpart: the head's face sliders, the skin's fat / thin), each point its closest reference point's offsets
// (barycentric), under the reference's own names (cas_morph_weight finds them). Returns how many targets were made.
std::size_t transfer_all_morphs(CasPartGeometry& part, const CasPartGeometry& reference);
// Skate 1's maps in Skate 3's terms (its character programs, renderer/shaders/map.frag): a normal map is read as .ag (x from alpha, y
// from green; Skate 1's is RGB with alpha 255), and a cloth's gloss is the diffuse alpha, squared (Skate 1's cloth leaves its diffuse
// alpha at 255 and keeps its gloss in the specular map's red: charactercloth.psh GetSpec1Mask / GetSpec2Mask). `normal` is repacked
// in place; `diffuse` gets `specular`'s red (sampled at its size) as its alpha, `gloss_scale` of it.
// Skate 2's and Skate 1's chests are flatter than Skate 3's (at the sternum, y 1.38 .. 1.42: Skate 3's tee z 0.090 / 0.085 / 0.078 just
// outside its head's neck flap 0.087 / 0.078 / 0.063 and its undershirt 0.094 / 0.084 / 0.074; Skate 2's tees 2-3 mm inside the flap,
// Skate 1's about 1 cm: "INFO CHEST"), so Skate 3's head flap and undershirt showed through their tops as flat skin / white patches.
// Every point of `top` inside `body`, or less than `margin` outside it, within `reach` of it, moves out along the top's own normal to
// `margin` (bind pose), smoothly (welded, a short spread). The body's pieces are wound consistently; each piece's outward sense is the
// one most of it agrees with. A piece whose nearest spot to a point is on its rim (an edge no other triangle shares) does not push that
// point: it is past the edge of that sheet (Skate 3's female undershirt is a front panel at the shoulder; behind its top rim the tops'
// shoulders read as inside it and came to a point). Returns how many points moved.
std::size_t push_outside(CasPartGeometry& top, const CasPartGeometry& body, float margin = 0.003f, float reach = 0.05f);
// A foreign top fitted over Skate 3's body (user 2026-12-01: the first fit, one push outside the undershirt at its fattest, "looks goofy":
// a normal skater's top ballooned; and the arms showed through sleeves: they were not part of the body). `body`: Skate 3's undershirt,
// the arm part the top asks for and a pair of its jeans, with their Body Shape targets. The top is kept `margin` outside them at the base
// shape and at each end of Body Shape (fat_* / thin_* at full weight), each on its own: the base becomes the top's shape and each end's
// difference a target of that end ("fat_fit", "thin_fit"), so between them it follows the body. A top with no body-shape targets
// (Skate 1's) takes the body's first (transfer_morphs, "fat_from_body" / "thin_from_body"). Returns the points moved per shape.
struct GarmentFit { std::size_t base = 0, fat = 0, thin = 0; bool transferred = false; };
GarmentFit fit_garment(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float margin = 0.003f, float reach = 0.05f);
// ==== marquee items ==== the same for a top of several layers in one mesh (a marquee jacket or flannel with the character's own tee
// inside it, a hoodie over a tee): fit_garment pushed each point out to the same 3 mm shell, the tee and the lining over it came to lie
// on one another and showed through each other (user 2026-12-02: Navarette's jacket lining through his tee as a grey print, "clipping
// top of the chest", "small clipping of undershirt"). The fit is made on a copy, and each point then moves by the moves of the points
// near it (a `bell`-wide falloff, normalised where moves crowd, fading where none are): a layer over a pushed one goes out with it.
// Its body-shape targets are the copy's. Returns fit_garment's counts.
GarmentFit fit_garment_layered(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float bell = 0.02f);
// ==== marquee items ==== a layer of a marquee top that its outer layer hides all but its edges (Ryan Gallant's tee inside his zipped
// hoodie showed only as a white strip under the hem and at the neck: user 2026-12-02 "doesnt need undershirt") is dropped: the map's
// islands (triangles sharing corners; the tee is sewn to the hoodie by position), each one's points looked at straight out from the body's axis (horizontally, from the middle
// of the top front to back): a piece with `hidden` of them or more under another piece within 8 cm loses its triangles. An open
// jacket's or flannel's tee shows down the front and stays. Returns the triangles dropped.
std::size_t drop_hidden_layers(CasPartGeometry& top, float hidden = 0.85f);
// A garment made for another game's body brought onto Skate 3's as it sat on its own, before fit_garment (user 2026-12-01: "females
// tshirts sit like high asf she look like she got shoulder pads"): the games' skeletons bind the same (foreign_cosmetics_tests "INFO
// BODY": every shared joint within 5 mm) but Skate 2's women are broader in the shoulder (its arms_female_wholetorso_female reaches
// 2.3 cm further out above y 1.40 than Skate 3's, its women's tees 2 cm higher at |x| 12 cm; the men's match), and pushed only outward
// a top kept those shoulders. `from` / `to`: each game's bare torso of the garment's gender (arms included; their points share no
// order, so they are matched by surface): each point of `from` moves to the nearest spot of `to` facing the same way within `match`,
// those moves smoothed over its neighbours; each garment point (welded) moves as the nearest spot of `from` under it does (barycentric),
// in full within 10 cm of it, fading to none at `reach`. Returns the vertices moved more than 1 mm, the largest and average move.
struct GarmentRetarget { std::size_t moved = 0; float largest = 0.f, average = 0.f; };
GarmentRetarget retarget_garment(CasPartGeometry& garment, const CasPartGeometry& from, const CasPartGeometry& to, float match = 0.06f, float reach = 0.25f);
// ==== marquee items ==== a marquee hat or cut made over its own character's head (every pro has his own) put on Skate 3's head `to`
// (user 2026-12-02: "stuff doesn't fit especially like hats": the skater's forehead came through the front of some caps, other caps'
// crowns sat inside his head under the hat hair). As fit_skate1_headwear, the whole part moves as one (moved point by point, by the
// surface under each, a cap's brim bent and crumpled where it passes over the brow): scaled by how the skulls' top 12 cm differ in
// width and depth (the height by their mean) and placed so the crowns meet. Then its points that cover the skull (over its top 10 cm,
// above the ears, within 3 cm of it: the front, sides and back as well as the crown; checked over the crown alone, the forehead and the
// hat hair still came through the front) are kept `room` outside it: each short point's push spread over the part by a 3 cm bell, a few
// rounds, until no more than one in ten is short (grown as one piece instead, three hats stood tall and wide: "these three look wrong").
// Skate 3's own caps leave 5 - 16 mm over the crown for the hat hair: foreign_cosmetics_tests INFO MARQUEE HATS; a cut: room 0, nothing
// of it inside the head. `to`: the head as worn (its face targets at the sliders' defaults). Returns the scales, the lift, the largest
// push and the room (10th centile of those points' distance outside) before and after (m).
struct HeadwearFit {
    float width = 1.f, depth = 1.f, lift = 0.f, largest = 0.f, room_before = 0.f, room_after = 0.f;
    std::array<float, 3> shift{}; // (moved as one piece first, 1 cm at most)
    float room_median = 0.f;      // (the median of the same: how far it stands off the skull as a whole)
    float shrink = 1.f;           // (stand_off)
};
// `stand_off` (> 0): a part standing off the skull more than that (its median over the same points) is shrunk evenly to it, then
// settled again (Skate 3's caps: median 1.5 cm; the trucker stood 2.3 cm off: "too big").
HeadwearFit fit_marquee_headwear(CasPartGeometry& part, const CasPartGeometry& from, const CasPartGeometry& to, float room, float stand_off = 0.f);
// ==== foreign cosmetics ==== (2026-12-08) a hat as one rigid piece on the head: every point skinned to the part's Head joint with its
// whole weight (its bind-pose shape kept). For Skate 2's trucker at 45 degrees right, skinned to Skate 2's whole head rig (HeadEnd, Face,
// the eye / brow / hair joints) that Skate 3's head does not match. Returns the points that hung on anything else (0: no Head joint, or
// none did).
std::size_t hat_rigid_on_head(CasPartGeometry& part);
// ==== marquee items ==== Mike's backpack (marquee.big mike_prop__bag_mike) on the skater as worn (user 2026-12-02: its strap stood off
// her chest; "do the strap too"). Its strap (one loop round the left shoulder, the pieces weighted to a shoulder / clavicle joint) was
// made round Mike's own top: a median 6.8 cm off Skate 3's male undershirt, the bag 6 cm behind its back (foreign_cosmetics_tests INFO
// MARQUEE ISLAND). `body`: what the skater wears there (the top, the undershirt under an open one, the arms), bind pose. The bag and the
// tools in it move as one until the bag's front stands `bag_off` from the back (8 cm at most), then the strap is wrapped on: each strap
// point moves along the body's normal under it until the strap's inner face (the nearest of its points within 1.5 cm) stands
// `stand_off` out, those moves smoothed over 2.5 cm (the band keeps its thickness and runs smooth), fading out within 8 cm of the bag (it
// stays sewn on), then any strap point still under `stand_off` pushed out. The strap points take the skin weights of the body under them
// (transfer_skin_weights) and the bag the body-shape targets of the first body part (the top), so both follow the skater. Returns what
// moved (m): the strap's median distance off the body before / after, the bag's gap before / after, the largest strap move.
struct BackpackFit {
    std::size_t strap_points = 0, bag_points = 0, reweighted = 0, targets = 0;
    float strap_before = 0.f, strap_after = 0.f, gap_before = 0.f, gap_after = 0.f, largest = 0.f;
};
BackpackFit fit_marquee_backpack(CasPartGeometry& bag, std::span<const CasPartGeometry* const> body, float stand_off = 0.006f, float bag_off = 0.012f);
// ==== marquee items ==== (HOST, user 2026-12-21: "the skate 1/2 MQ hair to always go under the hat") a marquee cut has no hat cut, so
// under a hat it is pressed in under it, as worn (bind pose; the hat and head as fitted). Directions from the skull's middle (9 cm under
// its crown) in 5 degree bins: the hat's inside radius in each (its opening filled from the crown above and the strap below), the
// skull's outside. In a bin the hat covers, the hair between the skull (2 mm off it) and its furthest point is squeezed along the
// direction into what the hat leaves less `room`, so its layers keep their order; over the hat's lowest `edge` bins (its band) the
// squeeze fades in from none at the edge, so a cut runs on through the band's underside and out under it as it is. `head`: the
// skater's head (nullptr: the hair's own inside is the floor).
// Returns the points moved, the largest move (m), and the points outside the hat's inside before / after.
struct HairUnderHatFit {
    std::size_t moved = 0, covered_bins = 0, outside_before = 0, outside_after = 0;
    float largest = 0.f;
};
HairUnderHatFit fit_hair_under_hat(CasPartGeometry& hair, const CasPartGeometry& hat, const CasPartGeometry* head, float room = 0.004f, int edge = 3);
// How far a garment stands out past Skate 3's body (foreign_cosmetics_tests INFO MARQUEE LOOSE): its outline in 2 cm bands of height
// over the body's middle (a top waist to chest, front to back only: its sleeves hang beside the torso in the bind pose; pants thigh to
// shin, each leg apart when `legs`), the 90th centile of its points' distance from the middle of `reference` (Skate 3's bare torso
// "wholetorso" for a top, a pair of its jeans for pants) against the reference's; the median band's excess (m). Skate 3's own men's
// tops measure 2.4 cm on median (loosest 6.1), its pants 1.7 (3.0); Big Black's tee 12.4 and jeans 10.5, made for his body. (A
// narrowing toward Skate 3's loosest was tried, 2026-12-02: his tee kept its width, his jeans came out pinched; left to the user.)
float measure_garment_excess(const CasPartGeometry& garment, const CasPartGeometry& reference, bool legs);
// Kept outside in the bind pose, a top of another game still crossed the body in a pose (user 2026-12-01: "clipping on the arms", the arm
// skin through a Skate 1 tee's sleeve with the arms hanging): its points are weighted to the skeleton as its own game made them, the body
// under it as Skate 3's. Each point of `top` within `full` of `body` (Skate 3's undershirt and the arms the top asks for) takes the skin
// weights of its closest body point (barycentric, by joint name), blended back to its own by `none`, so it bends with the skin under it.
// A sleeve point (weighted mostly to the arm joints) looks only at the arms (slot "Arm"), at least 6 / 12 cm out (a loose sleeve hangs
// off the arm), any other only at the rest: by nearest surface alone the back of a sleeve took the torso's weights and the arm swung
// through it. A joint the top had no weight on joins its table with the body's bind. Returns how many points changed.
std::size_t transfer_skin_weights(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float full = 0.03f, float none = 0.07f);
// Skate 1's parts carry no body-shape targets Skate 3 drives (their own _bm1 / _bm3 / _bm7 / _bm9 are not read), so they kept their
// shape when the Body Shape sliders changed Skate 3's (its undershirt then swelled through a Skate 1 shirt). `part` takes `reference`'s
// fat_* / thin_* targets (cas_morph_weight: Body Shape fat / thin): each point the offsets of the closest point of the reference
// (barycentric), as "fat_from_<reference>" / "thin_from_<reference>". A top takes Skate 3's undershirt's, pants and belts a pair of
// Skate 3 pants'. Returns how many targets were made.
std::size_t transfer_morphs(CasPartGeometry& part, const CasPartGeometry& reference, std::string_view reference_name);
// Skate 1's hair is strand cards only: Skate 1 blended them (their density adds up) over a hairline painted on its own head. Skate 3
// cuts hair at a threshold over a bare head, so where the strands thin out (the front) the forehead showed (user 2026-12-01: a scalp
// layer, "if it's closer to the game"). The layer is `head`'s own scalp under the hair: each head triangle above the ears whose outward
// ray meets a card within `reach` (Skate 1's fringes stand 3-6 cm off the head) or with a hair point within 2 cm (then one pass: gaps
// between covered neighbours filled, lone specks dropped), copied `lift` out along the head's normals, both UV sets on `solid_uv`
// (skate1_scalp_uv: solid hair in the cut's own map), skinned as the nearest hair point. A first version copied the cards lying on the
// head instead: the front, where the cards stand off it, stayed bare. The strands draw over it; the Color row colours it. Returns
// triangles added.
std::size_t add_scalp_layer(CasPartGeometry& hair, const CasPartGeometry& head, std::array<float, 2> solid_uv, float lift = 0.0025f,
                            float reach = 0.08f);
// The texel a Skate 1 cut's scalp layer samples, from its diffuse map as the disc has it (the alpha is the cut-out): the middle of the
// map's largest patch of opaque strands (alpha >= 200 all round, so it stays solid down the mips the patch survives), of those the one
// whose grey is nearest the opaque strands' mean. The map is not changed (a corner painted solid showed on the cards that use it: dark
// squares around an afro). nullopt when the map has no opaque texel.
std::optional<std::array<float, 2>> skate1_scalp_uv(const SkateTexture& diffuse);
void skate1_normal_to_skate3(SkateTexture& normal);
void skate1_gloss_to_diffuse_alpha(SkateTexture& diffuse, const SkateTexture& specular, float gloss_scale = 1.f);

} // namespace skate3::assets
