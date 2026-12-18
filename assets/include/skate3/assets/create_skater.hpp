// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Edit Skaters > Edit Skater: TU3's Create-A-Skater front end (Sk8::FE::FrontEndState_CaC, FE state 15) run on the retail
// cas/createskater movie, with the part database, record, filters and menu tables it uses. Evidence and addresses:
// research/CREATE_A_SKATER.md. Data, read at run time: the part database (createacharacter.big + DLC, cas_sources.hpp) and the
// Attrib collections (db.big, AttribDb below); the thumbnails private/menu/cas/thumbs/ (tools/cas/cas_export.py).
#include "skate3/assets/cosmetic_source.hpp"
#include "skate3/assets/griptape.hpp"
#include "skate3/assets/menu_search.hpp"
#include "skate3/assets/retail_screen.hpp"
#include "skate3/assets/save_cac.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>

namespace skate3::assets {
struct CasDb;
struct CasSources;
class AttribDatabase;
// db.big's schema + skatercollections vault (game_data.hpp load_attrib_database) with both summary reports' names
// (skaterschema_ and skatercollections_summaryreport.txt): the database AttribDb reads its collections and names from.
AttribDatabase load_cas_attrib_database(const std::filesystem::path& db_big);
}

namespace skate3::assets::cac {

// Sk8::CAC::PARTSLOT (CACPartDB::mPartSlotNames 0x82FCA0A0).
enum Slot : int {
    arm, leg, hair, rostral, torso, feet, accessory, equipment, skeleton, organ, misc, skate_board, skate_truck, skate_wheel, beard,
    pants, underwear, sock, hat, belt, glasses, wrist_item, inner_torso, outer_torso, piercings, jewellery, slot_count
};
const char* slot_name(int slot);
// ==== multi-select ==== (HOST, user 2026-11-29: "make so things like rings and necklaces can be multiselected and clicking a selected one
// just turns it off") The slots whose list toggles: the rings (Accessory) and the necklaces (Jewellery) can be worn several at once
// (the game's piercing slot has no part and no menu: Edit Skater did not reach it). The record's installed[slot] is the first one (what SKATER.P holds); Record::extras the others, the readable record
// keeps them. In the profile text / the built skater the k-th extra is a part of its own named extra_slot_name(slot, k): "Accessory_1".
// ==== marquee items ==== (HOST) and the props (Equipment: a cigarette, a backpack and a camera at once), and (user 2026-12-02: "make
// wrist items available for multiselect") the wrist items (a wristband on each wrist, a watch with them)
// ==== props ==== (HOST, user 2026-12-04) and the piercings (a pack's: ear studs, a brow bar, a septum ring and a lip ring at once;
// each place's row lists its own)
constexpr bool multi_slot(int slot) { return slot == accessory || slot == jewellery || slot == equipment || slot == wrist_item || slot == piercings; }
std::string extra_slot_name(int slot, std::size_t k);
// ==== hex colours ==== (HOST, user 2026-11-28: "have proper hex selector instead of just preset colours") A record colour may be
// "#RRGGBB" instead of a cac_colour name: picked with Edit Skater's Colour sliders or typed.
std::optional<std::array<float, 3>> hex_colour(std::string_view name); // "#RRGGBB" -> 0..1 RGB, else none
std::string hex_colour_name(const std::array<float, 3>& rgb);          // 0..1 RGB -> "#RRGGBB"
constexpr int shoes_colour_slot = 13;                                  // HOST: the shoes' colour
// ==== every item recolourable ==== (HOST, user 2026-11-28: "make retail shi recolorable too so like EVERY item be recolorable")
// the other shop items' colours: no zone, no presets, kept in the readable record only (the profile save has 13 slots)
constexpr int glasses_colour_slot = 14, wrist_colour_slot = 15, truck_colour_slot = 16, wheel_colour_slot = 17,
              necklace_colour_slot = 18, ring_colour_slot = 19, piercing_colour_slot = 20,
              belt_colour_slot = 21, /* ==== foreign cosmetics ==== Skate 1's belts */
              // ==== face hair ==== (HOST, face_hair.hpp) the brows' own colour (empty: painted as the hair's, TU3), and the id of a facial
              // hair style beyond the game's eight (no colour: kept here so it is saved, undone and swapped as the colours are)
              brow_colour_slot = 22, face_hair_slot = 23,
              // ==== griptape ==== (HOST, griptape.hpp) the grip's own colour ("#RRGGBB", empty: the deck's grip as it is) and its picture
              // (no colour: grip_graphic_text, kept here so it is saved, undone and swapped as the colours are)
              grip_colour_slot = 24, grip_graphic_slot = 25,
              // ==== face hair ==== (HOST, user 2026-12-10: "the eyebrow and beard thing are meant to be seperate from the hair in color")
              // the beard's own colour (empty: the hair's, TU3): the game's beards and the new styles alike
              beard_colour_slot = 26, colour_slot_count = 27;
// The u8 fields after ComponentType (CACPart +36..+68, CACPart::SetUp 0x82DDE1B8); 1 set, 0 clear, 0xFF missing.
enum Flag : int { is_colourizable, is_default, is_default_wear_style, is_layered_type, is_logoable, is_necklace_removed, is_skinned,
                  is_tattoo_viewing_choice, is_used_in_game, flag_count };
// The u16 string fields (CACPart +72 + 4 * field), ids into PartDb::strings; 0xFFFF missing.
enum Field : int {
    alternate_material_name, arm_model_required, arm_model_type, cost_category, costume_id, deck_colour, description_id, dlc_id,
    eyebrow_colour, eyebrow_style, eye_colour, facial_hair_colour, facial_hair_style, gender, hairline_shadow_colour,
    hairline_shadow_style, hair_model_type, hair_style, hat_orientation, hat_type, inner_cut_type, inner_cut_type_required,
    leg_model_required, leg_model_type, location, manufacturer_id, material_variant_name, model_name, outer_torso_material,
    outer_torso_model, requires_hairline_shadow_style, requires_hair_model_type, requires_removal_of_components,
    requires_sock_style, skin_normal, skin_tone, sock_style, sponsor_unlock, style_subcategory, supports_wrist_item,
    tattoo_category, top_type, unlock, wear_style, field_count
};
constexpr std::uint16_t missing16 = 0xFFFF;
constexpr std::uint8_t missing8 = 0xFF;

struct Part {
    int index = -1, slot = 0;
    std::string model, material;            // asset ids (hex), the build's selection
    std::uint32_t cost = 0xFFFFFFFFu;       // 0xFFFFFFFF missing
    std::array<std::uint8_t, flag_count> flags{};
    std::array<std::uint16_t, field_count> fields{};
    std::array<std::array<float, 4>, 5> stamp{}; // StampBorderConstraint, StampUVConstraintQ1..Q4
    std::string thumbnail;                  // "<gender>/<slot>/<model>_<material>" ('*' = the skater's gender: GetThumbnailPath)
    // ==== foreign cosmetics ==== (HOST) where the part comes from: Skate 3's data, the player's Skate 2 / Skate 1, a custom pack. The
    // Y filter shows and hides the lists by it (CasSession::shown).
    CosmeticSource source = CosmeticSource::skate3;
    // ==== marquee items ==== (HOST, 2026-12-07) a mask among the props (the Deerman's balaclava: an Equipment model with a MarqueeHead,
    // foreign_cosmetics.cpp): it covers the whole head, so the built skater wears no hair with it (corrected_record)
    bool head_mask = false;
    bool flag(Flag f) const { return flags[f] != 0 && flags[f] != missing8; }
};
// ==== cigarette smoke ==== (HOST) the Props cigarette (Dan Drehobl's marquee prop dan_drehobl__cigarette_prop, model 534d024e704b62be in
// marquee.big's cas_db): its Edit Clothing has the Smoke row (Record::smoke)
bool is_smoking_prop(const Part&);

// Sk8::CAC::CACPartDB over the authored part database.
class PartDb {
public:
    bool load(const std::filesystem::path& parts_txt);
    // ==== DLC ==== the same rows straight from a parsed cas_db (tools/cas/cas_export.py's export order and fields: comp -> mod ->
    // LOD 0 matvar; the model's cas ud overlaid by the material's non-empty ones), e.g. the newest DLC database (cas_sources.hpp).
    // mounted: the cas_db versions present (0 base, 10, 12, 15 ...), loaded: the one this database is (GetParts' DlcID check).
    // Not TU3's table: the .xml lists two pedestrian_low variants the game has no part for, in another order, and spells some
    // values differently ("on" / "no" where TU3 has "1" / "0"); Edit Skater uses load_recipe.
    bool load(const CasDb& db, std::vector<int> mounted = {0}, int loaded = 0);
    // CACPartDB::Initialize 0x82DDC668 over the binary cas_db .recipe TU3 loads (CasSources::part_recipe): its string container
    // and part table (RawPartDataV6 records in the game's order: slot, then model and material descending), with the load-time
    // part hacks (sub_82DDD2F8). Throws on a malformed file. research/CREATE_A_SKATER.md "Part database".
    bool load_recipe(std::span<const std::uint8_t> recipe, std::vector<int> mounted = {0}, int loaded = 0);
    // CASSimManager::GetParts 0x825368A8 / sub_825806C8: a part with a DlcID is listed only when a cas_db of that version is
    // mounted and it is not above the loaded one (DlcID 1 and 4 parts of the DLC databases never are: no pack ships them).
    bool dlc_owned(const Part&) const;
    std::vector<Part> parts;
    std::array<std::vector<int>, slot_count> by_slot;
    const std::string& string(std::uint16_t id) const; // GetString ("" for missing)
    std::uint16_t index(std::string_view text) const;  // CACDBStringContainer::GetIndex (missing16 if absent)
    const std::string& text(const Part& p, Field f) const { return string(p.fields[f]); }
    const Part* find(std::string_view model, std::string_view material) const;
    enum Gender { male, female, unisex };
    Gender gender(const Part&) const; // GetGender: "female" / "male", anything else unisex
    std::uint16_t wear_style_group(const Part&) const; // GetWearStyleGroupID: StyleSubcategory (hats: their material variant)
    std::vector<int> wear_style_parts(const Part&) const; // GetAllPartsInWearStyleGroup
    bool empty() const { return parts.empty(); }
    // ==== Custom Cosmetics ==== (custom_cosmetics.hpp, HOST) a part added after the load: appended to its slot's list; and a
    // string of its own (an existing one keeps its id).
    void add_part(Part p) { add(std::move(p)); }
    std::uint16_t add_string(const std::string& v) { return intern(v); }
    // ==== foreign cosmetics ==== (HOST, foreign_cosmetics.hpp) the parts of Skate 2's / Skate 1's models merged into `db`
    // (ForeignCas::models): one per LOD 0 material variant as load(CasDb) makes them, in Skate 3's words: never a slot default, never
    // locked or DLC, a wear-style group of their own game, the game's compiled spellings of on / off. Returns how many were added.
    std::size_t add_foreign_parts(const CasDb& db, std::span<const std::uint64_t> models, CosmeticSource source);
    // ==== undershirt ==== (HOST, user 2026-11-29: "the outtorsos in skate 3 that select a white undershirt that actually uses the
    // same UVs as the normal shirts have a button that when clicked takes you to the normal tshirt select menu so you can pick the
    // undershirt") The open jackets and zip hoodies (InnerCutTypeRequired) wear the retail InnerTorso part (one male, one female
    // T-shirt mesh, a white picture); a T-shirt picture goes on that mesh as one more InnerTorso part: the retail inner model with
    // the T-shirt's material. add_undershirt_parts adds one for every plain T-shirt part (call it after the last part is in: a pack's
    // too); the grid never lists an InnerTorso part. research/CREATE_A_SKATER.md "Undershirts".
    std::size_t add_undershirt_parts();
    // The plain T-shirts the undershirt list offers: a T-shirt / long-sleeve tee of one gender that is not a colour mask blank (a
    // pack item is).
    bool undershirt_eligible(const Part& tee) const;
    const Part* undershirt(const Part& tee) const;        // the InnerTorso part that shows `tee`'s picture (null: none was added)
    const Part* undershirt_source(const Part& inner) const; // the T-shirt an InnerTorso part shows (null: the retail white one)
    int undershirt_default(bool male) const;               // the retail InnerTorso part of the gender (IsDefault), -1 none
private:
    void clear();
    void add(Part p);
    std::uint16_t intern(const std::string& v);
    std::vector<std::string> strings_;
    std::unordered_map<std::string, std::uint16_t> ids_;
    std::unordered_map<std::string, int> by_id_;
    std::unordered_map<int, int> undershirt_of_;     // T-shirt part -> its InnerTorso part
    std::unordered_map<int, int> undershirt_source_; // InnerTorso part -> its T-shirt part
    std::vector<int> mounted_{0};
    int loaded_ = 0;
};

// The cac_* / sponsor attribute collections the screen reads, from the game's own vault (db.big data/db/skatercollections) at run
// time. Each field value is the text tools/cas/cas_export.py wrote for it from the converted collections.jsonl (numbers as Python
// repr, vectors comma joined, refs "class:KEY:name", arrays '|' joined; cas_attrib.cpp), so every reader parses what it did.
// Collection and field names are looked up by their Attrib key (attrib_hash64 of the name, or a "Hash_%016X" name): a name the
// vault's strings do not spell still resolves. Fields are stored under their "Hash_%016X" key.
struct Collection { std::string cls, key, name, parent; std::map<std::string, std::string, std::less<>> fields; };
class AttribDb {
public:
    // The collections of the classes the screen reads, in vault order (TU3's own Attrib database; nothing converted).
    bool load(const AttribDatabase&);
    bool load_db_big(const std::filesystem::path& db_big); // load_cas_attrib_database(db_big), then load()
    // The old export (tools/cas/cas_export.py from collections.jsonl): only the comparison test reads it now.
    bool load(const std::filesystem::path& attrib_txt);
    const Collection* find(std::string_view cls, std::string_view name) const;
    const Collection* by_key(std::string_view cls, std::uint64_t key) const;
    std::vector<const Collection*> of_class(std::string_view cls) const; // vault order
    // The field, following the parent chain like Attrib inheritance ("" when no level has it).
    std::string field(const Collection&, std::string_view name) const;
    const std::vector<Collection>& all() const { return all_; }
    static std::uint64_t key_of(std::string_view name);   // attrib_hash64(name), or the key a "Hash_%016X" name spells
    static std::string field_key(std::string_view name);  // "Hash_%016X" of key_of(name)
    static const std::vector<std::string_view>& classes(); // the classes read (cas_export.py CLASSES)
private:
    void index();
    std::vector<Collection> all_;
    std::unordered_map<std::string, std::size_t> by_key_;  // "cls\n<key in decimal>" -> first such collection
};

// One colour of a cac_colour family (the swatch the movie draws and the base / highlight the character shader takes).
struct Colour { std::string name, value; std::array<float, 4> swatch{}; std::array<float, 3> base{}, highlight{}; int order = 0; };

// Sk8::CAC::CACRecord: what the player's skater wears and does (private/cas/record.txt).
struct Record {
    bool male = true;                                  // +8240
    std::string body = "average";                      // +8241 the body (skin normal) name SetSkinNormal stores
    std::array<int, slot_count> installed{};           // part index per slot (+23328), -1 none
    float truck = .7f, wheel = .7f;                    // +8196 / +8200 (0..1); a fresh record's 0.7 (sub_82519538, InitializePlayer 0x8253D470)
    // +8208 (1 regular, 0 goofy: GetStringValue 0x82600118), +8212, +8216; a fresh record is goofy, style 3 (CACRecord reset
    // sub_82DDE700; sub_82519538 sets no stance after it)
    int stance = 0, style = 3, posture = 0;
    std::array<int, 4> gestures{0, 1, 2, 3};           // +8220..+8232 (gesture table indices)
    std::array<float, 21> morphs{};                    // raw morph values per MORPH_ZONE (cac_morph_params range)
    // COLOURIZED_SLOT (0..12) -> cac_colour name ("" = the zone default), or a hex colour "#RRGGBB" (HOST, hex_colour); 13..20: the
    // shoes, glasses, wrist item, trucks, wheels, necklace, ring and piercing (HOST: no zone, kept in the readable record, the
    // profile save has 13 slots)
    std::array<std::string, colour_slot_count> colours;
    // Character::Customizations (+23780): the texture stamps, one per KEY (0 hat, 1 shirt, 2 board, 3 upper tattoo, 4 lower
    // tattoo; max 5), and the tattoo block per ZONE SLOT (0 shirt, 1 upper tattoo, 2 lower tattoo, 3 board, 4 hat): location
    // (-1 none; shirt / upper 0 front, 1 back, 2 left arm, 3 right arm; lower 0 left leg, 1 right leg; board / hat 0) and
    // placement {Rotate (rad), Scale, TranslateX, TranslateY}; isTopless (+112) while no outer torso is worn.
    struct Stamp { // path = the Misc part's MaterialVariantName or a host local-png: reference
        int key = -1;
        std::string path, material;
        bool operator==(const Stamp&) const = default;
    };
    std::vector<Stamp> stamps;
    // ==== multi-select ==== the parts worn beside installed[slot] in a multi slot (see multi_slot); empty while installed[slot] is none
    std::array<std::vector<int>, slot_count> extras;
    std::vector<int> worn(int slot) const;                   // installed[slot] (if any), then the extras
    void set_worn(int slot, const std::vector<int>& parts);  // the first becomes installed[slot], the rest the extras
    std::array<int, 5> locations{-1, -1, -1, -1, -1};
    std::array<std::array<float, 4>, 5> placements{};  // not reset by Customizations::Initialize (U initial contents)
    // ==== tattoos ==== (HOST, user 2026-12-03: "allow multi tattoo, like I can with cosmetics") the tattoos worn beside a zone's own one
    // (stamp key 3 / 4 with locations / placements[1 / 2]: what SKATER.P holds, the one the adjust screen moves): each its zone (1 upper,
    // 2 lower), location, placement and stamp. The readable record keeps them ("tattoo" lines); the profile text gives them to the
    // parts they decorate ("tattoo" lines), which CasLiveSkater paints on (one chart image per part, map.frag's diffuse fetch)
    struct Tattoo {
        int zone = 1, location = 0;
        std::array<float, 4> placement{0.f, 1.f, -1.f, -1.f};
        std::string path, material;
        bool operator==(const Tattoo&) const = default;
    };
    std::vector<Tattoo> tattoos;
    bool topless = false;
    // ==== cigarette smoke ==== (HOST, user 2026-12-06: "make it so the smoke being on a option in edit skater") Edit Clothing's Smoke
    // row of the Props cigarette (is_smoking_prop): the drawn skater's cigarette smokes. The readable record keeps it ("smoke" line),
    // and so does the host text a skater setup carries (host_overlay_text); the profile save has no field for it.
    bool smoke = true;
    // ==== full characters ==== (HOST, full_character.hpp) Body Mods > Characters: the picked character's id as 16 hex digits (a pack's
    // "character": true entry, 0xCE61...), empty for none. The skater is then that character's glb, the board its own; what else the
    // record wears stays as picked under it (None brings it back). The readable record keeps it ("character" line), and so does the host
    // text a skater setup carries; the profile save has no field for it.
    std::string character;
    const Stamp* stamp(int key) const { for (const auto& s : stamps) if (s.key == key) return &s; return nullptr; }
    void set_stamp(int key, std::string path, std::string material); // SetStampInformation (replace, or append below 5)
    void remove_stamp(int key) { std::erase_if(stamps, [key](const Stamp& s) { return s.key == key; }); } // RemoveStamp
    Record() { installed.fill(-1); placements.fill({0.f, 1.f, -1.f, -1.f}); }
    bool load(const std::filesystem::path&, const PartDb&);
    void save(const std::filesystem::path&, const PartDb&) const;
};

// ==== saves ==== One CACRecord of the profile save (save_cac.hpp) as the editor's Record and back
// (research/SAVE_SKATER_TEAM_GRAPHICS.md section 3). record_from_save leaves out what a Record cannot hold: parts missing from the
// part database (DLC / promo ids), legacy online-graphic URLs, colour ids missing from attrib; zones 19 and 20
// of `defaults`' morphs (not saved) stay. record_to_save writes only the fields that differ from record_from_save(save), so
// everything else (those ids, the recipe, thumbnail, closet, the rendered colours of unchanged slots, stale bytes) stays as read
// and an unedited record writes back byte for byte. A newly worn part joins the slot's owned list (the port owns every part).
// Returns true when something the recipe is built from changed (parts, colours, morphs, stamps, placements, gender): the stored
// recipe (what the game renders) is then rebuilt with build_cac_recipe (save_cac_recipe.hpp; CasSession::save_record does it).
Record record_from_save(const CacRecordData&, const PartDb&, const AttribDb&, const Record& defaults = {});
bool record_to_save(const Record&, CacRecordData&, const PartDb&, const AttribDb&);

} // namespace skate3::assets::cac

namespace skate3::assets {

class ProfileSave;
struct CasDb;

// Everything the Edit Skater screen and the viewer share across the CAS set's reloads (process lifetime).
struct CasSession {
    cac::PartDb parts;
    cac::AttribDb attrib;
    cac::Record record, undo;               // the record being edited and the part-undo point (RestoreToLastUndoPoint)
    std::array<float, 21> morph_undo{};     // RestoreMorphsToLastUndoPoint
    // ==== gender switch ==== CACRecord's closet (two outfits, 0 male / 1 female: StoreCurrentOutfitInCloset 0x82DDF3A0,
    // SwitchToOutfit 0x82DDF428): the outfit each gender last wore in this session, as whole records (the switch takes their parts,
    // colours, morphs, stamps, body, stance and style). HOST: the profile's own closet bytes are kept as read, not mapped here.
    // ==== closet ==== (HOST, user 2026-12-10: "switching genders now just sometimes resets the skater completely") TU3 keeps the
    // closet in the save, so the other gender's outfit comes back after a restart; the port kept it for the process only, so the
    // first switch of a run (or after Swap Skater) gave InitializePlayer's new skater. The player's other-gender outfit is now
    // written on every save_record (closet_file: closet-male.txt / closet-female.txt, the record's own text format) and read back
    // by load_closet.
    // (user 2026-12-14: "it still fully resets your skater if you haven't been on the other gender for awhile") It was still lost
    // three ways: Swap Skater dropped it; Customize Teammate emptied the in-memory closet and the player's next save removed the
    // file; and the file was beside record_path, which in a player's install is the game's cache folder (gamedata\cache\files), not
    // their save. Now: the file is beside the profile save; a swap keeps the closet (a skater of the other gender stores the one
    // worn, as a gender switch does); an empty entry is read from its file before a switch; a save never removes the other
    // gender's file.
    std::array<std::optional<cac::Record>, 2> closet;
    std::filesystem::path closet_file(bool male) const; // beside the profile save, else (no profile) beside record_path
    bool load_closet();                     // the other gender's kept outfit into its empty closet entry (true: the entry holds one)
    void save_closet() const;               // the other gender's outfit to its closet file; the worn gender's file removed
    std::array<float, 21> default_morphs{}; // cac_morph_params defaults (CASMorphParams::GetDefaultSetting), InitializePlayer's
    int preview = -1;                       // CASSimManager::PreviewItem part (-1 none)
    std::uint64_t camera_key = 0xAD454A0ECD0E2EDFull; // SetCACCameraPresentationState (cac_camera key), "standing"
    std::uint64_t body_key = 0xAD454A0ECD0E2EDFull;   // CASSimManager+16 (cac_body state)
    float rotation = 0.f;                   // skater turn (LT / RT, sub_82536818)
    float camera_pan = 0.f;                 // ==== griptape ==== (HOST) the camera moved this far to its right (metres), onto the turned skater's board
    int gesture_request = -1;               // PlayGestureAnimation (gesture table index)
    std::uint64_t revision = 0;             // bumped whenever the built skater would differ
    // ==== foreign cosmetics ==== (HOST, user 2026-11-30: "a filter popup ... lets you toggle off types so you can just show skate 3/2/1
    // or only custom cosmetics") The sources whose items the part lists show (the Y popup's rows), for the session and config.ini. `has`:
    // the sources that have items at all (the popup says "Not found" for the others); `filter_revision` is bumped on a change so an open
    // list is built again; `shown_changed` saves it (the host writes config.ini cosmetics_sources).
    CosmeticSources shown;
    CosmeticSources has;
    std::uint64_t filter_revision = 0;
    std::function<void(const CosmeticSources&)> shown_changed;
    // Turns a source on or off (the last one on stays on). True when it changed.
    bool set_source(CosmeticSource source, bool on);
    // FrontEndState_CaC+6144 (the pending swap op, set by WearPart / RemovePart / SetColourForZone ..., cleared by FECASCallback
    // 0x825FAAF0 once the new skater is displayed): until then ReceiveInput takes every key, OnUpdate skips the turn / morph /
    // adjust rows and a preview fire is dropped. The host reports the revision on screen.
    std::uint64_t swap_revision = 0, shown_revision = 0;
    bool swapping() const { return swap_revision > shown_revision; }
    std::vector<const cac::Collection*> brands; // FrontEndState_CaC+6128: the leaf sponsor collections by key (ctor GetCollections)
    bool loaded = false, dirty = false, active = false;
    // data_dir: the thumbnails (thumbs/); record_path: the readable mirror of the record. db_big: the game's db.big the Attrib
    // collections come from (find_cas_game_file("big/db.big") at the first ensure_loaded when empty).
    std::filesystem::path data_dir = "private/menu/cas", record_path = "private/cas/record.txt", db_big;
    // ==== saves ==== The profile save the player's skater lives in (CAC slot 0, research/SAVE_SKATER_TEAM_GRAPHICS.md), set by
    // the host before the first ensure_loaded. Without one (or without a skater in it) the record comes from record_path, else
    // from private/cas/profile.txt once (the default skater); record_path is still written on Finish as a readable mirror.
    ProfileSave* profile = nullptr;
    // The part database (cas_db) the host's live skater reads: with it, Finish also rebuilds the record's recipe (what the game
    // renders, save_cac_recipe.hpp) whenever the look changed; without it the old recipe stays.
    std::shared_ptr<const CasDb> recipe_db;
    // ==== DLC ==== the game's part data with the DLC packs (cas_sources.hpp): when set (or open_sources gives it at the first
    // ensure_loaded) the part database is the cas_db TU3 picks (the newest DLC one), and recipe_db defaults to it. Without it
    // ensure_loaded fails (the converted private/menu/cas/parts.txt is no longer read).
    std::shared_ptr<const CasSources> sources;
    std::function<std::shared_ptr<const CasSources>()> open_sources;
    // UnlockablesBackEndCore::IsUnlocked 0x82503AE0 for Edit Skater's unlock filters: the PORT POLICY code-gated unlocks
    // (cas_unlock_policy.hpp), the DLC's .unlock grants, then the profile's granted unlocks (SKATER.P 0xDC90B828).
    bool unlocked(std::uint32_t category, std::string_view name) const;
    bool from_save = false;                 // the record was read from the profile's CAC slot 0
    bool ensure_loaded();                   // parts + attrib + record (above)
    // ==== career story ==== the CAC slot being edited (0 the player, 1..4 the teammates). TU3 FrontEndState_CaC +6004 is the slot
    // and works live on record 0x8309A800 + 23904 x slot (teammate-rows-report.md); the New Teammate screen's Customize row edits
    // slot t. switch_slot reads that slot's record (after ensure_loaded); save_record then writes it back (the readable mirror
    // record_path and the CAS statistics stay the player's). False when the slot holds no skater.
    int cac_slot = 0;
    bool switch_slot(int s);
    bool saved() const;                     // the player has saved a skater (profile slot 0 or record_path)
    void save_record();                     // Finish: record_path, then the profile's slot 0 (SKATER.P written)
    cac::Record built(bool going_into_game = false) const; // record + preview, corrected (CASAssembler::Correct 0x8253F648)
    std::string colour_value(int colour_slot) const;       // the record colour's value string (CASColourHelper::GetCASColourName)
    std::string profile_text(bool going_into_game = false) const; // tools/cas/cas_build.py input for built()
    // ==== body base ==== (HOST, user 2026-12-01: "allow in the body mods section to pick which body base you want skate 1 2 or 3") the game
    // whose body skins the skater wears: its head's (Skate 3 until another is picked; saved with the skater as its head). body_sources:
    // the games with a body for the skater's gender (Skate 3; Skate 2 when set up; Skate 1 when set up, men only). set_body: that game's
    // head nearest the one worn (the skin colour's tone, a Skate 1 body's own of the eight it paints; the hairline; facial hair and its
    // colour; brows), and with it its arms, legs, eyes and bare torso, which Correct takes from the head's game when the skater is built.
    // True when it changed (revision bumped). Body Shape > Body in Edit Skater.
    CosmeticSource body() const;
    std::vector<CosmeticSource> body_sources() const;
    bool set_body(CosmeticSource source);
    // HOST test hook (main.cpp --skater-bare-torso, for skin shading checks): the record's shirt taken off as Edit Skater does
    // (CreateSkaterScreen::remove on the outer torso). In memory only: nothing is saved. False when no bare torso part fits.
    bool bare_torso();
    // ==== gender switch ==== CASPlayerInitializer::InitializePlayer 0x8253D470 for `male` on the record: every slot's default part
    // (the board too), every colour zone's default, the authored morphs, truck / wheel 0.7, no stamps, the average body.
    void new_player(bool male);
    // ==== Cosmetic Builder ==== (main.cpp --cosmetic-preview) a new skater of the part's gender (new_player) wearing `part` in its
    // slot, rebuilt live (revision bumped). In memory only: nothing is saved. False before ensure_loaded or for no such part.
    bool dress_new_player(int part);
    // ==== Call Skater ==== another CAC slot of the profile (1..4: the teammates, research/CALL_SKATER.md) as profile text, built
    // like profile_text(true) for slot 0 (TU3 loads any of the five records as a playable skater, research/SAVE_SKATER_TEAM_GRAPHICS.md
    // 2.3); nullopt without a profile, before ensure_loaded or when the slot holds no skater (IsCharacterValid 0x82519BD0).
    std::optional<std::string> slot_profile_text(int slot) const;
    // ==== skater setups ==== (skater_setups.hpp) the profile's CAC record of `slot` as stored (nullopt: no profile, no skater
    // there, or a record that does not parse); the profile text of any record, as slot_profile_text builds it (a saved setup's
    // preview); and swap_in: `data` becomes the profile's slot 0 (the other slots, the online graphics and the rest of the
    // profile unchanged), the profile is written and it is the record Edit Skater edits from now on (revision bumped). False,
    // and nothing changed, without a profile, before ensure_loaded or when the profile cannot be written.
    // ==== foreign cosmetics ==== (HOST) a record's (or a setup's) part of Skate 2 / Skate 1 whose game is not set up here takes its
    // slot's default part in record_text and swap_in, as the saved skater's does at ensure_loaded (logged "CAS_RECORD ... not set up").
    // ==== multi-select ==== / ==== tattoos ==== `host` is what the profile save cannot hold of a skater (saved_host_text: the rings /
    // necklaces worn beside a slot's first, the tattoos worn beside a zone's own one, the shop items' colours); record_text puts it over
    // the record as ensure_loaded does with record_path, and swap_in makes it the readable mirror's too (record_path is rewritten for
    // the swapped-in skater). research/SKATER_SETUPS.md.
    std::optional<CacRecordData> slot_record(int slot) const;
    std::optional<std::string> record_text(const CacRecordData&, const std::string& host = {}) const;
    bool swap_in(const CacRecordData& data, const std::string& host = {});
    std::string saved_host_text() const; // the host lines of record_path (empty before ensure_loaded or without a record)
    // ==== foreign cosmetics ==== (HOST) the skater as a game without some of the other games draws it: profile_text(true) (or a
    // record's text) with every part of the sources in `missing` (foreign_source_bit: 1 Skate 2, 2 Skate 1) changed for its slot's
    // default part (GetDefaultPartID, a new player's; a ring / necklace of theirs taken off) and corrected again (the arms a top asks
    // for, the legs the pants ask for ...). Empty / nullopt when it wears none of them. Online (research/ONLINE.md "Skate 2 and Skate 1
    // items online"): a player of this port without that game draws this text, and a Skate 2 game, which has no Skate 1 files, is sent
    // the one without Skate 1 (one part file it lacks and it shows its default skater).
    std::string profile_text_without(unsigned missing) const;
    std::optional<std::string> record_text_without(const CacRecordData&, unsigned missing) const;
    std::vector<cac::Colour> colours_for_zone(int colour_slot) const; // CASColourHelper::GetColoursAvailableForZone
    // ==== gender switch ==== the colour InitializePlayer gives a COLOURIZED_SLOT: its zone's (GetColourZoneForComponent 0x82541310:
    // slots 3..5 are the skin zone 2) default cac_colour (cac_colour_zone Hash_74DF44D2C52AFC68); "" when the zone has none.
    std::string default_colour(int colour_slot) const;
    void set_colour(int colour_slot, const std::string& name); // CASSimManager::SetColourForZone 0x82538060 (eye / board parts)
    // ==== face hair ==== (HOST, user 2026-12-10: "the eyebrow and beard thing are meant to be seperate from the hair in color") called
    // before Edit Skater sets the hair colour: brows and a beard still following the hair keep the colour they show (the hair's until now)
    // as their own, so the new hair colour leaves them as they are. Skate 3's heads only (the only ones these colours draw on).
    void keep_face_colours();
    struct Gesture { const char* label; std::uint64_t animation; const char* clip; };
    static const std::array<Gesture, 37>& gestures(); // FrontEndState_CaC+6192 (ctor 0x825F4B98)
    // FrontEndState_CaC's own fields, kept here so a reload of the set (a rebuilt skater) resumes the screen where it was.
    struct FeState {
        struct Menu { int current = 0, window = 0; std::vector<int> options; };
        std::vector<int> stack;                  // +5840 the menu stack
        static constexpr std::size_t menu_count = 41;
        std::array<Menu, menu_count> menus{};    // gCACMenu records plus the host's Custom Logos menu (and the host's others after it)
        int banner = 0;                          // +6012: 0 Merchandise, 1 Body Mods, 2 Edit Skater
        int part_filter = 0, extra_filter = 0;   // +6028 option filter, +6036 the Filters menu choice
        bool both_genders = false;               // ==== both genders ==== (HOST) the Y filter's Both Genders row (off at every start)
        std::uint16_t brand = 0xFFFF;            // the brand filter's sponsor name (+5260+16, a part string id)
        const char* thumbs_title = "";           // +6024
        std::vector<int> parts;                  // +6040 (-2 = the remove entry, +6788)
        std::vector<int> stamps;                 // +6112 the stamp list (Misc parts; -2 = the remove entry +6792)
        std::vector<std::string> local_graphics;  // the Custom Logos list's local PNG references
        std::vector<std::uint64_t> characters;   // ==== full characters ==== (HOST) Body Mods > Characters: 0 (None) then each character
        bool unlimited_logo_scaling = false;
        // ==== moving grip ==== (HOST, user 2026-12-12: "moving a gif drops fps significatly ... freeze it for a set amount of time like a
        // cooldown") a moving grip picture is shown still while the sticks move it and until kGripStillTicks after (the host's request
        // reads it: CasLiveSkater::Request::grip_still)
        bool grip_still = false;
        int tattoo_category = 0;                // the Tattoo Categories row (cac_tattoo_category_order index)
        int tattoo_lower = 0;                    // +6064: 0 upper, 1 lower tattoo flow
        int tattoo_location = 0;                 // ==== tattoos ==== (HOST) the location picked for the next tattoo (the zone's own one keeps its)
        int stamp_zone = -1;                     // +6104 the selected cac_stamp_zone, as its zone slot (0 shirt .. 4 hat)
        // tattoo preview (0x825FB718 / 0x825FB8C8): the shirt taken off (+5860) / the pants swapped for shorts (+5861) and
        // what they carried (+5864.. the shirt graphic, +5944 / +5960 the parts)
        bool shirt_hidden = false, pants_swapped = false;
        int saved_torso = -1, saved_pants = -1, saved_shirt_location = -1;
        std::optional<cac::Record::Stamp> saved_shirt_stamp;
        std::array<float, 4> saved_shirt_placement{};
        int current_part = -1;                   // +6056
        // ==== undershirt ==== (HOST) the top whose Edit Clothing opened the T-shirt list to pick its undershirt (-1: the list is the
        // ordinary one); current_part is the highlighted T-shirt meanwhile and goes back to this top when the list closes
        int undershirt_top = -1;
        int undershirt_filter = 0, undershirt_grid_current = 0, undershirt_grid_window = 0; // the top's own list as it was left:
        const char* undershirt_title = "";                                                   // its filter, title and highlight
        int wear_index = 0, selector_index = 0;  // +6060, +6152
        std::array<int, 4> gesture_slots{};      // +6156..+6168
        std::vector<int> gesture_list;           // +6172
        int preset = 0;                          // the preset instance (+7200) number: 0 custom
        // ==== menu search ==== (HOST) the words in force on an item list (CreateSkaterScreen::set_search), the list menu they
        // belong to (-1 none), that list as it was built before the search (part or stamp indices) and the highlighted row
        // before the search began (restored when it is cleared)
        std::string search;
        int search_menu = -1, unsearched_menu = -1;
        std::vector<int> unsearched;
        int search_from_current = 0, search_from_window = 0;
    } fe;
};

// StateManagerFrontEnd::OpenPopup (sPopupInfo: title, description, options, select callback) on the retail popup/sk8popup
// movie: Popup.GetDescription / GetNumOptions / GetOption / IsPopupCancelable, the option picked with Game.OnMenuSelect.
class ConfirmPopup final : public RetailScreen {
public:
    explicit ConfirmPopup(std::shared_ptr<const AptMovieContext>);
    std::string description;               // ID_ key
    std::vector<std::string> options;      // ID_ keys
    std::function<void(int)> chosen;       // the option, -1 when cancelled with B
    // sPopupInfo::mIsCancellable (ctor 0x82D0B0B0 default 0; IsPopupCancelable 0x825AA1C8): false shows only "A Select" and B does nothing
    bool cancelable = false;
    void update(double seconds) override;
protected:
    void on_open() override;
    bool on_input(FeInput) override;
    std::optional<AptValue> native(std::string_view object, std::string_view method, std::span<const AptValue> args) override;
private:
    bool armed_ = false, shown_ = false;
};

class TextEntryPopup; // pause_submenus.hpp
class CreateSkaterScreen final : public RetailScreen, public MenuSearch {
public:
    CreateSkaterScreen(std::shared_ptr<const AptMovieContext>, CasSession&);
    // ==== menu search ==== (HOST, menu_search.hpp) The item lists (Merchandise's part thumbnails, the tattoo, brand graphic and team
    // graphic thumbnails) hold the entries whose name (or brand) has every word; the title shows the words. Words that match no
    // entry are not taken (the list stays as it was). The search lasts while its list is on the menu stack (Edit Clothing and
    // Filters over it keep it; entering a list again starts unfiltered); clearing it gives back the row highlighted before.
    const std::string& search() const override { static const std::string none; return s_.fe.search_menu == top() ? s_.fe.search : none; }
    void set_search(std::string words) override;
    bool searchable() const override;
    ConfirmPopup* popup_screen = nullptr; // the host's sk8popup (drawn over this screen while a popup is open)
    // ==== hex colours ==== (HOST) the Colour rows' typed code (the host's popup/sk8popup entry, PauseMenuHost::typing)
    TextEntryPopup* hex_popup = nullptr;
    // ==== foreign cosmetics ==== (HOST) Y on a part list: the host opens the Filter popup (the sources to show) over this screen
    std::function<void()> open_filter;
    // ==== Custom Cosmetics ==== (HOST) a custom item's tile takes the DLC state ("dlc", part_status), and its icon is drawn as this
    // texture (the S3CE mark, bound by the host) in place of the movie's DLC glyph; unset: the DLC glyph
    std::optional<AptTextureBinding> custom_item_icon;
    // ==== foreign cosmetics ==== (HOST, user 2026-12-01: "just use skate 3's normal font") the same for a Skate 2 / Skate 1 item's tile: "S2" / "S1" typed
    // in the movie's own bitmap font (Futura) where the DLC glyph is; false: the DLC glyph
    bool game_item_badges = false;
    bool shape_override(const AptInstance&, const CustomControlDraw&) const override;
    // (the colour rows' swatches: RetailScreen::solid_texture)
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const override;
    std::function<void()> finished; // B at the top level confirmed (Finish 0x82603290): the record is saved
    bool resume = false;            // the CAS set reloaded with a rebuilt skater: keep the menu where it was
protected:
    void on_prepare() override;
    void on_open() override;
    bool on_input(FeInput) override;
    std::optional<AptValue> native(std::string_view object, std::string_view method, std::span<const AptValue> args) override;
public:
    void update(double seconds) override;
    // OnUpdate's held inputs, per frame (shoulders = LB - RB; sticks -1..1, up / right positive)
    void analog(float left_x, float dpad_x, float left_trigger, float right_trigger, float left_y = 0.f, float right_x = 0.f,
                float right_y = 0.f, float shoulders = 0.f);
    // ==== hex colours ==== (HOST) the mouse, once per frame before analog(): clip space over the window (x right, y down, -1..1;
    // off the window: outside that) and the primary button held. A press on a Hue / Saturation / Brightness bar highlights that
    // row and takes the value under the pointer; dragging moves it, the colour going into the record as the stick's does.
    void pointer(float clip_x, float clip_y, bool down) { pointer_ = {clip_x, clip_y}; pointer_down_ = down; }
    // ==== mouse ==== over one of this page's colour bars, or dragging one: the menus' mouse (PauseMenuHost::menu_mouse) leaves it here
    bool pointer_on_slider() const;
    struct Popup { std::string title, text; std::vector<std::string> options; std::function<void(int)> chosen; };
    std::optional<Popup> popup;     // an open StateManagerFrontEnd popup (shown on popup_screen)
    void popup_choice(int option);
    void show_popup(Popup);
    // Finish's Yes without its question (any popup closed, a colour being slid kept): saved, `finished`, closed. ==== online ==== the
    // session moves or a round loads while Edit Skater is up (user 2026-12-15: "pulls the client out of edit skater").
    void finish_now();
    void local_graphic_imported(std::string_view reference);
    void delete_highlighted_logo();
    // ==== item codes ==== (HOST, user 2026-12-02: "if you have dev mode enabled you can press ctrl c with the keybind showing in the
    // top left and it copys the code you need to make that custom texture in the cosmetic builder", "the item you have hovered over
    // not specifically the selected one") the item the list's highlight is on (on a top / pants list's remove entry: the bare torso / the white shorts taking it off puts
    // on; -1: not an item list, or another list's remove entry), and its
    // code: "0x<model>:0x<variant>" (a pack item: its model and the retail variant it was made from), what the Cosmetic Builder's
    // Model box and a pack's "model" take (custom_cosmetics.hpp)
    int highlighted_part() const;
    std::string item_code(int part) const;
    std::string item_name(int part) const; // the item's name as the list shows it
private:
    using Menu = CasSession::FeState::Menu;
    int top() const { return stack_.empty() ? 15 : stack_.back(); } // the movie asks before OnEnter: EditSkaterMain
    int option_at(int menu, int index) const;
    void push(int menu);            // 0x82600780
    void pop_to(int menu);          // 0x82600820
    void pop();                     // PopScreenState 0x826008C0
    void set_screen_state(int menu); // SetScreenState 0x82600AF8
    // 0x82603480. ==== foreign cosmetics ==== `by_source`: the Y filter applies (the item grid, where Y opens it); the selector screens
    // (Hair's Style, Facial Hair, brows, body shape) list every source's parts
    void update_parts_list(bool by_source = false);
    std::string foreign_hair_label(const cac::Part& part) const; // ==== foreign cosmetics ==== Hair's Style text of a Skate 2 / Skate 1 cut
    void sort_parts(std::vector<int>&) const; // SortPartList 0x826035F0
    bool accept(int filter, const cac::Part&) const;
    bool filter_slot(int filter, int slot) const;
    std::string part_status(int part) const; // GetPartStatus 0x825FF5E8
    std::string part_description(int part) const; // the part's ID_CAC_PART_ key (GetDescriptionText's part branch)
    static bool search_list(int menu);
    std::u16string search_text(int menu, int entry) const; // what an entry of the list is found by
    void apply_search(int menu, std::vector<int>& list); // the list as built: kept for set_search, then filtered by the search
    void end_search();
    std::string item_text(int index) const;
    std::string description(int index) const;
    std::string option_type(int index) const;
    std::string thumbnail(int index) const;
    std::string string_value(int index) const;
    int integer_value(int index) const;
    int colour_slot(int option) const; // sub_82603E98
    int colour_index(int option) const;       // the preset the row steps from (a hex colour: the nearest)
    int shown_colour_index(int option) const; // the swatch the row highlights: -1 none (a colour no preset is, HOST)
    // ==== hex colours ==== (HOST) the Hue / Saturation / Brightness sliders and the #RRGGBB row under a menu's colour row
    int menu_colour_slot(int menu) const;          // the colour slot the menu's colour rows edit (-1: none)
    std::array<float, 3> colour_rgb(int slot) const; // the slot's colour as RGB (a hex colour, a preset's base, the default)
    std::array<float, 3>& colour_hsv(int slot) const; // the sliders' values for the slot (kept while it is still that colour)
    bool colour_bar(const AptInstance&, const CustomControlDraw&) const; // a slider's gradient bar and knob (shape_override)
    bool mouse_sliders();                          // per tick: a press / drag on a slider's bar (true while dragging)
    void hide_blurb(bool hide);                    // the description box, hidden under the Colour rows
    void commit_hsv();                             // the sliders' colour into the record (set_colour)
    bool colour_sliders(float left_x, float dpad_x); // per tick on a slider row; false elsewhere
    void open_hex_entry(int slot);
    void step_value(int option, int direction); // ReceiveInput left / right
    void select(int index);          // OnMenuSelect 0x825FE3C0
    void select_thumbnail(int index); // CAC_OnThumbnailSelect 0x825FD9F0
    void back();                     // 0x825FC768
    void finish();                   // Finish 0x82603290
    void wear(int part);             // CASSimManager::WearPart
    void remove(int slot, bool discard); // CASSimManager::RemovePart
    // ==== take a top off ==== (HOST, user 2026-11-29) the bare torso a top's remove entry gives (-1: none fits)
    int bare_torso_part() const;
    // ==== take pants off ==== (HOST, user 2026-11-29: "pants do shoes dont") what the Pants list's remove entry puts on: the white retro
    // shorts, the retail's own stand-in for no pants (the lower tattoo view, sub_825FB8C8); -1 when the part table lacks them
    int bare_pants_part() const;
    void apply_morph(int zone, float normalized);
    float morph_value(int zone) const; // normalized 0..1
    void changed(bool appearance = true, bool swap = true); // swap: a part / colour commit (CasSession::swap_revision); morphs are live
    std::vector<int> wear_alternates(int part) const; // GetWearStyleAlternates
    // ==== undershirt ==== (HOST) Edit Clothing's Undershirt row and the T-shirt list it opens (PartDb::add_undershirt_parts)
    bool picking_undershirt() const { return s_.fe.undershirt_top >= 0; }
    bool wants_undershirt(const cac::Part& top) const;  // an open jacket / zip hoodie: it asks for an InnerTorso part
    int worn_undershirt_tee() const;                    // the T-shirt the worn InnerTorso shows (-1: the retail white one)
    int undershirt_preview(int list_entry) const;       // the InnerTorso part to preview for a highlighted entry (-1: none to show)
    void choose_undershirt(int list_entry);             // A on an entry of the undershirt list
    // ==== multi-select ==== (HOST) the rings / necklaces lists: A turns an item on or off and stays in the list, the remove
    // entry takes off the lot the list shows, X opens Edit Clothing (the slot's colour) for the highlighted item
    bool multi_list() const;
    void toggle_worn(int part);
    void remove_listed();
    std::vector<int> stamp_parts(bool brand, bool team, bool tattoo, const cac::Collection* category) const; // sub_8253E4D8
    std::vector<const cac::Collection*> presets() const; // the leaf cac_presets
    bool preset_male(const cac::Collection&) const;
    int preset_number(const cac::Collection&) const;  // Hash_0DF636FBCE4D41B0 (0 custom)
    bool stamp_menu(int menu) const;
    const std::string* local_graphic_at(int index) const;
    const std::string* local_tattoo(int entry) const; // ==== tattoos ==== (HOST) a Custom Tattoos entry's picture (else null)
    bool tattoo_worn(int entry) const;                // ==== tattoos ==== (HOST) the entry is worn at the location picked (X Adjust)
    // ==== griptape ==== (HOST) Skateboards > Griptape: its graphic goes through the clothes' graphic lists and an adjust screen of its own
    bool for_griptape() const; // the graphic lists were opened from the Griptape menu
    void place_grip_graphic(const GripGraphic& g);
    void adjust_grip_graphic(float turn, float size, float along, float across);
    void leave_griptape();
    std::optional<GripGraphic> grip_edit_; // while the sticks move it (put in the record every kGripAdjustTicks)
    int grip_ticks_ = 0;
    int grip_still_ticks_ = 0; // ==== moving grip ==== FE ticks left before a still-held moving grip plays again (FeState::grip_still)
    float grip_rotation_ = 0.f; // the skater's turn before the griptape menu turned them round
    void select_tattoo(int index);                    // ==== tattoos ==== (HOST) A in a tattoo list: on / off, several at once
    void local_graphics_changed();
    void toggle_logo_scaling();
    void update_logo_footer();
    int adjust_zone(int menu) const;  // the zone slot an adjust screen (7 / 8 / 34 / 35 / 36) edits, -1 for other menus
    void begin_tattoo(bool lower, int option); // sub_825FE0E0 / sub_825FE280
    void show_location(int zone);     // the zone's camera / body for its location (0x83044528.. / 0x830445C8..)
    void show_location(int zone, int location);
    void adjust_tattoo(int index);    // ==== tattoos ==== (HOST) X in a tattoo list: a worn tattoo back to its adjust screen
    void set_placement(int zone, const std::array<float, 4>&); // sub_82536FA0
    void default_placement(int zone); // the region's table defaults (0x830442B8)
    void adjust_stamp(int zone, int axis, float delta); // sub_82536C40 -> 0x82C2E698
    void toggle_shirt();              // sub_825FB718
    void toggle_pants();              // sub_825FB8C8
    CasSession& s_;
    // the FE state's fields (CasSession::FeState)
    std::vector<int>& stack_ = s_.fe.stack;
    std::array<Menu, CasSession::FeState::menu_count>& menus_ = s_.fe.menus;
    int& banner_ = s_.fe.banner;
    int& part_filter_ = s_.fe.part_filter;
    int& extra_filter_ = s_.fe.extra_filter;
    const char*& thumbs_title_ = s_.fe.thumbs_title;
    std::vector<int>& parts_ = s_.fe.parts;
    std::vector<int>& stamps_ = s_.fe.stamps;
    int& current_part_ = s_.fe.current_part;
    int& wear_index_ = s_.fe.wear_index;
    int& selector_index_ = s_.fe.selector_index;
    std::array<int, 4>& gesture_slots_ = s_.fe.gesture_slots;
    std::vector<int>& gesture_list_ = s_.fe.gesture_list;
    int& preset_ = s_.fe.preset;
    bool preview_pending_ = false; double preview_timer_ = 0.0; // +7232 / +7236
    bool morph_sound_ = false;       // +6785
    mutable std::array<float, 3> hsv_{0.f, 0.f, 1.f}; // ==== hex colours ==== the sliders (hue, saturation, brightness 0..1)
    mutable int hsv_slot_ = -1;
    mutable std::string hsv_for_;    // the record colour hsv_ stands for
    bool hsv_dirty_ = false;         // moved, not yet in the record
    int hsv_ticks_ = 0;              // ticks moved since the last commit
    std::optional<std::pair<int, std::string>> typed_hex_; // slot, the accepted text (applied once the popup has closed)
    struct SliderBar { int menu = -1, row = -1; float x0 = 0.f, x1 = 0.f, y0 = 0.f, y1 = 0.f; }; // clip space: the bar, its hit band
    mutable std::vector<SliderBar> slider_bars_; // the bars drawn this frame (colour_bar), for the mouse
    std::array<float, 2> pointer_{-9.f, -9.f};
    bool pointer_down_ = false, pointer_was_down_ = false;
    int drag_row_ = -1, drag_menu_ = -1;        // the bar the mouse holds
    bool drag_moved_ = false;                   // its value moved (the rows are redrawn when it is let go)
    bool colour_rows_ = false;                  // the menu has the Colour sliders: no info panel (CAC_GetInfoPanelType)
    bool blurb_hidden_ = false;                 // hide_blurb hid the description box
    std::array<bool, 2> blurb_shown_{true, true}; // its parts' visibility before
    bool refresh_local_graphics_ = false;
    // Custom Logos' X / Y hints live on the movie's own panel button strip (panel.AddButtonItem, as retail's
    // UpdateButtonHelp adds B and A). Stale when the movie rebuilt the strip or the Y setting changed.
    bool logo_buttons_stale_ = true, logo_buttons_shown_ = false, logo_buttons_unlimited_ = false;
    int toggled_part_ = -1;           // ==== multi-select ==== (HOST) the item A just turned on / off: its list tile is highlighted, but not previewed
    bool logo_buttons_multi_ = false; // ==== multi-select ==== (HOST) the strip shown is the ring / necklace list's (X Colour)
    bool logo_buttons_filter_ = false; // ==== foreign cosmetics ==== (HOST) the strip shown has the part list's "Y Filter"
    bool logo_buttons_tattoo_ = false; // ==== tattoos ==== (HOST) the strip shown is the tattoo list's (A Toggle, X Adjust)
    std::uint64_t filter_revision_ = 0; // ==== foreign cosmetics ==== CasSession::filter_revision this screen last built its list for
    CosmeticSources list_sources_{0};   // ==== foreign cosmetics ==== the sources the open part list has items of (before the Y filter): Y works where it holds more than one
    std::size_t imported_logo_count_ = 0;
    double import_popup_delay_ = 0.0;
    std::string last_imported_logo_;
    std::string imported_tattoo_; // ==== tattoos ==== (HOST) the picture just dropped in the tattoo screens (its local-png reference)
};

} // namespace skate3::assets
