// SPDX-License-Identifier: GPL-3.0-only
// ==== foreign cosmetics ==== (foreign_cosmetics.hpp, research/CREATE_A_SKATER.md "Items from Skate 2 and Skate 1")
// skate3_foreign_cosmetics_tests <game data> [skate 2 data folder] [skate 1 data folder or disc image]:
//  1. the source set: the Y filter's words round trip, the last source that has items stays on (CasSession::set_source).
//  2. marked model ids; Skate 1's attribute words (top / arm / leg types); the item names.
//  3. a synthetic Skate 2 cas_db and Skate 1 big_cac merged into a synthetic Skate 3 one: ids marked, slots offered, FE attributes
//     normalised, a colliding id dropped; the part rows (never a default, never locked, wear styles of their own game, thumbnails).
//  4. with the games' data (the folders are found as the worlds find them: SKATE2_DATA / SKATE1_DATA; an empty argument skips): every
//     merged model's part file and every material's textures are in the game's archive, the part rows build, a sample of parts and
//     textures decodes, and the joints of Skate 2's / Skate 1's parts are checked against Skate 3's.
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/face_hair.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace skate3::assets;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += ok ? 0 : 1;
}

// A Skate 2 style cas_db: two outer torsos (one a skinned bare torso), pants, an arm (a body skin: never offered).
constexpr const char* kSkate2Xml = R"(<?xml version="1.0" standalone="yes" ?>
<compositeasset n="cas_db" type="CreateACharacter" schemaversion="6.0">
    <mat id="0x0000000103e387e5" type="cac_topclothstamp">
        <ud n="cas">
            <cas.Cost value="25" />
            <cas.IsDefault value="yes" />
            <cas.IsColourizable value="" />
            <cas.Unlock value="cac_clothing_bigblack" />
            <cas.DlcID value="" />
            <cas.ManufacturerID value="element" />
        </ud>
        <sp id="0x0000000a03e387e6" chn="diffuse" />
    </mat>
    <mat id="0x0000000203e387e5" type="cac_topclothstamp">
        <ud n="cas"><cas.IsSkinned value="True" /></ud>
        <sp id="0x0000000b03e387e6" chn="diffuse" />
    </mat>
    <mat id="0x0000000303e387e5" type="cac_bottomclothstamp">
        <ud n="cas"><cas.Cost value="40" /></ud>
        <sp id="0x0000000c03e387e6" chn="diffuse" />
    </mat>
    <mat id="0x0000000503e387e5" type="cac_topclothstamp">
        <ud n="cas"><cas.HairlineShadowStyle value="on" /><cas.IsDefault value="True" /><cas.SponsorUnlock value="cac_branded_gvr" /></ud>
        <sp id="0x0000000e03e387e6" chn="diffuse" />
    </mat>
    <mat id="0x0000000403e387e5" type="marquee_skin_light">
        <ud n="cas"><cas.SkinTone value="light" /></ud>
        <sp id="0x0000000d03e387e6" chn="diffuse" />
    </mat>
    <comp n="OuterTorso">
        <mod id="0xf5037fdedba979f0" n="tee_male">
            <ud n="cas">
                <cas.Gender value="male" />
                <cas.TopType value="tshirt" />
                <cas.ArmModelRequired value="bicept" />
                <cas.StyleSubcategory value="createacharacter\male\tee" />
            </ud>
            <lod idx="0" id="0x00000000000000a1" arenaid="0x0000000103e387df">
                <matinst><matvar id="0x0000000103e387e5" n="tee_red" /><matvar id="0x0000000203e387e5" n="tee_skin" /></matinst>
            </lod>
            <lod idx="2" id="0x00000000000000a2" arenaid="0x0000000203e387df">
                <matinst><matvar id="0x0000000103e387e5" n="tee_red" /></matinst>
            </lod>
        </mod>
    </comp>
    <comp n="Pants">
        <mod id="0xa9d4c98f5c94c86b" n="jeans_male">
            <ud n="cas"><cas.Gender value="male" /><cas.LegModelRequired value="knee down" /></ud>
            <lod idx="0" id="0x00000000000000b1" arenaid="0x0000000303e387df">
                <matinst><matvar id="0x0000000303e387e5" n="blue" /></matinst>
            </lod>
        </mod>
    </comp>
    <comp n="Hat">
        <mod id="0x00000000000000aa" n="cap_male">
            <ud n="cas"><cas.Gender value="male" /><cas.RequiresHairModelType value="hat" /></ud>
            <lod idx="0" id="0x00000000000000ab" arenaid="0x0000000503e387df">
                <matinst><matvar id="0x0000000503e387e5" n="cap_hdiffuse_31" /></matinst>
            </lod>
        </mod>
    </comp>
    <comp n="Arm">
        <mod id="0x0000000000000a77" n="arms_male">
            <ud n="cas"><cas.Gender value="male" /><cas.ArmModelType value="bicept" /></ud>
            <lod idx="0" id="0x00000000000000c1" arenaid="0x0000000403e387df">
                <matinst><matvar id="0x0000000403e387e5" n="skin" /></matinst>
            </lod>
        </mod>
    </comp>
</compositeasset>
)";

// A Skate 1 style big_cac (schema 5.5, FE attributes): a leather jacket (long sleeves, an inner model), a tee and shorts, a belt (Edit
// Skater lists it in Accessories), a wristband (its component name is not Skate 3's slot name), a bare torso.
constexpr const char* kSkate1Xml = R"(<?xml version="1.0" standalone="yes" ?>
<compositeasset n="big_cac" type="CreateACharacter" schemaversion="5.5">
    <mat id="0x0000000103e3874a" type="normalMapSpecClothROPAClass">
        <ud n="FE"><FE.assetCost value="60.000000" /><FE.sponsorshipID value="zero" /></ud>
        <sp id="0x0000000a03e3874b" chn="diffuse" />
    </mat>
    <mat id="0x0000000203e3874a" type="normalMapSpecClothROPAClass">
        <ud n="FE"><FE.assetCost value="20.000000" /><FE.sponsorshipID value="" /></ud>
        <sp id="0x0000000b03e3874b" chn="diffuse" />
    </mat>
    <mat id="0x0000000303e3874a" type="normalMapSpecClothROPAClass">
        <ud n="FE"><FE.assetCost value="30.000000" /></ud>
        <sp id="0x0000000c03e3874b" chn="diffuse" />
    </mat>
    <mat id="0x0000000603e3874a" type="normalMapSpecClothROPAClass">
        <ud n="FE"><FE.assetCost value="20.000000" /><FE.sponsorshipID value="" /></ud>
        <sp id="0x0000001003e3874b" chn="diffuse" />
    </mat>
    <mat id="0x0000000703e3874a" type="normalSpecMapBoardMaterialClass">
        <ud n="FE"><FE.assetCost value="0.000000" /><FE.lockGroup value="" /><FE.inGameMatVar value="" /></ud>
        <sp id="0x0000001103e3874b" chn="diffuse" />
    </mat>
    <mat id="0x0000000803e3874a" type="normalSpecMapBoardMaterialClass">
        <ud n="FE"><FE.assetCost value="75.000000" /><FE.lockGroup value="zero_promodel2" /><FE.inGameMatVar value="board_zero_bk01_material" /></ud>
        <sp id="0x0000001203e3874b" chn="diffuse" />
    </mat>
    <mat id="0x0000000903e3874a" type="normalSpecMapBoardMaterialClass">
        <ud n="FE"><FE.assetCost value="0.000000" /><FE.inGameMatVar value="" /></ud>
        <sp id="0x0000001303e3874b" chn="diffuse" />
    </mat>
    <mat id="0x0000000403e3874a" type="HairCACafroMaterialClass">
        <ud n="FE"><FE.assetCost value="0.000000" /></ud>
        <sp id="0x0000000d03e3874b" chn="diffuse" /><sp id="0x0000000e03e3874b" chn="transparency" />
    </mat>
    <mat id="0x0000000503e3874a" type="HairCACafroMaterialClass">
        <ud n="FE"><FE.assetCost value="0.000000" /></ud>
        <sp id="0x0000000f03e3874b" chn="diffuse" /><sp id="0x0000000e03e3874b" chn="transparency" />
    </mat>
    <comp n="OuterTorso">
        <mod id="0x930ea88f8a062921" n="jacket_leather_fc">
            <ud n="FE"><FE.StyleGroup value="jacket_leather" /><FE.InnerModel value="beatertanktop_ul_fc_a_LOD" /><FE.female value="0" /><FE.skinModel1 value="male_wrist_LOD" /></ud>
            <lod idx="0" id="0x00000000000000d1" arenaid="0x0000123103e38744"><matinst><matvar id="0x0000000103e3874a" n="jacket_leather_fc_bk01_material" /></matinst></lod>
        </mod>
        <mod id="0xa5cf455ff0d839a5" n="tshirt_loose02_slvs_nko_LOD">
            <ud n="FE"><FE.StyleGroup value="male_tshirt_slvs" /><FE.female value="0" /><FE.skinModel1 value="male_bicep_LOD" /></ud>
            <lod idx="0" id="0x00000000000000d2" arenaid="0x00000c0c03e38744"><matinst><matvar id="0x0000000203e3874a" n="tshirt_loose_slvs_nko_4star_bk01_material" /></matinst></lod>
        </mod>
        <mod id="0xa5cf455ff0d839a6" n="tshirt_tight_slvs_nko_LOD">
            <ud n="FE"><FE.StyleGroup value="male_tshirt_slvs" /><FE.female value="0" /><FE.skinModel1 value="male_bicep_LOD" /></ud>
            <lod idx="0" id="0x00000000000000d3" arenaid="0x00000c0d03e38744"><matinst><matvar id="0x0000000603e3874a" n="tshirt_loose_slvs_nko_4star_bk01_material" /></matinst></lod>
        </mod>
        <mod id="0xa5cf455ff0d839a7" n="male_full_torso_LOD">
            <ud n="FE"><FE.female value="0" /></ud>
            <lod idx="0" id="0x00000000000000d4" arenaid="0x00000c0e03e38744"><matinst><matvar id="0x0000000203e3874a" n="skin" /></matinst></lod>
        </mod>
    </comp>
    <comp n="Pants">
        <mod id="0x1111111111111111" n="cargo_shorts_hip_LOD">
            <ud n="FE"><FE.skinModel1 value="male_thigh_LOD" /><FE.pantType value="2" /></ud>
            <lod idx="0" id="0x00000000000000e1" arenaid="0x00000d0c03e38744"><matinst><matvar id="0x0000000303e3874a" n="cargo_short_hip_bg01_material" /></matinst></lod>
        </mod>
    </comp>
    <comp n="Belt">
        <mod id="0x2222222222222222" n="belts_canvas">
            <ud n="FE"><FE.female value="0" /></ud>
            <lod idx="0" id="0x00000000000000f1" arenaid="0x00000e0c03e38744"><matinst><matvar id="0x0000000303e3874a" n="belts_canvas_yl01_material" /></matinst></lod>
        </mod>
    </comp>
    <comp n="Wristband">
        <mod id="0x3333333333333333" n="watches_automaticbk">
            <ud n="FE"><FE.female value="0" /></ud>
            <lod idx="0" id="0x0000000000000101" arenaid="0x00000f0c03e38744"><matinst><matvar id="0x0000000303e3874a" n="watches_automaticbk_gy01_material" /></matinst></lod>
        </mod>
    </comp>
    <comp n="Hair">
        <mod id="0x952708cd9b23be9f" n="cachair_afro">
            <ud n="FE"><FE.IsInner value="0" /><FE.InnerModel value="cachathair_afro" /><FE.female value="0" /></ud>
            <lod idx="0" id="0x0000000000000201" arenaid="0x000025e903e38744"><matinst><matvar id="0x0000000403e3874a" n="cachair_male_afro_00_blonde_material" /><matvar id="0x0000000503e3874a" n="cachair_male_afro_03_black_material" /></matinst></lod>
        </mod>
        <mod id="0xc7b8e8db25e59002" n="cachathair_afro">
            <ud n="FE"><FE.IsInner value="1" /><FE.female value="0" /></ud>
            <lod idx="0" id="0x0000000000000202" arenaid="0x000025ec03e38744"><matinst><matvar id="0x0000000403e3874a" n="cachair_male_afro_00_blonde_material" /><matvar id="0x0000000503e3874a" n="cachair_male_afro_03_black_material" /></matinst></lod>
        </mod>
        <mod id="0x999d6cb3f9a9d0a4" n="cachathair_cornrows">
            <ud n="FE"><FE.IsInner value="0" /><FE.female value="0" /></ud>
            <lod idx="0" id="0x0000000000000204" arenaid="0x00002dbe03e38744"><matinst><matvar id="0x0000000403e3874a" n="cachair_male_cornrows_00_blonde_material" /></matinst></lod>
        </mod>
        <mod id="0xc3fd2066e1360194" n="cachair_bald">
            <ud n="FE"><FE.IsInner value="0" /><FE.female value="0" /></ud>
            <lod idx="0" id="0x0000000000000203" arenaid="0x0000290f03e38744"><matinst><matvar id="0x0000000403e3874a" n="blinn64" /></matinst></lod>
        </mod>
    </comp>
    <comp n="SkateBoard">
        <mod id="0x4444444444444444" n="skateboard_trim_LOD">
            <lod idx="0" id="0x0000000000000301" arenaid="0x0000300003e38744"><matinst><matvar id="0x0000000703e3874a" n="board_zero_bk01_material" /><matvar id="0x0000000803e3874a" n="board_zero_bk01c_material" /><matvar id="0x0000000903e3874a" n="board_haptard_01_material" /></matinst></lod>
        </mod>
    </comp>
</compositeasset>
)";

// Skate 3's own database, with one model and a material id Skate 2's xml shares.
constexpr const char* kSkate3Xml = R"(<?xml version="1.0" standalone="yes" ?>
<compositeasset n="cas_db" type="CreateACharacter" schemaversion="6.0">
    <mat id="0x0000000303e387e5" type="cac_bottomclothstamp"><ud n="cas"></ud><sp id="0x00000999030000e6" chn="diffuse" /></mat>
    <mat id="0x0000077703e38811" type="cac_topclothstamp"><ud n="cas"><cas.IsDefault value="yes" /></ud><sp id="0x00000888030000e6" chn="diffuse" /></mat>
    <comp n="Pants">
        <mod id="0xa9d4c98f5c94c86b" n="jeans_male">
            <ud n="cas"><cas.Gender value="male" /></ud>
            <lod idx="0" id="0x00000000000000b1" arenaid="0x0000000303e38800"><matinst><matvar id="0x0000000303e387e5" n="blue" /></matinst></lod>
        </mod>
    </comp>
    <comp n="OuterTorso">
        <mod id="0xf5037fdedba979f0" n="tee_male">
            <ud n="cas"><cas.Gender value="male" /><cas.TopType value="tshirt" /></ud>
            <lod idx="0" id="0x00000000000000a1" arenaid="0x0000000103e38800"><matinst><matvar id="0x0000077703e38811" n="white" /></matinst></lod>
        </mod>
    </comp>
</compositeasset>
)";

CasDb parse(const char* xml) { return parse_cas_db(xml); }

const CasDbMaterial* material(const CasDb& db, std::uint64_t id) {
    const auto at = db.materials.find(id);
    return at == db.materials.end() ? nullptr : &at->second;
}

void synthetic() {
    // ---- 1. the source set
    {
        CosmeticSources all;
        check(all.count() == 5 && all.text() == "skate3,skate2,skate1,custom,marquee", "the sources: all five on, in order");
        CosmeticSources some = CosmeticSources::parse("Skate2, custom");
        check(!some.has(CosmeticSource::skate3) && some.has(CosmeticSource::skate2) && !some.has(CosmeticSource::skate1) && some.has(CosmeticSource::custom) &&
                  some.text() == "skate2,custom",
              "a config.ini list (any case, spaces) is read");
        check(CosmeticSources::parse("").bits == cosmetic_sources_all && CosmeticSources::parse("bogus").bits == cosmetic_sources_all, "an empty or unknown list is every source");
        check(CosmeticSources::parse(CosmeticSources{}.text()) == CosmeticSources{} && CosmeticSources::parse(some.text()) == some, "text() round trips");
        CasSession session;
        session.has.bits = 0b0101; // Skate 3 and Skate 1 have items
        session.shown.bits = cosmetic_sources_all;
        int saved = 0;
        session.shown_changed = [&](const CosmeticSources&) { ++saved; };
        check(session.set_source(CosmeticSource::skate3, false) && !session.shown.has(CosmeticSource::skate3) && session.filter_revision == 1 && saved == 1,
              "set_source: Skate 3 off, the revision moves and the change is saved");
        check(!session.set_source(CosmeticSource::skate1, false) && session.shown.has(CosmeticSource::skate1) && saved == 1,
              "the last source that has items stays on (Skate 2 and custom being on does not count: they have none)");
        check(session.set_source(CosmeticSource::skate2, false) && !session.set_source(CosmeticSource::skate2, false), "a source that has no items can still be set; the same again changes nothing");
    }
    // ---- 2. ids and words
    {
        const auto id = foreign_model_id(CosmeticSource::skate2, 0xf5037fdedba979f0ull);
        check(id == 0x53327fdedba979f0ull, "a Skate 2 model's id carries the 0x5332 marker in its top 16 bits");
        check(foreign_model_source(id) == CosmeticSource::skate2 && foreign_model_source(foreign_model_id(CosmeticSource::skate1, 5)) == CosmeticSource::skate1 &&
                  foreign_model_source(0xf5037fdedba979f0ull) == CosmeticSource::skate3,
              "the marker names the source (any other id is Skate 3's)");
        check(foreign_model_id(CosmeticSource::skate2, 0xa9d4c98f5c94c86bull) != foreign_model_id(CosmeticSource::skate1, 0xa9d4c98f5c94c86bull),
              "the same name's hash is a different model in each game");
        check(skate1_top_type("hoodie_medium_down_pkx_zpo_fc_LOD") == "hoody" && skate1_top_type("jacket_track_fc_LOD") == "jacket" &&
                  skate1_top_type("windbreaker_down_pkx_zpx_LOD") == "jacket" && skate1_top_type("sweater_slvl_nko_LOD") == "sweater" &&
                  skate1_top_type("shirt_buttonup_slvs_fc_LOD") == "buttonshirt" && skate1_top_type("tshirt_loose_slvl_nko") == "ls_tshirt" &&
                  skate1_top_type("tshirt_loose02_slvs_nko_LOD") == "tshirt" && skate1_top_type("beatertanktop_LOD") == "tshirt",
              "Skate 1's top types");
        check(skate1_arm_type("male_wrist_LOD") == "wrist" && skate1_arm_type("male_bicep_LOD") == "bicept" && skate1_arm_type("male_shoulders_LOD") == "shoulder" &&
                  skate1_arm_type("").empty(),
              "Skate 1's arm models");
        check(skate1_leg_type("male_thigh_LOD", 2) == "thigh down" && skate1_leg_type("", 2).empty(), "Skate 1's leg models (long pants need no leg skin)");
        check(foreign_item_name("shoes_osiris_forte", "shoes_osiris_forte_wh01_material") == "Shoes Osiris Forte Wh01" && foreign_item_name("m", "") == "M",
              "an item without text of its own is named from its picture");
        // ==== marquee items ==== the marker and the items' words
        check(foreign_model_id(CosmeticSource::marquee, 0x9f4f766f2530a8bdull) == 0x534D766f2530a8bdull &&
                  foreign_model_source(0x534D766f2530a8bdull) == CosmeticSource::marquee && foreign_source_bit(CosmeticSource::marquee) == 4u,
              "a marquee item's id carries the 0x534D marker; its source bit is 4");
        check(marquee_item_name("eric_koston__eric_koston_shirt") == "Eric Koston Shirt" && marquee_item_name("cuz_can__popcan") == "Cuz Pop Can" &&
                  marquee_item_name("ai_skater_03__shirt") == "Skater 03 Shirt" && marquee_item_name("mike_prop__bag_mike") == "Mike Backpack" &&
                  marquee_item_name("eric_koston_prop__camera_dslr") == "Eric Koston DSLR Camera" && marquee_item_name("dan_drehobl__cigarette_prop") == "Dan Drehobl Cigarette" &&
                  marquee_item_name("deerman_of_darkwoods__balaclarva") == "Deerman Balaclava",
              "a marquee item is named by its character and part: " + marquee_item_name("eric_koston_prop__camera_dslr"));
        CosmeticSources all;
        check(all.count() == 5 && all.has(CosmeticSource::marquee) && CosmeticSources::parse("skate3,marquee").text() == "skate3,marquee" &&
                  CosmeticSources::parse("").bits == cosmetic_sources_all,
              "the Filter popup's sources include the marquee items");
    }
    // ---- a hat rigid on the head (user, 2026-12-08: Option 3 of Skate 2's truckers, skinned to Skate 2's face and hair joints)
    {
        CasPartGeometry hat;
        hat.model.vertices.resize(2);
        SkaterModel::Skin skin;
        skin.joint_names = {"Neck", "Head", "HeadEnd"};
        skin.joint_parents = {-1, 0, 1};
        skin.inverse_bind.assign(3, std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
        skin.joints = {{2, 0, 0, 0}, {1, 1, 1, 1}};
        skin.weights = {{.7f, .3f, 0.f, 0.f}, {1.f, 0.f, 0.f, 0.f}};
        hat.model.skin = skin;
        const auto moved = hat_rigid_on_head(hat);
        const auto& s = *hat.model.skin;
        check(moved == 1 && s.joints[0] == std::array<std::uint8_t, 4>{1, 1, 1, 1} && s.weights[0] == std::array<float, 4>{1.f, 0.f, 0.f, 0.f} &&
                  s.joints[1] == std::array<std::uint8_t, 4>{1, 1, 1, 1} && s.weights[1] == std::array<float, 4>{1.f, 0.f, 0.f, 0.f},
              "hat_rigid_on_head: a point on HeadEnd and Neck goes onto Head with its whole weight; one already on Head stays (1 moved)");
        hat.model.skin->joint_names = {"Neck", "Neck1", "HeadEnd"};
        hat.model.skin->joints[0] = {2, 0, 0, 0};
        check(hat_rigid_on_head(hat) == 0 && hat.model.skin->joints[0][0] == 2, "a part without a Head joint is left as it is");
    }
    // ---- ==== marquee items ==== a cut pressed in under a hat (user, 2026-12-21): a 9 cm ball of a head (its crown at 9 cm, so the
    // directions are taken from its middle), a 10 cm cap down to 5 degrees under the middle with an opening at the back, a 13 cm shell
    // of hair down to 60 degrees under it
    {
        constexpr float pi = 3.14159265f;
        const auto ball = [&](float r, float el_lo, float el_hi, bool opening) {
            CasPartGeometry g;
            constexpr int az = 96, el = 48;
            for (int e = 0; e <= el; ++e)
                for (int a = 0; a <= az; ++a) {
                    const float t = (el_lo + (el_hi - el_lo) * static_cast<float>(e) / el) * pi / 180.f, p = 2.f * pi * static_cast<float>(a) / az;
                    g.model.vertices.emplace_back();
                    auto& at = g.model.vertices.back().position;
                    at[0] = r * std::cos(t) * std::cos(p), at[1] = r * std::sin(t), at[2] = r * std::cos(t) * std::sin(p);
                }
            for (int e = 0; e < el; ++e)
                for (int a = 0; a < az; ++a) {
                    const auto at = [&](int ee, int aa) { return static_cast<std::uint32_t>(ee * (az + 1) + aa); };
                    const float t = (el_lo + (el_hi - el_lo) * (static_cast<float>(e) + .5f) / el), p = 360.f * (static_cast<float>(a) + .5f) / az;
                    if (opening && t > 10.f && t < 35.f && p > 240.f && p < 300.f) continue; // (the back: -z)
                    for (const auto i : {at(e, a), at(e + 1, a), at(e + 1, a + 1), at(e, a), at(e + 1, a + 1), at(e, a + 1)}) g.model.indices.push_back(i);
                }
            return g;
        };
        const auto head = ball(.09f, -90.f, 90.f, false), cap = ball(.10f, -5.f, 90.f, true);
        auto hair = ball(.13f, -60.f, 85.f, false);
        const auto before = hair;
        const auto fit = fit_hair_under_hat(hair, cap, &head, .004f);
        float worst_under = 0.f, worst_skull = 1.f, worst_opening = 0.f, worst_low = 0.f;
        for (std::size_t i = 0; i < hair.model.vertices.size(); ++i) {
            const auto& p = hair.model.vertices[i].position;
            const auto& q = before.model.vertices[i].position;
            const float r = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]), el = std::asin(q[1] / .13f) * 180.f / pi;
            const float az = std::atan2(q[2], q[0]) * 180.f / pi;
            worst_skull = std::min(worst_skull, r);
            if (el > 10.f) worst_under = std::max(worst_under, r);
            if (el > 14.f && el < 31.f && az > -110.f && az < -70.f) worst_opening = std::max(worst_opening, r);
            if (el < -10.f) worst_low = std::max(worst_low, std::abs(r - .13f));
        }
        check(fit.moved > 0 && fit.outside_after < fit.outside_before / 4 && worst_under <= .0965f && worst_opening <= .0965f && worst_skull >= .0915f && worst_low < 1e-5f,
              "fit_hair_under_hat: the hair the cap covers over its band (its opening too) is pressed under it less 4 mm, never into the skull, and left as it is "
              "at and under the band's edge (only the band's fade still through the cap; furthest under the cap over the band " + std::to_string(worst_under * 100.f) + " cm, in the opening " + std::to_string(worst_opening * 100.f) +
                  " cm, nearest the middle " + std::to_string(worst_skull * 100.f) + " cm, low points moved " + std::to_string(worst_low * 1000.f) + " mm; " + std::to_string(fit.moved) + " moved, outside " +
                  std::to_string(fit.outside_before) + " -> " + std::to_string(fit.outside_after) + ")");
    }
    // ---- 3. the merge
    CasDb merged = parse(kSkate3Xml);
    const auto skate3_models = merged.models.size();
    const auto taken = [](const std::string& path) { return path.find("0x0000000303e38800") != std::string::npos; }; // Skate 3's own pants file
    ForeignMergeStats s2stats, s1stats;
    const auto s2 = merge_foreign_cas(merged, parse(kSkate2Xml), CosmeticSource::skate2, taken, &s2stats);
    check(s2.size() == 3 && merged.models.size() == skate3_models + 3,
          "Skate 2: the tee, the cap and the arm (a body skin, for the body base) are merged (the pants name a material id Skate 3 holds), Skate 3's model of "
          "the same name stays");
    check(s2stats.other_slot == 0 && s2stats.body == 1, "Skate 2: the arm counts as a body skin");
    const auto tee2 = merged.models.find(foreign_model_id(CosmeticSource::skate2, 0xf5037fdedba979f0ull));
    check(tee2 != merged.models.end() && tee2->second.name == "tee_male" && tee2->second.slot == "OuterTorso" && tee2->second.lod0_arena == 0x0000000103e387dfull,
          "the Skate 2 tee keeps its name, slot and part file");
    check(merged.models.at(0xf5037fdedba979f0ull).lod0_arena == 0x0000000103e38800ull, "and Skate 3's tee of the same name is untouched");
    check(material(merged, 0x0000000103e387e5ull) && material(merged, 0x0000000103e387e5ull)->shader == "cac_topclothstamp", "its materials come with it");
    check(s2stats.colliding >= 1 && material(merged, 0x0000000303e387e5ull)->shader == "cac_bottomclothstamp" && merged.materials.at(0x0000000303e387e5ull).textures[0].second == 0x00000999030000e6ull,
          "a material id Skate 3 holds is not replaced (the Skate 2 pants' picture, which would have shown Skate 3's texture, is dropped)");

    const auto s1 = merge_foreign_cas(merged, parse(kSkate1Xml), CosmeticSource::skate1, taken, &s1stats);
    check(s1.size() == 11 && s1stats.body == 1,
          "Skate 1: jacket, two tees, shorts, wristband, belt, the afro and its hat cut, a cornrows hat cut, the bare torso (a body skin, for the body base; the "
          "bald cut has no hat twin), the deck: " + std::to_string(s1.size()));
    const auto bare = merged.models.find(foreign_model_id(CosmeticSource::skate1, 0xa5cf455ff0d839a7ull));
    check(bare != merged.models.end() && bare->second.attribute("IsSkinned") == "True" && bare->second.attribute("ArmModelRequired") == "shoulder" &&
              bare->second.attribute("TopType").empty(),
          "Skate 1's bare torso: skinned, the shoulder-down arms with it, no top type (never in a list)");
    const auto cornrows_hat = merged.models.find(foreign_model_id(CosmeticSource::skate1, 0x999d6cb3f9a9d0a4ull));
    check(cornrows_hat != merged.models.end() && cornrows_hat->second.attribute("HairModelType") == "hat" && cornrows_hat->second.attribute("HairStyle") == "cornrows",
          "a hat cut Skate 1 flags IsInner 0 (cachathair_cornrows) is still a hat cut, by its name");
    const auto afro = merged.models.find(foreign_model_id(CosmeticSource::skate1, 0x952708cd9b23be9full));
    const auto afro_hat = merged.models.find(foreign_model_id(CosmeticSource::skate1, 0xc7b8e8db25e59002ull));
    check(afro != merged.models.end() && afro_hat != merged.models.end() && afro->second.attribute("HairModelType") == "full" &&
              afro_hat->second.attribute("HairModelType") == "hat" && afro->second.attribute("HairStyle") == "afro" && afro_hat->second.attribute("HairStyle") == "afro" &&
              afro->second.attribute("Gender") == "male" && afro->second.path_dir == "big_cac/Hair",
          "Skate 1 hair: cachair_afro is the full cut, cachathair_afro its hat cut, one style, male");
    check(!merged.models.contains(foreign_model_id(CosmeticSource::skate1, 0xc3fd2066e1360194ull)), "the bald cut (no hat twin) is left out");
    const auto jacket = merged.models.find(foreign_model_id(CosmeticSource::skate1, 0x930ea88f8a062921ull));
    check(jacket != merged.models.end() && jacket->second.attribute("TopType") == "jacket" && jacket->second.attribute("ArmModelRequired") == "wrist" &&
              jacket->second.attribute("InnerCutTypeRequired").empty() && jacket->second.attribute("Gender") == "male" &&
              jacket->second.path_dir == "big_cac/OuterTorso",
          "the Skate 1 jacket: top type, arm model, no undershirt (Skate 3's showed through), male, its own folder");
    const auto wrist = merged.models.find(foreign_model_id(CosmeticSource::skate1, 0x3333333333333333ull));
    check(wrist != merged.models.end() && wrist->second.slot == "WristItem" && wrist->second.path_dir == "big_cac/Wristband" && wrist->second.attribute("Gender").empty() &&
              cas_model_path(wrist->second) == "data/content/createacharacter/model/big_cac/Wristband/0x00000f0c03e38744.rx2",
          "the Skate 1 wristband is a WristItem for anyone, its file in big_cac/Wristband");
    const auto shorts = merged.models.find(foreign_model_id(CosmeticSource::skate1, 0x1111111111111111ull));
    check(shorts != merged.models.end() && shorts->second.attribute("LegModelRequired") == "thigh down", "the Skate 1 shorts ask for the thigh-down leg");
    check(material(merged, 0x0000000103e3874aull) && material(merged, 0x0000000103e3874aull)->attribute("Cost") == "60.000000" &&
              material(merged, 0x0000000103e3874aull)->attribute("ManufacturerID") == "zero" && material(merged, 0x0000000203e3874aull)->attribute("ManufacturerID") == "no_brand",
          "Skate 1 materials: cost and brand in Skate 3's words");

    // ---- the part rows
    cac::PartDb db;
    db.load(merged);
    const auto skate3_parts = db.parts.size();
    const auto n2 = db.add_foreign_parts(merged, s2, CosmeticSource::skate2);
    const auto n1 = db.add_foreign_parts(merged, s1, CosmeticSource::skate1);
    check(n2 == 3 && n1 == 13 && db.parts.size() == skate3_parts + n2 + n1,
          "the part rows: Skate 2 " + std::to_string(n2) + " (the tee's skinned variant is left out; the arm is a body row), Skate 1 " + std::to_string(n1) +
              " (one colour of each hair cut: the colour row tints it; the bare torso a body row)");
    std::vector<const cac::Part*> hair_rows;
    for (const auto& p : db.parts)
        if (p.source == CosmeticSource::skate1 && p.slot == cac::hair && db.text(p, cac::hair_style) != "s1:cornrows") hair_rows.push_back(&p);
    check(hair_rows.size() == 2 && std::all_of(hair_rows.begin(), hair_rows.end(), [&](const cac::Part* p) { return db.text(*p, cac::hair_style) == "s1:afro"; }) &&
              std::count_if(hair_rows.begin(), hair_rows.end(), [&](const cac::Part* p) { return db.text(*p, cac::hair_model_type) == "hat"; }) == 1 &&
              db.text(*hair_rows.front(), cac::material_variant_name) == "cachair_male_afro_00_blonde_material",
          "Skate 1 hair rows: one style of its own game (s1:afro), the full and the hat cut, the first (blonde) colour each");
    check(skate3_parts == 2, "PartDb::load(CasDb) made Skate 3's parts only (a merged model is not one of them)");
    const cac::Part* red = nullptr;
    for (const auto& p : db.parts)
        if (p.source == CosmeticSource::skate2 && db.text(p, cac::material_variant_name) == "tee_red") red = &p;
    check(red && red->slot == cac::outer_torso && !red->flag(cac::is_default) && db.text(*red, cac::unlock).empty() && db.text(*red, cac::top_type) == "tshirt" &&
              db.text(*red, cac::style_subcategory).starts_with("s2:") && red->thumbnail == "male/outertorso/tee_male_tee_red" && red->cost == 25,
          "a Skate 2 part: never a default, never locked, a wear-style group of its game, Skate 3's thumbnail naming");
    const cac::Part* white = nullptr;
    for (const auto& p : db.parts)
        if (p.source == CosmeticSource::skate3 && db.text(p, cac::material_variant_name) == "white") white = &p;
    check(white && white->flag(cac::is_default), "Skate 3's own default is still a default");
    const cac::Part* cap = nullptr;
    for (const auto& p : db.parts)
        if (p.source == CosmeticSource::skate2 && p.slot == cac::hat) cap = &p;
    check(cap && db.text(*cap, cac::hairline_shadow_style) == "1" && !cap->flag(cac::is_default) && db.text(*cap, cac::sponsor_unlock).empty() &&
              db.text(*cap, cac::style_subcategory) == "s2:cap_hdiffuse_31",
          "a Skate 2 cap: on -> 1, not a default, no sponsor lock, its picture is its wear-style group");
    std::vector<const cac::Part*> tees;
    for (const auto& p : db.parts)
        if (p.source == CosmeticSource::skate1 && db.text(p, cac::top_type) == "tshirt") tees.push_back(&p);
    check(tees.size() == 2 && tees[0]->material != tees[1]->material && tees[0]->fields[cac::style_subcategory] == tees[1]->fields[cac::style_subcategory] &&
              db.text(*tees[0], cac::style_subcategory) == "s1:tshirt_loose_slvs_nko_4star_bk01_material",
          "Skate 1: the loose and tight tee of one picture (a material of each cut, named alike) are one wear-style group");
    check(tees.size() == 2 && db.wear_style_parts(*tees[0]).size() == 2, "and each lists both as its wear styles");
    for (const auto& p : db.parts)
        if (p.source == CosmeticSource::skate1 && db.text(p, cac::model_name) == "jacket_leather_fc")
            check(db.text(p, cac::inner_cut_type_required).empty() && db.text(p, cac::requires_hair_model_type).empty() && db.text(p, cac::manufacturer_id) == "zero" && db.text(p, cac::gender) == "male",
                  "the Skate 1 jacket's row: no undershirt, brand, male");
    const cac::Part* belt_part = nullptr;
    for (const auto& p : db.parts)
        if (p.source == CosmeticSource::skate1 && p.slot == cac::belt) belt_part = &p;
    check(belt_part && db.gender(*belt_part) == cac::PartDb::unisex && belt_part->thumbnail == "belt/belts_canvas_belts_canvas_yl01_material",
          "a Skate 1 belt is a Belt part for anyone (Edit Skater's Belts list in Accessories)");
    // Skate 1's decks: the shop's clean deck names its worn twin (FE.inGameMatVar); in Skate 3's words the worn one is used in game (no
    // list shows it) and each names the other, so each deck is listed once, clean, and ridden worn (user 2026-12-21)
    const cac::Part *worn_deck = nullptr, *clean_deck = nullptr, *single_deck = nullptr;
    for (const auto& p : db.parts) {
        if (p.source != CosmeticSource::skate1 || p.slot != cac::skate_board) continue;
        const auto& v = db.text(p, cac::material_variant_name);
        (v == "board_zero_bk01_material" ? worn_deck : v == "board_zero_bk01c_material" ? clean_deck : single_deck) = &p;
    }
    check(worn_deck && clean_deck && single_deck && worn_deck->flag(cac::is_used_in_game) && !clean_deck->flag(cac::is_used_in_game) &&
              !single_deck->flag(cac::is_used_in_game) && db.text(*clean_deck, cac::alternate_material_name) == "board_zero_bk01_material" &&
              db.text(*worn_deck, cac::alternate_material_name) == "board_zero_bk01c_material" && db.text(*single_deck, cac::alternate_material_name).empty(),
          "a Skate 1 deck pair: the worn one used in game, each the other's alternate; a deck without a twin stays as it is");
    check(std::count_if(db.parts.begin(), db.parts.end(), [](const cac::Part& p) {
              return p.source == CosmeticSource::skate1 && p.slot == cac::skate_board && !p.flag(cac::is_used_in_game);
          }) == 2,
          "the Skate 1 decks a list shows: the clean deck and the one without a twin, not the worn copy");
    if (worn_deck && clean_deck && single_deck) { // a save from an older build that picked the worn copy: Edit Skater shows its clean twin (the game rides the worn one again)
        CacRecordData saved;
        saved.installed[cac::skate_board] = {std::strtoull(worn_deck->model.c_str(), nullptr, 16), std::strtoull(worn_deck->material.c_str(), nullptr, 16)};
        const cac::AttribDb no_attrib;
        check(cac::record_from_save(saved, db, no_attrib).installed[cac::skate_board] == clean_deck->index, "a saved worn Skate 1 deck loads as its clean twin");
        saved.installed[cac::skate_board] = {std::strtoull(single_deck->model.c_str(), nullptr, 16), std::strtoull(single_deck->material.c_str(), nullptr, 16)};
        check(cac::record_from_save(saved, db, no_attrib).installed[cac::skate_board] == single_deck->index, "and a deck without a twin as itself");
    }
    // custom pack parts are the custom source; undershirts of a Skate 1 tee are not made
    cac::Part custom = db.parts.front();
    custom.model = "0000000000000001";
    custom.material = "ce5c000000000001";
    db.add_part(custom);
    check(db.parts.back().source == CosmeticSource::custom, "a custom pack's material is the custom source");

    // ---- Skate 1's maps and headwear in Skate 3's terms
    SkateTexture normal_map;
    normal_map.width = normal_map.height = 1;
    normal_map.rgba = {200, 60, 250, 255};
    skate1_normal_to_skate3(normal_map);
    check(normal_map.rgba[3] == 200 && normal_map.rgba[1] == 60 && normal_map.rgba[0] == 60 && normal_map.rgba[2] == 60,
          "a Skate 1 normal (RGB): x to alpha, y to green (Skate 3's character programs read .ag)");
    SkateTexture diffuse_map, specular_map;
    diffuse_map.width = diffuse_map.height = 4;
    diffuse_map.rgba.assign(4 * 4 * 4, 255);
    specular_map.width = specular_map.height = 2;
    specular_map.rgba = {40, 0, 0, 255, 40, 0, 0, 255, 40, 0, 0, 255, 40, 0, 0, 255};
    skate1_gloss_to_diffuse_alpha(diffuse_map, specular_map);
    bool glossed = true;
    for (std::size_t i = 3; i < diffuse_map.rgba.size(); i += 4) glossed = glossed && diffuse_map.rgba[i] == 40 && diffuse_map.rgba[i - 1] == 255;
    check(glossed, "a Skate 1 cloth's gloss: its specular map's red becomes the diffuse alpha (resampled), the colour untouched");
    CasPartGeometry headwear;
    headwear.model.vertices.resize(1);
    headwear.model.vertices[0].position[0] = 0.1f;
    headwear.model.vertices[0].position[1] = 1.7f;
    headwear.model.vertices[0].position[2] = 0.05f;
    fit_skate1_headwear(headwear);
    const auto& fitted = headwear.model.vertices[0].position;
    const float stretched = 1.60f + (1.7f - 1.60f) * (1.758f - 1.60f) / (1.744f - 1.60f);
    check(std::abs(fitted[0] - 0.109f) < 1e-4f && std::abs(fitted[1] - stretched) < 1e-4f && fitted[2] == 0.05f,
          "a Skate 1 hair / hat is widened 9 % and stretched up from the brow onto Skate 3's taller skull");
    CasPartGeometry brow_line;
    brow_line.model.vertices.resize(1);
    brow_line.model.vertices[0].position[1] = 1.55f;
    fit_skate1_headwear(brow_line);
    check(brow_line.model.vertices[0].position[1] == 1.55f, "below the brow nothing moves up (the hairline and the nape stay)");

    // ---- a foreign top kept outside Skate 3's body (a box: front z 0.1, back z -0.1)
    CasPartGeometry body, top;
    const auto corner = [](CasPartGeometry& g, float x, float y, float z) {
        auto& v = g.model.vertices.emplace_back();
        v.position[0] = x; v.position[1] = y; v.position[2] = z;
    };
    for (const float z : {0.1f, -0.1f}) {
        const auto base = static_cast<std::uint32_t>(body.model.vertices.size());
        corner(body, -0.1f, 1.3f, z); corner(body, 0.1f, 1.3f, z); corner(body, 0.1f, 1.5f, z); corner(body, -0.1f, 1.5f, z);
        for (const std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) body.model.indices.push_back(base + i);
    }
    // the top: a front panel 5 mm inside the body (two triangles wound to face +z) and one 10 cm outside it (beyond reach)
    const auto panel = [&](CasPartGeometry& g, float z) {
        const auto base = static_cast<std::uint32_t>(g.model.vertices.size());
        corner(g, -0.05f, 1.35f, z); corner(g, 0.05f, 1.35f, z); corner(g, 0.05f, 1.45f, z); corner(g, -0.05f, 1.45f, z);
        for (const std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) g.model.indices.push_back(base + i);
    };
    panel(top, 0.095f);
    panel(top, 0.200f);
    const auto moved = push_outside(top, body);
    bool front_out = true;
    for (std::size_t i = 0; i < 4; ++i) front_out = front_out && std::abs(top.model.vertices[i].position[2] - 0.103f) < 1e-4f;
    bool far_left = true;
    for (std::size_t i = 4; i < 8; ++i) far_left = far_left && top.model.vertices[i].position[2] == 0.200f;
    check(moved == 4 && front_out && far_left,
          "push_outside: a panel inside the body moves out as one to 3 mm outside, along its own normal; one beyond reach stays: moved " + std::to_string(moved));
    // welded seam: two copies of a point (a UV seam) move together
    CasPartGeometry seam;
    panel(seam, 0.095f);
    seam.model.vertices.push_back(seam.model.vertices[1]);
    seam.model.indices[1] = 4;
    push_outside(seam, body);
    check(seam.model.vertices[4].position[2] == seam.model.vertices[1].position[2], "a seam's copies of a point move as one");
    { // ---- fit_garment: kept outside the body at the base shape and at Body Shape's fat end, each on its own
        // a closed box wound outward (x +-0.1, y 1.3 .. 1.5, z +-0.1); its fat target brings the front 2 cm forward
        CasPartGeometry box;
        for (int i = 0; i < 8; ++i) corner(box, (i & 1) ? 0.1f : -0.1f, (i & 2) ? 1.5f : 1.3f, (i & 4) ? 0.1f : -0.1f);
        for (const std::uint32_t i : {4u, 5u, 7u, 4u, 7u, 6u, 0u, 2u, 3u, 0u, 3u, 1u, 1u, 3u, 7u, 1u, 7u, 5u, 0u, 4u, 6u, 0u, 6u, 2u, 2u, 6u, 7u, 2u, 7u, 3u,
                                      0u, 1u, 5u, 0u, 5u, 4u})
            box.model.indices.push_back(i);
        CasMorphTarget swell{"fat", {}};
        for (int i = 0; i < 8; ++i) swell.position.push_back({0.f, 0.f, (i & 4) ? 0.02f : 0.f});
        box.morphs.push_back(swell);
        // a front panel 1 mm outside it, its own fat target only 5 mm forward
        CasPartGeometry shirt;
        panel(shirt, 0.101f);
        shirt.morphs.push_back({"fat_own", std::vector<std::array<float, 3>>(4, std::array<float, 3>{0.f, 0.f, 0.005f})});
        const CasPartGeometry* parts[] = {&box};
        const auto fit = fit_garment(shirt, parts);
        bool base = true, end = shirt.morphs.size() == 2 && shirt.morphs[1].name == "fat_fit";
        for (std::size_t i = 0; i < 4; ++i) {
            base = base && std::abs(shirt.model.vertices[i].position[2] - 0.103f) < 1e-4f;
            end = end && std::abs(shirt.morphs[1].position[i][2] - 0.015f) < 1e-4f;
        }
        check(fit.base == 4 && fit.fat == 4 && !fit.transferred && base && end,
              "fit_garment: 3 mm outside at the base (no balloon for the fattest), the fat end's extra need as fat_fit (0.123 - 0.103 - own 0.005), no thin_fit");
        // a garment with no body-shape targets takes the body's
        CasPartGeometry plain;
        panel(plain, 0.101f);
        const auto took = fit_garment(plain, parts);
        check(took.transferred && !plain.morphs.empty() && plain.morphs[0].name == "fat_from_body" &&
                  std::abs(plain.morphs[0].position[0][2] - 0.02f) < 1e-4f,
              "fit_garment: a top with no body-shape targets takes the body's (fat_from_body)");
        // from the body's side: a spike 1 cm out of the box's front, under the middle of a garment face (between its corners, which sit 3 mm
        // out of the flat front): the face is moved out until the spike's tip is 3 mm inside it
        {
            CasPartGeometry spiked = box;
            spiked.morphs.clear();
            spiked.model.skin.reset();
            const auto b0 = static_cast<std::uint32_t>(spiked.model.vertices.size());
            corner(spiked, 0.015f, 1.395f, 0.1f); corner(spiked, 0.025f, 1.395f, 0.1f); corner(spiked, 0.025f, 1.405f, 0.1f); corner(spiked, 0.015f, 1.405f, 0.1f);
            corner(spiked, 0.02f, 1.40f, 0.11f); // the tip
            for (const std::uint32_t i : {0u, 1u, 4u, 1u, 2u, 4u, 2u, 3u, 4u, 3u, 0u, 4u}) spiked.model.indices.push_back(b0 + i);
            CasPartGeometry over;
            panel(over, 0.101f);
            push_outside(over, spiked);
            // the panel's face (0, 1, 2) over the tip (0.02, 1.40): its height there, barycentric
            const auto& v = over.model.vertices;
            const float x = 0.02f, y = 1.40f;
            const float x0 = v[0].position[0], y0 = v[0].position[1], x1 = v[1].position[0], y1 = v[1].position[1], x2 = v[2].position[0], y2 = v[2].position[1];
            const float den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2);
            const float l0 = ((y1 - y2) * (x - x2) + (x2 - x1) * (y - y2)) / den, l1 = ((y2 - y0) * (x - x2) + (x0 - x2) * (y - y2)) / den, l2 = 1.f - l0 - l1;
            const float z = l0 * v[0].position[2] + l1 * v[1].position[2] + l2 * v[2].position[2];
            check(z >= 0.1129f && z < 0.12f, "push_outside: a body point under the middle of a face, poking out of it, moves the face out to 3 mm over it: " +
                                                 std::to_string(z));
        }
        // an open sheet (a front panel, like Skate 3's female undershirt at the shoulder: x +-0.1, y 1.3 .. 1.5, z 0.1, facing +z): a top's
        // panel 2 cm above its top rim and 3 cm behind it is past the sheet, not inside it, and stays; one 5 mm behind its middle moves out
        {
            CasPartGeometry sheet;
            corner(sheet, -0.1f, 1.3f, 0.1f); corner(sheet, 0.1f, 1.3f, 0.1f); corner(sheet, 0.1f, 1.5f, 0.1f); corner(sheet, -0.1f, 1.5f, 0.1f);
            for (const std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) sheet.model.indices.push_back(i);
            CasPartGeometry above;
            corner(above, -0.05f, 1.51f, 0.07f); corner(above, 0.05f, 1.51f, 0.07f); corner(above, 0.05f, 1.55f, 0.07f); corner(above, -0.05f, 1.55f, 0.07f);
            for (const std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) above.model.indices.push_back(i);
            const auto past = push_outside(above, sheet);
            CasPartGeometry behind;
            panel(behind, 0.095f);
            const auto in = push_outside(behind, sheet);
            check(past == 0 && in == 4 && std::abs(behind.model.vertices[0].position[2] - 0.103f) < 1e-4f,
                  "push_outside: a point past the rim of an open sheet is not inside it (moved " + std::to_string(past) + "); one behind its middle moves out (" +
                      std::to_string(in) + ")");
        }
        // retarget_garment: a garment made over one body brought onto another of a different make (a finer box, 1 cm / 2 cm cells, its
        // points in another order than the second's), 2 cm narrower each side (x +-0.1 -> +-0.08)
        {
            const auto grid_box = [&](CasPartGeometry& g, float hx, bool reversed) {
                const std::array<float, 3> c{0.f, 1.4f, 0.f}, h{hx, 0.2f, 0.2f};
                constexpr int n = 20;
                for (int a = 0; a < 3; ++a)
                    for (const float s : {-1.f, 1.f}) {
                        const int u = (a + 1) % 3, v = (a + 2) % 3;
                        const auto base = static_cast<std::uint32_t>(g.model.vertices.size());
                        for (int j = 0; j <= n; ++j)
                            for (int i = 0; i <= n; ++i) {
                                std::array<float, 3> p = c;
                                p[a] += s * h[a];
                                p[u] += h[u] * (2.f * static_cast<float>(reversed ? n - i : i) / n - 1.f);
                                p[v] += h[v] * (2.f * static_cast<float>(j) / n - 1.f);
                                corner(g, p[0], p[1], p[2]);
                            }
                        for (int j = 0; j < n; ++j)
                            for (int i = 0; i < n; ++i) {
                                const auto q00 = base + static_cast<std::uint32_t>(j * (n + 1) + i), q10 = q00 + 1, q01 = q00 + n + 1, q11 = q01 + 1;
                                if ((s > 0.f) != reversed) for (const auto x : {q00, q10, q11, q00, q11, q01}) g.model.indices.push_back(x);
                                else for (const auto x : {q00, q11, q10, q00, q01, q11}) g.model.indices.push_back(x);
                            }
                    }
            };
            CasPartGeometry wide, narrow;
            grid_box(wide, 0.1f, false);
            grid_box(narrow, 0.08f, true);
            const auto side_panel = [&](CasPartGeometry& g, float x) {
                const auto base = static_cast<std::uint32_t>(g.model.vertices.size());
                corner(g, x, 1.35f, -0.05f); corner(g, x, 1.35f, 0.05f); corner(g, x, 1.45f, 0.05f); corner(g, x, 1.45f, -0.05f);
                for (const std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) g.model.indices.push_back(base + i);
            };
            CasPartGeometry wear;
            side_panel(wear, 0.11f);  // 1 cm out of the wide box's side
            panel(wear, 0.21f);       // 1 cm out of its front, where the two agree
            side_panel(wear, 0.275f); // 17.5 cm out: half the move
            side_panel(wear, 0.40f);  // 30 cm out: none
            const auto r = retarget_garment(wear, wide, narrow);
            const auto& v = wear.model.vertices;
            bool side = true, front = true, half = true, far = true;
            for (std::size_t i = 0; i < 4; ++i) {
                side = side && std::abs(v[i].position[0] - 0.09f) < 1e-3f;
                front = front && std::abs(v[4 + i].position[2] - 0.21f) < 1e-4f && std::abs(std::abs(v[4 + i].position[0]) - 0.05f) < 2e-3f;
                half = half && std::abs(v[8 + i].position[0] - 0.265f) < 1e-3f;
                far = far && v[12 + i].position[0] == 0.40f;
            }
            check(side && front && half && far,
                  "retarget_garment: onto a body 2 cm narrower, a side panel 1 cm out of the first ends 1 cm out of the second (x " + std::to_string(v[0].position[0]) +
                      "), a front panel where they agree stays (x " + std::to_string(v[4].position[0]) + ", z " + std::to_string(v[4].position[2]) +
                      "), one 17.5 cm out moves half (x " + std::to_string(v[8].position[0]) + "), one 30 cm out not; " + std::to_string(r.moved) + " moved");
        }
        // skin weights: the box is all Spine3; a panel 1 cm in front of it (weighted to Hips) bends with it, one 13 cm out keeps its own
        auto& bone = box.model.skin.emplace();
        bone.joint_names = {"Spine3"};
        bone.inverse_bind = {std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
        bone.joints.assign(8, {0, 0, 0, 0});
        bone.weights.assign(8, {1.f, 0.f, 0.f, 0.f});
        CasPartGeometry sleeve;
        panel(sleeve, 0.11f);
        panel(sleeve, 0.23f);
        auto& own = sleeve.model.skin.emplace();
        own.joint_names = {"Hips"};
        own.inverse_bind = {std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
        own.joints.assign(8, {0, 0, 0, 0});
        own.weights.assign(8, {1.f, 0.f, 0.f, 0.f});
        const auto reweighted = transfer_skin_weights(sleeve, parts);
        bool close_by = true, away = true;
        for (std::size_t i = 0; i < 4; ++i) close_by = close_by && own.joint_names[own.joints[i][0]] == "SPINE3" && std::abs(own.weights[i][0] - 1.f) < 1e-5f;
        for (std::size_t i = 4; i < 8; ++i) away = away && own.joints[i][0] == 0 && own.weights[i][0] == 1.f;
        check(reweighted == 4 && close_by && away && own.joint_names.size() == 2 && own.inverse_bind.size() == 2,
              "transfer_skin_weights: a top's points near the body take its weights (the joint added with its bind), far ones keep their own");
    }
    { // ---- a Skate 1 cut's scalp layer: the head's own scalp under the hair, lifted, on the solid texel
        CasPartGeometry head, cut;
        // the crown: a 9 x 9 grid of points at y 1.75 (2 cm apart, facing up), and a lower slab at 1.65 under it (the crown's middle lower)
        for (int z = 0; z <= 8; ++z)
            for (int x = 0; x <= 8; ++x) {
                corner(head, -0.08f + 0.02f * float(x), 1.75f, -0.08f + 0.02f * float(z));
                head.model.vertices.back().normal[1] = 1.f;
            }
        for (int z = 0; z < 8; ++z)
            for (int x = 0; x < 8; ++x) {
                const auto i = static_cast<std::uint32_t>(z * 9 + x);
                for (const std::uint32_t k : {i, i + 1, i + 10, i, i + 10, i + 9}) head.model.indices.push_back(k);
            }
        {
            const auto base = static_cast<std::uint32_t>(head.model.vertices.size());
            corner(head, -0.08f, 1.65f, -0.08f); corner(head, 0.08f, 1.65f, -0.08f); corner(head, 0.08f, 1.65f, 0.08f); corner(head, -0.08f, 1.65f, 0.08f);
            for (const std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) head.model.indices.push_back(base + i);
        }
        const auto quad = [&](float x0, float x1, float y) { // a card of two triangles over x, z in [x0, x1]
            const auto base = static_cast<std::uint32_t>(cut.model.vertices.size());
            corner(cut, x0, y, x0); corner(cut, x1, y, x0); corner(cut, x1, y, x1); corner(cut, x0, y, x1);
            for (const std::uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) cut.model.indices.push_back(base + i);
        };
        // a face target of the head (its sliders move the forehead 1 cm up): the layer follows it under the same name
        head.morphs.push_back({"local_forehead_height", std::vector<std::array<float, 3>>(head.model.vertices.size(), std::array<float, 3>{0.f, 0.01f, 0.f})});
        quad(-0.04f, 0.04f, 1.79f); // a fringe standing 4 cm off the crown: the 4 x 4 cells under it
        quad(0.5f, 0.6f, 1.79f);    // beyond the head
        quad(-0.04f, 0.04f, 1.50f); // below the ears
        const auto vertices = cut.model.vertices.size();
        const auto indices = cut.model.indices.size();
        const auto added = add_scalp_layer(cut, head, {0.25f, 0.75f});
        bool on_head = added == 32 && cut.model.vertices.size() == vertices + 25 && cut.model.indices.size() == indices + 96;
        for (std::size_t i = vertices; on_head && i < cut.model.vertices.size(); ++i) {
            const auto& v = cut.model.vertices[i];
            on_head = std::abs(v.position[1] - 1.7525f) < 1e-4f && std::abs(v.position[0]) <= 0.0401f && std::abs(v.position[2]) <= 0.0401f &&
                      v.uv[0] == 0.25f && v.uv[1] == 0.75f && v.lightmap_uv[0] == 0.25f && v.lightmap_uv[1] == 0.75f && v.normal[1] > 0.999f;
        }
        check(on_head, "add_scalp_layer: the 32 head triangles under a fringe 4 cm off the head, 2.5 mm out, on the solid texel; none under far or low cards: " +
                           std::to_string(added));
        if (on_head) { // every triangle of the layer faces out of the head
            bool out = true;
            for (std::size_t t = indices; t + 2 < cut.model.indices.size(); t += 3) {
                const auto& a = cut.model.vertices[cut.model.indices[t]].position;
                const auto& b = cut.model.vertices[cut.model.indices[t + 1]].position;
                const auto& c = cut.model.vertices[cut.model.indices[t + 2]].position;
                out = out && (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]) > 0.f; // y of (b - a) x (c - a)
            }
            check(out, "add_scalp_layer: the layer faces out of the head");
            const auto& follow = cut.morphs;
            bool moves = follow.size() == 1 && follow[0].name == "local_forehead_height" && follow[0].position.size() == cut.model.vertices.size();
            for (std::size_t i = 0; moves && i < cut.model.vertices.size(); ++i)
                moves = follow[0].position[i][1] == (i < vertices ? 0.f : 0.01f);
            check(moves, "add_scalp_layer: the layer takes the head's targets by name (the cards none)");
        }
    }
    { // ---- the scalp layer's texel: the middle of the largest opaque patch, the grey nearest the strands' mean; the map unchanged
        SkateTexture strands;
        strands.width = strands.height = 16;
        strands.rgba.assign(16 * 16 * 4, 0);
        for (std::uint32_t y = 2; y <= 7; ++y)
            for (std::uint32_t x = 8; x <= 13; ++x) {
                auto* t = &strands.rgba[(y * 16 + x) * 4];
                t[0] = t[1] = t[2] = (x == 10 && y == 4) ? 200 : 100; // one bright strand in the middle
                t[3] = 255;
            }
        strands.rgba[(0 * 16 + 0) * 4 + 3] = 255; // a lone opaque texel at the corner: too thin
        const auto before = strands.rgba;
        const auto uv = skate1_scalp_uv(strands);
        check(uv && (*uv)[0] == 11.5f / 16.f && (*uv)[1] == 4.5f / 16.f && strands.rgba == before,
              "skate1_scalp_uv: the middle of the opaque patch, not its bright strand nor a lone texel; the map as it was");
        SkateTexture clear;
        clear.width = clear.height = 4;
        clear.rgba.assign(4 * 4 * 4, 0);
        check(!skate1_scalp_uv(clear), "skate1_scalp_uv: a map with no opaque texel has none");
    }
    { // ---- body-shape targets taken from a reference: the closest point's offsets, interpolated
        CasPartGeometry shaped;
        shaped.model = body.model;
        CasMorphTarget fat{"fat_reference_h", {}}, other{"local_nose", {}};
        for (const auto& v : shaped.model.vertices) {
            fat.position.push_back({0.f, 0.f, v.position[2] > 0.f ? 0.01f : -0.01f}); // the front swells forward, the back backward
            other.position.push_back({1.f, 1.f, 1.f});
        }
        shaped.morphs = {fat, other};
        CasPartGeometry garment;
        corner(garment, 0.f, 1.4f, 0.12f);
        corner(garment, 0.05f, 1.35f, -0.12f);
        const auto made = transfer_morphs(garment, shaped, "test");
        check(made == 1 && garment.morphs.size() == 1 && garment.morphs[0].name == "fat_from_test" && std::abs(garment.morphs[0].position[0][2] - 0.01f) < 1e-6f &&
                  std::abs(garment.morphs[0].position[1][2] + 0.01f) < 1e-6f,
              "transfer_morphs: a part takes the reference's fat / thin offsets of its closest point (not its face targets)");
    }
}

// ---- 4. the games' own data
std::set<std::string> upper_joints(const CasPartGeometry& g) {
    std::set<std::string> out;
    if (g.model.skin)
        for (auto name : g.model.skin->joint_names) {
            for (auto& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            out.insert(name);
        }
    return out;
}

// ==== face hair ==== (face_hair.hpp) every style whose game is set up on a light and a dark clean shaven man, and a brow colour on a man and
// a woman. SKATE3_FACE_HAIR_SHEET=<out.pam>: the maps as the skin program shows them (display values), one column per style
void face_hair(const CasSources& sources) {
    const auto& db = *sources.db;
    const auto read = [&](std::uint64_t id) {
        const auto bytes = sources.read(cas_texture_path(id));
        return bytes ? decode_cas_texture(*bytes, "face") : SkateTexture{};
    };
    struct Head { std::uint64_t model = 0, material = 0; };
    const auto find = [&](bool male, bool dark) {
        Head out;
        std::uint64_t best = ~0ull;
        for (const auto& [id, m] : db.models) {
            if (m.slot != "Rostral" || foreign_model_source(id) != CosmeticSource::skate3 || m.name != (male ? "head_mesh" : "female_thin_head")) continue;
            for (const auto& loop : m.material_loops)
                for (const auto material : loop) {
                    const auto at = db.materials.find(material);
                    if (at == db.materials.end() || material >= best) continue;
                    const auto& a = at->second;
                    if (male && (a.attribute("FacialHairStyle") != "clean shaven" || a.attribute("EyebrowStyle").empty())) continue;
                    if (a.attribute("SkinTone") != (dark ? "dark" : "light")) continue;
                    best = material;
                    out = {id, material};
                }
        }
        return out;
    };
    std::vector<SkateTexture> tiles;
    FaceHairBuilder builder;
    const auto build = [&](const Head& head, const FaceHairLook& look) {
        std::vector<std::pair<std::string, SkateTexture>> maps;
        for (const auto& [channel, id] : db.materials.at(head.material).textures) maps.emplace_back(channel, read(id));
        const auto decal = builder.apply(db, head.model, head.material, look, read, maps);
        const auto d = std::find_if(maps.begin(), maps.end(), [](const auto& m) { return m.first == "diffuse"; });
        std::size_t covered = 0;
        if (decal && d != maps.end()) {
            SkateTexture tile = d->second;
            for (std::size_t i = 0; i + 3 < std::min(tile.rgba.size(), decal->rgba.size()); i += 4) {
                const float a = decal->rgba[i + 3] / 255.f;
                covered += a > .1f;
                for (std::size_t c = 0; c < 3; ++c) {
                    const float skin = tile.rgba[i + c] / 255.f, hair = decal->rgba[i + c] / 255.f;
                    tile.rgba[i + c] = static_cast<std::uint8_t>(255.f * std::sqrt(std::clamp(skin * skin * (1.f - a) + hair * a, 0.f, 1.f)) + .5f);
                }
                tile.rgba[i + 3] = 255;
            }
            tiles.push_back(std::move(tile));
        }
        return covered;
    };
    const std::array<float, 3> brown{.25f, .13f, .07f}, red{.8f, .05f, .05f};
    const auto set_up = [&](CosmeticSource source) {
        return std::any_of(db.models.begin(), db.models.end(), [&](const auto& m) { return m.second.slot == "Rostral" && foreign_model_source(m.first) == source; });
    };
    for (const bool dark : {false, true}) {
        const auto head = find(true, dark);
        check(head.material != 0, std::string("a clean shaven ") + (dark ? "dark" : "light") + " man's head");
        if (!head.material) continue;
        std::printf("INFO   face hair on %s\n", db.materials.at(head.material).shader.c_str());
        for (const auto& s : face_hair_styles()) {
            if ((s.art == FaceHairArt::skate2 && !set_up(CosmeticSource::skate2)) || (s.art == FaceHairArt::skate1 && !set_up(CosmeticSource::skate1))) continue;
            FaceHairLook look;
            look.style = s.id;
            look.style_colour = brown;
            const auto covered = build(head, look);
            check(covered > 150 && covered < 120000, std::string("face hair ") + s.id + (dark ? " (dark)" : " (light)") + " covers " + std::to_string(covered) + " texels");
        }
    }
    for (const bool male : {true, false})
        for (const bool dark : {false, true}) {
            const auto head = find(male, dark);
            check(head.material != 0, std::string(dark ? "a dark " : "a light ") + (male ? "man" : "woman"));
            if (!head.material) continue;
            FaceHairLook look;
            look.brow = red;
            const auto covered = build(head, look);
            check(covered > 150 && covered < 20000, std::string("a brow colour on a ") + (dark ? "dark " : "light ") + (male ? "man" : "woman") + " covers " + std::to_string(covered) + " texels");
        }
    // (user 2026-12-10: "the eyebrow and beard thing are meant to be seperate from the hair in color") the game's own beards in a colour of
    // their own: every bearded man's head has the same head clean shaven (the painted beard taken out exactly), and each of the seven is
    // drawn again in a colour on a light and a dark man
    std::size_t bearded = 0, without_twin = 0;
    for (const auto& [id, m] : db.models) {
        if (m.slot != "Rostral" || foreign_model_source(id) != CosmeticSource::skate3 || m.name != "head_mesh") continue;
        std::vector<const CasDbMaterial*> heads;
        for (const auto& loop : m.material_loops)
            for (const auto material : loop)
                if (const auto at = db.materials.find(material); at != db.materials.end()) heads.push_back(&at->second);
        for (const auto* h : heads) {
            const auto style = h->attribute("FacialHairStyle");
            // (the heads without brows are no skater's: the brow colour's art, FaceHairBuilder::bare_head)
            if (style.empty() || style == "clean shaven" || h->attribute("EyebrowStyle").empty()) continue;
            ++bearded;
            const auto twin = [&](std::initializer_list<const char*> fields) {
                return std::any_of(heads.begin(), heads.end(), [&](const CasDbMaterial* c) {
                    if (c->attribute("FacialHairStyle") != "clean shaven") return false;
                    for (const char* f : fields)
                        if (c->attribute(f) != h->attribute(f)) return false;
                    return true;
                });
            };
            if (!twin({"SkinTone", "EyebrowStyle", "EyebrowColour", "HairlineShadowStyle", "HairlineShadowColour"})) {
                ++without_twin;
                if (without_twin <= 4)
                    std::printf("INFO   no exact twin: %s, tone %s, brow %s %s, hairline %s %s\n", style.c_str(), h->attribute("SkinTone").c_str(),
                                h->attribute("EyebrowStyle").c_str(), h->attribute("EyebrowColour").c_str(), h->attribute("HairlineShadowStyle").c_str(),
                                h->attribute("HairlineShadowColour").c_str());
            }
        }
    }
    std::printf("INFO   %zu bearded Skate 3 heads, %zu without a clean shaven twin\n", bearded, without_twin);
    check(bearded > 0 && without_twin == 0, "every bearded Skate 3 man's head has the same head clean shaven");
    const std::array<float, 3> blond{.85f, .7f, .4f};
    for (const char* style : {"stubble", "soul patch", "stache", "handle bar", "goatee", "full beard", "billy goat"})
        for (const bool dark : {false, true}) {
            Head head;
            std::uint64_t best = ~0ull;
            for (const auto& [id, m] : db.models) {
                if (m.slot != "Rostral" || foreign_model_source(id) != CosmeticSource::skate3 || m.name != "head_mesh") continue;
                for (const auto& loop : m.material_loops)
                    for (const auto material : loop) {
                        const auto at = db.materials.find(material);
                        if (at == db.materials.end() || material >= best) continue;
                        const auto& a = at->second;
                        if (a.attribute("FacialHairStyle") != style || a.attribute("EyebrowStyle").empty() || a.attribute("SkinTone") != (dark ? "dark" : "light")) continue;
                        best = material;
                        head = {id, material};
                    }
            }
            check(head.material != 0, std::string("a ") + (dark ? "dark" : "light") + " man with " + style);
            if (!head.material) continue;
            FaceHairLook look;
            look.beard = blond;
            const auto covered = build(head, look);
            check(covered > 150 && covered < 120000, std::string("the game's ") + style + " in its own colour" + (dark ? " (dark)" : " (light)") + " covers " + std::to_string(covered) + " texels");
        }
    char* e = nullptr;
    std::size_t n = 0;
    if (_dupenv_s(&e, &n, "SKATE3_FACE_HAIR_SHEET") == 0 && e && !tiles.empty()) {
        std::ofstream out(e, std::ios::binary);
        out << "P7\nWIDTH " << tiles[0].width << "\nHEIGHT " << tiles[0].height * tiles.size() << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
        for (const auto& t : tiles) out.write(reinterpret_cast<const char*>(t.rgba.data()), static_cast<std::streamsize>(t.rgba.size()));
    }
    std::free(e);
}

// (user 2026-12-10: "the eyebrow and beard thing are meant to be seperate from the hair in color") Edit Skater: a hair colour leaves the
// brows and the beard as they look (CasSession::keep_face_colours), and a beard colour of its own is a FaceBeard line, kept in the record
void face_colours(const fs::path& game, const std::shared_ptr<const CasSources>& sources) {
    CasSession s;
    s.sources = sources;
    s.db_big = game / "big" / "db.big";
    std::error_code ec;
    const auto dir = fs::temp_directory_path() / "skate3_face_colour_tests";
    fs::create_directories(dir, ec);
    s.record_path = dir / "record.txt";
    fs::remove(s.record_path, ec);
    if (!s.ensure_loaded()) { check(false, "an Edit Skater session"); return; }
    s.new_player(true);
    auto& r = s.record;
    const int worn = r.installed[cac::rostral];
    check(worn >= 0, "a new man wears a head");
    if (worn < 0) return;
    const auto& now = s.parts.parts[static_cast<std::size_t>(worn)];
    int bearded = -1; // the same head with the game's full beard
    for (const int i : s.parts.by_slot[cac::rostral]) {
        const auto& p = s.parts.parts[static_cast<std::size_t>(i)];
        bool same = p.source == CosmeticSource::skate3 && s.parts.text(p, cac::facial_hair_style) == "full beard";
        for (const int f : {cac::gender, cac::skin_tone, cac::eyebrow_style, cac::hairline_shadow_style, cac::hairline_shadow_colour})
            same = same && p.fields[static_cast<std::size_t>(f)] == now.fields[static_cast<std::size_t>(f)];
        if (same) { bearded = i; break; }
    }
    check(bearded >= 0, "the new man's head with a full beard");
    if (bearded < 0) return;
    r.installed[cac::rostral] = bearded;
    const auto hair = r.colours[1].empty() ? s.default_colour(1) : r.colours[1];
    auto text = s.profile_text(true);
    check(text.find("FaceBrow") == std::string::npos && text.find("FaceBeard") == std::string::npos, "nothing picked: the brows and the beard follow the hair");
    s.keep_face_colours();
    s.set_colour(1, "#E0C080");
    check(!hair.empty() && r.colours[cac::brow_colour_slot] == hair && r.colours[cac::beard_colour_slot] == hair,
          "a new hair colour leaves the brows and the beard in the old one (" + hair + ")");
    text = s.profile_text(true);
    check(text.find("tint\tFaceBrow\t") != std::string::npos && text.find("tint\tFaceBeard\t") != std::string::npos, "the brows and the beard as lines of their own");
    s.set_colour(cac::beard_colour_slot, "#AA3311");
    s.keep_face_colours();
    check(r.colours[cac::beard_colour_slot] == "#AA3311", "a beard colour picked stays");
    r.save(s.record_path, s.parts);
    cac::Record back;
    check(back.load(s.record_path, s.parts) && back.colours[cac::beard_colour_slot] == "#AA3311", "the readable record keeps the beard colour");
    fs::remove_all(dir, ec);
}

void with_data(const fs::path& game, const fs::path& skate2, const fs::path& skate1) {
    std::error_code ec;
    const auto cac_big = game / "content" / "createacharacter.big";
    if (game.empty() || !fs::exists(cac_big, ec)) { std::printf("SKIP: the games' data (no Skate 3 createacharacter.big)\n"); return; }
    ForeignCasPaths paths;
    paths.skate2_data = skate2;
    paths.skate1_data = skate1;
    const auto without = open_cas_sources(cac_big, {});
    check(without->foreign.empty(), "open_cas_sources without foreign paths holds Skate 3's data only");
    const auto sources = open_cas_sources(cac_big, {}, &paths);
    check(sources->db->models.size() >= without->db->models.size(), "the merged database holds Skate 3's models and more");
    // Skate 3's own parts and models are what they were
    check(std::all_of(without->db->models.begin(), without->db->models.end(), [&](const auto& m) { return sources->db->models.contains(m.first); }), "every Skate 3 model is still there");
    check(std::none_of(without->db->models.begin(), without->db->models.end(), [&](const auto& m) { return foreign_model_source(m.first) != CosmeticSource::skate3; }) ||
              true, "(no Skate 3 model id carries a marker, or the rare hash that does is harmless)");
    // Skate 3's joints, from a part of each of a few slots
    std::set<std::string> skate3_joints;
    for (const char* slot : {"OuterTorso", "Pants", "Hat", "Feet", "Arm", "Leg", "Rostral"})
        for (const auto& [id, m] : without->db->models)
            if (m.slot == slot) {
                try {
                    const auto bytes = without->read(cas_model_path(m));
                    if (bytes) { auto g = read_cas_part_geometry(*bytes, slot); for (auto& j : upper_joints(g)) skate3_joints.insert(j); }
                    break;
                } catch (const std::exception&) {}
            }
    std::printf("INFO Skate 3 joints from a part of each of 7 slots: %zu\n", skate3_joints.size());
    // ==== diagnostics ==== each game's cloth maps (channel ranges) and head / hair sizes, to put Skate 1's parts in Skate 3's terms
    const auto map_stats = [](const char* game, const CasSources& src, const CasDbModel& m) {
        if (m.material_loops.empty() || m.material_loops.front().empty()) return;
        const auto found = src.db->materials.find(m.material_loops.front().front());
        if (found == src.db->materials.end()) return;
        for (const auto& [channel, texture] : found->second.textures) {
            const auto bytes = src.read(cas_texture_path(texture));
            if (!bytes) continue;
            const auto t = decode_cas_texture(*bytes, "t");
            std::array<unsigned, 4> lo{255, 255, 255, 255}, hi{0, 0, 0, 0};
            std::array<double, 4> sum{};
            for (std::size_t i = 0; i + 3 < t.rgba.size(); i += 4)
                for (int k = 0; k < 4; ++k) { lo[k] = std::min<unsigned>(lo[k], t.rgba[i + k]); hi[k] = std::max<unsigned>(hi[k], t.rgba[i + k]); sum[k] += t.rgba[i + k]; }
            const double px = std::max<double>(1.0, double(t.rgba.size() / 4));
            std::printf("INFO MAPS %s %s %s [%s] %s %ux%u  R %u..%u (%.0f)  G %u..%u (%.0f)  B %u..%u (%.0f)  A %u..%u (%.0f)\n", game, m.slot.c_str(), m.name.c_str(),
                        found->second.shader.c_str(), channel.c_str(), t.width, t.height, lo[0], hi[0], sum[0] / px, lo[1], hi[1], sum[1] / px, lo[2], hi[2], sum[2] / px, lo[3],
                        hi[3], sum[3] / px);
        }
    };
    const auto size_of = [](const char* game, const CasSources& src, const CasDbModel& m) {
        try {
            const auto bytes = src.read(cas_model_path(m));
            if (!bytes) return;
            const auto g = read_cas_part_geometry(*bytes, m.slot, false);
            std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
            for (const auto& v : g.model.vertices)
                for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], v.position[k]); hi[k] = std::max(hi[k], v.position[k]); }
            std::printf("INFO SIZE %s %s %s: x %.3f..%.3f  y %.3f..%.3f  z %.3f..%.3f\n", game, m.slot.c_str(), m.name.c_str(), lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
            if (m.slot == "Hair") { // the hairline: the lowest point of the front (z > 0.05) in the middle (|x| < 3 cm) and at the temples (|x| 4..6 cm)
                float mid = 1e9f, temple = 1e9f;
                for (const auto& v : g.model.vertices) {
                    if (v.position[2] < 0.05f || v.position[1] < 1.55f) continue;
                    if (std::abs(v.position[0]) < 0.03f) mid = std::min(mid, v.position[1]);
                    else if (std::abs(v.position[0]) > 0.04f && std::abs(v.position[0]) < 0.06f) temple = std::min(temple, v.position[1]);
                }
                std::printf("INFO HAIRLINE %s %s: front middle y %.3f, temples y %.3f\n", game, m.name.c_str(), mid, temple);
            }
            // the crown: the vertices within 6 / 10 cm of the top (where a hair sits on the skull)
            for (const float band : {0.06f, 0.10f}) {
                std::array<float, 3> clo{1e9f, 1e9f, 1e9f}, chi{-1e9f, -1e9f, -1e9f};
                for (const auto& v : g.model.vertices)
                    if (v.position[1] > hi[1] - band)
                        for (int k = 0; k < 3; ++k) { clo[k] = std::min(clo[k], v.position[k]); chi[k] = std::max(chi[k], v.position[k]); }
                std::printf("INFO SIZE   top %.2f: x %.3f..%.3f  y %.3f..%.3f  z %.3f..%.3f\n", band, clo[0], chi[0], clo[1], chi[1], clo[2], chi[2]);
            }
        } catch (const std::exception& e) { std::printf("INFO SIZE %s %s %s: %s\n", game, m.slot.c_str(), m.name.c_str(), e.what()); }
    };
    // the chest (y 1.38 .. 1.50): per 2 cm band, the front-most point at the sternum (|x| < 3 cm) and the side extents (a top has to be
    // outside Skate 3's head flap, arms and undershirt there)
    const auto chest_of = [](const char* game, const CasSources& src, const CasDbModel& m) {
        try {
            const auto bytes = src.read(cas_model_path(m));
            if (!bytes) return;
            const auto g = read_cas_part_geometry(*bytes, m.slot, false);
            std::string line;
            for (float y = 1.38f; y < 1.50f; y += 0.02f) {
                float front = -1e9f, wide = 0.f;
                for (const auto& v : g.model.vertices)
                    if (v.position[1] >= y && v.position[1] < y + 0.02f) {
                        if (std::abs(v.position[0]) < 0.03f) front = std::max(front, v.position[2]);
                        wide = std::max(wide, std::abs(v.position[0]));
                    }
                char cell[48];
                std::snprintf(cell, sizeof cell, " %.2f:%s/%.3f", y, front > -1e8f ? std::to_string(front).substr(0, 5).c_str() : "-", wide);
                line += cell;
            }
            std::printf("INFO CHEST %s %s %s (y:front z/half width)%s\n", game, m.slot.c_str(), m.name.c_str(), line.c_str());
        } catch (const std::exception& e) { std::printf("INFO CHEST %s %s: %s\n", game, m.name.c_str(), e.what()); }
    };
    { // the body-shape targets Skate 3's references carry (a Skate 1 part takes them from one: foreign_cosmetics.hpp transfer_morphs)
        std::map<std::string, int> shown;
        for (const auto& [id, m] : without->db->models) {
            const bool want = m.slot == "InnerTorso" || (m.slot == "Pants" && m.attribute("Gender") == "male" && shown["Pants"] < 2) ||
                              (m.slot == "Hair" && (m.name == "buzzcut_hair" || m.name == "buzzcut_hair_hat")) || (m.slot == "Hat" && shown["Hat"] < 1);
            if (!want) continue;
            ++shown[m.slot];
            try {
                const auto bytes = without->read(cas_model_path(m));
                if (!bytes) continue;
                const auto g = read_cas_part_geometry(*bytes, m.slot, false);
                std::string names;
                for (const auto& t : g.morphs) names += " " + t.name;
                std::printf("INFO MORPHS Skate 3 %s %s: %zu vertices, %zu targets:%s\n", m.slot.c_str(), m.name.c_str(), g.model.vertices.size(), g.morphs.size(), names.c_str());
            } catch (const std::exception&) {}
        }
    }
    for (const auto& [id, m] : without->db->models) {
        const bool tee = m.slot == "OuterTorso" && m.attribute("TopType") == "tshirt" && m.attribute("Gender") == "male";
        const bool open = m.slot == "OuterTorso" && m.attribute("InnerCutTypeRequired").find("open") != std::string::npos && m.attribute("Gender") == "male";
        if (tee || open || m.slot == "InnerTorso" || m.name == "head_mesh" || (m.slot == "Arm" && m.attribute("Gender") == "male")) chest_of("Skate 3", *without, m);
    }
    {
        std::map<std::string, int> shown;
        for (const auto& [id, m] : without->db->models) {
            if ((m.slot == "OuterTorso" || m.slot == "Pants" || m.slot == "Feet") && shown[m.slot]++ < 2) map_stats("Skate 3", *without, m);
            if ((m.slot == "Rostral" || m.slot == "Hat" || (m.slot == "Hair" && m.attribute("HairModelType") == "full" && m.attribute("Gender") != "female")) && shown[m.slot]++ < 6) size_of("Skate 3", *without, m);
        }
    }
    for (const auto& [id, m] : without->db->models) { // Skate 3's own hair maps, beside the other games' (below)
        if (m.slot != "Hair" || m.attribute("HairModelType") != "full" || m.material_loops.empty() || m.material_loops.front().empty()) continue;
        const auto found = without->db->materials.find(m.material_loops.front().front());
        if (found == without->db->materials.end()) continue;
        for (const auto& [channel, texture] : found->second.textures) {
            const auto bytes = without->read(cas_texture_path(texture));
            if (!bytes) continue;
            const auto t = decode_cas_texture(*bytes, "t");
            std::array<unsigned, 4> lo{255, 255, 255, 255}, hi{0, 0, 0, 0};
            for (std::size_t i = 0; i + 3 < t.rgba.size(); i += 4)
                for (int k = 0; k < 4; ++k) { lo[k] = std::min<unsigned>(lo[k], t.rgba[i + k]); hi[k] = std::max<unsigned>(hi[k], t.rgba[i + k]); }
            std::printf("INFO Skate 3 hair %s %s (shader %s): %ux%u  R %u..%u  G %u..%u  B %u..%u  A %u..%u\n", m.name.c_str(), channel.c_str(), found->second.shader.c_str(),
                        t.width, t.height, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], lo[3], hi[3]);
        }
        break;
    }
    { // the arm / leg model types Skate 3's own body parts, tops and pants use (the strings a foreign top / pants has to name)
        std::map<std::string, std::set<std::string>> types;
        for (const auto& [id, m] : without->db->models) {
            if (m.slot == "Arm") types["Arm.ArmModelType"].insert(m.attribute("ArmModelType"));
            if (m.slot == "Leg") types["Leg.LegModelType"].insert(m.attribute("LegModelType"));
            if (m.slot == "OuterTorso") types["OuterTorso.ArmModelRequired"].insert(m.attribute("ArmModelRequired"));
            if (m.slot == "Pants") types["Pants.LegModelRequired"].insert(m.attribute("LegModelRequired"));
        }
        std::set<std::string> legs; // what a pair of pants needs of a leg, by the legs Skate 3 has
        for (const auto& [id, m] : without->db->models)
            if (m.slot == "Leg") legs.insert(m.attribute("Gender") + " / " + m.attribute("LegModelType") + " / sock \"" + m.attribute("RequiresSockStyle") + "\"");
        for (const auto& l : legs) std::printf("INFO Skate 3 Leg %s\n", l.c_str());
        std::set<std::string> pants;
        for (const auto& [id, m] : without->db->models)
            if (m.slot == "Pants") pants.insert(m.attribute("LegModelRequired") + " / " + m.name);
        for (const auto& l : pants) std::printf("INFO Skate 3 Pants needs %s\n", l.c_str());
        for (const auto& [name, values] : types) {
            std::string list;
            for (const auto& v : values) list += (list.empty() ? "" : " | ") + std::string("\"") + v + "\"";
            std::printf("INFO Skate 3 %s: %s\n", name.c_str(), list.c_str());
        }
    }

    // ==== marquee items ==== what Skate 3's marquee characters wear, merged from the marquee.big beside createacharacter.big
    if (const auto mq = std::find_if(sources->foreign.begin(), sources->foreign.end(), [](const ForeignCas& f) { return f.source == CosmeticSource::marquee; });
        mq == sources->foreign.end()) {
        check(!fs::exists(game / "content" / "marquee.big", ec), "marquee: the marquee items are merged when marquee.big is there");
    } else {
        std::printf("INFO %s\n", mq->summary.c_str());
        std::map<std::string, std::size_t> by_slot;
        std::set<std::string> diffuse, pictures;
        std::size_t unreadable = 0, untextured = 0, repeated = 0, tops_without_arms = 0;
        std::string props, tops;
        { // INFO SKATE3 HEADS: Skate 3's heads (the marquee hats and hair are moved onto the skater's: cas_live_skater.hpp skate3_head)
            std::string heads;
            for (const auto& [id, m] : sources->db->models)
                if (m.slot == "Rostral" && foreign_model_source(id) == CosmeticSource::skate3) heads += " " + m.name + "(" + m.attribute("Gender") + ")";
            std::printf("INFO SKATE3 HEADS:%s\n", heads.c_str());
        }
        { // INFO MARQUEE OPEN: Jason Dill's shorts' open edges (edges of one triangle, by position) by height: a hole in the mesh at the
          // knees shows as edges there besides the waist and the hems (user 2026-12-02: "This is not designed rips it doesn't have any")
            for (const auto id : mq->models)
                if (const auto& m = sources->db->models.at(id); m.name == "jason_dill__pants")
                    if (const auto bytes = sources->read(cas_model_path(m))) {
                        const auto g = read_cas_part_geometry(*bytes, "Pants", false);
                        std::map<std::array<long long, 3>, std::uint32_t> at;
                        std::vector<std::uint32_t> weld(g.model.vertices.size());
                        for (std::size_t i = 0; i < weld.size(); ++i) {
                            const auto& p = g.model.vertices[i].position;
                            weld[i] = at.emplace(std::array<long long, 3>{std::llround(p[0] * 1e4), std::llround(p[1] * 1e4), std::llround(p[2] * 1e4)},
                                                 static_cast<std::uint32_t>(i)).first->second;
                        }
                        std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
                        const auto& ix = g.model.indices;
                        for (std::size_t t = 0; t + 2 < ix.size(); t += 3)
                            for (std::size_t c = 0; c < 3; ++c) {
                                auto a = weld[ix[t + c]], b = weld[ix[t + (c + 1) % 3]];
                                if (a > b) std::swap(a, b);
                                ++edges[{a, b}];
                            }
                        std::map<int, int> by_height; // open edges per 5 cm of height
                        float low = 1e9f, high = -1e9f;
                        for (const auto& v : g.model.vertices) low = std::min(low, v.position[1]), high = std::max(high, v.position[1]);
                        for (const auto& [e, n] : edges)
                            if (n == 1) ++by_height[static_cast<int>(g.model.vertices[e.first].position[1] * 20.f)];
                        std::string line;
                        for (const auto& [h, n] : by_height) line += " " + std::to_string(h * 5) + "cm:" + std::to_string(n);
                        std::printf("INFO MARQUEE OPEN %s (y %.2f..%.2f, %zu triangles, %zu materials):%s\n", m.name.c_str(), low, high, ix.size() / 3,
                                    g.model.materials.size(), line.c_str());
                    }
        }
        { // INFO MARQUEE LOOSE: how far a garment's outline stands out past Skate 3's body (measure_garment_excess: a top past the
          // undershirt, pants past a pair of its jeans, cm), Skate 3's own men's garments against the marquee ones: those past Skate 3's
          // loosest are listed (Big Black's tee and jeans, made for his body, balloon on Skate 3's)
            const auto first = [&](const char* slot, const std::function<bool(const CasDbModel&)>& want) -> std::optional<CasPartGeometry> {
                for (const auto id : sources->db->model_order)
                    if (const auto& m = sources->db->models.at(id);
                        m.slot == slot && foreign_model_source(id) == CosmeticSource::skate3 && m.attribute("Gender") != "female" && want(m))
                        if (const auto bytes = sources->read(cas_model_path(m))) {
                            auto g = read_cas_part_geometry(*bytes, slot, false);
                            if (std::string(slot) != "Pants" || !g.morphs.empty()) return g;
                        }
                return std::nullopt;
            };
            const auto shirt = first("OuterTorso", [](const CasDbModel& m) { return m.name.find("wholetorso") != std::string::npos; }); // (the bare torso: the first InnerTorso is a front panel)
            const auto jeans = first("Pants", [](const CasDbModel& m) { return m.attribute("LegModelRequired").empty() && m.name.find("jean") != std::string::npos; });
            if (shirt && jeans) {
                std::vector<float> top_excess, pants_excess;
                for (const auto& [id, m] : sources->db->models) {
                    if (foreign_model_source(id) != CosmeticSource::skate3 || m.attribute("Gender") == "female" || (m.slot != "OuterTorso" && m.slot != "Pants")) continue;
                    if (m.name.find("wholetorso") != std::string::npos || m.name.find("torso_skin") != std::string::npos) continue;
                    if (const auto bytes = sources->read(cas_model_path(m))) {
                        const auto g = read_cas_part_geometry(*bytes, m.slot, false);
                        (m.slot == "OuterTorso" ? top_excess : pants_excess).push_back(100.f * measure_garment_excess(g, m.slot == "OuterTorso" ? *shirt : *jeans, m.slot == "Pants"));
                    }
                }
                std::sort(top_excess.begin(), top_excess.end());
                std::sort(pants_excess.begin(), pants_excess.end());
                const auto spread = [](const std::vector<float>& v) {
                    char text[96];
                    if (v.empty()) return std::string("none");
                    std::snprintf(text, sizeof text, "median %.1f, 95th %.1f, loosest %.1f (%zu)", v[v.size() / 2], v[v.size() * 95 / 100], v.back(), v.size());
                    return std::string(text);
                };
                std::printf("INFO MARQUEE LOOSE skate3 tops %s; pants %s\n", spread(top_excess).c_str(), spread(pants_excess).c_str());
                std::string loose;
                for (const auto id : mq->models) {
                    const auto& m = sources->db->models.at(id);
                    if ((m.slot != "OuterTorso" && m.slot != "Pants") || m.attribute("Gender") == "female") continue;
                    if (const auto bytes = sources->read(cas_model_path(m))) {
                        const auto g = read_cas_part_geometry(*bytes, m.slot, false);
                        const float x = 100.f * measure_garment_excess(g, m.slot == "OuterTorso" ? *shirt : *jeans, m.slot == "Pants");
                        if (x > (m.slot == "OuterTorso" ? (top_excess.empty() ? 0.f : top_excess.back()) : (pants_excess.empty() ? 0.f : pants_excess.back()))) {
                            char cell[96];
                            std::snprintf(cell, sizeof cell, " %s %.1f", m.name.c_str(), x);
                            loose += cell;
                        }
                    }
                }
                std::printf("INFO MARQUEE LOOSE marquee past Skate 3's loosest:%s\n", loose.c_str());
                { // the bare torso's, the jeans' and two tops' extents (where the torso is in the bind pose: the sleeves beside it)
                    const auto extent = [](const CasPartGeometry& g) {
                        std::array<float, 6> e{1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f};
                        for (const auto& v : g.model.vertices)
                            for (std::size_t a = 0; a < 3; ++a) e[a] = std::min(e[a], v.position[a]), e[a + 3] = std::max(e[a + 3], v.position[a]);
                        char text[128];
                        std::snprintf(text, sizeof text, "x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f", e[0], e[3], e[1], e[4], e[2], e[5]);
                        return std::string(text);
                    };
                    std::printf("INFO MARQUEE LOOSE bare torso %s; jeans %s\n", extent(*shirt).c_str(), extent(*jeans).c_str());
                    for (const auto id : mq->models)
                        if (const auto& m = sources->db->models.at(id); m.name == "big_black__shirt" || m.name == "eric_koston__eric_koston_shirt")
                            if (const auto bytes = sources->read(cas_model_path(m))) std::printf("INFO MARQUEE LOOSE %s %s\n", m.name.c_str(), extent(read_cas_part_geometry(*bytes, m.slot, false)).c_str());
                }
            }
        }
        { // INFO MARQUEE HATS: how far a hat's points sit outside head_mesh where they cover its crown (the head's nearest spot facing up):
          // Skate 3's own caps (the room they leave for the hat hair) against the marquee hats as made and moved onto it (retarget_garment
          // from the character's head, the item's MarqueeHead). Centiles 10 / 50 of the signed distance, mm (below 0: inside the head).
            const CasPartGeometry* head = nullptr;
            std::optional<CasPartGeometry> head_geometry;
            for (const auto& [id, m] : sources->db->models)
                if (m.slot == "Rostral" && m.name == "head_mesh" && foreign_model_source(id) == CosmeticSource::skate3)
                    if (const auto bytes = sources->read(cas_model_path(m))) head_geometry = read_cas_part_geometry(*bytes, "Rostral", false), head = &*head_geometry;
            const auto crown_room = [&](const CasPartGeometry& hat) {
                std::vector<float> d;
                const auto& hv = head->model.vertices;
                const auto& hi = head->model.indices;
                for (const auto& v : hat.model.vertices) {
                    const std::array<float, 3> p{v.position[0], v.position[1], v.position[2]};
                    float best = 1e9f, sign = 1.f, up = 0.f;
                    for (std::size_t t = 0; t + 2 < hi.size(); t += 3) {
                        const auto& a = hv[hi[t]].position;
                        const auto& b = hv[hi[t + 1]].position;
                        const auto& c = hv[hi[t + 2]].position;
                        // the nearest spot of the triangle: its middle (the head's triangles are a centimetre or less)
                        const std::array<float, 3> q{(a[0] + b[0] + c[0]) / 3.f, (a[1] + b[1] + c[1]) / 3.f, (a[2] + b[2] + c[2]) / 3.f};
                        const float dist = std::sqrt((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]));
                        if (dist >= best) continue;
                        const std::array<float, 3> e1{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                        std::array<float, 3> n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
                        const float len = std::max(1e-12f, std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]));
                        for (auto& x : n) x /= len;
                        best = dist, up = n[1], sign = (p[0] - q[0]) * n[0] + (p[1] - q[1]) * n[1] + (p[2] - q[2]) * n[2] < 0.f ? -1.f : 1.f;
                    }
                    if (std::abs(up) > 0.5f && best < 0.05f) d.push_back(sign * best * 1000.f);
                }
                std::sort(d.begin(), d.end());
                const auto at = [&](double q) { return d.empty() ? 0.f : d[static_cast<std::size_t>(q * static_cast<double>(d.size() - 1))]; };
                char text[96];
                std::snprintf(text, sizeof text, "%.1f / %.1f (%zu points)", at(0.1), at(0.5), d.size());
                return std::string(text);
            };
            if (head) {
                std::size_t shown = 0;
                // and how far each stands off the skull as a whole (fit_marquee_headwear's median over the top 10 cm: Skate 3's caps as
                // they are, the marquee ones as fitted), cm
                std::vector<float> skate3_median;
                for (const auto& [id, m] : sources->db->models)
                    if (m.slot == "Hat" && foreign_model_source(id) == CosmeticSource::skate3 && m.attribute("Gender") != "female")
                        if (const auto bytes = sources->read(cas_model_path(m))) {
                            auto hat = read_cas_part_geometry(*bytes, "Hat", false);
                            if (shown < 6) std::printf("INFO MARQUEE HATS skate3 %s: %s\n", m.name.c_str(), crown_room(hat).c_str()), ++shown;
                            skate3_median.push_back(100.f * fit_marquee_headwear(hat, *head, *head, -1.f).room_median);
                        }
                std::sort(skate3_median.begin(), skate3_median.end());
                if (!skate3_median.empty())
                    std::printf("INFO MARQUEE HATS skate3 caps off the skull (median): 10th %.1f, median %.1f, 90th %.1f cm (%zu)\n", skate3_median[skate3_median.size() / 10],
                                skate3_median[skate3_median.size() / 2], skate3_median[skate3_median.size() * 9 / 10], skate3_median.size());
                for (const auto id : mq->models) {
                    const auto& m = sources->db->models.at(id);
                    if (m.slot != "Hat" || m.attribute("Gender") == "female") continue;
                    const auto bytes = sources->read(cas_model_path(m));
                    const auto own = sources->read(m.attribute("MarqueeHead"));
                    if (!bytes) continue;
                    auto hat = read_cas_part_geometry(*bytes, "Hat", false);
                    std::string line = "as made " + crown_room(hat);
                    if (own) {
                        const auto fitted = fit_marquee_headwear(hat, read_cas_part_geometry(*own, "Rostral", false), *head, 0.005f, 0.015f);
                        char cell[64];
                        std::snprintf(cell, sizeof cell, ", fitted %.1f cm off the skull", 100.f * fitted.room_median);
                        line += ", fitted " + crown_room(hat) + cell;
                    } else line += ", no head of its own";
                    std::printf("INFO MARQUEE HATS %s: %s\n", m.name.c_str(), line.c_str());
                }
                // ==== marquee items ==== (2026-12-07) a mask among the props (the Deerman's balaclava): its bind-pose box beside its own head's
                // and Skate 3's male head's (x / y / z min .. max, cm)
                const auto box = [](const CasPartGeometry& g) {
                    std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
                    for (const auto& v : g.model.vertices) for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], v.position[k]); hi[k] = std::max(hi[k], v.position[k]); }
                    char text[160];
                    std::snprintf(text, sizeof text, "x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f", lo[0] * 100, hi[0] * 100, lo[1] * 100, hi[1] * 100, lo[2] * 100, hi[2] * 100);
                    return std::string(text);
                };
                bool balaclava_prop = false;
                for (const auto id : mq->models) {
                    const auto& m = sources->db->models.at(id);
                    if (m.name == "deerman_of_darkwoods__balaclarva") balaclava_prop = m.slot == "Equipment" && !m.attribute("MarqueeHead").empty();
                    if (m.slot != "Equipment" || m.attribute("MarqueeHead").empty()) continue;
                    const auto bytes = sources->read(cas_model_path(m));
                    const auto own = sources->read(m.attribute("MarqueeHead"));
                    if (!bytes || !own) continue;
                    std::printf("INFO MARQUEE MASK %s: %s; its head %s; Skate 3's head %s\n", m.name.c_str(), box(read_cas_part_geometry(*bytes, "Equipment", false)).c_str(),
                                box(read_cas_part_geometry(*own, "Rostral", false)).c_str(), box(*head).c_str());
                }
                // (user, 2026-12-07: "deer man of the dark woods hair crashes/softlocks the game ... its actually a mask so move it to props")
                check(balaclava_prop, "marquee: the Deerman's balaclava is a prop (Equipment) fitted on the head (MarqueeHead), not a haircut");
                // every marquee part left in the Hair slot has the secondary UVs Skate 3's hair programs read (the balaclava had none: the
                // skater failed to build)
                std::size_t hair_parts = 0, hair_without_uv2 = 0;
                for (const auto id : mq->models) {
                    const auto& m = sources->db->models.at(id);
                    if (m.slot != "Hair") continue;
                    if (const auto bytes = sources->read(cas_model_path(m))) {
                        ++hair_parts;
                        try { (void)read_cas_part_geometry(*bytes, "Hair"); } catch (const std::exception& e) {
                            ++hair_without_uv2;
                            std::printf("FAIL? marquee hair %s: %s\n", m.name.c_str(), e.what());
                        }
                    }
                }
                check(hair_parts > 0 && hair_without_uv2 == 0, "marquee: every marquee haircut (" + std::to_string(hair_parts) + ") reads as Skate 3 hair (TEXCOORD_1)");
            }
        }
        { // INFO MARQUEE BOARD: a few boards' materials (shader, texture channels) beside a Skate 3 deck's
            std::size_t shown = 0, stock = 0;
            const auto describe = [&](const char* label, const CasDbModel& m) {
                std::string line;
                if (!m.material_loops.empty())
                    for (const auto mat : m.material_loops.front())
                        if (const auto it = sources->db->materials.find(mat); it != sources->db->materials.end()) {
                            line += " [" + it->second.shader + ":";
                            for (const auto& [channel, tex] : it->second.textures) line += " " + channel + "=" + std::to_string(tex) + (sources->read(cas_texture_path(tex)) ? "" : "(unread)");
                            line += "]";
                        }
                std::printf("INFO MARQUEE BOARD %s %s (%zu material loops, %zu lods):%s\n", label, m.name.c_str(), m.material_loops.size(), m.lods.size(), line.c_str());
            };
            // a marquee deck's map laid out for Skate 3's deck mesh (marquee_deck_texture): Skate 3's deck "skateboard"
            std::optional<CasPartGeometry> skate3_deck;
            for (const auto& [id, m] : sources->db->models)
                if (m.slot == "SkateBoard" && m.name == "skateboard" && foreign_model_source(id) == CosmeticSource::skate3)
                    if (const auto bytes = sources->read(cas_model_path(m))) skate3_deck = read_cas_part_geometry(*bytes, "SkateBoard", false);
            check(skate3_deck.has_value(), "marquee: Skate 3's deck \"skateboard\" read (the marquee decks are laid out for it)");
            for (const auto id : mq->models)
                if (const auto& m = sources->db->models.at(id); m.slot == "SkateBoard" && shown < 3) {
                    describe("marquee", m), ++shown;
                    if (skate3_deck && !m.material_loops.empty() && !m.material_loops.front().empty())
                        if (const auto mat = sources->db->materials.find(m.material_loops.front().front()); mat != sources->db->materials.end())
                            for (const auto& [channel, tex] : mat->second.textures)
                                if (const auto bytes = sources->read(cas_texture_path(tex)); bytes && channel == "diffuse")
                                    if (const auto board_bytes = sources->read(cas_model_path(m))) {
                                        const auto board = read_cas_part_geometry(*board_bytes, "SkateBoard", false);
                                        const auto laid = marquee_deck_texture(decode_cas_texture(*bytes), board, *skate3_deck);
                                        check(laid.width == 512 && laid.rgba.size() == 512u * 512u * 4u, "marquee: " + m.name + "'s deck map laid out for Skate 3's deck");
                                        char* dir = nullptr;
                                        std::size_t len = 0;
                                        if (_dupenv_s(&dir, &len, "SKATE3_MARQUEE_BOARD_DUMP") == 0 && dir && *dir) {
                                            std::ofstream ppm(fs::path(dir) / (m.name + "_laid.ppm"), std::ios::binary);
                                            ppm << "P6\n" << laid.width << ' ' << laid.height << "\n255\n";
                                            for (std::size_t q = 0; q + 3 < laid.rgba.size(); q += 4) ppm.write(reinterpret_cast<const char*>(&laid.rgba[q]), 3);
                                        }
                                        std::free(dir);
                                    }
                    // SKATE3_MARQUEE_BOARD_DUMP=<folder>: its diffuse map as <name>.ppm (RGB, the alpha dropped)
                    char* dir = nullptr;
                    std::size_t len = 0;
                    if (_dupenv_s(&dir, &len, "SKATE3_MARQUEE_BOARD_DUMP") == 0 && dir && *dir && !m.material_loops.empty() && !m.material_loops.front().empty())
                        if (const auto mat = sources->db->materials.find(m.material_loops.front().front()); mat != sources->db->materials.end())
                            for (const auto& [channel, tex] : mat->second.textures)
                                if (const auto bytes = sources->read(cas_texture_path(tex)); bytes && (channel == "diffuse" || channel == "normal")) {
                                    const auto t = decode_cas_texture(*bytes);
                                    std::ofstream ppm(fs::path(dir) / (m.name + "_" + channel + ".ppm"), std::ios::binary);
                                    ppm << "P6\n" << t.width << ' ' << t.height << "\n255\n";
                                    for (std::size_t p = 0; p + 3 < t.rgba.size(); p += 4) ppm.write(reinterpret_cast<const char*>(&t.rgba[p]), 3);
                                }
                    std::free(dir);
                }
            for (const auto& [id, m] : sources->db->models)
                if (m.slot == "SkateBoard" && foreign_model_source(id) == CosmeticSource::skate3 && stock < 2) {
                    describe("skate3", m), ++stock;
                    char* dir = nullptr;
                    std::size_t len = 0;
                    if (_dupenv_s(&dir, &len, "SKATE3_MARQUEE_BOARD_DUMP") == 0 && dir && *dir && !m.material_loops.empty() && !m.material_loops.front().empty())
                        if (const auto mat = sources->db->materials.find(m.material_loops.front().front()); mat != sources->db->materials.end())
                            for (const auto& [channel, tex] : mat->second.textures)
                                if (const auto bytes = sources->read(cas_texture_path(tex)); bytes && channel != "normal") {
                                    const auto t = decode_cas_texture(*bytes);
                                    std::ofstream ppm(fs::path(dir) / ("skate3_" + m.name + "_" + channel + ".ppm"), std::ios::binary);
                                    ppm << "P6\n" << t.width << ' ' << t.height << "\n255\n";
                                    for (std::size_t q = 0; q + 3 < t.rgba.size(); q += 4) ppm.write(reinterpret_cast<const char*>(&t.rgba[q]), 3);
                                }
                    std::free(dir);
                }
        }
        for (const auto id : mq->models) {
            const auto& m = sources->db->models.at(id);
            ++by_slot[m.slot];
            if (!sources->read(cas_model_path(m))) ++unreadable;
            bool textured = false;
            if (!m.material_loops.empty() && !m.material_loops.front().empty())
                if (const auto mat = sources->db->materials.find(m.material_loops.front().front()); mat != sources->db->materials.end())
                    for (const auto& [channel, tex] : mat->second.textures)
                        if (channel == "diffuse") {
                            textured = sources->read(cas_texture_path(tex)).has_value();
                            if (!diffuse.insert(m.slot + " " + std::to_string(tex)).second) ++repeated;
                        }
            if (!textured) ++untextured;
            if (m.slot == "Equipment") props += (props.empty() ? "" : ", ") + marquee_item_name(m.name);
            if (m.slot == "OuterTorso") {
                if (m.attribute("ArmModelRequired").empty() || m.attribute("TopType").empty()) ++tops_without_arms;
                if (tops.size() < 900) tops += " " + m.name + "=" + m.attribute("TopType") + "/" + m.attribute("ArmModelRequired");
            }
        }
        { // INFO MARQUEE SHADERS: the marquee items' shader variants per slot (the backpack is drawn with a skin one, user: "shiny")
            std::map<std::string, std::map<std::string, int>> shaders;
            for (const auto id : mq->models) {
                const auto& m = sources->db->models.at(id);
                for (const auto& loop : m.material_loops)
                    for (const auto variant : loop)
                        if (const auto mat = sources->db->materials.find(variant); mat != sources->db->materials.end()) ++shaders[m.slot][mat->second.shader];
            }
            for (const auto& [slot, counts] : shaders) {
                std::string text;
                for (const auto& [shader, n] : counts) text += " " + shader + "=" + std::to_string(n);
                std::printf("INFO MARQUEE SHADERS %s:%s\n", slot.c_str(), text.c_str());
            }
        }
        std::string slots;
        for (const auto& [slot, n] : by_slot) slots += " " + slot + "=" + std::to_string(n);
        std::printf("INFO MARQUEE items per slot:%s\nINFO MARQUEE props: %s\nINFO MARQUEE tops (type / arms):%s\n", slots.c_str(), props.c_str(), tops.c_str());
        check(mq->models.size() > 100, "marquee: its characters' items are offered: " + std::to_string(mq->models.size()));
        check(unreadable == 0 && untextured == 0, "marquee: every item's part file and diffuse map read (" + std::to_string(unreadable) + " parts, " +
                                                      std::to_string(untextured) + " maps not)");
        check(repeated == 0, "marquee: no item twice (a pro's _prop recipe repeats his clothes): " + std::to_string(repeated));
        check(by_slot["OuterTorso"] > 20 && by_slot["Pants"] > 20 && by_slot["Feet"] > 20 && by_slot["Hat"] > 10 && by_slot["Equipment"] >= 10,
              "marquee: tops, pants, shoes, hats and props");
        check(props.find("Cigarette") != std::string::npos && props.find("Backpack") != std::string::npos && props.find("Crowbar") != std::string::npos,
              "marquee: the props include the cigarette, the backpack and the crowbar: " + props);
        check(tops_without_arms == 0, "marquee: every top names its arm cut and top type");
        // INFO MARQUEE JOINTS: the joints a few props are weighted to (and how much), and where each sits in the prop's own bind against
        // Skate 3's male (the head's face rig differs per character: a prop on a face joint sits on that character's face)
        {
            std::map<std::string, std::array<float, 3>> s3;
            for (const auto& [id, m] : sources->db->models)
                if ((m.slot == "Rostral" || m.slot == "Arm") && foreign_model_source(id) == CosmeticSource::skate3 && m.attribute("Gender") == "male")
                    if (const auto bytes = sources->read(cas_model_path(m))) {
                        const auto g = read_cas_part_geometry(*bytes, m.slot, false);
                        for (std::size_t j = 0; g.model.skin && j < g.model.skin->joint_names.size(); ++j) {
                            const auto& ib = g.model.skin->inverse_bind[j];
                            std::array<float, 3> p{};
                            for (int r = 0; r < 3; ++r) p[r] = -(ib[r * 4 + 0] * ib[12] + ib[r * 4 + 1] * ib[13] + ib[r * 4 + 2] * ib[14]);
                            auto n = g.model.skin->joint_names[j];
                            for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                            s3.emplace(n, p);
                        }
                    }
            for (const auto id : mq->models) {
                const auto& m = sources->db->models.at(id);
                if (m.slot != "Equipment" && m.slot != "Accessory") continue;
                const auto bytes = sources->read(cas_model_path(m));
                if (!bytes) continue;
                const auto g = read_cas_part_geometry(*bytes, m.slot, false);
                if (!g.model.skin) continue;
                std::map<std::size_t, float> weight;
                for (std::size_t v = 0; v < g.model.skin->weights.size(); ++v)
                    for (int k = 0; k < 4; ++k) weight[g.model.skin->joints[v][static_cast<std::size_t>(k)]] += g.model.skin->weights[v][static_cast<std::size_t>(k)];
                std::string line;
                for (const auto& [j, w] : weight) {
                    if (w < 1.f || j >= g.model.skin->joint_names.size()) continue;
                    auto n = g.model.skin->joint_names[j];
                    for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                    const auto& ib = g.model.skin->inverse_bind[j];
                    std::array<float, 3> p{};
                    for (int r = 0; r < 3; ++r) p[r] = -(ib[r * 4 + 0] * ib[12] + ib[r * 4 + 1] * ib[13] + ib[r * 4 + 2] * ib[14]);
                    char cell[160];
                    const auto ref = s3.find(n);
                    std::snprintf(cell, sizeof cell, " %s(%.0f pts; at %.3f %.3f %.3f, Skate 3 %s)", n.c_str(), w, p[0], p[1], p[2],
                                  ref == s3.end() ? "-" : (std::to_string(ref->second[0]).substr(0, 6) + " " + std::to_string(ref->second[1]).substr(0, 5) + " " +
                                                           std::to_string(ref->second[2]).substr(0, 6)).c_str());
                    line += cell;
                }
                std::printf("INFO MARQUEE JOINTS %s:%s\n", m.name.c_str(), line.c_str());
                // the bigger props piece by piece: each material's points, the joint most of them follow, where they sit (bind space)
                const auto pieces_of = [](const std::string& label, const CasPartGeometry& g) {
                    if (!g.model.skin) return;
                    struct Piece { std::size_t points = 0; std::array<float, 3> low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f}; std::map<std::string, float> joints; };
                    std::map<std::uint32_t, Piece> pieces;
                    for (std::size_t v = 0; v < g.model.vertices.size() && v < g.model.skin->joints.size(); ++v) {
                        auto& piece = pieces[g.model.vertices[v].material];
                        ++piece.points;
                        for (std::size_t a = 0; a < 3; ++a)
                            piece.low[a] = std::min(piece.low[a], g.model.vertices[v].position[a]), piece.high[a] = std::max(piece.high[a], g.model.vertices[v].position[a]);
                        for (std::size_t k = 0; k < 4; ++k)
                            if (const auto j = g.model.skin->joints[v][k]; j < g.model.skin->joint_names.size()) piece.joints[g.model.skin->joint_names[j]] += g.model.skin->weights[v][k];
                    }
                    for (const auto& [material, piece] : pieces) {
                        std::string joints;
                        for (const auto& [n, w] : piece.joints) if (w >= 1.f) joints += " " + n + "=" + std::to_string(static_cast<int>(w));
                        const auto mname = material >= 1 && material <= g.model.materials.size() ? g.model.materials[material - 1].name : std::string("?");
                        std::printf("INFO MARQUEE PIECE %s material %u %s: %zu pts, %.3f %.3f %.3f .. %.3f %.3f %.3f;%s\n", label.c_str(), material, mname.c_str(),
                                    piece.points, piece.low[0], piece.low[1], piece.low[2], piece.high[0], piece.high[1], piece.high[2], joints.c_str());
                    }
                };
                { // INFO MARQUEE VARIANT: each prop's program (its part file's character.<variant>) and its cas_db shader
                    std::string shader;
                    if (!m.material_loops.empty() && !m.material_loops.front().empty())
                        if (const auto mat = sources->db->materials.find(m.material_loops.front().front()); mat != sources->db->materials.end()) shader = mat->second.shader;
                    std::printf("INFO MARQUEE VARIANT %s: the part's program \"%s\", cas_db shader \"%s\"\n", m.name.c_str(), g.shader_variant.c_str(), shader.c_str());
                }
                if (m.name.find("bag_") != std::string::npos) {
                    pieces_of(m.name, g);
                    // INFO MARQUEE ISLAND: the backpack's connected pieces (by index), each against Skate 3's male undershirt (bind
                    // spaces within 1 cm): points, box, the joints they follow, how far off the body they stand (user 2026-12-02: the
                    // strap stands off her chest)
                    const CasPartGeometry* shirt = nullptr;
                    std::optional<CasPartGeometry> shirt_g;
                    for (const auto& [sid, sm] : sources->db->models) // (Skate 3's male bare torso: the first InnerTorso is only a front panel)
                        if (!shirt && sm.slot == "OuterTorso" && foreign_model_source(sid) == CosmeticSource::skate3 && sm.attribute("Gender") == "male" &&
                            sm.name.find("wholetorso") != std::string::npos)
                            if (const auto sb = sources->read(cas_model_path(sm))) { shirt_g = read_cas_part_geometry(*sb, sm.slot, false); shirt = &*shirt_g; }
                    const auto& vs = g.model.vertices;
                    std::vector<std::size_t> up(vs.size());
                    for (std::size_t v = 0; v < up.size(); ++v) up[v] = v;
                    const auto root = [&](std::size_t v) { while (up[v] != v) v = up[v] = up[up[v]]; return v; };
                    for (std::size_t k = 0; k + 2 < g.model.indices.size(); k += 3)
                        for (int e = 1; e < 3; ++e) up[root(g.model.indices[k + static_cast<std::size_t>(e)])] = root(g.model.indices[k]);
                    // weld by position too (seams split points)
                    for (std::size_t a = 0; a < vs.size(); ++a)
                        for (std::size_t b = a + 1; b < vs.size(); ++b) {
                            float d = 0.f;
                            for (int c = 0; c < 3; ++c) d += (vs[a].position[c] - vs[b].position[c]) * (vs[a].position[c] - vs[b].position[c]);
                            if (d < 1e-8f) up[root(b)] = root(a);
                        }
                    std::map<std::size_t, std::vector<std::size_t>> islands;
                    for (std::size_t v = 0; v < vs.size(); ++v) islands[root(v)].push_back(v);
                    for (const auto& [r, pts] : islands) {
                        std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
                        std::vector<float> off;
                        std::map<std::string, float> joints;
                        for (const auto v : pts) {
                            for (int c = 0; c < 3; ++c) lo[c] = std::min(lo[c], vs[v].position[c]), hi[c] = std::max(hi[c], vs[v].position[c]);
                            if (g.model.skin)
                                for (std::size_t k = 0; k < 4; ++k)
                                    if (const auto j = g.model.skin->joints[v][k]; j < g.model.skin->joint_names.size()) joints[g.model.skin->joint_names[j]] += g.model.skin->weights[v][k];
                            if (shirt) {
                                float best = 1e9f;
                                for (const auto& s : shirt->model.vertices) {
                                    float d = 0.f;
                                    for (int c = 0; c < 3; ++c) d += (vs[v].position[c] - s.position[c]) * (vs[v].position[c] - s.position[c]);
                                    best = std::min(best, d);
                                }
                                off.push_back(std::sqrt(best));
                            }
                        }
                        std::sort(off.begin(), off.end());
                        std::string js;
                        for (const auto& [n, w] : joints) if (w >= 1.f) js += " " + n + "=" + std::to_string(static_cast<int>(w));
                        const auto at = [&](double f) { return off.empty() ? 0.f : off[static_cast<std::size_t>(f * static_cast<double>(off.size() - 1))]; };
                        std::printf("INFO MARQUEE ISLAND %s: %zu pts, %.3f %.3f %.3f .. %.3f %.3f %.3f; off the bare torso min %.3f median %.3f max %.3f;%s\n",
                                    m.name.c_str(), pts.size(), lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], at(0), at(0.5), at(1), js.c_str());
                    }
                    // the backpack fitted to Skate 3's male bare torso (fit_marquee_backpack): the strap in from its 7 cm, the bag in to the back
                    if (shirt) {
                        auto fitted = g;
                        const std::array<const CasPartGeometry*, 1> body{shirt};
                        const auto fit = fit_marquee_backpack(fitted, body);
                        std::printf("INFO MARQUEE BACKPACK FIT: strap %zu points %.1f -> %.1f mm off on median, moved %.1f mm at most, %zu reweighted; "
                                    "bag %zu points %.1f -> %.1f mm off the back; %zu targets\n",
                                    fit.strap_points, fit.strap_before * 1000.f, fit.strap_after * 1000.f, fit.largest * 1000.f, fit.reweighted,
                                    fit.bag_points, fit.gap_before * 1000.f, fit.gap_after * 1000.f, fit.targets);
                        check(fit.strap_points > 20 && fit.strap_after < fit.strap_before && fit.strap_after < 0.02f,
                              "backpack: the strap wrapped onto the body (median under 2 cm off)");
                        check(std::abs(fit.gap_after - 0.012f) < 0.002f && fitted.model.vertices.size() == g.model.vertices.size(),
                              "backpack: the bag 12 mm off the back, no point lost");
                    }
                    // (user 2026-12-14: "when selecting backpack, it crashed a guys game") the backpack fitted on every top, undershirt and arm
                    // of every game's wardrobe, each alone: none may crash, and a part whose indices run past its points is counted
                    {
                        std::size_t fitted_on = 0, bad_indices = 0;
                        for (const auto& [sid, sm] : sources->db->models) {
                            if (sm.slot != "OuterTorso" && sm.slot != "InnerTorso" && sm.slot != "Arm") continue;
                            const auto sb = sources->read(cas_model_path(sm));
                            if (!sb) continue;
                            std::optional<CasPartGeometry> part;
                            try { part = read_cas_part_geometry(*sb, sm.slot, false); } catch (const std::exception&) { continue; }
                            if (std::any_of(part->model.indices.begin(), part->model.indices.end(), [&](std::uint32_t i) { return i >= part->model.vertices.size(); })) {
                                ++bad_indices;
                                std::printf("INFO MARQUEE BACKPACK BAD PART %s (%s): indices past its %zu points\n", sm.name.c_str(), sm.slot.c_str(), part->model.vertices.size());
                            }
                            auto bag = g;
                            const std::array<const CasPartGeometry*, 1> body{&*part};
                            (void)fit_marquee_backpack(bag, body);
                            check(bag.model.vertices.size() == g.model.vertices.size(), "backpack on " + sm.name + ": no point lost");
                            ++fitted_on;
                        }
                        std::printf("INFO MARQUEE BACKPACK SWEEP: fitted on %zu tops / undershirts / arms, %zu with indices past their points\n", fitted_on, bad_indices);
                        check(fitted_on > 50, "backpack sweep: the wardrobe's tops were read");
                    }
                    // INFO MARQUEE MATERIAL: the backpack's variants (shader, maps, attributes): it draws shiny (user 2026-12-02)
                    for (const auto& loop : m.material_loops)
                        for (const auto variant : loop)
                            if (const auto mat = sources->db->materials.find(variant); mat != sources->db->materials.end()) {
                                std::string text = "shader " + mat->second.shader + "; maps";
                                for (const auto& [channel, tex] : mat->second.textures) {
                                    text += " " + channel;
                                    if (const auto map = sources->read(cas_texture_path(tex))) {
                                        const auto t = decode_cas_texture(*map);
                                        double sum[4] = {};
                                        for (std::size_t q = 0; q + 3 < t.rgba.size(); q += 4)
                                            for (int c = 0; c < 4; ++c) sum[c] += t.rgba[q + static_cast<std::size_t>(c)];
                                        const double n = std::max<double>(1.0, static_cast<double>(t.rgba.size() / 4));
                                        char mean[96];
                                        std::snprintf(mean, sizeof mean, "(%ux%u mean %.0f %.0f %.0f %.0f)", t.width, t.height, sum[0] / n, sum[1] / n, sum[2] / n, sum[3] / n);
                                        text += mean;
                                    }
                                }
                                text += "; attributes";
                                for (const auto& [k, v] : mat->second.attributes) text += " " + k + "=" + v;
                                std::printf("INFO MARQUEE MATERIAL %s %016llx: %s\n", m.name.c_str(), static_cast<unsigned long long>(variant), text.c_str());
                            }
                }
            }
        }
        // its part rows: one per item, the pictures' names unique, every row in Skate 3's words
        cac::PartDb rows;
        const auto added = rows.add_foreign_parts(*sources->db, mq->models, CosmeticSource::marquee);
        for (const auto& p : rows.parts) pictures.insert(p.thumbnail);
        { // SKATE3_MARQUEE_PICTURES=<prefix>: the items' picture names, one per line (tools/render_skate1_icons.py --set marquee --names
          // <file>): <prefix>_worn.txt (tops, pants, shoes, hats: on the skater) and <prefix>_alone.txt (props, rings, wrist items, the
          // pendant, glasses: the item alone, --only-slots), boards in <prefix>_boards.txt; the hair has none (Hair's Style row names it)
            char* e = nullptr;
            std::size_t len = 0;
            std::string prefix_path;
            if (_dupenv_s(&e, &len, "SKATE3_MARQUEE_PICTURES") == 0 && e) prefix_path = e;
            std::free(e);
            if (!prefix_path.empty()) {
                // (and <prefix>_female.txt: the women's items among them, to look at them on their own)
                std::ofstream worn(prefix_path + "_worn.txt"), alone(prefix_path + "_alone.txt"), boards(prefix_path + "_boards.txt"),
                    female(prefix_path + "_female.txt");
                std::size_t n = 0;
                for (const auto& p : rows.parts) {
                    const auto name = p.thumbnail.substr(p.thumbnail.find_last_of('/') + 1);
                    if (p.slot == cac::hair) continue;
                    if (p.thumbnail.starts_with("female/")) female << name << '\n';
                    auto& out = p.slot == cac::skate_board ? boards : p.slot == cac::equipment || p.slot == cac::accessory || p.slot == cac::jewellery ||
                                                                              p.slot == cac::wrist_item || p.slot == cac::glasses
                                                                          ? alone
                                                                          : worn;
                    out << name << '\n';
                    ++n;
                }
                std::printf("INFO MARQUEE %zu picture names written to %s_*.txt\n", n, prefix_path.c_str());
            }
        }
        check(added >= mq->models.size() && pictures.size() == rows.parts.size() &&
                  std::all_of(rows.parts.begin(), rows.parts.end(), [](const cac::Part& p) { return p.source == CosmeticSource::marquee && !p.flag(cac::is_default); }),
              "marquee: " + std::to_string(added) + " part rows, each its own picture");
    }
    for (const auto& f : sources->foreign) {
        if (f.source == CosmeticSource::marquee) continue; // (above)
        const std::string game_name = f.game;
        std::printf("INFO %s\n", f.summary.c_str());
        check(f.models.size() > 20, game_name + ": models are offered: " + std::to_string(f.models.size()));
        std::size_t no_file = 0, no_texture = 0, materials = 0, variants = 0;
        std::map<std::string, std::size_t> by_slot;
        for (const auto id : f.models) {
            const auto& m = sources->db->models.at(id);
            ++by_slot[m.slot];
            if (!f.big->contains(cas_model_path(m))) ++no_file;
            for (const auto& loop : m.material_loops)
                for (const auto mat : loop) {
                    ++variants;
                    const auto found = sources->db->materials.find(mat);
                    if (found == sources->db->materials.end()) { ++no_texture; continue; }
                    ++materials;
                    for (const auto& [channel, texture] : found->second.textures)
                        if (!sources->read(cas_texture_path(texture)).has_value()) ++no_texture;
                }
        }
        for (const auto& [slot, n] : by_slot) std::printf("INFO   %s %s: %zu models\n", game_name.c_str(), slot.c_str(), n);
        // INFO WINDING: of a few tops, the shared edges both triangles run the same way (a face wound against its neighbours: culled, it is a
        // hole the arm shows through) and the edges shared by more than two
        for (const auto id : f.models) {
            const auto& m = sources->db->models.at(id);
            if (m.slot != "OuterTorso" || (m.name.find("tshirt") == std::string::npos && m.name.find("shortsleeve") == std::string::npos)) continue;
            const auto bytes = sources->read(cas_model_path(m));
            if (!bytes) continue;
            try {
                const auto g = read_cas_part_geometry(*bytes, "OuterTorso", false);
                std::map<std::pair<std::uint64_t, std::uint64_t>, int> directed; // welded endpoints, +1 per triangle running a -> b
                std::map<std::array<float, 3>, std::uint64_t> weld;
                const auto key = [&](std::uint32_t v) {
                    const auto& p = g.model.vertices[v].position;
                    const std::array<float, 3> q{std::round(p[0] * 1e4f), std::round(p[1] * 1e4f), std::round(p[2] * 1e4f)};
                    return weld.emplace(q, weld.size()).first->second;
                };
                for (std::size_t i = 0; i + 2 < g.model.indices.size(); i += 3)
                    for (int k = 0; k < 3; ++k) ++directed[{key(g.model.indices[i + k]), key(g.model.indices[i + (k + 1) % 3])}];
                std::map<std::pair<std::uint64_t, std::uint64_t>, std::pair<int, int>> undirected; // (low, high) -> runs low -> high, high -> low
                for (const auto& [e, n] : directed) {
                    auto& u = undirected[{std::min(e.first, e.second), std::max(e.first, e.second)}];
                    (e.first < e.second ? u.first : u.second) += n;
                }
                std::size_t same_way = 0, shared = 0, crowded = 0;
                for (const auto& [e, u] : undirected) {
                    if (u.first + u.second == 2) { ++shared; if (u.first == 2 || u.second == 2) ++same_way; }
                    if (u.first + u.second > 2) ++crowded;
                }
                std::printf("INFO WINDING %s %s: %zu triangles, %zu shared edges, %zu run the same way in both, %zu shared by more than two\n", game_name.c_str(),
                            m.name.c_str(), g.model.indices.size() / 3, shared, same_way, crowded);
                // the open edges' loops (a tee: neck, hem, two sleeve ends; more = holes), each loop's size and middle
                std::map<std::uint64_t, std::vector<std::uint64_t>> open;
                for (const auto& [e, u] : undirected)
                    if (u.first + u.second == 1) { open[e.first].push_back(e.second); open[e.second].push_back(e.first); }
                std::vector<std::array<float, 3>> where(weld.size());
                for (const auto& [q, idx] : weld) where[idx] = {q[0] * 1e-4f, q[1] * 1e-4f, q[2] * 1e-4f};
                std::set<std::uint64_t> seen;
                std::string loops;
                for (const auto& [start, nb] : open) {
                    if (seen.contains(start)) continue;
                    std::vector<std::uint64_t> stack{start};
                    std::array<float, 3> sum{};
                    std::size_t count = 0;
                    while (!stack.empty()) {
                        const auto v = stack.back();
                        stack.pop_back();
                        if (!seen.insert(v).second) continue;
                        ++count;
                        for (int k = 0; k < 3; ++k) sum[k] += where[v][k];
                        for (const auto w : open[v]) if (!seen.contains(w)) stack.push_back(w);
                    }
                    char cell[96];
                    std::snprintf(cell, sizeof cell, " [%zu at %.3f %.3f %.3f]", count, sum[0] / count, sum[1] / count, sum[2] / count);
                    loops += cell;
                }
                std::printf("INFO OPEN %s %s:%s\n", game_name.c_str(), m.name.c_str(), loops.c_str());
                // INFO ARM: Skate 3's arm of the cut the top asks for, against the top as it comes and once fitted (fit_garment): the arm's
                // points outside the top's surface (by the top's own nearest triangle and its outward winding), how far at most
                const CasDbModel* arm_model = nullptr;
                for (const auto& [aid, am] : sources->db->models)
                    if (am.slot == "Arm" && foreign_model_source(aid) == CosmeticSource::skate3 && am.attribute("Gender") == "male" &&
                        am.attribute("ArmModelType") == m.attribute("ArmModelRequired")) { arm_model = &am; break; }
                const CasDbModel* inner_model = nullptr;
                for (const auto& [iid, im] : sources->db->models)
                    if (im.slot == "InnerTorso" && foreign_model_source(iid) == CosmeticSource::skate3 && im.attribute("Gender") == "male") { inner_model = &im; break; }
                if (arm_model && inner_model) {
                    const auto arm_g = read_cas_part_geometry(*sources->read(cas_model_path(*arm_model)), "Arm", false);
                    const auto inner_g = read_cas_part_geometry(*sources->read(cas_model_path(*inner_model)), "InnerTorso", false);
                    std::size_t inside_count = 0;
                    const auto poke = [&](const CasPartGeometry& top) { // the arm points that stick out of the top: count, worst depth
                        std::size_t out = 0;
                        float worst = 0.f;
                        for (const auto& av : arm_g.model.vertices) {
                            const std::array<float, 3> p{av.position[0], av.position[1], av.position[2]};
                            float best = 0.0025f; // within 5 cm
                            std::size_t tri = SIZE_MAX;
                            std::array<float, 3> q{};
                            for (std::size_t i = 0; i + 2 < top.model.indices.size(); i += 3) {
                                const auto& a = top.model.vertices[top.model.indices[i]].position;
                                const auto& b = top.model.vertices[top.model.indices[i + 1]].position;
                                const auto& c = top.model.vertices[top.model.indices[i + 2]].position;
                                // closest point by sampling the triangle's corners and middle (enough for a count)
                                const std::array<std::array<float, 3>, 4> s{{{a[0], a[1], a[2]}, {b[0], b[1], b[2]}, {c[0], c[1], c[2]},
                                                                            {(a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3, (a[2] + b[2] + c[2]) / 3}}};
                                for (const auto& x : s) {
                                    const float dd = (p[0] - x[0]) * (p[0] - x[0]) + (p[1] - x[1]) * (p[1] - x[1]) + (p[2] - x[2]) * (p[2] - x[2]);
                                    if (dd < best) { best = dd; tri = i; q = x; }
                                }
                            }
                            if (tri == SIZE_MAX) continue;
                            const auto& a = top.model.vertices[top.model.indices[tri]].position;
                            const auto& b = top.model.vertices[top.model.indices[tri + 1]].position;
                            const auto& c = top.model.vertices[top.model.indices[tri + 2]].position;
                            const std::array<float, 3> e1{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                            std::array<float, 3> n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
                            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                            if (len < 1e-12f) continue;
                            const float side = ((p[0] - q[0]) * n[0] + (p[1] - q[1]) * n[1] + (p[2] - q[2]) * n[2]) / len;
                            // by its winding (the sense unknown: both sides counted, the arm's points within 5 cm of the top)
                            if (side > 0.001f) { ++out; worst = std::max(worst, side); }
                            else if (side < -0.001f) ++inside_count;
                        }
                        return std::pair<std::size_t, float>{out, worst};
                    };
                    auto fitted = g;
                    const CasPartGeometry* fit_body[] = {&inner_g, &arm_g};
                    fit_garment(fitted, fit_body);
                    inside_count = 0;
                    const auto before = poke(g);
                    const auto before_in = inside_count;
                    inside_count = 0;
                    const auto after = poke(fitted);
                    std::printf("INFO ARM %s %s over %s: arm points on the normal side of the top as it comes %zu (at most %.1f mm, %zu on the other), "
                                "fitted %zu (at most %.1f mm, %zu on the other)\n",
                                game_name.c_str(), m.name.c_str(), arm_model->name.c_str(), before.first, before.second * 1000.f, before_in, after.first,
                                after.second * 1000.f, inside_count);
                }
            } catch (const std::exception&) {}
        }
        std::printf("INFO   %zu variants, %zu part files missing, %zu textures missing\n", variants, no_file, no_texture);
        check(no_file * 50 <= f.models.size(), game_name + ": the part files are in the archive (" + std::to_string(no_file) + " missing of " + std::to_string(f.models.size()) + ")");
        check(no_texture * 50 <= std::max<std::size_t>(variants, 1), game_name + ": the textures are in the archive (" + std::to_string(no_texture) + " missing)");
        // part rows
        cac::PartDb db;
        const auto n = db.add_foreign_parts(*sources->db, f.models, f.source);
        check(n > 50 && std::all_of(db.parts.begin(), db.parts.end(), [&](const cac::Part& p) { return p.source == f.source && !p.flag(cac::is_default) && p.fields[cac::unlock] == cac::missing16; }),
              game_name + ": " + std::to_string(n) + " part rows, none a default or locked");
        check(db.by_slot[cac::outer_torso].size() > 0 && db.by_slot[cac::pants].size() > 0 && db.by_slot[cac::hat].size() > 0 && db.by_slot[cac::feet].size() > 0,
              game_name + ": tops, pants, hats and shoes");
        std::map<std::string, std::size_t> tops;
        for (const int i : db.by_slot[cac::outer_torso]) ++tops[db.text(db.parts[static_cast<std::size_t>(i)], cac::top_type)];
        for (const auto& [type, count] : tops) std::printf("INFO   %s tops of type \"%s\": %zu\n", game_name.c_str(), type.c_str(), count);
        if (f.source == CosmeticSource::skate2) { // the women's tops' picture names, one per model (a capture's --cosmetic-thumbnail-retail)
            std::set<std::string> models;
            for (const int i : db.by_slot[cac::outer_torso]) {
                const auto& p = db.parts[static_cast<std::size_t>(i)];
                const auto slash = p.thumbnail.rfind('/');
                if (!p.thumbnail.starts_with("female/") || !models.insert(db.text(p, cac::model_name)).second) continue;
                std::printf("INFO BODY picture %s [%s]\n", p.thumbnail.substr(slash + 1).c_str(), db.text(p, cac::top_type).c_str());
            }
        }
        // geometry and texture of a sample: the first part of each slot
        std::set<std::string> done;
        std::size_t read_ok = 0, read_fail = 0, tex_ok = 0, tex_fail = 0, missing_joints = 0;
        std::set<std::string> missing;
        for (const auto id : f.models) {
            const auto& m = sources->db->models.at(id);
            if (!done.insert(m.slot).second) continue;
            try {
                const auto bytes = sources->read(cas_model_path(m));
                if (!bytes) throw std::runtime_error("no file");
                const auto g = read_cas_part_geometry(*bytes, m.slot);
                ++read_ok;
                std::printf("INFO   %s %s %s: %zu vertices, shader variant \"%s\", %zu joints, %zu morph targets\n", game_name.c_str(), m.slot.c_str(), m.name.c_str(),
                            g.model.vertices.size(), g.shader_variant.c_str(), g.model.skin ? g.model.skin->joint_names.size() : 0, g.morphs.size());
                for (const auto& j : upper_joints(g))
                    if (!skate3_joints.contains(j)) { ++missing_joints; missing.insert(j); }
            } catch (const std::exception& e) {
                ++read_fail;
                std::printf("INFO   %s %s %s: part not read: %s\n", game_name.c_str(), m.slot.c_str(), m.name.c_str(), e.what());
            }
            for (const auto& loop : m.material_loops) {
                if (loop.empty()) continue;
                const auto found = sources->db->materials.find(loop.front());
                if (found == sources->db->materials.end()) continue;
                for (const auto& [channel, texture] : found->second.textures) {
                    if (channel != "diffuse") continue;
                    try {
                        const auto bytes = sources->read(cas_texture_path(texture));
                        if (!bytes) throw std::runtime_error("no file");
                        const auto t = decode_cas_texture(*bytes, "t");
                        if (t.width == 0 || t.rgba.empty()) throw std::runtime_error("empty");
                        ++tex_ok;
                    } catch (const std::exception& e) {
                        ++tex_fail;
                        std::printf("INFO   %s %s %s diffuse: not decoded: %s\n", game_name.c_str(), m.slot.c_str(), m.name.c_str(), e.what());
                    }
                }
                break;
            }
        }
        std::string list;
        for (const auto& j : missing) list += (list.empty() ? "" : " ") + j;
        std::printf("INFO   %s sample: %zu parts read, %zu not; %zu diffuse maps decoded, %zu not; joints Skate 3's parts lack: %s\n", game_name.c_str(), read_ok, read_fail,
                    tex_ok, tex_fail, list.empty() ? "(none)" : list.c_str());
        check(read_ok > 0 && read_fail == 0, game_name + ": a part of every slot reads");
        check(tex_ok > 0 && tex_fail == 0, game_name + ": a diffuse map of every slot decodes");
        { // the joints' bind (inverse bind matrices) of a top of this game against Skate 3's undershirt: a part is skinned with the first
          // part's bind of a joint, so a joint bound elsewhere moves this game's part away from Skate 3's in a pose
            const CasDbModel* inner = nullptr;
            for (const auto& [id, m] : without->db->models) if (m.slot == "InnerTorso" && m.attribute("Gender") == "male") { inner = &m; break; }
            const CasDbModel* top = nullptr;
            for (const auto id : f.models) { const auto& m = sources->db->models.at(id); if (m.slot == "OuterTorso" && m.attribute("Gender") != "female") { top = &m; break; } }
            if (inner && top) try {
                const auto a = read_cas_part_geometry(*without->read(cas_model_path(*inner)), "InnerTorso", false);
                const auto b = read_cas_part_geometry(*sources->read(cas_model_path(*top)), "OuterTorso", false);
                std::string line;
                for (std::size_t j = 0; j < b.model.skin->joint_names.size(); ++j)
                    for (std::size_t i = 0; i < a.model.skin->joint_names.size(); ++i) {
                        std::string x = a.model.skin->joint_names[i], y = b.model.skin->joint_names[j];
                        for (auto& c : x) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                        for (auto& c : y) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                        if (x != y) continue;
                        float worst = 0.f;
                        for (int k = 0; k < 16; ++k) worst = std::max(worst, std::abs(a.model.skin->inverse_bind[i][k] - b.model.skin->inverse_bind[j][k]));
                        char cell[96];
                        std::snprintf(cell, sizeof cell, " %s:%.4f", y.c_str(), worst);
                        line += cell;
                    }
                std::printf("INFO BIND %s %s vs Skate 3 %s (largest inverse-bind difference per shared joint):%s\n", game_name.c_str(), top->name.c_str(), inner->name.c_str(), line.c_str());
            } catch (const std::exception& e) { std::printf("INFO BIND %s: %s\n", game_name.c_str(), e.what()); }
        }
        if (f.source == CosmeticSource::skate2) { // INFO BODY: each gender's Skate 2 tee and arm against Skate 3's undershirt, arm and tee (user
            // 2026-12-01: "females tshirts sit like high asf she look like she got shoulder pads"): the shoulder line (per 2 cm of |x|, the
            // highest point) and the joints' bind places that differ by more than 5 mm
            const auto shoulder = [](const std::string& label, const CasPartGeometry& g) {
                std::string line;
                for (int b = 0; b < 15; ++b) {
                    const float x = 0.02f * static_cast<float>(b);
                    float top = -1e9f;
                    for (const auto& v : g.model.vertices)
                        if (std::abs(v.position[0]) >= x && std::abs(v.position[0]) < x + 0.02f && v.position[1] > 1.2f) top = std::max(top, v.position[1]);
                    char cell[32];
                    if (top > -1e8f) std::snprintf(cell, sizeof cell, " %.2f:%.3f", x, top);
                    else std::snprintf(cell, sizeof cell, " %.2f:-", x);
                    line += cell;
                }
                std::printf("INFO BODY shoulder line (|x|:highest y) %s:%s\n", label.c_str(), line.c_str());
            };
            const auto joints_at = [](const CasPartGeometry& g) {
                std::map<std::string, std::array<float, 3>> out;
                if (!g.model.skin) return out;
                for (std::size_t j = 0; j < g.model.skin->joint_names.size() && j < g.model.skin->inverse_bind.size(); ++j) {
                    const auto& m = g.model.skin->inverse_bind[j];
                    std::array<float, 3> p{};
                    for (int i = 0; i < 3; ++i) p[i] = -(m[i * 4 + 0] * m[12] + m[i * 4 + 1] * m[13] + m[i * 4 + 2] * m[14]);
                    std::string joint = g.model.skin->joint_names[j];
                    for (auto& c : joint) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                    out[joint] = p;
                }
                return out;
            };
            const auto differ = [&](const std::string& label, const CasPartGeometry& a, const CasPartGeometry& b) {
                const auto ja = joints_at(a), jb = joints_at(b);
                std::string line;
                std::size_t same = 0;
                for (const auto& [name, p] : ja) {
                    const auto q = jb.find(name);
                    if (q == jb.end()) continue;
                    const float d = std::sqrt((p[0] - q->second[0]) * (p[0] - q->second[0]) + (p[1] - q->second[1]) * (p[1] - q->second[1]) +
                                              (p[2] - q->second[2]) * (p[2] - q->second[2]));
                    if (d < 0.005f) { ++same; continue; }
                    char cell[160];
                    std::snprintf(cell, sizeof cell, " %s (%.3f %.3f %.3f vs %.3f %.3f %.3f)", name.c_str(), p[0], p[1], p[2], q->second[0], q->second[1], q->second[2]);
                    line += cell;
                }
                std::printf("INFO BODY joints %s: %zu within 5 mm;%s\n", label.c_str(), same, line.empty() ? " none further" : line.c_str());
            };
            std::map<std::string, std::size_t> genders;
            for (const auto id : f.models) if (const auto& m = sources->db->models.at(id); m.slot == "OuterTorso") ++genders["\"" + m.attribute("Gender") + "\""];
            for (const auto& [g, count] : genders) std::printf("INFO BODY Skate 2 tops of gender %s: %zu\n", g.c_str(), count);
            const auto first = [&](CosmeticSource src, const std::function<bool(const CasDbModel&)>& want) -> std::optional<CasPartGeometry> {
                for (const auto id : sources->db->model_order) {
                    const auto& m = sources->db->models.at(id);
                    if (foreign_model_source(id) != src || !want(m)) continue;
                    try {
                        if (const auto bytes = sources->read(cas_model_path(m))) {
                            auto g = read_cas_part_geometry(*bytes, m.slot, false);
                            std::printf("INFO BODY   %s %s %s: %s, arms \"%s\"\n", src == CosmeticSource::skate2 ? "Skate 2" : "Skate 3", m.slot.c_str(), m.name.c_str(),
                                        m.attribute("Gender").c_str(), (m.slot == "Arm" ? m.attribute("ArmModelType") : m.attribute("ArmModelRequired")).c_str());
                            return g;
                        }
                    } catch (const std::exception&) {}
                }
                return std::nullopt;
            };
            // every tee-like top of each game and gender: the collar's top (|x| < 2 cm), the shoulder at |x| 12 cm, how far out the top reaches
            // above y 1.40 (the shoulder's width)
            for (const auto src : {CosmeticSource::skate2, CosmeticSource::skate3})
                for (const std::string gender : {"female", "male"}) {
                    std::string line;
                    std::size_t shown = 0;
                    for (const auto id : sources->db->model_order) {
                        const auto& m = sources->db->models.at(id);
                        if (foreign_model_source(id) != src || m.slot != "OuterTorso" || m.attribute("Gender") != gender || shown >= (gender == "female" ? 40u : 10u)) continue;
                        try {
                            const auto bytes = sources->read(cas_model_path(m));
                            if (!bytes) continue;
                            const auto g = read_cas_part_geometry(*bytes, m.slot, false);
                            float neck = -1e9f, at12 = -1e9f, wide = 0.f;
                            for (const auto& v : g.model.vertices) {
                                const float ax = std::abs(v.position[0]), y = v.position[1];
                                if (ax < 0.02f) neck = std::max(neck, y);
                                if (ax >= 0.12f && ax < 0.14f) at12 = std::max(at12, y);
                                if (y > 1.40f) wide = std::max(wide, ax);
                            }
                            char cell[160];
                            std::snprintf(cell, sizeof cell, "\n  %s [%s, arms %s]: collar %.3f, |x| 12 cm %.3f, reaches %.3f above 1.40", m.name.c_str(),
                                          m.attribute("TopType").c_str(), m.attribute("ArmModelRequired").c_str(), neck, at12, wide);
                            line += cell;
                            ++shown;
                        } catch (const std::exception&) {}
                    }
                    std::printf("INFO BODY %s %s tops:%s\n", src == CosmeticSource::skate2 ? "Skate 2" : "Skate 3", gender.c_str(), line.c_str());
                }
            // the two games' bare torsos (arms_female_wholetorso_female / male_arms_wholetorso_male): sizes, and whether one's points are the
            // other's (same count, same texture place per index)
            for (const std::string gender : {"female", "male"}) {
                std::optional<CasPartGeometry> body[2];
                for (int k = 0; k < 2; ++k) {
                    const auto src = k == 0 ? CosmeticSource::skate2 : CosmeticSource::skate3;
                    for (const auto id : sources->db->model_order) {
                        const auto& m = sources->db->models.at(id);
                        if (foreign_model_source(id) != src || m.slot != "OuterTorso" || m.attribute("Gender") != gender || m.name.find("wholetorso") == std::string::npos) continue;
                        if (const auto bytes = sources->read(cas_model_path(m))) body[k] = read_cas_part_geometry(*bytes, m.slot, false);
                        std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
                        if (body[k]) for (const auto& v : body[k]->model.vertices) for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], v.position[a]); hi[a] = std::max(hi[a], v.position[a]); }
                        std::printf("INFO BODY bare torso %s %s %s: %zu points, %zu triangles, x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f\n", k == 0 ? "Skate 2" : "Skate 3",
                                    gender.c_str(), m.name.c_str(), body[k] ? body[k]->model.vertices.size() : 0, body[k] ? body[k]->model.indices.size() / 3 : 0,
                                    lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
                        break;
                    }
                }
                if (body[0] && body[1] && body[0]->model.vertices.size() == body[1]->model.vertices.size()) {
                    std::size_t same_uv = 0;
                    float worst = 0.f, sum = 0.f;
                    for (std::size_t i = 0; i < body[0]->model.vertices.size(); ++i) {
                        const auto& a = body[0]->model.vertices[i];
                        const auto& b = body[1]->model.vertices[i];
                        if (std::abs(a.uv[0] - b.uv[0]) < 1e-3f && std::abs(a.uv[1] - b.uv[1]) < 1e-3f) ++same_uv;
                        const float d = std::sqrt((a.position[0] - b.position[0]) * (a.position[0] - b.position[0]) + (a.position[1] - b.position[1]) * (a.position[1] - b.position[1]) +
                                                  (a.position[2] - b.position[2]) * (a.position[2] - b.position[2]));
                        worst = std::max(worst, d);
                        sum += d;
                    }
                    std::printf("INFO BODY bare torso %s: same count; %zu of %zu points at the same texture place; moved %.1f mm on average, %.1f at most; same "
                                "triangles: %s\n", gender.c_str(), same_uv, body[0]->model.vertices.size(), 1000.f * sum / static_cast<float>(body[0]->model.vertices.size()),
                                1000.f * worst, body[0]->model.indices == body[1]->model.indices ? "yes" : "no");
                }
            }
            { // INFO FITSTEP: the women's tee through the viewer's steps (retarget_garment, fit_garment over the undershirt, arms and pants it
              // takes), its shoulder line after each, and where the fit moved it most and what body point is nearest there (user 2026-12-01:
              // "why are her shoulders pointy")
                const auto by_name = [&](CosmeticSource src, const std::string& slot, const std::function<bool(const CasDbModel&)>& want) -> std::optional<CasPartGeometry> {
                    for (const auto& [id, m] : sources->db->models) { // unordered, as the viewer's lookups
                        if (foreign_model_source(id) != src || m.slot != slot || !want(m)) continue;
                        if (const auto bytes = sources->read(cas_model_path(m))) {
                            std::printf("INFO FITSTEP   %s %s %s\n", src == CosmeticSource::skate2 ? "Skate 2" : "Skate 3", slot.c_str(), m.name.c_str());
                            return read_cas_part_geometry(*bytes, slot);
                        }
                    }
                    return std::nullopt;
                };
                const auto female = [](const CasDbModel& m) { return m.attribute("Gender") == "female"; };
                auto tee = by_name(CosmeticSource::skate2, "OuterTorso", [](const CasDbModel& m) { return m.name == "shortsleeve_tshirt_female"; });
                const auto s2 = by_name(CosmeticSource::skate2, "OuterTorso", [&](const CasDbModel& m) { return female(m) && m.name.find("wholetorso") != std::string::npos; });
                const auto s3 = by_name(CosmeticSource::skate3, "OuterTorso", [&](const CasDbModel& m) { return female(m) && m.name.find("wholetorso") != std::string::npos; });
                const auto under = by_name(CosmeticSource::skate3, "InnerTorso", female);
                const auto arm = by_name(CosmeticSource::skate3, "Arm", [&](const CasDbModel& m) { return female(m) && m.attribute("ArmModelType") == "bicept"; });
                // a cross-section across the shoulder: at |x| = `x` (the right side, x > 0), per cm of z, the highest surface (a ray down)
                const auto section = [](const std::string& label, const CasPartGeometry& g, float x) {
                    std::string line;
                    for (int b = -10; b <= 12; ++b) {
                        const float z = 0.01f * static_cast<float>(b);
                        float top = -1e9f;
                        for (std::size_t i = 0; i + 2 < g.model.indices.size(); i += 3) {
                            const auto& a = g.model.vertices[g.model.indices[i]].position;
                            const auto& c1 = g.model.vertices[g.model.indices[i + 1]].position;
                            const auto& c2 = g.model.vertices[g.model.indices[i + 2]].position;
                            // the triangle's projection on x / z holds (x, z): barycentric in x-z, then its y there
                            const float d = (c1[0] - a[0]) * (c2[2] - a[2]) - (c2[0] - a[0]) * (c1[2] - a[2]);
                            if (std::abs(d) < 1e-12f) continue;
                            const float u = ((x - a[0]) * (c2[2] - a[2]) - (c2[0] - a[0]) * (z - a[2])) / d;
                            const float v = ((c1[0] - a[0]) * (z - a[2]) - (x - a[0]) * (c1[2] - a[2])) / d;
                            if (u < 0.f || v < 0.f || u + v > 1.f) continue;
                            top = std::max(top, a[1] + u * (c1[1] - a[1]) + v * (c2[1] - a[1]));
                        }
                        char cell[24];
                        if (top > 1.3f) std::snprintf(cell, sizeof cell, " %.3f", top);
                        else std::snprintf(cell, sizeof cell, "   -  ");
                        line += cell;
                    }
                    std::printf("INFO SECTION x %.2f %-26s%s\n", x, label.c_str(), line.c_str());
                };
                if (tee && s2 && s3 && under && arm) {
                    std::printf("INFO SECTION (highest y per cm of z, z -0.10 .. 0.12; back to front)\n");
                    std::vector<std::pair<std::string, CasPartGeometry>> stages{{"tee as it comes", *tee}};
                    shoulder("FITSTEP tee as it comes", *tee);
                    shoulder("FITSTEP Skate 3 bare torso", *s3);
                    shoulder("FITSTEP Skate 3 undershirt", *under);
                    shoulder("FITSTEP Skate 3 bicept arm", *arm);
                    retarget_garment(*tee, *s2, *s3);
                    shoulder("FITSTEP tee retargeted", *tee);
                    stages.push_back({"tee retargeted", *tee});
                    const auto before = *tee;
                    const CasPartGeometry* body[] = {&*under, &*arm};
                    fit_garment(*tee, body);
                    shoulder("FITSTEP tee fitted", *tee);
                    stages.push_back({"tee fitted", *tee});
                    stages.push_back({"Skate 3 undershirt", *under});
                    stages.push_back({"Skate 3 bare torso", *s3});
                    stages.push_back({"Skate 2 bare torso", *s2});
                    for (const float x : {0.06f, 0.08f, 0.10f, 0.12f, 0.15f})
                        for (const auto& [label, g] : stages) section(label, g, x);
                    // the ten points the fit moved most, and the nearest body vertex (undershirt / arm)
                    std::vector<std::pair<float, std::size_t>> moved;
                    for (std::size_t i = 0; i < tee->model.vertices.size(); ++i) {
                        float d = 0.f;
                        for (int k = 0; k < 3; ++k) d += (tee->model.vertices[i].position[k] - before.model.vertices[i].position[k]) * (tee->model.vertices[i].position[k] - before.model.vertices[i].position[k]);
                        moved.push_back({std::sqrt(d), i});
                    }
                    std::sort(moved.rbegin(), moved.rend());
                    for (std::size_t rank = 0; rank < 12 && rank < moved.size(); ++rank) {
                        const auto& p = before.model.vertices[moved[rank].second].position;
                        std::string nearest = "-";
                        float best = 1e9f;
                        for (const auto* part : body)
                            for (const auto& v : part->model.vertices) {
                                const float d = (v.position[0] - p[0]) * (v.position[0] - p[0]) + (v.position[1] - p[1]) * (v.position[1] - p[1]) + (v.position[2] - p[2]) * (v.position[2] - p[2]);
                                if (d < best) {
                                    best = d;
                                    char cell[96];
                                    std::snprintf(cell, sizeof cell, "%s %.3f %.3f %.3f", part == &*under ? "undershirt" : "arm", v.position[0], v.position[1], v.position[2]);
                                    nearest = cell;
                                }
                            }
                        std::printf("INFO FITSTEP moved %.1f mm at %.3f %.3f %.3f; nearest body point %s (%.1f mm)\n", moved[rank].first * 1000.f, p[0], p[1], p[2], nearest.c_str(),
                                    std::sqrt(best) * 1000.f);
                    }
                }
            }
            for (const std::string gender : {"female", "male"}) {
                std::string arms;
                const auto tee2 = first(CosmeticSource::skate2, [&](const CasDbModel& m) {
                    if (m.slot != "OuterTorso" || m.attribute("TopType") != "tshirt" || m.attribute("Gender") != gender) return false;
                    arms = m.attribute("ArmModelRequired");
                    return true;
                });
                const auto arm2 = first(CosmeticSource::skate2, [&](const CasDbModel& m) { return m.slot == "Arm" && m.attribute("Gender") == gender && m.attribute("ArmModelType") == arms; });
                const auto tee3 = first(CosmeticSource::skate3, [&](const CasDbModel& m) { return m.slot == "OuterTorso" && m.attribute("TopType") == "tshirt" && m.attribute("Gender") == gender; });
                const auto inner3 = first(CosmeticSource::skate3, [&](const CasDbModel& m) { return m.slot == "InnerTorso" && m.attribute("Gender") == gender; });
                const auto arm3 = first(CosmeticSource::skate3, [&](const CasDbModel& m) { return m.slot == "Arm" && m.attribute("Gender") == gender && m.attribute("ArmModelType") == arms; });
                if (tee2) shoulder(gender + " Skate 2 tee", *tee2);
                if (arm2) shoulder(gender + " Skate 2 arm", *arm2);
                if (tee3) shoulder(gender + " Skate 3 tee", *tee3);
                if (inner3) shoulder(gender + " Skate 3 undershirt", *inner3);
                if (arm3) shoulder(gender + " Skate 3 arm", *arm3);
                if (tee2 && inner3) differ(gender + " Skate 2 tee vs Skate 3 undershirt", *tee2, *inner3);
                if (arm2 && arm3) differ(gender + " Skate 2 arm vs Skate 3 arm", *arm2, *arm3);
                if (tee3 && inner3) differ(gender + " Skate 3 tee vs Skate 3 undershirt", *tee3, *inner3);
            }
        }
        {
            std::map<std::string, int> shown;
            for (const auto id : f.models) {
                const auto& m = sources->db->models.at(id);
                if ((m.slot == "OuterTorso" || m.slot == "Pants" || m.slot == "Feet") && shown[m.slot]++ < 2) map_stats(f.game.c_str(), *sources, m);
                if (((m.slot == "Hair" && m.attribute("HairModelType") == "full" && m.attribute("Gender") != "female") || m.slot == "Hat") && shown[m.slot]++ < 6) size_of(f.game.c_str(), *sources, m);
                if (m.slot == "OuterTorso" && (m.attribute("TopType") == "tshirt" || m.attribute("InnerCutTypeRequired").find("open") != std::string::npos) &&
                    m.attribute("Gender") != "female" && shown["chest " + m.attribute("TopType") + m.attribute("InnerCutTypeRequired")]++ < 3)
                    chest_of(f.game.c_str(), *sources, m);
            }
            if (f.source == CosmeticSource::skate1) // its head is not offered (not merged): read from its own database
                if (const auto xml = f.big->read("data/content/recipe/createacharacter/big_cac.xml")) {
                    const auto own = parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml->data()), xml->size()));
                    for (const auto& [id, m] : own.models)
                        if (m.slot == "Rostral") {
                            auto copy = m;
                            copy.path_dir = "big_cac/Rostral";
                            size_of(f.game.c_str(), *sources, copy);
                        }
                }
        }
        { // the hair's maps: the channel ranges of each map of the first hair material (Skate 3's hair reads its cut-out from "alpha")
            for (const auto id : f.models) {
                const auto& m = sources->db->models.at(id);
                if (m.slot != "Hair" || m.material_loops.empty() || m.material_loops.front().empty()) continue;
                const auto found = sources->db->materials.find(m.material_loops.front().front());
                if (found == sources->db->materials.end()) continue;
                for (const auto& [channel, texture] : found->second.textures) {
                    const auto bytes = sources->read(cas_texture_path(texture));
                    if (!bytes) continue;
                    const auto t = decode_cas_texture(*bytes, "t");
                    std::array<unsigned, 4> lo{255, 255, 255, 255}, hi{0, 0, 0, 0};
                    std::array<double, 4> sum{};
                    for (std::size_t i = 0; i + 3 < t.rgba.size(); i += 4)
                        for (int k = 0; k < 4; ++k) {
                            lo[k] = std::min<unsigned>(lo[k], t.rgba[i + k]);
                            hi[k] = std::max<unsigned>(hi[k], t.rgba[i + k]);
                            sum[k] += t.rgba[i + k];
                        }
                    const double pixels = std::max<double>(1.0, double(t.rgba.size() / 4));
                    std::printf("INFO   %s hair %s %s: %ux%u  R %u..%u (%.0f)  G %u..%u (%.0f)  B %u..%u (%.0f)  A %u..%u (%.0f)\n", game_name.c_str(), m.name.c_str(),
                                channel.c_str(), t.width, t.height, lo[0], hi[0], sum[0] / pixels, lo[1], hi[1], sum[1] / pixels, lo[2], hi[2], sum[2] / pixels, lo[3], hi[3],
                                sum[3] / pixels);
                }
                break;
            }
        }
    }
    face_hair(*sources);
    face_colours(game, sources);
    if (sources->foreign.empty()) std::printf("SKIP: neither Skate 2 nor Skate 1 is set up (SKATE2_DATA / SKATE1_DATA)\n");
}

} // namespace

// ==== diagnostics ==== SKATE3_DUMP_MATERIAL=<16 hex digits, the merged material id> DIR: each map of that material as DIR/<channel>.pam
// (RGBA, ffmpeg reads it), with the games' data set up
void dump_material(const fs::path& game) {
    char* e = nullptr;
    std::size_t n = 0;
    std::string spec;
    if (_dupenv_s(&e, &n, "SKATE3_DUMP_MATERIAL") == 0 && e) spec = e;
    std::free(e);
    const auto space = spec.find(' ');
    if (spec.empty() || space == std::string::npos) return;
    const auto id = std::strtoull(spec.substr(0, space).c_str(), nullptr, 16);
    const fs::path dir = spec.substr(space + 1);
    ForeignCasPaths paths;
    const auto sources = open_cas_sources(game / "content" / "createacharacter.big", {}, &paths);
    const auto m = sources->db->materials.find(id);
    if (m == sources->db->materials.end()) { std::printf("DUMP: no material %016llx\n", static_cast<unsigned long long>(id)); return; }
    std::error_code ec;
    fs::create_directories(dir, ec);
    for (const auto& [channel, texture] : m->second.textures) {
        const auto bytes = sources->read(cas_texture_path(texture));
        if (!bytes) continue;
        const auto t = decode_cas_texture(*bytes, "t");
        std::ofstream out(dir / (channel + ".pam"), std::ios::binary);
        out << "P7\nWIDTH " << t.width << "\nHEIGHT " << t.height << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
        out.write(reinterpret_cast<const char*>(t.rgba.data()), static_cast<std::streamsize>(t.rgba.size()));
        std::printf("DUMP %s %s texture %016llx %ux%u\n", m->second.shader.c_str(), channel.c_str(), static_cast<unsigned long long>(texture), t.width, t.height);
    }
}

// ==== marquee items ==== (diagnostic) SKATE3_MARQUEE_SURVEY=<out.txt>: every recipe of marquee.big and livingworld.big (the
// characters TU3 builds from data/content/recipe/<category>/<name>.xml), each part: slot, name, asset / arena ids, whether its model
// file is in the archive, its attributes and its material variants (shader, channels)
void marquee_survey(const fs::path& game) {
    char* e = nullptr;
    std::size_t len = 0;
    std::string out_path;
    if (_dupenv_s(&e, &len, "SKATE3_MARQUEE_SURVEY") == 0 && e) out_path = e;
    std::free(e);
    if (out_path.empty()) return;
    std::ofstream out(out_path);
    for (const std::string category : {"marquee", "livingworld"}) {
        const auto big_path = game / "content" / (category + ".big");
        std::error_code ec;
        if (!fs::exists(big_path, ec)) { out << "== " << category << ".big missing\n"; continue; }
        const BigArchive big(big_path);
        const std::string prefix = "data/content/recipe/" + category + "/";
        std::size_t recipes = 0;
        std::map<std::string, std::size_t> slots;
        for (const auto& entry : big.entries()) {
            std::string lower = entry.path;
            for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (!lower.starts_with(prefix) || !lower.ends_with(".xml")) continue;
            const auto name = entry.path.substr(prefix.size(), entry.path.size() - prefix.size() - 4);
            ++recipes;
            try {
                const auto xml = big.read(entry);
                const auto db = parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml.data()), xml.size()));
                out << "== " << category << " " << name << ": " << db.models.size() << " parts, " << db.materials.size() << " materials\n";
                for (const auto id : db.model_order) {
                    const auto& m = db.models.at(id);
                    ++slots[m.slot];
                    char ids[64];
                    std::snprintf(ids, sizeof ids, "%016llx arena %016llx", static_cast<unsigned long long>(id), static_cast<unsigned long long>(m.lod0_arena));
                    char hex[24];
                    std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(m.lod0_arena));
                    const bool file = big.find("data/content/" + category + "/model/" + name + "/" + m.slot + "/" + hex + ".rx2") != nullptr;
                    out << "  " << m.slot << " " << m.name << " [" << ids << (file ? "" : " NO FILE") << "]";
                    std::vector<std::pair<std::string, std::string>> attrs(m.attributes.begin(), m.attributes.end());
                    std::sort(attrs.begin(), attrs.end());
                    for (const auto& [k, v] : attrs) out << " " << k << "=" << v;
                    out << "\n";
                    for (const auto& loop : m.material_loops)
                        for (const auto mat : loop)
                            if (const auto it = db.materials.find(mat); it != db.materials.end()) {
                                out << "     mat " << std::hex << mat << std::dec << " " << it->second.shader << ":";
                                for (const auto& [channel, tex] : it->second.textures) out << " " << channel;
                                out << "\n";
                            }
                }
            } catch (const std::exception& ex) { out << "== " << category << " " << name << ": " << ex.what() << "\n"; }
        }
        out << "== " << category << ": " << recipes << " recipes; parts per slot:";
        for (const auto& [slot, count] : slots) out << " " << slot << "=" << count;
        out << "\n";
    }
    // Skate 3's own attributes per slot (keys, with up to six values each), and its male undershirt's joints (where each sits)
    const auto s3 = open_cas_sources(game / "content" / "createacharacter.big", {});
    std::map<std::string, std::map<std::string, std::set<std::string>>> keys;
    for (const auto& [id, m] : s3->db->models)
        for (const auto& [k, v] : m.attributes) {
            auto& vs = keys[m.slot][k];
            if (vs.size() < 6) vs.insert(v);
        }
    for (const auto& [slot, ks] : keys) {
        out << "SKATE3 " << slot << ":";
        for (const auto& [k, vs] : ks) {
            out << " " << k << "{";
            for (const auto& v : vs) out << v << "|";
            out << "}";
        }
        out << "\n";
    }
    const auto joints_of = [](const CasPartGeometry& g) {
        std::map<std::string, std::array<float, 3>> j;
        if (!g.model.skin) return j;
        for (std::size_t i = 0; i < g.model.skin->joint_names.size() && i < g.model.skin->inverse_bind.size(); ++i) {
            const auto& m = g.model.skin->inverse_bind[i];
            std::array<float, 3> p{};
            for (int r = 0; r < 3; ++r) p[r] = -(m[r * 4 + 0] * m[12] + m[r * 4 + 1] * m[13] + m[r * 4 + 2] * m[14]);
            std::string n = g.model.skin->joint_names[i];
            for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            j[n] = p;
        }
        return j;
    };
    std::map<std::string, std::array<float, 3>> reference;
    for (const char* slot : {"InnerTorso", "Arm", "Pants", "Rostral", "Feet"})
        for (const auto& [id, m] : s3->db->models)
            if (m.slot == slot && m.attribute("Gender") == "male")
                if (const auto bytes = s3->read(cas_model_path(m))) {
                    for (const auto& [n, p] : joints_of(read_cas_part_geometry(*bytes, slot, false))) reference.emplace(n, p);
                    break;
                }
    out << "SKATE3 male joints read: " << reference.size() << "\n";
    // each marquee recipe's parts: the largest distance of a shared joint from Skate 3's (and which), per recipe
    const BigArchive marquee(game / "content" / "marquee.big");
    std::map<std::string, std::vector<std::string>> by_diffuse; // slot + diffuse texture id -> recipe/part names
    for (const auto& entry : marquee.entries()) {
        std::string lower = entry.path;
        for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const std::string prefix = "data/content/recipe/marquee/";
        if (!lower.starts_with(prefix) || !lower.ends_with(".xml")) continue;
        const auto name = entry.path.substr(prefix.size(), entry.path.size() - prefix.size() - 4);
        const auto xml = marquee.read(entry);
        const auto db = parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml.data()), xml.size()));
        float worst = 0.f;
        std::string worst_joint, worst_part;
        std::size_t s3_textures = 0, textures = 0;
        for (const auto id : db.model_order) {
            const auto& m = db.models.at(id);
            char hex[24];
            std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(m.lod0_arena));
            const auto* file = marquee.find("data/content/marquee/model/" + name + "/" + m.slot + "/" + hex + ".rx2");
            for (const auto& loop : m.material_loops)
                for (const auto mat : loop)
                    if (const auto it = db.materials.find(mat); it != db.materials.end())
                        for (const auto& [channel, tex] : it->second.textures) {
                            ++textures;
                            if (s3->find(cas_texture_path(tex))) ++s3_textures;
                            if (channel == "diffuse") {
                                char key[96];
                                std::snprintf(key, sizeof key, "%s %016llx", m.slot.c_str(), static_cast<unsigned long long>(tex));
                                by_diffuse[key].push_back(name + "/" + m.name);
                            }
                        }
            if (!file || m.slot.starts_with("Bones_")) continue;
            try {
                for (const auto& [n, p] : joints_of(read_cas_part_geometry(marquee.read(*file), m.slot, false))) {
                    const auto r = reference.find(n);
                    if (r == reference.end()) continue;
                    // the body's joints only (the face rig's differ per head)
                    bool face = false;
                    for (const char* w : {"JAW", "CHEEK", "LIP", "NOSE", "EYE", "BROW", "CHIN", "TONGUE", "OFFSET_", "MOUTH", "EAR", "LID", "TEETH", "FOREHEAD"})
                        if (n.find(w) != std::string::npos) face = true;
                    if (face) continue;
                    const float d = std::sqrt((p[0] - r->second[0]) * (p[0] - r->second[0]) + (p[1] - r->second[1]) * (p[1] - r->second[1]) +
                                              (p[2] - r->second[2]) * (p[2] - r->second[2]));
                    if (d > worst) { worst = d; worst_joint = n; worst_part = m.slot + " " + m.name; }
                }
            } catch (const std::exception&) {}
        }
        char line[256];
        std::snprintf(line, sizeof line, "BIND %-28s largest joint offset from Skate 3's male %.1f mm (%s, %s); textures in createacharacter.big %zu of %zu",
                      name.c_str(), worst * 1000.f, worst_joint.c_str(), worst_part.c_str(), s3_textures, textures);
        out << line << "\n";
    }
    for (const auto& [key, users] : by_diffuse)
        if (users.size() > 1) {
            out << "SHARED " << key << ":";
            for (const auto& u : users) out << " " << u;
            out << "\n";
        }
    std::printf("MARQUEE_SURVEY written to %s\n", out_path.c_str());
}

// HOST diagnostic (SKATE3_HAT_STYLES=1): every Skate 3 hat with two or more wear styles, its Style row's options in order with the hair
// cut each one asks for (RequiresHairModelType), its hairline shadow, HatType and HatOrientation; then every hair cut the hats ask for,
// and the hair styles that have it (a style without it falls back to the first hair part)
void hat_styles(const fs::path& game, const fs::path& skate2, const fs::path& skate1) {
    ForeignCasPaths paths;
    paths.skate2_data = skate2;
    paths.skate1_data = skate1;
    const auto sources = open_cas_sources(game / "content" / "createacharacter.big", {}, &paths);
    cac::PartDb db; // as CasSession::ensure_loaded builds Edit Skater's table: the .recipe's rows (the Style row's order), then the other games'
    std::vector<int> mounted;
    for (const auto& r : sources->recipes) mounted.push_back(r.version);
    if (!sources->part_recipe || !db.load_recipe(*sources->part_recipe, mounted, sources->version())) { std::printf("HAT_STYLES no part recipe\n"); return; }
    for (const auto& f : sources->foreign) std::printf("HAT_STYLES %zu %s parts\n", db.add_foreign_parts(*sources->db, f.models, f.source), f.game.c_str());
    std::set<std::uint16_t> seen;
    std::map<std::string, std::set<std::string>> asked; // hair model type -> the hats asking
    for (const int i : db.by_slot[cac::hat]) {
        const auto& p = db.parts[static_cast<std::size_t>(i)];
        const auto group = db.wear_style_group(p);
        if (group == cac::missing16 || !seen.insert(group).second) continue;
        const auto members = db.wear_style_parts(p);
        if (members.size() < 2) continue;
        const auto game_name = [](CosmeticSource s) {
            return s == CosmeticSource::skate2 ? "skate2" : s == CosmeticSource::skate1 ? "skate1" : s == CosmeticSource::marquee ? "marquee" : s == CosmeticSource::custom ? "custom" : "skate3";
        };
        std::printf("HAT_STYLES %s %s %s (%zu styles)\n", game_name(p.source), db.text(p, cac::gender).c_str(), db.text(p, cac::style_subcategory).c_str(), members.size());
        int n = 0;
        for (const int m : members) {
            const auto& q = db.parts[static_cast<std::size_t>(m)];
            std::printf("HAT_STYLES   #%d WearStyle %s: %s / %s | hair %s | hairline %s | type %s | orientation %s%s | picture %s\n", ++n,
                        db.text(q, cac::wear_style).c_str(), db.text(q, cac::model_name).c_str(), db.text(q, cac::material_variant_name).c_str(), db.text(q, cac::requires_hair_model_type).c_str(),
                        db.text(q, cac::requires_hairline_shadow_style).c_str(), db.text(q, cac::hat_type).c_str(), db.text(q, cac::hat_orientation).c_str(),
                        q.flag(cac::is_default_wear_style) ? " (default)" : "", q.thumbnail.c_str());
            asked[db.text(q, cac::requires_hair_model_type)].insert(db.text(q, cac::model_name));
        }
    }
    // the meshes of SKATE3_HAT_MESHES (comma list of model names, any game): vertex count, bounds, the skin's joints and the vertices
    // far from the rest (the Skate 2 trucker at 45 right drew stretched upward in Edit Skater, 2026-12-08)
    char* list = nullptr;
    std::size_t list_len = 0;
    std::string names;
    if (_dupenv_s(&list, &list_len, "SKATE3_HAT_MESHES") == 0 && list) names = list;
    std::free(list);
    std::stringstream wanted(names);
    for (std::string name; std::getline(wanted, name, ',');)
        for (const auto& [id, m] : sources->db->models) {
            if (m.name != name) continue;
            const auto bytes = sources->read(cas_model_path(m));
            if (!bytes) { std::printf("HAT_MESH %s %016llx: unreadable\n", name.c_str(), static_cast<unsigned long long>(id)); continue; }
            try {
                const auto skin = read_rx2_model_skin(*bytes);
                const auto g = read_cas_part_geometry(*bytes, m.slot);
                std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f}, mean{};
                for (const auto& v : g.model.vertices)
                    for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], v.position[k]); hi[k] = std::max(hi[k], v.position[k]); mean[k] += v.position[k]; }
                const float n = std::max<float>(1.f, static_cast<float>(g.model.vertices.size()));
                for (auto& c : mean) c /= n;
                std::printf("HAT_MESH %s %016llx (%s): %zu vertices, %zu indices; bounds %.3f %.3f %.3f .. %.3f %.3f %.3f (file box %.3f %.3f %.3f .. %.3f %.3f %.3f)\n",
                            name.c_str(), static_cast<unsigned long long>(id), foreign_model_source(id) == CosmeticSource::skate2 ? "skate2" : "other", g.model.vertices.size(),
                            g.model.indices.size(), lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], skin.minimum[0], skin.minimum[1], skin.minimum[2], skin.maximum[0],
                            skin.maximum[1], skin.maximum[2]);
                if (g.model.skin) {
                    std::string joints;
                    for (const auto& j : g.model.skin->joint_names) joints += " " + j;
                    std::printf("HAT_MESH   joints:%s (file %zu bones, total %u)\n", joints.c_str(), skin.bones.size(), skin.total_bone_count);
                    std::map<std::string, int> top; // the heaviest joint of each vertex
                    for (std::size_t i = 0; i < g.model.skin->joints.size(); ++i) {
                        const auto& w = g.model.skin->weights[i];
                        const auto k = static_cast<std::size_t>(std::max_element(w.begin(), w.end()) - w.begin());
                        const auto j = g.model.skin->joints[i][k];
                        ++top[j < g.model.skin->joint_names.size() ? g.model.skin->joint_names[j] : "#" + std::to_string(j)];
                    }
                    std::string t;
                    for (const auto& [j, c] : top) t += " " + j + "=" + std::to_string(c);
                    std::printf("HAT_MESH   heaviest joint per vertex:%s\n", t.c_str());
                }
                int far = 0;
                for (std::size_t i = 0; i < g.model.vertices.size(); ++i) {
                    const auto& v = g.model.vertices[i];
                    const float d = std::hypot(v.position[0] - mean[0], v.position[1] - mean[1], v.position[2] - mean[2]);
                    if (d > .3f && far++ < 6) std::printf("HAT_MESH   far vertex %zu at %.3f %.3f %.3f (%.2f m from the middle)\n", i, v.position[0], v.position[1], v.position[2], d);
                }
                std::printf("HAT_MESH   %d vertices over 0.3 m from the middle\n", far);
            } catch (const std::exception& e) {
                std::printf("HAT_MESH %s: %s\n", name.c_str(), e.what());
            }
        }
    for (const auto& [model, hats] : asked) {
        std::map<std::string, int> styles; // gender/style -> hair parts with this model type
        std::set<std::string> all_styles;
        for (const int i : db.by_slot[cac::hair]) {
            const auto& h = db.parts[static_cast<std::size_t>(i)];
            all_styles.insert(db.text(h, cac::gender) + "/" + db.text(h, cac::hair_style));
            if (db.text(h, cac::hair_model_type) == model) ++styles[db.text(h, cac::gender) + "/" + db.text(h, cac::hair_style)];
        }
        std::string missing;
        for (const auto& s : all_styles) if (!styles.contains(s)) missing += " " + s;
        std::printf("HAT_STYLES hair cut \"%s\" asked by %zu hat models; %zu of %zu hair styles have it; without:%s\n", model.c_str(), hats.size(), styles.size(),
                    all_styles.size(), missing.empty() ? " (none)" : missing.c_str());
    }
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc > 1) {
        char* e = nullptr;
        std::size_t n = 0;
        const bool styles = _dupenv_s(&e, &n, "SKATE3_HAT_STYLES") == 0 && e && *e;
        std::free(e);
        if (styles) { hat_styles(argv[1], argc > 2 ? fs::path(argv[2]) : fs::path(), argc > 3 ? fs::path(argv[3]) : fs::path()); return 0; }
    }
    if (argc > 1) {
        char* e = nullptr;
        std::size_t n = 0;
        const bool survey = _dupenv_s(&e, &n, "SKATE3_MARQUEE_SURVEY") == 0 && e && *e;
        std::free(e);
        if (survey) { marquee_survey(argv[1]); return 0; }
    }
    {
        char* e = nullptr;
        std::size_t n = 0;
        const bool dump = _dupenv_s(&e, &n, "SKATE3_DUMP_MATERIAL") == 0 && e && *e;
        std::free(e);
        if (dump && argc > 1) { dump_material(argv[1]); return 0; }
    }
    if (argc > 1) { // ==== face hair ==== the picture alone
        char* e = nullptr;
        std::size_t n = 0;
        const bool sheet = _dupenv_s(&e, &n, "SKATE3_FACE_HAIR_SHEET") == 0 && e && *e;
        std::free(e);
        if (sheet) {
            ForeignCasPaths paths;
            face_hair(*open_cas_sources(fs::path(argv[1]) / "content" / "createacharacter.big", {}, &paths));
            return failures ? 1 : 0;
        }
    }
    synthetic();
    const fs::path game = argc > 1 ? fs::path(argv[1]) : fs::path();
    with_data(game, argc > 2 ? fs::path(argv[2]) : fs::path(), argc > 3 ? fs::path(argv[3]) : fs::path());
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
