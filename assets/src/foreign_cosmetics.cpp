// SPDX-License-Identifier: GPL-3.0-only
// ==== foreign cosmetics ==== Skate 2's and Skate 1's Create-A-Skater items, read from the player's own game (foreign_cosmetics.hpp).
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/griptape.hpp"

#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <set>
#include <stdexcept>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace skate3::assets {
namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
bool has(std::string_view text, std::string_view word) { return lower(text).find(word) != std::string::npos; }

// The slots Edit Skater offers from each game (the component names of its cas_db). The body skins (Arm, Leg, Rostral, Organ, Misc,
// InnerTorso) are not: the Assembler matches arms and legs to a top / pants by their model type strings and Skate 3's own body fits
// every garment (neither game has facial hair parts: Skate 3's beards stay). Skate 1's Belt is offered: Skate 3's part table has the slot
// and no list, so Edit Skater gets a Belts list in Accessories (user 2026-12-01). Skate 1's Hair (user 2026-12-01: "have you done the hair
// and shi skate 1/2"): its pairs are put in Skate 3's words (normalise_skate1).
bool offered(CosmeticSource source, std::string_view comp) {
    static constexpr std::array<std::string_view, 13> skate2{"Accessory", "Feet",       "Glasses",    "Hair",       "Hat",       "Jewellery", "OuterTorso",
                                                             "Pants",     "Sock",       "WristItem",  "SkateBoard", "SkateTruck", "SkateWheel"};
    static constexpr std::array<std::string_view, 11> skate1{"OuterTorso", "Pants",      "Hat",        "Feet",      "Glasses", "Wristband",
                                                             "Belt",       "SkateBoard", "SkateTruck", "SkateWheel", "Hair"};
    if (source == CosmeticSource::skate2) return std::find(skate2.begin(), skate2.end(), comp) != skate2.end();
    return std::find(skate1.begin(), skate1.end(), comp) != skate1.end();
}
// ==== body base ==== (HOST, user 2026-12-01: "allow in the body mods section to pick which body base you want skate 1 2 or 3") the body
// skins of each game, merged too but never listed: Edit Skater's Body Shape > Body row swaps the skater's head, arms, legs, eyes and bare
// torso for that game's (create_skater.hpp CasSession::set_body). Skate 2's use Skate 3's words; Skate 1's are put in them
// (normalise_skate1). Skate 1 has no eyes part (its heads carry their own) and no women.
bool body_component(CosmeticSource source, std::string_view comp) {
    if (source == CosmeticSource::skate2) return comp == "Arm" || comp == "Leg" || comp == "Rostral" || comp == "Organ";
    return comp == "Arm" || comp == "Leg" || comp == "Rostral";
}

std::string texture_path(std::uint64_t id) { return cas_texture_path(id); }

} // namespace

// ------------------------------------------------------------------ Skate 1's words
std::string skate1_top_type(std::string_view model_name) {
    const auto n = lower(model_name);
    if (n.find("hood") != std::string::npos) return "hoody";
    if (n.find("jacket") != std::string::npos || n.find("windbreaker") != std::string::npos) return "jacket";
    if (n.find("sweater") != std::string::npos) return "sweater";
    if (n.find("button") != std::string::npos) return "buttonshirt";
    if (n.find("slvl") != std::string::npos || n.find("_long_") != std::string::npos) return "ls_tshirt";
    return "tshirt"; // tshirt_*, collared, beater tank tops
}
std::string skate1_arm_type(std::string_view skin_model) {
    const auto n = lower(skin_model);
    if (n.find("wrist") != std::string::npos) return "wrist";
    if (n.find("bicep") != std::string::npos) return "bicept";
    if (n.find("forearm") != std::string::npos) return "forearm";
    if (n.find("shoulder") != std::string::npos) return "shoulder";
    return {};
}
std::string skate1_leg_type(std::string_view skin_model, int pant_type) {
    (void)pant_type;
    const auto n = lower(skin_model);
    if (n.find("thigh") != std::string::npos) return "thigh down"; // the leg shown under shorts (Skate 1: male_thigh_LOD)
    if (n.find("calf") != std::string::npos) return "knee down";
    return {};                                                    // long pants: no leg skin
}

namespace {

// The slot's component name as Edit Skater calls it, and the folder its part files are in.
void normalise_skate1(CasDbModel& m, const std::string& comp) {
    m.path_dir = "big_cac/" + comp;
    if (comp == "Wristband") m.slot = "WristItem";
    const auto fe = [&](const char* key) { return m.attribute(std::string("FE.") + key); };
    auto& a = m.attributes;
    const bool female = fe("female") == "1";
    const bool garment = m.slot == "OuterTorso" || m.slot == "Pants";
    a["Gender"] = female ? "female" : garment ? "male" : ""; // Skate 1's clothes are male cuts; shoes, hats, glasses, wrist items and board parts fit anyone
    if (m.slot == "OuterTorso") {
        a["TopType"] = skate1_top_type(m.name);
        auto arm = skate1_arm_type(fe("skinModel1"));
        if (arm.empty()) arm = "bicept";
        a["ArmModelRequired"] = arm;
        // No undershirt (user 2026-12-01: "just turn off the undershirt it doesnt need it"): Skate 3's InnerTorso under a Skate 1 shirt
        // showed through it (Skate 1's chest is flatter, its rest skeleton not Skate 3's); Skate 1's own FE.InnerModel is not asked for
    }
    if (m.slot == "Pants") {
        const auto leg = skate1_leg_type(fe("skinModel1"), std::atoi(fe("pantType").c_str()));
        if (!leg.empty()) a["LegModelRequired"] = leg;
    }
    if (m.slot == "Hat") {
        a["RequiresHairModelType"] = "hat";
        if (fe("hatType") == "1") a["HatType"] = "helmet";
    }
    // ==== body base ==== Skate 1's body skins in Skate 3's words (its skaters are men): arms from the shoulder / bicep / wrist down
    // (Skate 3's ArmModelType shoulder / bicept / wrist; the wrist cut wears no wrist item, as Skate 3's), legs from the thigh / calf
    // down (Skate 3's male "thigh" / "knee"; the underwear and full legs have no Skate 3 use), the head, the bare torso (skinned; its arms
    // are the shoulder cut's). Each tone is a material (normalise_skate1(CasDbMaterial&): SkinTone "s1:tone<N>").
    if (comp == "Arm") {
        const auto n = lower(m.name);
        a["Gender"] = "male";
        a["ArmModelType"] = n.find("shoulder") != std::string::npos ? "shoulder" : n.find("bicep") != std::string::npos ? "bicept"
                          : n.find("wrist") != std::string::npos    ? "wrist"
                                                                     : "";
        if (a["ArmModelType"] == "wrist") a["SupportsWristItem"] = "no";
        a["IsSkinned"] = "True";
    }
    if (comp == "Leg") {
        const auto n = lower(m.name);
        a["Gender"] = "male";
        a["LegModelType"] = n.find("thigh") != std::string::npos ? "thigh" : n.find("calf") != std::string::npos ? "knee" : "";
        a["IsSkinned"] = "True";
    }
    if (comp == "Rostral") a["Gender"] = "male";
    if (m.slot == "OuterTorso" && lower(m.name).find("full_torso") != std::string::npos) {
        a["Gender"] = "male";
        a["IsSkinned"] = "True";
        a["ArmModelRequired"] = "shoulder";
        a["TopType"] = "";
    }
    if (m.slot == "Hair") {
        // Skate 1's hair comes in pairs: cachair_<style> (FE.InnerModel names its twin) and cachathair_<style> (FE.IsInner 1), the cut
        // worn under a hat, both with the same colour materials. Skate 3 pairs them by HairStyle + HairModelType full / hat (CorrectHair).
        const auto n = lower(m.name);
        const bool under_hat = fe("IsInner") == "1" || n.starts_with("cachathair_");
        a["HairModelType"] = under_hat ? "hat" : "full";
        const auto cut = n.find('_');
        a["HairStyle"] = cut == std::string::npos ? n : n.substr(cut + 1);
        a["Gender"] = "male"; // Skate 1's skaters are men
        // No hairline shadow: Skate 3's (the head variant CorrectRostral picks for a hair that asks for one) is painted for its own cuts'
        // hairline, lower than Skate 1's: under a Skate 1 cut it showed as a flat grey band on the forehead (it does not take the hair colour)
        a["RequiresHairlineShadowStyle"] = "off";
    }
}
// Skate 1's hair without a cut for under a hat (cachair_bald): a hat over it would find no twin of its game, so it is left out. (The hat
// cuts are known by their name: four of them say FE.IsInner 0.)
bool skate1_hair_without_twin(const CasDbModel& m) {
    return m.slot == "Hair" && !lower(m.name).starts_with("cachathair_") && m.attribute("FE.IsInner") != "1" && m.attribute("FE.InnerModel").empty();
}
void normalise_skate1(CasDbMaterial& m) {
    const auto fe = [&](const char* key) { const auto i = m.attributes.find(std::string("FE.") + key); return i == m.attributes.end() ? std::string() : i->second; };
    auto& a = m.attributes;
    if (const auto cost = fe("assetCost"); !cost.empty()) a["Cost"] = cost;
    const auto brand = fe("sponsorshipID");
    a["ManufacturerID"] = brand.empty() ? "no_brand" : brand;
    // ==== body base ==== a skin's tone (Skate 1 has eight, 00 cauc_light .. 07 african_dark, painted in; Skate 3 has light / dark and
    // tints them): "s1:tone<N>", which CasSession picks from the skater's skin colour (skate1_tone)
    if (const auto tone = fe("skintone"); !tone.empty() && tone != "-1") a["SkinTone"] = "s1:tone" + tone;
    // a head's face (bakedface_fehc_<hair colour>_febs_<beard>_febc_<beard colour>_fest_<tone>): Skate 1's beards are Skate 3's eight
    // facial hair styles (its CACBeardSelectorInfo clip names: Stubble, SoulPatch, Magnum, Handlebar, Goatee, Full, BillyGoat, None), its
    // hair colours 0 blonde, 1 / 2 brown, 3 black (the colour words of its cachair_ materials of each hairColor); the hairline is painted
    // on every head (HairlineShadowStyle on). It has no eyebrow choice (one style, the hair's colour).
    if (const auto beard = fe("beardStyle"); !beard.empty()) {
        static constexpr std::array<const char*, 8> styles{"stubble", "soul patch", "stache", "handle bar", "goatee", "full beard", "billy goat", "clean shaven"};
        static constexpr std::array<const char*, 4> beard_colours{"blond", "brown", "brown", "black"};
        static constexpr std::array<const char*, 5> hair_colours{"blonde", "medium brown", "medium brown", "black", ""};
        const int b = std::atoi(beard.c_str()), bc = std::atoi(fe("beardColor").c_str()), hc = std::atoi(fe("hairColor").c_str());
        if (b >= 0 && b < 8) a["FacialHairStyle"] = styles[static_cast<std::size_t>(b)];
        if (b != 7 && bc >= 0 && bc < 4) a["FacialHairColour"] = beard_colours[static_cast<std::size_t>(bc)];
        if (hc >= 0 && hc < 5) {
            a["HairlineShadowColour"] = hair_colours[static_cast<std::size_t>(hc)];
            a["EyebrowColour"] = hc == 0 ? "blond" : hc == 3 ? "black" : "brown";
        }
        a["HairlineShadowStyle"] = "on";
        a["EyebrowStyle"] = "style1";
    }
}
// Skate 1's decks come in pairs (RECOVERED, big_cac.xml: 75 pairs, all decks): the shop's clean deck "board_<x>c_material" (its
// assetCost, its lockGroup) names the worn one the game rides with, "board_<x>_material", in FE.inGameMatVar. Put in Skate 3's words
// (its decks' "_d" twins, research/SAVE_RECIPE_REGEN.md 4.1): the worn one IsUsedInGame (no list shows it; Correct swaps it in going
// into the game, GetInGamePart 0x82DDBAD0), and each names the other as its AlternateMaterialName (GetDisplayOnlyPart 0x82DDC350).
// (user 2026-12-21: "just show the dirty in game and clean in edit skater")
void pair_skate1_twins(CasDb& into, const CasDbModel& m) {
    std::unordered_map<std::string, std::uint64_t> by_name;
    for (const auto& lod : m.lods)
        if (lod.index == 0)
            for (const auto& inst : lod.instances)
                for (const auto& [id, name] : inst) by_name.emplace(name, id);
    for (const auto& [name, id] : by_name) {
        const auto clean = into.materials.find(id);
        if (clean == into.materials.end()) continue;
        const auto worn_name = clean->second.attribute("FE.inGameMatVar");
        const auto worn_id = worn_name.empty() || worn_name == name ? by_name.end() : by_name.find(worn_name);
        if (worn_id == by_name.end()) continue;
        const auto worn = into.materials.find(worn_id->second);
        if (worn == into.materials.end()) continue;
        clean->second.attributes["AlternateMaterialName"] = worn_name;
        worn->second.attributes["AlternateMaterialName"] = name;
        worn->second.attributes["IsUsedInGame"] = "1";
    }
}

} // namespace

// ------------------------------------------------------------------ merge
std::vector<std::uint64_t> merge_foreign_cas(CasDb& into, CasDb from, CosmeticSource source,
                                             const std::function<bool(const std::string&)>& taken, ForeignMergeStats* stats) {
    ForeignMergeStats local;
    auto& st = stats ? *stats : local;
    const bool skate1 = source == CosmeticSource::skate1;
    std::vector<std::uint64_t> merged;
    std::unordered_set<std::uint64_t> wanted_materials;
    struct Pending { CasDbModel model; bool body = false; };
    std::vector<Pending> pending;
    for (const auto original : from.model_order) {
        auto found = from.models.find(original);
        if (found == from.models.end()) continue;
        CasDbModel m = std::move(found->second);
        const std::string comp = m.slot;
        const bool body = body_component(source, comp) || (comp == "OuterTorso" && has(m.name, "full_torso")); // ==== body base ====
        if (!offered(source, comp) && !body) { ++st.other_slot; continue; }
        if (skate1 && skate1_hair_without_twin(m)) { ++st.other_slot; continue; }
        if (skate1) normalise_skate1(m, comp);
        // Skate 1's hair colours are separate materials (blonde, light brown, brown, black: the same cut); Skate 3 colours a hair with the
        // Hair screen's colour row (a grey map tinted). The first, the blonde, is kept: its map is made grey and tinted (cas_live_skater.hpp)
        if (skate1 && m.slot == "Hair")
            for (auto& lod : m.lods)
                for (auto& inst : lod.instances)
                    if (inst.size() > 1) inst.resize(1);
        // a bare torso (Skate 1's male_full_torso; Skate 2's skinned bare tops: PartDb::add_foreign_parts) is body, never a top in a
        // list: it is merged for the body base only
        if (m.lod0_arena == 0) continue;
        m.asset_id = foreign_model_id(source, original);
        if (into.models.contains(m.asset_id) || std::any_of(pending.begin(), pending.end(), [&](const Pending& p) { return p.model.asset_id == m.asset_id; })) { ++st.colliding; continue; }
        if (taken && taken(lower(cas_model_path(m)))) { ++st.no_file; continue; }
        for (const auto& lod : m.lods)
            for (const auto& inst : lod.instances)
                for (const auto& v : inst) wanted_materials.insert(v.first);
        pending.push_back({std::move(m), body});
    }
    // the materials those models name: each one whose id and texture files are free
    std::unordered_set<std::uint64_t> dropped;
    for (const auto id : wanted_materials) {
        const auto found = from.materials.find(id);
        if (found == from.materials.end()) { dropped.insert(id); continue; }
        bool free_files = !into.materials.contains(id);
        for (const auto& [channel, texture] : found->second.textures)
            if (taken && taken(lower(texture_path(texture)))) free_files = false;
        if (!free_files) { dropped.insert(id); ++st.colliding; continue; }
        auto material = std::move(found->second);
        if (skate1) normalise_skate1(material);
        into.materials.emplace(id, std::move(material));
        ++st.materials;
    }
    for (auto& p : pending) {
        auto& m = p.model;
        for (auto& lod : m.lods)
            for (auto& inst : lod.instances) std::erase_if(inst, [&](const auto& v) { return dropped.contains(v.first); });
        m.material_loops.clear();
        for (const auto& lod : m.lods)
            if (lod.index == 0)
                for (const auto& inst : lod.instances) {
                    auto& loop = m.material_loops.emplace_back();
                    for (const auto& v : inst) loop.push_back(v.first);
                }
        const bool any = std::any_of(m.lods.begin(), m.lods.end(), [](const CasDbModel::Lod& l) {
            return l.index == 0 && std::any_of(l.instances.begin(), l.instances.end(), [](const auto& i) { return !i.empty(); });
        });
        if (!any) continue;
        if (skate1) pair_skate1_twins(into, m);
        const auto id = m.asset_id;
        into.model_order.push_back(id);
        into.models.emplace(id, std::move(m));
        merged.push_back(id);
        ++st.models;
        if (p.body) ++st.body;
    }
    return merged;
}

// ------------------------------------------------------------------ names
std::string foreign_item_name(std::string_view model, std::string_view variant) {
    std::string text(variant.empty() ? model : variant);
    for (const char* suffix : {"_material", "_mat", "_tga"}) {
        const std::string s(suffix);
        if (text.size() > s.size() && lower(text).ends_with(s)) { text.resize(text.size() - s.size()); break; }
    }
    std::string out;
    bool word_start = true;
    for (const char c : text) {
        if (c == '_' || c == ' ') { if (!out.empty() && out.back() != ' ') out += ' '; word_start = true; continue; }
        out += static_cast<char>(word_start ? std::toupper(static_cast<unsigned char>(c)) : c);
        word_start = false;
    }
    return out.empty() ? "Item" : out;
}

// ------------------------------------------------------------------ opening
std::vector<ForeignCas> open_foreign_cas(CasDb& into, const std::function<bool(const std::string&)>& taken_by_skate3, const ForeignCasPaths& paths) {
    std::vector<ForeignCas> out;
    const auto taken = [&](const std::string& path) {
        if (taken_by_skate3 && taken_by_skate3(path)) return true;
        return std::any_of(out.begin(), out.end(), [&](const ForeignCas& f) { return f.big && f.big->contains(path); });
    };
    const auto open = [&](CosmeticSource source, const char* game, const std::optional<std::filesystem::path>& data, std::string_view xml_name,
                          const char* thumbnails) {
        if (!data) return;
        const auto began = std::chrono::steady_clock::now();
        try {
            ForeignCas f;
            f.source = source;
            f.game = game;
            f.path = *data / "content" / "createacharacter.big";
            f.big = std::make_shared<const Skate2Big>(f.path);
            const auto xml = f.big->read("data/content/recipe/createacharacter/" + std::string(xml_name));
            if (!xml) throw std::runtime_error(std::string("no ") + std::string(xml_name) + " in " + f.path.string());
            auto parsed = parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml->data()), xml->size()));
            ForeignMergeStats stats;
            f.models = merge_foreign_cas(into, std::move(parsed), source, taken, &stats);
            if (thumbnails) {
                std::error_code ec;
                const auto fe = *data / "fe" / thumbnails;
                if (skate3::io::is_regular_file(fe, ec)) try { f.thumbnails = std::make_shared<const Skate2Big>(fe); } catch (const std::exception&) {}
            }
            const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
            char line[640];
            std::snprintf(line, sizeof line, "%s from %s: %zu models (%zu of them body skins for the body base), %zu materials offered (%zu models of other slots left out, %zu files Skate 3 holds, %zu ids Skate 3 holds), %s, %.0f ms",
                          game, f.path.string().c_str(), stats.models, stats.body, stats.materials, stats.other_slot, stats.no_file, stats.colliding,
                          f.thumbnails ? "with its thumbnails" : "no thumbnails", ms);
            f.summary = line;
            std::cout << "FOREIGN_CAS " << f.summary << '\n';
            if (!f.models.empty()) out.push_back(std::move(f));
        } catch (const std::exception& e) {
            std::cout << "FOREIGN_CAS " << game << " left out: " << e.what() << '\n';
        }
    };
    {
        std::optional<std::filesystem::path> data;
        if (!paths.skate2_data.empty()) data = paths.skate2_data;
        else data = find_skate2_data();
        if (data) {
            std::error_code ec;
            if (!skate3::io::is_regular_file(*data / "content" / "createacharacter.big", ec)) data.reset();
        }
        open(CosmeticSource::skate2, "Skate 2", data, "cas_db_000.xml", "cas.big");
    }
    {
        std::optional<std::filesystem::path> data;
        if (!paths.skate1_data.empty()) data = resolve_skate1_data(paths.skate1_data);
        else data = find_skate1_data();
        if (data) {
            std::error_code ec;
            if (!skate3::io::is_regular_file(*data / "content" / "createacharacter.big", ec)) data.reset();
        }
        open(CosmeticSource::skate1, "Skate 1", data, "big_cac.xml", nullptr);
    }
    return out;
}

// ------------------------------------------------------------------ marquee items
namespace {

// The character a recipe is, in words ("eric_koston_prop" -> "Eric Koston", "ai_skater_03" -> "Skater 03", "cuz_can" -> "Cuz")
std::string marquee_character(std::string recipe) {
    if (recipe.ends_with("_prop")) recipe.resize(recipe.size() - 5);
    static const std::unordered_map<std::string, std::string> special{
        {"cuz_can", "Cuz"}, {"deerman_of_darkwoods", "Deerman"}, {"tutorial_male", "Tutorial"}};
    if (const auto s = special.find(recipe); s != special.end()) return s->second;
    if (recipe.starts_with("ai_skater_")) return "Skater " + recipe.substr(10);
    std::string out;
    bool start = true;
    for (const char c : recipe) {
        if (c == '_') { if (!out.empty() && out.back() != ' ') out += ' '; start = true; continue; }
        out += static_cast<char>(start ? std::toupper(static_cast<unsigned char>(c)) : c);
        start = false;
    }
    return out;
}

// A part's own words: the character's name and "mesh" / "prop" / "model" left out, run-together words split
std::string marquee_part_words(std::string_view recipe, std::string part) {
    part = lower(part);
    std::string base(recipe);
    if (base.ends_with("_prop")) base.resize(base.size() - 5);
    if (!base.empty() && part.starts_with(base + "_")) part.erase(0, base.size() + 1);
    static const std::unordered_map<std::string, std::string> words{
        {"popcan", "pop can"}, {"coffeecup", "coffee cup"}, {"waterbottle", "water bottle"}, {"cellphone", "cell phone"}, {"bull_horn", "bullhorn"},
        {"camera_dslr", "dslr camera"}, {"marqueepen", "pen"}, {"bag_mike", "backpack"}, {"piercing_sammy", "piercing"},
        {"bolt_cutter", "bolt cutter"}, {"new_era_hat", "new era hat"}, {"new_era", "new era hat"}, {"terry_kennedy_pendant", "pendant"},
        {"balaclarva", "balaclava"}}; // (the Deerman's, misspelt in marquee.big)
    for (const char* suffix : {"_mesh", "_prop", "_model"})
        if (part.size() > std::string_view(suffix).size() && part.ends_with(suffix)) part.resize(part.size() - std::string_view(suffix).size());
    if (const auto w = words.find(part); w != words.end()) part = w->second;
    std::string out;
    bool start = true;
    for (const char c : part) {
        if (c == '_' || c == ' ') { if (!out.empty() && out.back() != ' ') out += ' '; start = true; continue; }
        out += static_cast<char>(start ? std::toupper(static_cast<unsigned char>(c)) : c);
        start = false;
    }
    if (out == "Dslr Camera") out = "DSLR Camera";
    return out;
}

// The bind-pose top (highest y) of a part's points
float part_top(const CasPartGeometry& g) {
    float top = -1e9f;
    for (const auto& v : g.model.vertices) top = std::max(top, v.position[1]);
    return top;
}

std::string marquee_top_type(std::string_view model_name, std::string_view arms) {
    const auto n = lower(model_name);
    if (n.find("hood") != std::string::npos) return "hoody";
    if (n.find("jacket") != std::string::npos) return "jacket";
    if (n.find("sweater") != std::string::npos) return "sweater";
    if (n.find("polo") != std::string::npos || n.find("button") != std::string::npos) return "buttonshirt";
    return arms == "wrist" ? "ls_tshirt" : "tshirt";
}

} // namespace

std::string marquee_item_name(std::string_view model_name) {
    const auto at = model_name.find("__");
    if (at == std::string_view::npos) return foreign_item_name(model_name, {});
    const std::string recipe(model_name.substr(0, at));
    const auto words = marquee_part_words(recipe, std::string(model_name.substr(at + 2)));
    const auto who = marquee_character(recipe);
    return who.empty() ? words : who + " " + words;
}

std::optional<ForeignCas> open_marquee_cas(CasDb& into, const std::filesystem::path& marquee_big,
                                           const std::function<std::optional<std::vector<std::uint8_t>>(const std::string&)>& read_skate3) {
    const auto began = std::chrono::steady_clock::now();
    std::error_code ec;
    if (marquee_big.empty() || !skate3::io::is_regular_file(marquee_big, ec)) {
        std::cout << "MARQUEE_CAS no " << marquee_big.string() << ": no marquee items\n";
        return std::nullopt;
    }
    try {
        ForeignCas f;
        f.source = CosmeticSource::marquee;
        f.game = "Marquee";
        f.path = marquee_big;
        f.archive = std::make_shared<const BigArchive>(marquee_big);
        const auto& big = *f.archive;
        // Skate 3's own arm and leg cuts, by gender: the top of each (an arm cut starts lower the more sleeve it is worn under; a leg cut the
        // higher the shorter the pants)
        struct Cut { std::string gender, type; float top; };
        std::vector<Cut> arm_cuts, leg_cuts;
        for (const auto id : into.model_order) {
            const auto& m = into.models.at(id);
            if (foreign_model_source(id) != CosmeticSource::skate3 || (m.slot != "Arm" && m.slot != "Leg")) continue;
            const auto gender = m.attribute("Gender");
            const auto type = m.attribute(m.slot == "Arm" ? "ArmModelType" : "LegModelType");
            if (gender.empty() || type.empty() || type == "shoulder with tummy" || type == "legs_tight") continue;
            auto& cuts = m.slot == "Arm" ? arm_cuts : leg_cuts;
            if (std::any_of(cuts.begin(), cuts.end(), [&](const Cut& c) { return c.gender == gender && c.type == type; })) continue;
            try {
                if (const auto bytes = read_skate3 ? read_skate3(lower(cas_model_path(m))) : std::nullopt)
                    cuts.push_back({gender, type, part_top(read_cas_part_geometry(*bytes, m.slot, false))});
            } catch (const std::exception&) {}
        }
        const auto nearest = [](const std::vector<Cut>& cuts, const std::string& gender, float top) {
            const Cut* best = nullptr;
            for (const auto& c : cuts)
                if (c.gender == gender && (!best || std::abs(c.top - top) < std::abs(best->top - top))) best = &c;
            return best ? best->type : std::string();
        };
        // the recipes, by name (a character's own before its "_prop" twin, which repeats his clothes)
        const std::string prefix = "data/content/recipe/marquee/";
        std::vector<std::pair<std::string, const BigEntry*>> recipes;
        for (const auto& e : big.entries()) {
            const auto path = lower(e.path);
            if (!path.starts_with(prefix) || !path.ends_with(".xml")) continue;
            const auto name = path.substr(prefix.size(), path.size() - prefix.size() - 4);
            if (name.find('/') != std::string::npos) continue;
            // the scene props (z_tally_board, z_podium, z_pen ...), the skeleton character and a guard are not wardrobe. z_legend neither: it is
            // Isaac Clarke, the Dead Space cheat character (cheat_codes.cpp kDeadSpaceToo); its "backpack" (InnerTorso) is his suit's spine
            // and its "backpack1" (Accessory) a flat teal quad over the face (foreign_cosmetics_tests INFO MARQUEE PIECE; pictured
            // 2026-12-02). The wearable backpack is Mike's ("bag_mike").
            if (name.starts_with("z_") || name.starts_with("dem_bones") || name.starts_with("security_")) continue;
            recipes.emplace_back(name, &e);
        }
        std::sort(recipes.begin(), recipes.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        std::set<std::string> seen; // slot + diffuse texture: an item met before
        std::size_t parts = 0, same = 0, stock = 0, characters = 0;
        for (const auto& [name, entry] : recipes) {
            CasDb db;
            try {
                const auto xml = big.read(*entry);
                db = parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml.data()), xml.size()));
            } catch (const std::exception& e) {
                std::cout << "MARQUEE_CAS " << name << " not read: " << e.what() << '\n';
                continue;
            }
            const auto file_of = [&](const CasDbModel& m) {
                char hex[24];
                std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(m.lod0_arena));
                return "data/content/marquee/model/" + name + "/" + m.slot + "/" + hex + ".rx2";
            };
            // the character: a woman when its body parts say so; the cut of its own arms and legs
            bool female = false;
            std::string arms, legs;
            for (const auto& [id, m] : db.models)
                if ((m.slot == "Arm" || m.slot == "Leg" || m.slot == "Rostral") && lower(m.name).find("female") != std::string::npos) female = true;
            const std::string gender = female ? "female" : "male";
            for (const auto id : db.model_order) {
                const auto& m = db.models.at(id);
                if ((m.slot != "Arm" && m.slot != "Leg") || !m.lod0_arena) continue;
                const auto* file = big.find(file_of(m));
                if (!file) continue;
                try {
                    const float top = part_top(read_cas_part_geometry(big.read(*file), m.slot, false));
                    if (m.slot == "Arm") arms = nearest(arm_cuts, gender, top);
                    else legs = nearest(leg_cuts, gender, top);
                } catch (const std::exception&) {}
            }
            if (arms.empty()) arms = "bicept";
            // its own head (the first Rostral part): its hats and hair were made over it (cas_live_skater moves them onto the skater's head)
            std::string head_file;
            for (const auto id : db.model_order)
                if (const auto& m = db.models.at(id); m.slot == "Rostral" && m.lod0_arena && big.find(file_of(m))) { head_file = file_of(m); break; }
            if (!female) { // Skate 3's men's shorts name "knee" / "thigh" (its "... down" legs are the women's)
                if (legs == "knee down") legs = "knee";
                else if (legs == "thigh down" || legs == "mid_thigh_down") legs = "thigh";
            }
            bool any = false;
            for (const auto original : db.model_order) {
                auto found = db.models.find(original);
                if (found == db.models.end() || !found->second.lod0_arena) continue;
                CasDbModel m = found->second;
                const std::string comp = m.slot, part = lower(m.name);
                std::string slot;
                // (user, 2026-12-07: "deer man of the dark woods hair crashes/softlocks the game i suspect its cause its actually a mask so move
                // it to props") a mask in a character's Hair component (the Deerman's "balaclarva", the deer head) is worn over the head, not
                // a haircut: a prop, fitted onto the skater's head as hats are (MarqueeHead below); the skater keeps their own hair
                const bool mask = comp == "Hair" && (part.find("balac") != std::string::npos || part.find("mask") != std::string::npos);
                if (mask) slot = "Equipment";
                else if (comp == "Torso" || comp == "OuterTorso") slot = "OuterTorso";
                else if (comp == "Pants" || comp == "Feet" || comp == "Hat" || comp == "Hair" || comp == "Glasses" || comp == "WristItem" ||
                         comp == "SkateBoard")
                    slot = comp;
                else if (comp == "Jewellery") slot = "Accessory"; // its rings are Skate 3's rings
                else if (comp == "Accessory") slot = part.find("pendant") != std::string::npos ? "Jewellery" : "Equipment";
                else if (comp == "Equipment") slot = "Equipment";
                if (slot.empty()) continue;
                if (!big.find(file_of(m))) continue;
                // the part's LOD 0 materials: one Skate 3's part data has is that item (left out); the first diffuse names the item
                const auto lod0 = std::find_if(m.lods.begin(), m.lods.end(), [](const CasDbModel::Lod& l) { return l.index == 0; });
                if (lod0 == m.lods.end()) continue;
                std::vector<std::uint64_t> materials;
                for (const auto& inst : lod0->instances) for (const auto& v : inst) materials.push_back(v.first);
                if (materials.empty()) continue;
                if (std::any_of(materials.begin(), materials.end(), [&](std::uint64_t id) { return into.materials.contains(id) && !seen.contains("material " + std::to_string(id)); })) {
                    ++stock;
                    continue;
                }
                std::string key = slot + " " + part;
                if (const auto mat = db.materials.find(materials.front()); mat != db.materials.end())
                    for (const auto& [channel, tex] : mat->second.textures)
                        if (channel == "diffuse") { key = slot + " " + std::to_string(tex); break; }
                if (!seen.insert(key).second) { ++same; continue; }
                m.asset_id = foreign_model_id(CosmeticSource::marquee, original);
                if (into.models.contains(m.asset_id)) { ++same; continue; }
                m.path_dir = "data/content/marquee/model/" + name + "/" + comp;
                m.slot = slot;
                m.name = name + "__" + part; // unique (its picture's name), marquee_item_name its words
                auto& a = m.attributes;
                a["Marquee"] = name;
                a["MarqueeGender"] = gender;
                if ((slot == "Hat" || slot == "Hair" || mask) && !head_file.empty()) a["MarqueeHead"] = head_file;
                if (slot == "OuterTorso") {
                    a["Gender"] = gender;
                    a["ArmModelRequired"] = arms;
                    a["TopType"] = marquee_top_type(part, arms);
                } else if (slot == "Pants") {
                    a["Gender"] = gender;
                    if (!legs.empty()) a["LegModelRequired"] = legs;
                } else if (slot == "Feet" || slot == "SkateBoard") a["Gender"] = female ? "female" : "unisex";
                else if (slot == "Hat") {
                    a["Gender"] = gender;
                    a["RequiresHairModelType"] = part.find("headband") != std::string::npos ? "full" : "hat";
                    if (part.find("new_era") != std::string::npos) a["HatType"] = "new era";
                } else if (slot == "Hair") {
                    a["Gender"] = gender;
                    a["HairModelType"] = "full";
                    a["HairStyle"] = name; // its own style (a hat over it finds no hat cut of it: no hair under the hat)
                } else a["Gender"] = ""; // props, rings, the pendant, glasses, wrist items: anyone (cas_live_skater moves a man's onto a woman)
                for (const auto id : materials) {
                    if (into.materials.contains(id)) continue;
                    if (const auto mat = db.materials.find(id); mat != db.materials.end()) {
                        auto material = mat->second;
                        material.attributes["ManufacturerID"] = "no_brand";
                        into.materials.emplace(id, std::move(material));
                        seen.insert("material " + std::to_string(id));
                    }
                }
                m.material_loops.clear();
                for (const auto& inst : lod0->instances) {
                    auto& loop = m.material_loops.emplace_back();
                    for (const auto& v : inst) loop.push_back(v.first);
                }
                const auto id = m.asset_id;
                into.model_order.push_back(id);
                into.models.emplace(id, std::move(m));
                f.models.push_back(id);
                ++parts;
                any = true;
            }
            characters += any ? 1 : 0;
        }
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        char line[512];
        std::snprintf(line, sizeof line, "Marquee from %s: %zu items of %zu characters (%zu repeats and %zu stock items left out; arm cuts %zu, leg cuts %zu measured), %.0f ms",
                      marquee_big.string().c_str(), parts, characters, same, stock, arm_cuts.size(), leg_cuts.size(), ms);
        f.summary = line;
        std::cout << "MARQUEE_CAS " << f.summary << '\n';
        if (f.models.empty()) return std::nullopt;
        return f;
    } catch (const std::exception& e) {
        std::cout << "MARQUEE_CAS left out: " << e.what() << '\n';
        return std::nullopt;
    }
}

// ------------------------------------------------------------------ thumbnails
bool is_foreign_thumbnail(std::string_view key) { return key.starts_with("skate2/") || key.starts_with("skate1/") || key.starts_with("marquee/"); }

namespace {

// `source` fitted into a width x height square: area-averaged, centred, the rest transparent; `opaque`: the source's alpha ignored (a
// diffuse map's alpha is gloss).
SkateTexture fit_square(const SkateTexture& source, std::uint32_t width, std::uint32_t height, bool opaque) {
    SkateTexture out;
    out.name = source.name;
    out.width = width;
    out.height = height;
    out.rgba.assign(std::size_t(width) * height * 4, 0);
    if (!source.width || !source.height || source.rgba.size() < std::size_t(source.width) * source.height * 4) return out;
    const double fit = std::min(double(width) / source.width, double(height) / source.height);
    const auto fw = std::clamp(static_cast<std::uint32_t>(source.width * fit + .5), 1u, width);
    const auto fh = std::clamp(static_cast<std::uint32_t>(source.height * fit + .5), 1u, height);
    const auto left = (width - fw) / 2, top = (height - fh) / 2;
    for (std::uint32_t y = 0; y < fh; ++y)
        for (std::uint32_t x = 0; x < fw; ++x) {
            const auto x0 = x * source.width / fw, x1 = std::max(x0 + 1, (x + 1) * source.width / fw);
            const auto y0 = y * source.height / fh, y1 = std::max(y0 + 1, (y + 1) * source.height / fh);
            double sum[4] = {0, 0, 0, 0};
            std::size_t n = 0;
            for (auto sy = y0; sy < y1 && sy < source.height; ++sy)
                for (auto sx = x0; sx < x1 && sx < source.width; ++sx) {
                    const auto* p = &source.rgba[(std::size_t(sy) * source.width + sx) * 4];
                    const double a = opaque ? 255.0 : p[3];
                    sum[0] += p[0] * a; sum[1] += p[1] * a; sum[2] += p[2] * a; sum[3] += a;
                    ++n;
                }
            auto* o = &out.rgba[(std::size_t(top + y) * width + left + x) * 4];
            if (sum[3] > 0) for (int k = 0; k < 3; ++k) o[k] = static_cast<std::uint8_t>(std::clamp(sum[k] / sum[3] + .5, 0.0, 255.0));
            o[3] = static_cast<std::uint8_t>(n ? std::clamp(sum[3] / double(n) + .5, 0.0, 255.0) : 0.0);
        }
    return out;
}

} // namespace

// ------------------------------------------------------------------ Skate 1's parts on Skate 3's skater
void fit_skate1_headwear(CasPartGeometry& geometry) {
    // stretched up from the brow (y 1.60), not lifted: the top meets Skate 3's (1.744 -> 1.758) and the hairline stays where Skate 1
    // put it (a lift took the front edge up 1.4 cm and bared Skate 3's painted hairline shadow on the forehead as a grey band)
    constexpr float brow = 1.60f, stretch = (1.758f - brow) / (1.744f - brow);
    for (auto& v : geometry.model.vertices) {
        v.position[0] *= 1.09f; // the crown's width: Skate 3 0.168, Skate 1 0.154
        if (v.position[1] > brow) v.position[1] = brow + (v.position[1] - brow) * stretch;
    }
}
void fit_headwear_to_skate1(CasPartGeometry& geometry) {
    constexpr float brow = 1.60f, stretch = (1.758f - brow) / (1.744f - brow);
    for (auto& v : geometry.model.vertices) {
        v.position[0] /= 1.09f;
        if (v.position[1] > brow) v.position[1] = brow + (v.position[1] - brow) / stretch;
    }
    for (auto& t : geometry.morphs) // a target's offsets shrink with the shape
        for (auto& d : t.position) d[0] /= 1.09f;
}

namespace {
using V3 = std::array<float, 3>;
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 add(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 mul(const V3& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
// the closest point of triangle abc to p (Ericson, Real-Time Collision Detection 5.1.5)
V3 closest_on_triangle(const V3& p, const V3& a, const V3& b, const V3& c) {
    const V3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.f && d2 <= 0.f) return a;
    const V3 bp = sub(p, b);
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.f && d4 <= d3) return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.f && d1 >= 0.f && d3 <= 0.f) return add(a, mul(ab, d1 / (d1 - d3)));
    const V3 cp = sub(p, c);
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.f && d5 <= d6) return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f) return add(a, mul(ac, d2 / (d2 - d6)));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.f && (d4 - d3) >= 0.f && (d5 - d6) >= 0.f) return add(b, mul(sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
    const float denom = 1.f / (va + vb + vc);
    return add(a, add(mul(ab, vb * denom), mul(ac, vc * denom)));
}
} // namespace

namespace {
// Points welded by position (0.1 mm): a seam's copies are one point.
struct Welded {
    std::vector<std::uint32_t> group_of; // vertex -> point
    std::vector<V3> at;                  // point positions
};
Welded weld(const std::vector<V3>& positions) {
    Welded w;
    w.group_of.resize(positions.size());
    std::unordered_map<std::uint64_t, std::uint32_t> cells;
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const auto quant = [](float f) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(f * 10000.f)) & 0x1FFFFF); };
        const auto& p = positions[i];
        const std::uint64_t key = quant(p[0]) | quant(p[1]) << 21 | quant(p[2]) << 42;
        const auto [it, added] = cells.emplace(key, static_cast<std::uint32_t>(w.at.size()));
        if (added) w.at.push_back(p);
        w.group_of[i] = it->second;
    }
    return w;
}
std::vector<V3> positions_of(const CasPartGeometry& g) {
    std::vector<V3> out;
    out.reserve(g.model.vertices.size());
    for (const auto& v : g.model.vertices) out.push_back({v.position[0], v.position[1], v.position[2]});
    return out;
}
// `open`: which of its edges (bit 0 ab, 1 bc, 2 ca) no other triangle shares (the rim of an open sheet: an undershirt's front panel, an
// arm's top); `rim_corner`: which of its corners (bit 0 a, 1 b, 2 c) lie on such an edge (of any triangle)
struct BodyTri { V3 a, b, c, n, lo, hi; std::uint32_t piece = 0; std::uint8_t open = 0, rim_corner = 0; };
// Whether `spot` (a point of t) lies on the rim: one of its open edges, or a corner on one. When a point's nearest spot of a piece of the
// body is on its rim, the point is past the edge of that sheet, not over it, and the half-space of the rim's triangle says nothing about
// it (user 2026-12-01: "why are her shoulders pointy": Skate 3's female undershirt is a front panel at the shoulder, so every point of a
// top behind its top rim, within reach, read as inside it and the top of the shoulder rose 1-1.5 cm)
bool on_open_edge(const BodyTri& t, const V3& spot) {
    if (!t.open && !t.rim_corner) return false;
    const V3 e0 = sub(t.b, t.a), e1 = sub(t.c, t.a), e2 = sub(spot, t.a);
    const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
    if (den == 0.f) return false;
    const float wb = (d11 * d20 - d01 * d21) / den, wc = (d00 * d21 - d01 * d20) / den, wa = 1.f - wb - wc;
    constexpr float eps = 1e-4f;
    if (((t.open & 1) && wc < eps) || ((t.open & 2) && wa < eps) || ((t.open & 4) && wb < eps)) return true;
    return ((t.rim_corner & 1) && wa > 1.f - eps) || ((t.rim_corner & 2) && wb > 1.f - eps) || ((t.rim_corner & 4) && wc > 1.f - eps);
}
// The body's triangles with outward normals. The parts are wound consistently (TU3's character effects cull one winding,
// research/CULLING.md), so each connected piece (the torso, each arm, each leg) takes one sense for its whole winding: the one most of
// its area agrees is away from the piece's own vertical axis (the middle of its bounding box in x / z). (An earlier version turned each
// triangle away from the whole body's axis: an arm's inner side, which faces the torso, came out pointing inward.)
std::vector<BodyTri> body_triangles(const std::vector<V3>& positions, const std::vector<std::uint32_t>& indices, float reach) {
    const auto w = weld(positions);
    std::vector<std::uint32_t> root(w.at.size());
    for (std::uint32_t i = 0; i < root.size(); ++i) root[i] = i;
    const auto find = [&](std::uint32_t i) { while (root[i] != i) i = root[i] = root[root[i]]; return i; };
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        for (int k = 1; k < 3; ++k) {
            const auto a = find(w.group_of[indices[i]]), b = find(w.group_of[indices[i + k]]);
            if (a != b) root[a] = b;
        }
    struct Box { float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; float vote = 0.f; };
    std::unordered_map<std::uint32_t, Box> pieces;
    for (std::uint32_t g = 0; g < w.at.size(); ++g) {
        auto& b = pieces[find(g)];
        b.x0 = std::min(b.x0, w.at[g][0]); b.x1 = std::max(b.x1, w.at[g][0]);
        b.z0 = std::min(b.z0, w.at[g][2]); b.z1 = std::max(b.z1, w.at[g][2]);
    }
    // edges by welded ends: how many triangles use each (one: an open edge)
    std::unordered_map<std::uint64_t, int> edge_use;
    const auto edge_key = [&](std::size_t i, std::size_t j) {
        const std::uint64_t a = w.group_of[indices[i]], b = w.group_of[indices[j]];
        return std::min(a, b) << 32 | std::max(a, b);
    };
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        for (int k = 0; k < 3; ++k) ++edge_use[edge_key(i + k, i + (k + 1) % 3)];
    std::vector<char> on_rim(w.at.size(), 0);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        for (int k = 0; k < 3; ++k)
            if (edge_use[edge_key(i + k, i + (k + 1) % 3)] == 1) on_rim[w.group_of[indices[i + k]]] = on_rim[w.group_of[indices[i + (k + 1) % 3]]] = 1;
    std::vector<BodyTri> tris;
    std::vector<std::uint32_t> piece_of;
    tris.reserve(indices.size() / 3);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        BodyTri t{positions[indices[i]], positions[indices[i + 1]], positions[indices[i + 2]], {}, {}, {}};
        for (int k = 0; k < 3; ++k) {
            if (edge_use[edge_key(i + k, i + (k + 1) % 3)] == 1) t.open |= static_cast<std::uint8_t>(1u << k);
            if (on_rim[w.group_of[indices[i + k]]]) t.rim_corner |= static_cast<std::uint8_t>(1u << k);
        }
        const V3 n = cross(sub(t.b, t.a), sub(t.c, t.a));
        const float len = std::sqrt(dot(n, n));
        if (len < 1e-12f) continue;
        t.n = mul(n, 1.f / len);
        const auto piece = find(w.group_of[indices[i]]);
        auto& box = pieces[piece];
        const V3 mid = mul(add(add(t.a, t.b), t.c), 1.f / 3.f);
        box.vote += dot(n, V3{mid[0] - (box.x0 + box.x1) * .5f, 0.f, mid[2] - (box.z0 + box.z1) * .5f}); // area weighted
        for (int k = 0; k < 3; ++k) {
            t.lo[k] = std::min({t.a[k], t.b[k], t.c[k]}) - reach;
            t.hi[k] = std::max({t.a[k], t.b[k], t.c[k]}) + reach;
        }
        t.piece = piece;
        tris.push_back(t);
        piece_of.push_back(piece);
    }
    for (std::size_t t = 0; t < tris.size(); ++t)
        if (pieces[piece_of[t]].vote < 0.f) tris[t].n = mul(tris[t].n, -1.f);
    return tris;
}
// Where each vertex of a garment (`positions`, its triangles `indices`) goes to sit `margin` outside `body`, within `reach` of it. The
// garment moves smoothly (user 2026-12-01: "The jackets are not clean tf it's jagged": each point pushed along the body normal of its own
// nearest spot bent the surface, a jacket's pinstripes kinked): its points welded by position (a seam's copies move as one), each along
// the garment's own outward normal by what keeps it `margin` outside the body, that amount spread a little over the neighbours (never
// below what a point needs). `moved`: how many vertices moved.
std::vector<V3> pushed_outside(const std::vector<V3>& positions, const std::vector<std::uint32_t>& indices, const std::vector<BodyTri>& body,
                               float margin, float reach, std::size_t* moved = nullptr) {
    std::vector<V3> out = positions;
    if (moved) *moved = 0;
    if (body.empty() || positions.empty()) return out;
    const auto w = weld(positions);
    const auto& at = w.at;
    const std::size_t groups = at.size();
    std::vector<V3> normal(groups, V3{0.f, 0.f, 0.f});
    std::vector<std::vector<std::uint32_t>> next(groups);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        const std::uint32_t g[3] = {w.group_of[indices[i]], w.group_of[indices[i + 1]], w.group_of[indices[i + 2]]};
        const V3 n = cross(sub(at[g[1]], at[g[0]]), sub(at[g[2]], at[g[0]])); // area weighted, by winding
        for (int k = 0; k < 3; ++k) {
            normal[g[k]] = add(normal[g[k]], n);
            next[g[k]].push_back(g[(k + 1) % 3]);
            next[g[k]].push_back(g[(k + 2) % 3]);
        }
    }
    for (auto& n : normal) {
        const float len = std::sqrt(dot(n, n));
        if (len > 1e-12f) n = mul(n, 1.f / len);
    }
    // each point's nearest spot of each piece of the body (the torso, each arm, the jeans), within reach; a piece whose nearest spot is on
    // its rim (an open edge) does not count: the point is past the edge of that sheet (on_open_edge)
    struct Near { std::uint32_t piece; float dd; const BodyTri* tri; V3 spot; bool rim; };
    std::vector<std::vector<Near>> near_of(groups);
    for (std::size_t g = 0; g < groups; ++g) {
        const V3& p = at[g];
        auto& list = near_of[g];
        for (const auto& t : body) {
            if (p[0] < t.lo[0] || p[0] > t.hi[0] || p[1] < t.lo[1] || p[1] > t.hi[1] || p[2] < t.lo[2] || p[2] > t.hi[2]) continue;
            const V3 c = closest_on_triangle(p, t.a, t.b, t.c);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd >= reach * reach) continue;
            auto e = std::find_if(list.begin(), list.end(), [&](const Near& x) { return x.piece == t.piece; });
            if (e == list.end()) list.push_back({t.piece, dd, &t, c, on_open_edge(t, c)});
            else if (dd < e->dd) *e = {t.piece, dd, &t, c, on_open_edge(t, c)};
        }
        std::erase_if(list, [](const Near& x) { return x.rim; });
    }
    // the garment's winding sense: the one most of its points near the body agree faces the same way as the body there (its nearest piece)
    float facing = 0.f;
    for (std::size_t g = 0; g < groups; ++g)
        if (!near_of[g].empty()) {
            const auto e = std::min_element(near_of[g].begin(), near_of[g].end(), [](const Near& x, const Near& y) { return x.dd < y.dd; });
            facing += dot(normal[g], e->tri->n);
        }
    if (facing < 0.f) for (auto& n : normal) n = mul(n, -1.f);
    // what each point needs along its own normal: the most any piece asks (user 2026-12-01: "clipping on the arms": a sleeve point by the
    // armpit had the torso as its nearest piece and sat outside it, while inside the arm, whose top then showed through the sleeve)
    std::vector<float> need(groups, 0.f);
    for (std::size_t g = 0; g < groups; ++g)
        for (const auto& e : near_of[g]) {
            const float outside = dot(sub(at[g], e.spot), e.tri->n);
            if (outside >= margin) continue;
            // a face of the garment that looks away from the body (a collar's inside, a hem's turn-up) is not pushed: pushed along its own
            // normal it went the wrong way (a jacket's stand-up collar rolled out into a thick turtleneck)
            const float facing_body = dot(normal[g], e.tri->n);
            if (facing_body < 0.3f) continue;
            need[g] = std::max(need[g], std::min((margin - outside) / facing_body, 0.02f));
        }
    // spread: a short diffusion that never goes below a point's need and fades within a few rings (user 2026-12-01: "the shapekeys expand
    // thing ... looks goofy": a long, slow spread swelled whole panels, and the garment ballooned)
    std::vector<float> amount = need, round(groups);
    const auto spread = [&] {
        amount = need;
        for (int r = 0; r < 6; ++r) {
            for (std::size_t g = 0; g < groups; ++g) {
                float sum = 0.f;
                for (const auto n : next[g]) sum += amount[n];
                const float mean = next[g].empty() ? amount[g] : sum / static_cast<float>(next[g].size());
                round[g] = std::max(need[g], .45f * amount[g] + .4f * mean);
            }
            amount.swap(round);
        }
    };
    spread();
    // From the body's side (user 2026-12-01: "clipping on the arms", a sliver of arm at the back of a Skate 1 sleeve's hem): a body point
    // that lies under a face of the garment (its closest point inside that face, not on an edge: the forearm below a sleeve's hem or the neck
    // above a collar is not under it) but less than `margin` inside it, between the garment's points where the point-by-point push cannot
    // see it, moves that face's corners out by the shortfall; twice, the spread again after each.
    std::vector<std::pair<V3, V3>> body_points; // position, outward normal (welded corners of the body's faces)
    {
        std::unordered_map<std::uint64_t, std::size_t> seen;
        const auto quant = [](float f) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(f * 10000.f)) & 0x1FFFFF); };
        for (const auto& t : body)
            for (const V3* c : {&t.a, &t.b, &t.c}) {
                const std::uint64_t key = quant((*c)[0]) | quant((*c)[1]) << 21 | quant((*c)[2]) << 42;
                const auto [it, added] = seen.emplace(key, body_points.size());
                if (added) body_points.push_back({*c, t.n});
                else body_points[it->second].second = add(body_points[it->second].second, t.n);
            }
        for (auto& [p, n] : body_points) {
            const float len = std::sqrt(dot(n, n));
            if (len > 1e-12f) n = mul(n, 1.f / len);
        }
    }
    const float sense = facing < 0.f ? -1.f : 1.f; // the garment's faces' outward sense (its winding, as its points' normals above)
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<V3> now(groups);
        for (std::size_t g = 0; g < groups; ++g) now[g] = add(at[g], mul(normal[g], amount[g]));
        struct Face { std::uint32_t g[3]; V3 n, lo, hi; };
        std::vector<Face> faces;
        faces.reserve(indices.size() / 3);
        for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
            Face f{{w.group_of[indices[i]], w.group_of[indices[i + 1]], w.group_of[indices[i + 2]]}, {}, {}, {}};
            const V3 n = cross(sub(now[f.g[1]], now[f.g[0]]), sub(now[f.g[2]], now[f.g[0]]));
            const float len = std::sqrt(dot(n, n));
            if (len < 1e-12f) continue;
            f.n = mul(n, sense / len);
            for (int k = 0; k < 3; ++k) {
                f.lo[k] = std::min({now[f.g[0]][k], now[f.g[1]][k], now[f.g[2]][k]}) - reach;
                f.hi[k] = std::max({now[f.g[0]][k], now[f.g[1]][k], now[f.g[2]][k]}) + reach;
            }
            faces.push_back(f);
        }
        bool more = false;
        for (const auto& [bp, bn] : body_points) {
            float best = reach * reach;
            const Face* under = nullptr;
            V3 spot{};
            for (const auto& f : faces) {
                if (bp[0] < f.lo[0] || bp[0] > f.hi[0] || bp[1] < f.lo[1] || bp[1] > f.hi[1] || bp[2] < f.lo[2] || bp[2] > f.hi[2]) continue;
                const V3 c = closest_on_triangle(bp, now[f.g[0]], now[f.g[1]], now[f.g[2]]);
                const V3 d = sub(bp, c);
                const float dd = dot(d, d);
                if (dd < best) { best = dd; under = &f; spot = c; }
            }
            if (!under || dot(bn, under->n) < 0.3f) continue; // the body there faces another way (the face covers something else)
            // the closest spot inside the face, clear of its edges (barycentric, each corner's share at least 2 %)
            const V3 e0 = sub(now[under->g[1]], now[under->g[0]]), e1 = sub(now[under->g[2]], now[under->g[0]]), e2 = sub(spot, now[under->g[0]]);
            const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
            if (den == 0.f) continue;
            const float wb = (d11 * d20 - d01 * d21) / den, wc = (d00 * d21 - d01 * d20) / den, wa = 1.f - wb - wc;
            if (wa < .02f || wb < .02f || wc < .02f) continue;
            const float inside = -dot(sub(bp, spot), under->n); // how far the body point is inside the face (negative: out through it)
            if (inside >= margin) continue;
            const float short_by = std::min(margin - inside, 0.02f);
            for (const auto g : under->g)
                if (amount[g] + short_by > need[g]) { need[g] = std::min(amount[g] + short_by, 0.03f); more = true; }
        }
        if (!more) break;
        spread();
    }
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const auto g = w.group_of[i];
        if (amount[g] <= 1e-6f) continue;
        out[i] = add(at[g], mul(normal[g], amount[g]));
        if (moved) ++*moved;
    }
    return out;
}
bool fat_target(std::string_view name) { return name == "fat" || name.starts_with("fat_"); }
bool thin_target(std::string_view name) { return name == "thin" || name.starts_with("thin_"); }
// a part's body-shape offsets at Body Shape's fat (or thin) end: every fat_* (thin_*) target at full weight (cas_morph_weight)
std::vector<V3> shape_offsets(const CasPartGeometry& g, bool fat) {
    std::vector<V3> out(g.model.vertices.size(), V3{0.f, 0.f, 0.f});
    for (const auto& t : g.morphs)
        if ((fat ? fat_target(t.name) : thin_target(t.name)) && t.position.size() == out.size())
            for (std::size_t v = 0; v < out.size(); ++v)
                for (int k = 0; k < 3; ++k) out[v][k] += t.position[v][k];
    return out;
}
} // namespace

std::size_t push_outside(CasPartGeometry& top, const CasPartGeometry& body, float margin, float reach) {
    if (body.model.vertices.empty() || body.model.indices.size() < 3) return 0;
    const auto tris = body_triangles(positions_of(body), body.model.indices, reach);
    std::size_t moved = 0;
    const auto at = pushed_outside(positions_of(top), top.model.indices, tris, margin, reach, &moved);
    for (std::size_t i = 0; i < at.size(); ++i)
        for (int k = 0; k < 3; ++k) top.model.vertices[i].position[k] = at[i][k];
    return moved;
}

std::size_t drop_hidden_layers(CasPartGeometry& top, float hidden) {
    auto& v = top.model.vertices;
    auto& idx = top.model.indices;
    if (v.empty() || idx.size() < 6) return 0;
    // the pieces: triangles joined through shared corners, not welded by position: each island of the map (Gallant's tee is sewn to his
    // hoodie at the neck and hem, one piece by position, but its own island in the map)
    std::vector<std::uint32_t> weld(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) weld[i] = static_cast<std::uint32_t>(i);
    std::vector<std::uint32_t> parent(v.size());
    for (std::size_t i = 0; i < parent.size(); ++i) parent[i] = static_cast<std::uint32_t>(i);
    const auto find = [&](std::uint32_t x) {
        while (parent[x] != x) x = parent[x] = parent[parent[x]];
        return x;
    };
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        for (std::size_t c = 1; c < 3; ++c) {
            const auto a = find(weld[idx[t]]), b = find(weld[idx[t + c]]);
            if (a != b) parent[a] = b;
        }
    std::map<std::uint32_t, std::vector<std::size_t>> pieces; // root -> its triangles (first index)
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3) pieces[find(weld[idx[t]])].push_back(t);
    if (pieces.size() < 2) return 0;
    float mid_z = 0.f;
    for (const auto& p : v) mid_z += p.position[2];
    mid_z /= static_cast<float>(v.size());
    // Moller-Trumbore: does the ray from o along d meet triangle t within `reach`
    const auto meets = [&](const V3& o, const V3& d, std::size_t t, float reach) {
        const V3 a{v[idx[t]].position[0], v[idx[t]].position[1], v[idx[t]].position[2]};
        const V3 e1 = sub(V3{v[idx[t + 1]].position[0], v[idx[t + 1]].position[1], v[idx[t + 1]].position[2]}, a);
        const V3 e2 = sub(V3{v[idx[t + 2]].position[0], v[idx[t + 2]].position[1], v[idx[t + 2]].position[2]}, a);
        const auto pv = cross(d, e2);
        const float det = dot(e1, pv);
        if (std::abs(det) < 1e-12f) return false;
        const auto tv = sub(o, a);
        const float u = dot(tv, pv) / det;
        if (u < 0.f || u > 1.f) return false;
        const auto qv = cross(tv, e1);
        const float w = dot(d, qv) / det;
        if (w < 0.f || u + w > 1.f) return false;
        const float s = dot(e2, qv) / det;
        return s > 1e-4f && s < reach;
    };
    std::size_t dropped = 0;
    std::vector<bool> drop(idx.size() / 3, false);
    // the garment's lowest point, and how far out from the body's axis its main (largest) piece's hem is (its points' median in its
    // lowest 6 cm)
    const auto radius = [&](std::uint32_t i) { return std::hypot(v[i].position[0], v[i].position[2] - mid_z); };
    float bottom = 1e9f;
    for (const auto& p : v) bottom = std::min(bottom, p.position[1]);
    float hem = 0.f, main_low = 1e9f;
    {
        const auto main = std::max_element(pieces.begin(), pieces.end(), [](const auto& a, const auto& b) { return a.second.size() < b.second.size(); });
        for (const auto t : main->second)
            for (std::size_t c = 0; c < 3; ++c) main_low = std::min(main_low, v[idx[t + c]].position[1]);
        std::vector<float> r;
        for (const auto t : main->second)
            for (std::size_t c = 0; c < 3; ++c)
                if (v[idx[t + c]].position[1] < main_low + 0.06f) r.push_back(radius(idx[t + c]));
        if (!r.empty()) std::nth_element(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(r.size() / 2), r.end()), hem = r[r.size() / 2];
    }
    for (const auto& [root, tris] : pieces) {
        if (tris.size() < 40) continue; // (a button, a zip pull: left)
        std::vector<std::uint32_t> points;
        for (const auto t : tris)
            for (std::size_t c = 0; c < 3; ++c) points.push_back(idx[t + c]);
        std::sort(points.begin(), points.end());
        points.erase(std::unique(points.begin(), points.end()), points.end());
        std::size_t looked = 0, under = 0;
        float low = 1e9f, high = -1e9f;
        std::vector<float> seen; // the heights of the points not under another piece
        for (const auto i : points) low = std::min(low, v[i].position[1]), high = std::max(high, v[i].position[1]);
        for (std::size_t k = 0; k < points.size(); k += 2) {
            const auto& p = v[points[k]].position;
            V3 d{p[0], 0.f, p[2] - mid_z};
            const float len = std::sqrt(dot(d, d));
            if (len < 1e-4f) continue;
            d = mul(d, 1.f / len);
            ++looked;
            const V3 o{p[0], p[1], p[2]};
            bool covered = false;
            for (const auto& [other, others] : pieces) {
                if (other == root || covered) continue;
                for (const auto t : others)
                    if (meets(o, d, t, 0.08f)) { covered = true; break; }
            }
            under += covered ? 1 : 0;
            if (!covered) seen.push_back(p[1]);
        }
        // or a band of an under layer hanging out below the hem: at most 12 cm tall, at the garment's lowest edge and 1 cm or more below
        // the main piece's, inside its hem (Gallant's tee: a 9 cm band under his hoodie, 3 cm below it, two thirds of it in sight; a
        // tee's own folded hem ends level with it: Lizard King's raglan, taken, had specks of dark along its hem)
        std::vector<float> r;
        for (const auto i : points) r.push_back(radius(i));
        std::nth_element(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(r.size() / 2), r.end());
        const bool strip = hem > 0.f && high - low <= 0.12f && low <= bottom + 0.03f && low < main_low - 0.01f && r[r.size() / 2] <= hem * 1.02f &&
                           tris.size() * 4 < idx.size() / 3;
        if (char* debug = nullptr; _dupenv_s(&debug, nullptr, "SKATE3_LAYER_DEBUG") == 0 && debug && (std::free(debug), true))
            std::printf("LAYER piece of %zu triangles: %zu of %zu points under another piece, y %.2f..%.2f, shown at y %.2f..%.2f%s\n", tris.size(), under, looked,
                        low, high, seen.empty() ? 0.f : *std::min_element(seen.begin(), seen.end()), seen.empty() ? 0.f : *std::max_element(seen.begin(), seen.end()),
                        strip ? " (an under layer's band below the hem)" : "");
        // (a hidden piece at the hem is the inside of the hem's fold, not a layer: taken, the hem was see-through in specks, Lizard King's
        // raglan and a challenge skater's tee)
        const bool hidden_layer = static_cast<float>(under) >= hidden * static_cast<float>(looked) && low > bottom + 0.04f;
        if (looked && (hidden_layer || strip)) {
            for (const auto t : tris) drop[t / 3] = true;
            dropped += tris.size();
        }
    }
    if (!dropped) return 0;
    std::vector<std::uint32_t> kept;
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        if (!drop[t / 3]) kept.insert(kept.end(), idx.begin() + static_cast<std::ptrdiff_t>(t), idx.begin() + static_cast<std::ptrdiff_t>(t + 3));
    idx = std::move(kept);
    return dropped;
}

GarmentFit fit_garment_layered(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float bell) {
    auto fitted = top;
    const auto counts = fit_garment(fitted, body);
    auto& v = top.model.vertices;
    if (fitted.model.vertices.size() != v.size()) return counts;
    std::vector<std::pair<std::array<float, 3>, std::array<float, 3>>> moves; // (where, how far) of the points the fit moved
    for (std::size_t i = 0; i < v.size(); ++i) {
        const std::array<float, 3> d{fitted.model.vertices[i].position[0] - v[i].position[0], fitted.model.vertices[i].position[1] - v[i].position[1],
                                     fitted.model.vertices[i].position[2] - v[i].position[2]};
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 1e-8f) moves.push_back({{v[i].position[0], v[i].position[1], v[i].position[2]}, d});
    }
    const float floor = std::exp(-0.5f), spread = 2.f * bell * bell;
    float bottom = 1e9f; // (the hem's height)
    for (const auto& p : v) bottom = std::min(bottom, p.position[1]);
    std::vector<std::array<float, 3>> shift(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) {
        std::array<float, 3> sum{};
        float weight = 0.f;
        for (const auto& [at, d] : moves) {
            const float dx = v[i].position[0] - at[0], dy = v[i].position[1] - at[1], dz = v[i].position[2] - at[2];
            const float w = std::exp(-(dx * dx + dy * dy + dz * dz) / spread);
            for (std::size_t k = 0; k < 3; ++k) sum[k] += w * d[k];
            weight += w;
        }
        for (std::size_t k = 0; k < 3; ++k) shift[i][k] = sum[k] / std::max(weight, floor);
        // (at the hem, its lowest 8 cm, never less than its own push: averaged there, the jeans came through Lizard King's raglan hem in
        // specks; higher up the layers' moves stay averaged, each taking its own the lining came through Navarette's tee again)
        const std::array<float, 3> own{fitted.model.vertices[i].position[0] - v[i].position[0], fitted.model.vertices[i].position[1] - v[i].position[1],
                                       fitted.model.vertices[i].position[2] - v[i].position[2]};
        if (v[i].position[1] < bottom + 0.08f &&
            own[0] * own[0] + own[1] * own[1] + own[2] * own[2] > shift[i][0] * shift[i][0] + shift[i][1] * shift[i][1] + shift[i][2] * shift[i][2])
            shift[i] = own;
    }
    for (std::size_t i = 0; i < v.size(); ++i)
        for (std::size_t k = 0; k < 3; ++k) v[i].position[k] += shift[i][k];
    top.morphs = std::move(fitted.morphs); // (the body-shape targets the fit made or took from the body)
    return counts;
}

GarmentFit fit_garment(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float margin, float reach) {
    GarmentFit fit;
    // the body as one mesh, with its offsets at the fat and thin ends
    CasPartGeometry merged;
    std::vector<V3> body_fat, body_thin;
    for (const auto* part : body) {
        if (!part || part->model.indices.size() < 3) continue;
        const auto base = static_cast<std::uint32_t>(merged.model.vertices.size());
        merged.model.vertices.insert(merged.model.vertices.end(), part->model.vertices.begin(), part->model.vertices.end());
        for (const auto i : part->model.indices) merged.model.indices.push_back(base + i);
        const auto f = shape_offsets(*part, true), t = shape_offsets(*part, false);
        body_fat.insert(body_fat.end(), f.begin(), f.end());
        body_thin.insert(body_thin.end(), t.begin(), t.end());
    }
    if (merged.model.indices.empty() || top.model.vertices.empty()) return fit;
    // a garment with no body-shape targets Skate 3 drives (Skate 1's) takes the body's first, each point its closest body point's
    const bool has_shape = std::any_of(top.morphs.begin(), top.morphs.end(), [](const CasMorphTarget& t) { return fat_target(t.name) || thin_target(t.name); });
    if (!has_shape) {
        auto& fat = merged.morphs.emplace_back();
        fat.name = "fat";
        for (const auto& d : body_fat) fat.position.push_back({d[0], d[1], d[2]});
        auto& thin = merged.morphs.emplace_back();
        thin.name = "thin";
        for (const auto& d : body_thin) thin.position.push_back({d[0], d[1], d[2]});
        fit.transferred = transfer_morphs(top, merged, "body") > 0;
    }
    const auto body_at = positions_of(merged);
    const auto shaped = [](const std::vector<V3>& at, const std::vector<V3>& offsets) {
        auto out = at;
        for (std::size_t v = 0; v < out.size(); ++v) out[v] = add(out[v], offsets[v]);
        return out;
    };
    const auto top_at = positions_of(top);
    const auto top_fat = shape_offsets(top, true), top_thin = shape_offsets(top, false);
    // the garment kept outside the body at the base shape and at each end of Body Shape, each on its own; the base is the garment's
    // shape, each end's difference a target of that end ("fat_fit" / "thin_fit"), so in between it follows the body as it swells
    const auto base = pushed_outside(top_at, top.model.indices, body_triangles(body_at, merged.model.indices, reach), margin, reach, &fit.base);
    const auto fat = pushed_outside(shaped(top_at, top_fat), top.model.indices, body_triangles(shaped(body_at, body_fat), merged.model.indices, reach),
                                    margin, reach, &fit.fat);
    const auto thin = pushed_outside(shaped(top_at, top_thin), top.model.indices, body_triangles(shaped(body_at, body_thin), merged.model.indices, reach),
                                     margin, reach, &fit.thin);
    for (std::size_t v = 0; v < base.size(); ++v)
        for (int k = 0; k < 3; ++k) top.model.vertices[v].position[k] = base[v][k];
    const auto correction = [&](const std::vector<V3>& end, const std::vector<V3>& own, const char* name) {
        CasMorphTarget t{name, {}};
        bool any = false;
        for (std::size_t v = 0; v < base.size(); ++v) {
            const V3 d = sub(sub(end[v], base[v]), own[v]); // what the end needs beyond the base's move and the garment's own target
            any = any || std::abs(d[0]) + std::abs(d[1]) + std::abs(d[2]) > 1e-6f;
            t.position.push_back({d[0], d[1], d[2]});
        }
        if (any) top.morphs.push_back(std::move(t));
    };
    correction(fat, top_fat, "fat_fit");
    correction(thin, top_thin, "thin_fit");
    return fit;
}

std::size_t hat_rigid_on_head(CasPartGeometry& part) {
    if (!part.model.skin) return 0;
    auto& s = *part.model.skin;
    std::size_t head = s.joint_names.size();
    for (std::size_t j = 0; j < s.joint_names.size() && head == s.joint_names.size(); ++j) {
        std::string n = s.joint_names[j];
        for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (n == "HEAD") head = j;
    }
    if (head >= s.joint_names.size() || head > 0xFF) return 0;
    const auto h = static_cast<std::uint8_t>(head);
    std::size_t moved = 0;
    for (std::size_t i = 0; i < s.joints.size() && i < s.weights.size(); ++i) {
        bool elsewhere = false;
        for (int k = 0; k < 4; ++k) elsewhere = elsewhere || (s.weights[i][k] > 0.f && s.joints[i][k] != h);
        if (!elsewhere) continue;
        s.joints[i] = {h, h, h, h};
        s.weights[i] = {1.f, 0.f, 0.f, 0.f};
        ++moved;
    }
    return moved;
}

HeadwearFit fit_marquee_headwear(CasPartGeometry& part, const CasPartGeometry& from, const CasPartGeometry& to, float room, float stand_off) {
    HeadwearFit fit;
    // each head's skull: its top 12 cm (above the brows): its crown's height, its middle and its width / depth there
    struct Skull { float top = -1e9f, x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; };
    const auto skull = [](const CasPartGeometry& head) {
        Skull s;
        for (const auto& v : head.model.vertices) s.top = std::max(s.top, v.position[1]);
        for (const auto& v : head.model.vertices)
            if (v.position[1] > s.top - 0.12f)
                s.x0 = std::min(s.x0, v.position[0]), s.x1 = std::max(s.x1, v.position[0]), s.z0 = std::min(s.z0, v.position[2]), s.z1 = std::max(s.z1, v.position[2]);
        return s;
    };
    const auto a = skull(from), b = skull(to);
    if (a.x1 <= a.x0 || a.z1 <= a.z0 || b.x1 <= b.x0 || b.z1 <= b.z0) return fit;
    fit.width = (b.x1 - b.x0) / (a.x1 - a.x0);
    fit.depth = (b.z1 - b.z0) / (a.z1 - a.z0);
    const float height = 0.5f * (fit.width + fit.depth);
    fit.lift = b.top - a.top;
    const V3 from_middle{0.5f * (a.x0 + a.x1), a.top, 0.5f * (a.z0 + a.z1)}, to_middle{0.5f * (b.x0 + b.x1), b.top, 0.5f * (b.z0 + b.z1)};
    const auto place = [&](V3 p) {
        return V3{to_middle[0] + (p[0] - from_middle[0]) * fit.width, to_middle[1] + (p[1] - from_middle[1]) * height, to_middle[2] + (p[2] - from_middle[2]) * fit.depth};
    };
    for (auto& v : part.model.vertices) {
        const auto p = place({v.position[0], v.position[1], v.position[2]});
        for (std::size_t k = 0; k < 3; ++k) v.position[k] = p[k];
    }
    for (auto& t : part.morphs) // a target's offsets take the same scale
        for (auto& d : t.position) d[0] *= fit.width, d[1] *= height, d[2] *= fit.depth;
    // Where it covers the skull: each of its points over the head's top 10 cm within 3 cm of it (a brim further out is free), by the
    // signed distance to the head's nearest spot there (below 0: inside) and that spot's outward normal (the triangles' winding)
    struct Tri { V3 a, b, c, n; };
    std::vector<Tri> tris;
    {
        const auto& hv = to.model.vertices;
        const auto& hi = to.model.indices;
        for (std::size_t t = 0; t + 2 < hi.size(); t += 3) {
            const V3 ta{hv[hi[t]].position[0], hv[hi[t]].position[1], hv[hi[t]].position[2]};
            const V3 tb{hv[hi[t + 1]].position[0], hv[hi[t + 1]].position[1], hv[hi[t + 1]].position[2]};
            const V3 tc{hv[hi[t + 2]].position[0], hv[hi[t + 2]].position[1], hv[hi[t + 2]].position[2]};
            if (std::max({ta[1], tb[1], tc[1]}) < b.top - 0.14f) continue;
            auto n = cross(sub(tb, ta), sub(tc, ta));
            const float len = std::sqrt(dot(n, n));
            if (len < 1e-12f) continue;
            tris.push_back({ta, tb, tc, mul(n, 1.f / len)});
        }
    }
    struct Near { float d; V3 n, p; };
    const auto covering = [&]() {
        std::vector<Near> out;
        for (const auto& v : part.model.vertices) {
            const V3 p{v.position[0], v.position[1], v.position[2]};
            if (p[1] < b.top - 0.10f) continue; // (above the ears: they stand out of Skate 3's head, a beanie's band over them grew it x 1.3)
            float best = 1e9f;
            Near near{};
            for (const auto& t : tris) {
                const auto off = sub(p, closest_on_triangle(p, t.a, t.b, t.c));
                const float dist = std::sqrt(dot(off, off));
                if (dist < best) best = dist, near = {dot(off, t.n) < 0.f ? -dist : dist, t.n, p};
            }
            if (best < 0.03f) out.push_back(near);
        }
        return out;
    };
    const auto tenth = [](std::vector<Near> near, float otherwise) {
        if (near.empty()) return otherwise;
        std::sort(near.begin(), near.end(), [](const Near& x, const Near& y) { return x.d < y.d; });
        return near[near.size() / 10].d;
    };
    auto near = covering();
    fit.room_before = tenth(near, room);
    // the room a point wants: `room` over the crown (the hat hair), easing to 2 mm at the band 6 - 10 cm under it (Skate 3's caps hug
    // the forehead there; 5 mm all the way down, the low-cut trucker and flat cap came out bulky: user 2026-12-02 "too big", "too large")
    const auto wanted = [&](const V3& p) {
        return room <= 0.002f ? room : 0.002f + (room - 0.002f) * std::clamp((p[1] - (b.top - 0.10f)) / 0.04f, 0.f, 1.f);
    };
    const auto settle = [&]() {
        // First the whole part moved as one piece (never grown) toward where its short points want to be, at most 1 cm in all: the overlap
        // a placement leaves is mostly an offset, and pushed point by point it bulged.
        for (int round = 0; round < 6; ++round) {
            V3 shift{};
            std::size_t short_of = 0;
            for (const auto& n : near)
                if (const float want = wanted(n.p); n.d < want) shift = add(shift, mul(n.n, want - n.d)), ++short_of;
            if (short_of * 10 <= near.size()) break;
            shift = mul(shift, 0.6f / static_cast<float>(short_of));
            const float total = std::sqrt(dot(add(fit.shift, shift), add(fit.shift, shift)));
            if (total > 0.01f) shift = mul(shift, std::max(0.f, 1.f - (total - 0.01f) / std::max(1e-6f, std::sqrt(dot(shift, shift)))));
            for (auto& v : part.model.vertices)
                for (std::size_t k = 0; k < 3; ++k) v.position[k] += shift[k];
            fit.shift = add(fit.shift, shift);
            near = covering();
        }
        // Then what is still short (the forehead or the hat hair came through): each such point wants its room out along its spot's normal,
        // and that push is spread over the part (every point moves by the pushes near it, weighted by a 3 cm bell, fading where none are), a
        // few rounds, until no more than one point in ten stays short (a cut: room 0, nothing of it inside the head). Its size stays its own:
        // grown about the skull as one piece instead (x 1.15), the trucker, the flat cap and the fedora stood tall and wide over the head
        // (user 2026-12-02: "these three look wrong"); the push is smooth enough that a brim moves with the band it hangs from.
        constexpr float bell = 0.03f;
        for (int round = 0; round < 8; ++round) {
            std::vector<std::pair<V3, V3>> pushes; // (where, how far)
            for (const auto& n : near)
                if (const float want = wanted(n.p); n.d < want) pushes.emplace_back(n.p, mul(n.n, want - n.d));
            if (pushes.size() * 10 <= near.size()) break;
            std::vector<V3> move(part.model.vertices.size());
            for (std::size_t i = 0; i < move.size(); ++i) {
                const V3 p{part.model.vertices[i].position[0], part.model.vertices[i].position[1], part.model.vertices[i].position[2]};
                V3 sum{};
                float weight = 0.f;
                for (const auto& [at, push] : pushes) {
                    const auto off = sub(p, at);
                    const float w = std::exp(-dot(off, off) / (2.f * bell * bell));
                    sum = add(sum, mul(push, w));
                    weight += w;
                }
                // (normalised where pushes crowd, so a point among them moves as they do; fading to nothing one bell or more from any)
                move[i] = mul(sum, 1.f / std::max(weight, std::exp(-0.5f)));
            }
            for (std::size_t i = 0; i < move.size(); ++i) {
                for (std::size_t k = 0; k < 3; ++k) part.model.vertices[i].position[k] += move[i][k];
                fit.largest = std::max(fit.largest, std::sqrt(dot(move[i], move[i])));
            }
            near = covering();
        }
    };
    settle();
    // Then a part that stands off the skull more than Skate 3's caps do (their median 1.5 cm, 1.0 - 1.9: foreign_cosmetics_tests INFO
    // MARQUEE HATS; Dan Drehobl's trucker 2.3, Reda's flat cap 1.7: user 2026-12-02 "too big", "too large") is shrunk evenly about the
    // skull's middle to `stand_off`, and settled again (what the shrink took inside is pushed back out)
    const auto median = [&]() {
        if (near.empty()) return 0.f;
        std::vector<float> d;
        for (const auto& n : near) d.push_back(n.d);
        std::sort(d.begin(), d.end());
        return d[d.size() / 2];
    };
    if (const float off = median(); stand_off > 0.f && off > stand_off) {
        const V3 middle{to_middle[0], b.top - 0.09f, to_middle[2]};
        std::vector<float> reach;
        for (const auto& n : near) reach.push_back(std::sqrt(dot(sub(n.p, middle), sub(n.p, middle))));
        std::sort(reach.begin(), reach.end());
        fit.shrink = std::clamp(1.f - (off - stand_off) / std::max(0.05f, reach[reach.size() / 2]), 0.85f, 1.f);
        for (auto& v : part.model.vertices)
            for (std::size_t k = 0; k < 3; ++k) v.position[k] = middle[k] + (v.position[k] - middle[k]) * fit.shrink;
        for (auto& t : part.morphs)
            for (auto& d : t.position)
                for (auto& x : d) x *= fit.shrink;
        near = covering();
        settle();
    }
    fit.room_after = tenth(near, room);
    if (!near.empty()) { // (the median: how far it stands off the skull as a whole)
        std::sort(near.begin(), near.end(), [](const Near& x, const Near& y) { return x.d < y.d; });
        fit.room_median = near[near.size() / 2].d;
    }
    return fit;
}

namespace {

// measure_garment_excess: the reference's and the garment's outlines in 2 cm bands of height, per side (pants:
// each leg, split at x = 0)
struct GarmentBand {
    bool reference = false, garment = false;
    float mx = 0.f, mz = 0.f, rx = 0.f, rz = 0.f, gx = 0.f, gz = 0.f; // the reference's middle; its and the garment's 90th centile reach
};
struct GarmentBands {
    static constexpr float step = 0.02f;
    float y0 = 0.f;
    std::vector<std::array<GarmentBand, 2>> bands;
    int band(float y) const {
        const int i = static_cast<int>(std::floor((y - y0) / step));
        return i < 0 || i >= static_cast<int>(bands.size()) ? -1 : i;
    }
};
std::size_t garment_side(float x, bool legs) { return legs && x > 0.f ? 1 : 0; }
float centile90(std::vector<float>& v) {
    if (v.empty()) return 0.f;
    std::sort(v.begin(), v.end());
    return v[v.size() * 9 / 10];
}
GarmentBands garment_bands(const CasPartGeometry& garment, const CasPartGeometry& reference, bool legs) {
    GarmentBands b;
    float lo = 1e9f, hi = -1e9f;
    for (const auto& v : reference.model.vertices) lo = std::min(lo, v.position[1]), hi = std::max(hi, v.position[1]);
    if (hi < lo) return b;
    b.y0 = lo;
    b.bands.resize(static_cast<std::size_t>((hi - lo) / GarmentBands::step) + 1);
    std::vector<std::array<std::vector<std::array<float, 2>>, 2>> at(b.bands.size());
    for (const auto& v : reference.model.vertices)
        if (const int i = b.band(v.position[1]); i >= 0) at[static_cast<std::size_t>(i)][garment_side(v.position[0], legs)].push_back({v.position[0], v.position[2]});
    for (std::size_t i = 0; i < at.size(); ++i)
        for (std::size_t s = 0; s < 2; ++s) {
            auto& points = at[i][s];
            if (points.size() < 4) continue;
            auto& band = b.bands[i][s];
            for (const auto& p : points) band.mx += p[0], band.mz += p[1];
            band.mx /= static_cast<float>(points.size()), band.mz /= static_cast<float>(points.size());
            std::vector<float> dx, dz;
            for (const auto& p : points) dx.push_back(std::abs(p[0] - band.mx)), dz.push_back(std::abs(p[1] - band.mz));
            band.rx = centile90(dx), band.rz = centile90(dz);
            band.reference = true;
        }
    std::vector<std::array<std::array<std::vector<float>, 2>, 2>> reach(b.bands.size());
    for (const auto& v : garment.model.vertices) {
        const int i = b.band(v.position[1]);
        if (i < 0) continue;
        const auto s = garment_side(v.position[0], legs);
        const auto& band = b.bands[static_cast<std::size_t>(i)][s];
        if (!band.reference) continue;
        const float dx = std::abs(v.position[0] - band.mx);
        if (!legs && dx > 1.1f * band.rx + 0.02f) continue; // a sleeve (the bind pose's arms hang beside the torso: a tee reaches 43 cm out)
        reach[static_cast<std::size_t>(i)][s][0].push_back(dx);
        reach[static_cast<std::size_t>(i)][s][1].push_back(std::abs(v.position[2] - band.mz));
    }
    for (std::size_t i = 0; i < reach.size(); ++i)
        for (std::size_t s = 0; s < 2; ++s)
            if (reach[i][s][0].size() >= 4) {
                auto& band = b.bands[i][s];
                band.gx = centile90(reach[i][s][0]), band.gz = centile90(reach[i][s][1]);
                band.garment = true;
            }
    return b;
}

} // namespace

namespace {
// the body's middle, where an outline is measured: a top from the waist to the chest, pants from the thigh to the shin (the widest
// band was a collar, a hood or the crotch: Skate 3's own tees measured 23 cm past the undershirt)
bool garment_core(float y, bool legs) { return legs ? y > 0.35f && y < 0.85f : y > 1.05f && y < 1.35f; }
} // namespace

float measure_garment_excess(const CasPartGeometry& garment, const CasPartGeometry& reference, bool legs) {
    const auto b = garment_bands(garment, reference, legs);
    std::vector<float> excess;
    for (std::size_t i = 0; i < b.bands.size(); ++i)
        if (garment_core(b.y0 + (static_cast<float>(i) + 0.5f) * GarmentBands::step, legs))
            for (const auto& band : b.bands[i])
                if (band.reference && band.garment) excess.push_back(legs ? std::max(band.gx - band.rx, band.gz - band.rz) : band.gz - band.rz); // (a top: front to back, the sleeves beside it)
    if (char* debug = nullptr; _dupenv_s(&debug, nullptr, "SKATE3_GARMENT_DEBUG") == 0 && debug && (std::free(debug), true))
        for (std::size_t i = 0; i < b.bands.size(); ++i)
            if (garment_core(b.y0 + (static_cast<float>(i) + 0.5f) * GarmentBands::step, legs) && b.bands[i][0].reference)
                std::printf("GARMENT band y %.2f: middle %.3f %.3f, reference %.3f %.3f, garment %.3f %.3f\n", b.y0 + (static_cast<float>(i) + 0.5f) * GarmentBands::step,
                            b.bands[i][0].mx, b.bands[i][0].mz, b.bands[i][0].rx, b.bands[i][0].rz, b.bands[i][0].gx, b.bands[i][0].gz);
    if (excess.empty()) return 0.f;
    std::sort(excess.begin(), excess.end());
    return excess[excess.size() / 2];
}

GarmentRetarget retarget_garment(CasPartGeometry& garment, const CasPartGeometry& from, const CasPartGeometry& to, float match, float reach) {
    GarmentRetarget out;
    if (from.model.indices.size() < 3 || to.model.indices.size() < 3 || garment.model.vertices.empty()) return out;
    // a body's faces with outward normals (one sense for the whole mesh, the one most of its area agrees is away from its vertical axis,
    // as body_triangles), its welded points' normals and neighbours
    struct Face { std::uint32_t g[3]; V3 n, lo, hi; };
    struct Body { Welded w; std::vector<Face> faces; std::vector<V3> normal; std::vector<std::vector<std::uint32_t>> next; };
    const auto make = [](const CasPartGeometry& part, float grow) {
        Body b;
        b.w = weld(positions_of(part));
        const auto& at = b.w.at;
        float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        for (const auto& p : at) { x0 = std::min(x0, p[0]); x1 = std::max(x1, p[0]); z0 = std::min(z0, p[2]); z1 = std::max(z1, p[2]); }
        float vote = 0.f;
        const auto& idx = part.model.indices;
        for (std::size_t i = 0; i + 2 < idx.size(); i += 3) {
            Face f{{b.w.group_of[idx[i]], b.w.group_of[idx[i + 1]], b.w.group_of[idx[i + 2]]}, {}, {}, {}};
            const V3 n = cross(sub(at[f.g[1]], at[f.g[0]]), sub(at[f.g[2]], at[f.g[0]]));
            const float len = std::sqrt(dot(n, n));
            if (len < 1e-12f) continue;
            const V3 mid = mul(add(add(at[f.g[0]], at[f.g[1]]), at[f.g[2]]), 1.f / 3.f);
            vote += dot(n, V3{mid[0] - (x0 + x1) * .5f, 0.f, mid[2] - (z0 + z1) * .5f}); // area weighted
            f.n = mul(n, 1.f / len);
            for (int k = 0; k < 3; ++k) {
                f.lo[k] = std::min({at[f.g[0]][k], at[f.g[1]][k], at[f.g[2]][k]}) - grow;
                f.hi[k] = std::max({at[f.g[0]][k], at[f.g[1]][k], at[f.g[2]][k]}) + grow;
            }
            b.faces.push_back(f);
        }
        b.normal.assign(at.size(), V3{0.f, 0.f, 0.f});
        b.next.resize(at.size());
        for (auto& f : b.faces) {
            if (vote < 0.f) f.n = mul(f.n, -1.f);
            for (int k = 0; k < 3; ++k) {
                b.normal[f.g[k]] = add(b.normal[f.g[k]], f.n);
                b.next[f.g[k]].push_back(f.g[(k + 1) % 3]);
                b.next[f.g[k]].push_back(f.g[(k + 2) % 3]);
            }
        }
        for (auto& n : b.normal) {
            const float len = std::sqrt(dot(n, n));
            if (len > 1e-12f) n = mul(n, 1.f / len);
        }
        return b;
    };
    const Body a = make(from, reach), b = make(to, match);
    // each point of `from`: its move to the nearest spot of `to` that faces the same way, within `match`
    const std::size_t points = a.w.at.size();
    std::vector<V3> move(points, V3{0.f, 0.f, 0.f});
    std::vector<char> known(points, 0);
    for (std::size_t g = 0; g < points; ++g) {
        const V3& p = a.w.at[g];
        float best = match * match;
        for (const auto& f : b.faces) {
            if (p[0] < f.lo[0] || p[0] > f.hi[0] || p[1] < f.lo[1] || p[1] > f.hi[1] || p[2] < f.lo[2] || p[2] > f.hi[2]) continue;
            if (dot(f.n, a.normal[g]) < 0.3f) continue;
            const V3 d = sub(closest_on_triangle(p, b.w.at[f.g[0]], b.w.at[f.g[1]], b.w.at[f.g[2]]), p);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; move[g] = d; known[g] = 1; }
        }
    }
    // smoothed over the neighbours (the nearest spot jumps from face to face; a point with none takes its neighbours')
    for (int r = 0; r < 4; ++r) {
        auto moved_next = move;
        auto known_next = known;
        for (std::size_t g = 0; g < points; ++g) {
            V3 sum{0.f, 0.f, 0.f};
            int n = 0;
            for (const auto x : a.next[g]) if (known[x]) { sum = add(sum, move[x]); ++n; }
            if (n == 0) continue;
            const V3 mean = mul(sum, 1.f / static_cast<float>(n));
            moved_next[g] = known[g] ? add(mul(move[g], .5f), mul(mean, .5f)) : mean;
            known_next[g] = 1;
        }
        move.swap(moved_next);
        known.swap(known_next);
    }
    // each garment point moves as the nearest spot of `from` does, in full within 10 cm, fading to none at `reach`
    const auto gw = weld(positions_of(garment));
    std::vector<V3> shift(gw.at.size(), V3{0.f, 0.f, 0.f});
    for (std::size_t g = 0; g < gw.at.size(); ++g) {
        const V3& p = gw.at[g];
        float best = reach * reach;
        const Face* under = nullptr;
        V3 spot{};
        for (const auto& f : a.faces) {
            if (p[0] < f.lo[0] || p[0] > f.hi[0] || p[1] < f.lo[1] || p[1] > f.hi[1] || p[2] < f.lo[2] || p[2] > f.hi[2]) continue;
            const V3 c = closest_on_triangle(p, a.w.at[f.g[0]], a.w.at[f.g[1]], a.w.at[f.g[2]]);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; under = &f; spot = c; }
        }
        if (!under) continue;
        const V3 e0 = sub(a.w.at[under->g[1]], a.w.at[under->g[0]]), e1 = sub(a.w.at[under->g[2]], a.w.at[under->g[0]]), e2 = sub(spot, a.w.at[under->g[0]]);
        const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float wa = 1.f - wb - wc;
        const auto corner = [&](int k) { return known[under->g[k]] ? move[under->g[k]] : V3{0.f, 0.f, 0.f}; };
        const float far = std::sqrt(best);
        const float weight = far <= 0.10f ? 1.f : std::max(0.f, (reach - far) / std::max(reach - 0.10f, 1e-6f));
        shift[g] = mul(add(add(mul(corner(0), wa), mul(corner(1), wb)), mul(corner(2), wc)), weight);
    }
    double sum = 0.0;
    for (std::size_t i = 0; i < garment.model.vertices.size(); ++i) {
        const V3& s = shift[gw.group_of[i]];
        const float len = std::sqrt(dot(s, s));
        for (int k = 0; k < 3; ++k) garment.model.vertices[i].position[k] += s[k];
        if (len > 0.001f) ++out.moved;
        out.largest = std::max(out.largest, len);
        sum += len;
    }
    out.average = static_cast<float>(sum / static_cast<double>(garment.model.vertices.size()));
    return out;
}

std::size_t transfer_skin_weights(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float full, float none) {
    if (!top.model.skin || top.model.vertices.empty()) return 0;
    auto& skin = *top.model.skin;
    if (skin.joints.size() != top.model.vertices.size() || skin.weights.size() != top.model.vertices.size()) return 0;
    const auto upper = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; };
    // the body's triangles, each corner's weights by joint name, and each joint's inverse bind (for a joint the top lacks)
    struct Corner { std::array<std::pair<std::string, float>, 4> w; };
    struct Tri { V3 a, b, c, lo, hi; std::array<const Corner*, 3> corner; bool limb = false; };
    std::vector<std::vector<Corner>> corners;
    corners.reserve(body.size()); // the triangles point into these
    std::vector<Tri> tris;
    std::unordered_map<std::string, std::array<float, 16>> binds;
    // a sleeve reaches further from its arm than a torso panel from the chest (a loose tee's sleeve hangs 4-8 cm off the upper arm)
    const float limb_full = std::max(full, 0.06f), limb_none = std::max(none, 0.12f);
    for (const auto* part : body) {
        if (!part || !part->model.skin || part->model.skin->joints.size() != part->model.vertices.size()) continue;
        const auto& s = *part->model.skin;
        const bool limb = part->slot == "Arm";
        auto& cs = corners.emplace_back(part->model.vertices.size());
        for (std::size_t v = 0; v < cs.size(); ++v)
            for (int k = 0; k < 4; ++k) {
                const auto j = s.joints[v][static_cast<std::size_t>(k)];
                const float w = s.weights[v][static_cast<std::size_t>(k)];
                if (w > 0.f && j < s.joint_names.size()) cs[v].w[static_cast<std::size_t>(k)] = {upper(s.joint_names[j]), w};
            }
        for (std::size_t j = 0; j < s.joint_names.size() && j < s.inverse_bind.size(); ++j) binds.emplace(upper(s.joint_names[j]), s.inverse_bind[j]);
        const auto& pv = part->model.vertices;
        const auto& pi = part->model.indices;
        for (std::size_t i = 0; i + 2 < pi.size(); i += 3) {
            Tri t{};
            t.limb = limb;
            const std::uint32_t idx[3] = {pi[i], pi[i + 1], pi[i + 2]};
            V3* at[3] = {&t.a, &t.b, &t.c};
            for (int k = 0; k < 3; ++k) {
                *at[k] = {pv[idx[k]].position[0], pv[idx[k]].position[1], pv[idx[k]].position[2]};
                t.corner[static_cast<std::size_t>(k)] = &cs[idx[k]];
            }
            const float pad = limb ? limb_none : none;
            for (int k = 0; k < 3; ++k) {
                t.lo[k] = std::min({t.a[k], t.b[k], t.c[k]}) - pad;
                t.hi[k] = std::max({t.a[k], t.b[k], t.c[k]}) + pad;
            }
            tris.push_back(t);
        }
    }
    if (tris.empty()) return 0;
    std::unordered_map<std::string, std::uint8_t> joint_of;
    for (std::size_t j = 0; j < skin.joint_names.size(); ++j) joint_of.emplace(upper(skin.joint_names[j]), static_cast<std::uint8_t>(j));
    std::size_t changed = 0;
    const bool any_limb = std::any_of(tris.begin(), tris.end(), [](const Tri& t) { return t.limb; });
    for (std::size_t v = 0; v < top.model.vertices.size(); ++v) {
        const auto& pp = top.model.vertices[v].position;
        const V3 p{pp[0], pp[1], pp[2]};
        // A sleeve point (the top weights it mostly to the arm's joints: *ARM*, *HAND*, not the shoulder blade) takes the arms' weights, any
        // other the torso's: by the nearest surface alone the back of a sleeve by the armpit took the torso's, stayed put while the arm
        // swung back in the hanging pose, and the arm's top showed through the sleeve (user 2026-12-01: "clipping on the arms")
        float arm_share = 0.f;
        for (int k = 0; k < 4; ++k)
            if (const auto j = skin.joints[v][static_cast<std::size_t>(k)]; j < skin.joint_names.size()) {
                const auto n = upper(skin.joint_names[j]);
                if ((n.find("ARM") != std::string::npos || n.find("HAND") != std::string::npos) && n.find("SHOULDER") == std::string::npos)
                    arm_share += skin.weights[v][static_cast<std::size_t>(k)];
            }
        // the nearest arm and the nearest torso point; a point nearer an arm than the torso is a sleeve point too (a Skate 1 sleeve's hem
        // at the back is weighted to its torso joints: it stayed while the arm swung, and a sliver of arm showed above the hem)
        struct Hit { const Tri* tri = nullptr; float dd = 0.f; V3 q{}; };
        Hit limb_hit{nullptr, limb_none * limb_none, {}}, torso_hit{nullptr, none * none, {}};
        for (const auto& t : tris) {
            if (p[0] < t.lo[0] || p[0] > t.hi[0] || p[1] < t.lo[1] || p[1] > t.hi[1] || p[2] < t.lo[2] || p[2] > t.hi[2]) continue;
            const V3 c = closest_on_triangle(p, t.a, t.b, t.c);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            auto& h = t.limb ? limb_hit : torso_hit;
            if (dd < h.dd) h = {&t, dd, c};
        }
        const bool sleeve = any_limb && limb_hit.tri && (arm_share >= 0.5f || !torso_hit.tri || limb_hit.dd < torso_hit.dd);
        const auto& hit = sleeve ? limb_hit : torso_hit;
        const float reach_full = sleeve ? limb_full : full, reach_none = sleeve ? limb_none : none;
        const float best = hit.dd;
        const Tri* nearest = hit.tri;
        const V3 q = hit.q;
        if (!nearest) continue;
        const float share = std::clamp((reach_none - std::sqrt(best)) / std::max(reach_none - reach_full, 1e-6f), 0.f, 1.f);
        if (share <= 0.f) continue;
        // the closest point's barycentric weights in its triangle, then the body's skin weights there by joint name
        const V3 e0 = sub(nearest->b, nearest->a), e1 = sub(nearest->c, nearest->a), e2 = sub(q, nearest->a);
        const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float bary[3] = {1.f - wb - wc, wb, wc};
        std::map<std::string, float> mix;
        for (int k = 0; k < 4; ++k)
            if (const float w = skin.weights[v][static_cast<std::size_t>(k)]; w > 0.f && skin.joints[v][static_cast<std::size_t>(k)] < skin.joint_names.size())
                mix[upper(skin.joint_names[skin.joints[v][static_cast<std::size_t>(k)]])] += (1.f - share) * w;
        for (int c = 0; c < 3; ++c)
            for (const auto& [name, w] : nearest->corner[static_cast<std::size_t>(c)]->w)
                if (w > 0.f) mix[name] += share * bary[c] * w;
        std::vector<std::pair<float, std::string>> ranked;
        for (const auto& [name, w] : mix) ranked.emplace_back(w, name);
        std::sort(ranked.begin(), ranked.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        if (ranked.size() > 4) ranked.resize(4);
        float total = 0.f;
        for (const auto& r : ranked) total += r.first;
        if (total <= 0.f) continue;
        std::array<std::uint8_t, 4> joints{};
        std::array<float, 4> weights{};
        bool ok = true;
        for (std::size_t k = 0; k < ranked.size() && ok; ++k) {
            auto at = joint_of.find(ranked[k].second);
            if (at == joint_of.end()) { // a joint the top had no weight on: added to its table, with the body's bind
                const auto bind = binds.find(ranked[k].second);
                if (bind == binds.end() || skin.joint_names.size() >= 255) { ok = false; break; }
                at = joint_of.emplace(ranked[k].second, static_cast<std::uint8_t>(skin.joint_names.size())).first;
                skin.joint_names.push_back(ranked[k].second);
                if (!skin.joint_parents.empty()) skin.joint_parents.push_back(-1);
                skin.inverse_bind.push_back(bind->second);
            }
            joints[k] = at->second;
            weights[k] = ranked[k].first / total;
        }
        if (!ok) continue;
        skin.joints[v] = joints;
        skin.weights[v] = weights;
        ++changed;
    }
    return changed;
}

std::size_t transfer_morphs(CasPartGeometry& part, const CasPartGeometry& reference, std::string_view reference_name) {
    const auto& rv = reference.model.vertices;
    const auto& ri = reference.model.indices;
    std::vector<const CasMorphTarget*> shapes;
    for (const auto& t : reference.morphs)
        if ((t.name == "fat" || t.name.starts_with("fat_") || t.name == "thin" || t.name.starts_with("thin_")) && t.position.size() == rv.size()) shapes.push_back(&t);
    if (shapes.empty() || ri.size() < 3 || part.model.vertices.empty()) return 0;
    const auto at = [&](std::uint32_t i) { const auto& p = rv[i].position; return V3{p[0], p[1], p[2]}; };
    std::vector<CasMorphTarget> made(shapes.size());
    for (std::size_t s = 0; s < shapes.size(); ++s) {
        const bool fat = shapes[s]->name.starts_with("fat");
        made[s].name = std::string(fat ? "fat" : "thin") + "_from_" + std::string(reference_name);
        made[s].position.resize(part.model.vertices.size());
    }
    for (std::size_t v = 0; v < part.model.vertices.size(); ++v) {
        const auto& pp = part.model.vertices[v].position;
        const V3 p{pp[0], pp[1], pp[2]};
        float best = 1e30f;
        std::size_t tri = 0;
        V3 q{};
        for (std::size_t i = 0; i + 2 < ri.size(); i += 3) {
            const V3 c = closest_on_triangle(p, at(ri[i]), at(ri[i + 1]), at(ri[i + 2]));
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; tri = i; q = c; }
        }
        // the closest point's barycentric weights in its triangle
        const V3 a = at(ri[tri]), b = at(ri[tri + 1]), c = at(ri[tri + 2]);
        const V3 v0 = sub(b, a), v1 = sub(c, a), v2 = sub(q, a);
        const float d00 = dot(v0, v0), d01 = dot(v0, v1), d11 = dot(v1, v1), d20 = dot(v2, v0), d21 = dot(v2, v1);
        const float den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float wa = 1.f - wb - wc;
        for (std::size_t s = 0; s < shapes.size(); ++s) {
            const auto& d = shapes[s]->position;
            for (int k = 0; k < 3; ++k)
                made[s].position[v][k] = d[ri[tri]][k] * wa + d[ri[tri + 1]][k] * wb + d[ri[tri + 2]][k] * wc;
        }
    }
    for (auto& t : made) part.morphs.push_back(std::move(t));
    return shapes.size();
}

std::size_t transfer_all_morphs(CasPartGeometry& part, const CasPartGeometry& reference) {
    const auto& rv = reference.model.vertices;
    const auto& ri = reference.model.indices;
    std::vector<const CasMorphTarget*> shapes;
    for (const auto& t : reference.morphs)
        if (t.position.size() == rv.size()) shapes.push_back(&t);
    if (shapes.empty() || ri.size() < 3 || part.model.vertices.empty()) return 0;
    std::vector<CasMorphTarget> made(shapes.size());
    for (std::size_t s = 0; s < shapes.size(); ++s) {
        made[s].name = shapes[s]->name;
        made[s].position.resize(part.model.vertices.size());
    }
    const auto at = [&](std::uint32_t i) { const auto& p = rv[i].position; return std::array<float, 3>{p[0], p[1], p[2]}; };
    for (std::size_t v = 0; v < part.model.vertices.size(); ++v) {
        const auto& pp = part.model.vertices[v].position;
        const std::array<float, 3> p{pp[0], pp[1], pp[2]};
        float best = 1e30f;
        std::size_t tri = 0;
        std::array<float, 3> q{};
        for (std::size_t i = 0; i + 2 < ri.size(); i += 3) {
            const auto c = closest_on_triangle(p, at(ri[i]), at(ri[i + 1]), at(ri[i + 2]));
            const auto d = sub(p, c);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; tri = i; q = c; }
        }
        const auto a = at(ri[tri]), b = at(ri[tri + 1]), c = at(ri[tri + 2]);
        const auto v0 = sub(b, a), v1 = sub(c, a), v2 = sub(q, a);
        const float d00 = dot(v0, v0), d01 = dot(v0, v1), d11 = dot(v1, v1), d20 = dot(v2, v0), d21 = dot(v2, v1), den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float wa = 1.f - wb - wc;
        for (std::size_t s = 0; s < shapes.size(); ++s) {
            const auto& d = shapes[s]->position;
            for (int k = 0; k < 3; ++k) made[s].position[v][k] = d[ri[tri]][k] * wa + d[ri[tri + 1]][k] * wb + d[ri[tri + 2]][k] * wc;
        }
    }
    for (auto& t : made) part.morphs.push_back(std::move(t));
    return shapes.size();
}

BackpackFit fit_marquee_backpack(CasPartGeometry& bag, std::span<const CasPartGeometry* const> body, float stand_off, float bag_off) {
    BackpackFit out;
    if (!bag.model.skin || bag.model.vertices.empty()) return out;
    const auto& skin = *bag.model.skin;
    if (skin.joints.size() != bag.model.vertices.size() || skin.weights.size() != bag.model.vertices.size()) return out;
    // the body as one list of triangles with outward normals (each part its own pieces)
    std::vector<V3> body_at;
    std::vector<std::uint32_t> body_idx;
    for (const auto* part : body) {
        if (!part) continue;
        const auto base = static_cast<std::uint32_t>(body_at.size());
        for (const auto& v : part->model.vertices) body_at.push_back({v.position[0], v.position[1], v.position[2]});
        for (const auto i : part->model.indices) body_idx.push_back(base + i);
    }
    constexpr float reach = 0.25f;
    const auto tris = body_triangles(body_at, body_idx, reach);
    if (tris.empty()) return out;
    struct Near { bool found = false; V3 spot{}, n{}; float s = 0.f; };
    const auto nearest = [&](const V3& p) {
        Near best;
        float dd_best = reach * reach;
        for (const auto& t : tris) {
            if (p[0] < t.lo[0] || p[0] > t.hi[0] || p[1] < t.lo[1] || p[1] > t.hi[1] || p[2] < t.lo[2] || p[2] > t.hi[2]) continue;
            const V3 c = closest_on_triangle(p, t.a, t.b, t.c);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd >= dd_best || on_open_edge(t, c)) continue;
            // a point far behind a sheet is not inside the body: it is behind a front panel (an undershirt is only the front), the
            // bag behind the back read as 25 cm inside it
            if (dot(d, t.n) < -0.03f) continue;
            dd_best = dd;
            best = {true, c, t.n, dot(d, t.n)};
        }
        return best;
    };
    // the bag's pieces (welded, by index): the strap is the pieces weighted to a shoulder / clavicle joint, the rest (the bag, the tools)
    // moves as one
    const auto positions = positions_of(bag);
    const auto w = weld(positions);
    const std::size_t groups = w.at.size();
    std::vector<std::uint32_t> root(groups);
    for (std::uint32_t i = 0; i < groups; ++i) root[i] = i;
    const auto find = [&](std::uint32_t i) { while (root[i] != i) i = root[i] = root[root[i]]; return i; };
    const auto& idx = bag.model.indices;
    for (std::size_t i = 0; i + 2 < idx.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            const auto a = w.group_of[idx[i + static_cast<std::size_t>(k)]], b = w.group_of[idx[i + static_cast<std::size_t>((k + 1) % 3)]];
            if (find(a) != find(b)) root[find(a)] = find(b);
        }
    const auto upper = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; };
    std::unordered_set<std::uint32_t> strap_pieces;
    for (std::size_t v = 0; v < positions.size(); ++v)
        for (int k = 0; k < 4; ++k)
            if (const auto j = skin.joints[v][static_cast<std::size_t>(k)]; skin.weights[v][static_cast<std::size_t>(k)] >= 0.1f && j < skin.joint_names.size()) {
                const auto n = upper(skin.joint_names[j]);
                if (n.find("SHOULDER") != std::string::npos || n.find("CLAVICLE") != std::string::npos) strap_pieces.insert(find(w.group_of[v]));
            }
    if (strap_pieces.empty()) return out;
    std::vector<char> strap(groups, 0);
    for (std::uint32_t g = 0; g < groups; ++g) strap[g] = strap_pieces.contains(find(g)) ? 1 : 0;
    for (std::uint32_t g = 0; g < groups; ++g) (strap[g] ? out.strap_points : out.bag_points) += 1;
    std::vector<V3> at = w.at;
    const auto median_off = [&]() {
        std::vector<float> s;
        for (std::uint32_t g = 0; g < groups; ++g)
            if (strap[g]) if (const auto n = nearest(at[g]); n.found) s.push_back(n.s);
        if (s.empty()) return 0.f;
        std::nth_element(s.begin(), s.begin() + static_cast<std::ptrdiff_t>(s.size() / 2), s.end());
        return s[s.size() / 2];
    };
    out.strap_before = median_off();
    // 1. the bag (and everything with it) in to the back: its point standing nearest the body sets the move, along the body's normal there
    {
        Near closest;
        for (std::uint32_t g = 0; g < groups; ++g)
            if (!strap[g])
                if (const auto n = nearest(at[g]); n.found && (!closest.found || n.s < closest.s)) closest = n;
        if (closest.found) {
            out.gap_before = closest.s;
            const float by = std::clamp(bag_off - closest.s, -0.08f, 0.08f);
            const V3 move = mul(closest.n, by);
            for (auto& p : at) p = add(p, move);
            out.gap_after = closest.s + by;
        }
    }
    // 2. the strap wrapped on: each point's need along the body's normal under it (its inner face's distance), faded near the bag
    std::vector<V3> move(groups, V3{0.f, 0.f, 0.f});
    {
        std::vector<Near> near_of(groups);
        for (std::uint32_t g = 0; g < groups; ++g) if (strap[g]) near_of[g] = nearest(at[g]);
        for (std::uint32_t g = 0; g < groups; ++g) {
            if (!strap[g] || !near_of[g].found) continue;
            float inner = near_of[g].s;
            for (std::uint32_t h = 0; h < groups; ++h)
                if (strap[h] && near_of[h].found) {
                    const V3 d = sub(at[h], at[g]);
                    if (dot(d, d) < 0.015f * 0.015f) inner = std::min(inner, near_of[h].s);
                }
            float to_bag = 1e9f;
            for (std::uint32_t h = 0; h < groups; ++h)
                if (!strap[h]) {
                    const V3 d = sub(at[h], at[g]);
                    to_bag = std::min(to_bag, dot(d, d));
                }
            const float fade = std::clamp((std::sqrt(to_bag) - 0.01f) / 0.07f, 0.f, 1.f);
            move[g] = mul(near_of[g].n, (stand_off - inner) * fade);
        }
        // smoothed: each strap point by the moves of the strap points within 2.5 cm (a cone falloff)
        std::vector<V3> smooth(groups, V3{0.f, 0.f, 0.f});
        constexpr float bell = 0.025f;
        for (std::uint32_t g = 0; g < groups; ++g) {
            if (!strap[g]) continue;
            V3 sum{0.f, 0.f, 0.f};
            float total = 0.f;
            for (std::uint32_t h = 0; h < groups; ++h) {
                if (!strap[h]) continue;
                const V3 d = sub(at[h], at[g]);
                const float r = std::sqrt(dot(d, d));
                if (r >= bell) continue;
                const float f = (1.f - r / bell) * (1.f - r / bell);
                sum = add(sum, mul(move[h], f));
                total += f;
            }
            smooth[g] = total > 0.f ? mul(sum, 1.f / total) : move[g];
        }
        for (std::uint32_t g = 0; g < groups; ++g)
            if (strap[g]) {
                at[g] = add(at[g], smooth[g]);
                out.largest = std::max(out.largest, std::sqrt(dot(smooth[g], smooth[g])));
            }
        // 3. nothing of the strap left inside: a point under `stand_off` (where the smoothing took a dip in the body) pushed out
        for (std::uint32_t g = 0; g < groups; ++g)
            if (strap[g])
                if (const auto n = nearest(at[g]); n.found && n.s < stand_off) at[g] = add(at[g], mul(n.n, stand_off - n.s));
    }
    out.strap_after = median_off();
    for (std::size_t v = 0; v < positions.size(); ++v)
        for (int k = 0; k < 3; ++k) bag.model.vertices[v].position[k] = at[w.group_of[v]][static_cast<std::size_t>(k)];
    // the strap bends with the body under it (its weights; the bag keeps its spine weights, the joint table only grows)
    {
        CasPartGeometry copy = bag;
        transfer_skin_weights(copy, body);
        auto& mine = *bag.model.skin;
        const auto& theirs = *copy.model.skin;
        const auto old_joints = mine.joints;
        const auto old_weights = mine.weights;
        mine.joint_names = theirs.joint_names;
        mine.joint_parents = theirs.joint_parents;
        mine.inverse_bind = theirs.inverse_bind;
        for (std::size_t v = 0; v < positions.size(); ++v) {
            const bool on_strap = strap[w.group_of[v]] != 0;
            mine.joints[v] = on_strap ? theirs.joints[v] : old_joints[v];
            mine.weights[v] = on_strap ? theirs.weights[v] : old_weights[v];
            if (on_strap && (theirs.joints[v] != old_joints[v] || theirs.weights[v] != old_weights[v])) ++out.reweighted;
        }
    }
    // and with Body Shape: the body-shape targets of the first body part (the top) for the whole bag
    if (!body.empty() && body.front()) out.targets = transfer_morphs(bag, *body.front(), "worn_top");
    return out;
}

HairUnderHatFit fit_hair_under_hat(CasPartGeometry& hair, const CasPartGeometry& hat, const CasPartGeometry* head, float room, int edge) {
    HairUnderHatFit out;
    if (hair.model.vertices.empty() || hat.model.vertices.empty() || hat.model.indices.size() < 3) return out;
    // the middle the directions are taken from: the skull's (the top 12 cm of the head, else of the hat) 9 cm under its crown
    const auto& skull_of = head && !head->model.vertices.empty() ? *head : hat;
    float top = -1e9f, x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (const auto& v : skull_of.model.vertices) top = std::max(top, v.position[1]);
    for (const auto& v : skull_of.model.vertices)
        if (v.position[1] > top - 0.12f) x0 = std::min(x0, v.position[0]), x1 = std::max(x1, v.position[0]), z0 = std::min(z0, v.position[2]), z1 = std::max(z1, v.position[2]);
    const V3 middle{0.5f * (x0 + x1), top - 0.09f, 0.5f * (z0 + z1)};
    // directions in 5 degree bins: azimuth round the up axis (wrapping), elevation from straight down to straight up
    constexpr int az_bins = 72, el_bins = 36;
    constexpr float pi = 3.14159265f;
    const auto cell = [&](const V3& p, float& r, float& u, float& v) {
        const V3 d = sub(p, middle);
        r = std::sqrt(dot(d, d));
        if (r < 1e-5f) return false;
        u = (std::atan2(d[2], d[0]) + pi) / (2.f * pi) * static_cast<float>(az_bins);
        v = (std::asin(std::clamp(d[1] / r, -1.f, 1.f)) + 0.5f * pi) / pi * static_cast<float>(el_bins);
        return true;
    };
    const auto index = [&](int a, int e) { return static_cast<std::size_t>(((a % az_bins) + az_bins) % az_bins) + static_cast<std::size_t>(std::clamp(e, 0, el_bins - 1)) * az_bins; };
    constexpr std::size_t bins = static_cast<std::size_t>(az_bins) * el_bins;
    // a surface sampled every 1.5 mm into the bins: the hat's nearest radius (its inside), the head's furthest (the skull)
    const auto sample = [&](const CasPartGeometry& g, std::vector<float>& into, bool nearest) {
        const auto& gv = g.model.vertices;
        const auto& gi = g.model.indices;
        for (std::size_t t = 0; t + 2 < gi.size(); t += 3) {
            if (gi[t] >= gv.size() || gi[t + 1] >= gv.size() || gi[t + 2] >= gv.size()) continue;
            const V3 a{gv[gi[t]].position[0], gv[gi[t]].position[1], gv[gi[t]].position[2]};
            const V3 b{gv[gi[t + 1]].position[0], gv[gi[t + 1]].position[1], gv[gi[t + 1]].position[2]};
            const V3 c{gv[gi[t + 2]].position[0], gv[gi[t + 2]].position[1], gv[gi[t + 2]].position[2]};
            const float longest = std::sqrt(std::max({dot(sub(b, a), sub(b, a)), dot(sub(c, b), sub(c, b)), dot(sub(a, c), sub(a, c))}));
            const int n = std::clamp(static_cast<int>(std::ceil(longest / 0.0015f)), 1, 96);
            for (int i = 0; i <= n; ++i)
                for (int j = 0; i + j <= n; ++j) {
                    const float s = static_cast<float>(i) / static_cast<float>(n), q = static_cast<float>(j) / static_cast<float>(n);
                    const V3 p = add(a, add(mul(sub(b, a), s), mul(sub(c, a), q)));
                    float r = 0.f, u = 0.f, v = 0.f;
                    if (!cell(p, r, u, v)) continue;
                    auto& slot = into[index(static_cast<int>(u), static_cast<int>(v))];
                    if (slot <= 0.f || (nearest ? r < slot : r > slot)) slot = r;
                }
        }
    };
    std::vector<float> hat_r(bins, 0.f), skull_r(bins, 0.f);
    sample(hat, hat_r, true);
    if (head) sample(*head, skull_r, false);
    // what the hat covers: each azimuth's column from its lowest covered bin to its highest, the gaps between filled from above and
    // below (a snapback's opening, the strap under it); near the top (over 60 degrees) a bin too narrow for the samples takes the
    // nearest covered one round its row
    std::vector<int> lowest(az_bins, -1);
    for (int a = 0; a < az_bins; ++a) {
        int lo = -1, hi = -1;
        for (int e = 0; e < el_bins; ++e) if (hat_r[index(a, e)] > 0.f) { if (lo < 0) lo = e; hi = e; }
        lowest[static_cast<std::size_t>(a)] = lo;
        for (int e = lo + 1; lo >= 0 && e < hi; ++e) {
            if (hat_r[index(a, e)] > 0.f) continue;
            int below = e - 1, above = e + 1;
            while (hat_r[index(a, below)] <= 0.f) --below;
            while (hat_r[index(a, above)] <= 0.f) ++above;
            const float t = static_cast<float>(e - below) / static_cast<float>(above - below);
            hat_r[index(a, e)] = hat_r[index(a, below)] + (hat_r[index(a, above)] - hat_r[index(a, below)]) * t;
        }
    }
    for (int e = el_bins * 5 / 6; e < el_bins; ++e) {
        std::vector<float> row(az_bins);
        for (int a = 0; a < az_bins; ++a) row[static_cast<std::size_t>(a)] = hat_r[index(a, e)];
        for (int a = 0; a < az_bins; ++a) {
            if (row[static_cast<std::size_t>(a)] > 0.f) continue;
            for (int k = 1; k < az_bins / 2; ++k) {
                const float l = row[index(a - k, 0)], r = row[index(a + k, 0)];
                if (l > 0.f || r > 0.f) { hat_r[index(a, e)] = l > 0.f ? l : r; break; }
            }
        }
    }
    // the hair's furthest radius round each bin (its 3 x 3 neighbours: a cut's tufts are not squeezed apart from their neighbours)
    std::vector<V3> at(hair.model.vertices.size());
    std::vector<float> hair_max(bins, 0.f), hair_min(bins, 1e9f);
    for (std::size_t i = 0; i < at.size(); ++i) {
        const auto& p = hair.model.vertices[i].position;
        at[i] = {p[0], p[1], p[2]};
        float r = 0.f, u = 0.f, v = 0.f;
        if (!cell(at[i], r, u, v)) continue;
        for (int da = -1; da <= 1; ++da)
            for (int de = -1; de <= 1; ++de) {
                const auto k = index(static_cast<int>(u) + da, static_cast<int>(v) + de);
                hair_max[k] = std::max(hair_max[k], r);
                hair_min[k] = std::min(hair_min[k], r);
            }
    }
    // each bin's squeeze: the hair between the skull (2 mm off it; without a head, the hair's own inside) and its furthest is pressed
    // into the room under the hat less `room`. Over the hat's lowest `edge` bins (its band) the squeeze fades in from none at the edge
    // (user 2026-12-21: "by the edge smooth it through it doesn't matter if it clips a little just along as it's clipping on the
    // underside": pressed flat at the band, a fringe left skin bare under the brim); under the band the cut is as it is
    std::vector<float> scale(bins, 1.f), floor_r(bins, 0.f);
    for (std::size_t k = 0; k < bins; ++k) {
        if (hat_r[k] <= 0.f || hair_max[k] <= 0.f) continue;
        ++out.covered_bins;
        const float limit = hat_r[k] - room;
        float base = skull_r[k] > 0.f ? skull_r[k] + 0.002f : hair_min[k];
        base = std::min(base, limit - 0.001f);
        floor_r[k] = base;
        if (hair_max[k] > limit) scale[k] = std::clamp((limit - base) / std::max(1e-5f, hair_max[k] - base), 0.f, 1.f);
    }
    std::vector<char> band(bins, 0); // (the fade's bins: no clamp to the room there, below)
    for (int a = 0; a < az_bins; ++a) {
        const int lo = lowest[static_cast<std::size_t>(a)];
        for (int k = 0; lo >= 0 && k < edge && lo + k < el_bins; ++k) {
            const auto b = index(a, lo + k);
            scale[b] = 1.f - (1.f - scale[b]) * static_cast<float>(k) / static_cast<float>(edge);
            band[b] = 1;
        }
    }
    // each hair point pressed in by the squeeze round it (blended between the four bins' middles)
    // (`only_set`: the bins with a value, so a floor does not sink toward a bin that has none)
    const auto blend = [&](const std::vector<float>& f, float u, float v, bool only_set) {
        const float fu = u - 0.5f, fv = std::clamp(v - 0.5f, 0.f, static_cast<float>(el_bins - 1));
        const int a = static_cast<int>(std::floor(fu)), e = static_cast<int>(std::floor(fv));
        const float tu = fu - static_cast<float>(a), tv = fv - static_cast<float>(e);
        float sum = 0.f, weight = 0.f;
        for (const auto& [k, w] : {std::pair{index(a, e), (1.f - tu) * (1.f - tv)}, std::pair{index(a + 1, e), tu * (1.f - tv)},
                                   std::pair{index(a, e + 1), (1.f - tu) * tv}, std::pair{index(a + 1, e + 1), tu * tv}})
            if (!only_set || f[k] > 0.f) sum += f[k] * w, weight += w;
        return weight > 1e-6f ? sum / weight : 0.f;
    };
    for (std::size_t i = 0; i < at.size(); ++i) {
        float r = 0.f, u = 0.f, v = 0.f;
        if (!cell(at[i], r, u, v)) continue;
        const auto k = index(static_cast<int>(u), static_cast<int>(v));
        if (hat_r[k] > 0.f && r > hat_r[k]) ++out.outside_before;
        const float s = blend(scale, u, v, false);
        const float base = blend(floor_r, u, v, true);
        float to = s < 0.999f && base > 0.f && r > base ? base + (r - base) * s : r;
        // never past its own bin's room: blended with a bin whose hat stands further out (a fedora's pinched crown, a helmet's
        // vents), a point came through the hat (user's pictures, 2026-12-21: specks on the crown)
        if (hat_r[k] > 0.f && !band[k] && to > hat_r[k] - room) to = std::max(hat_r[k] - room, std::min(to, base));
        if (to >= r) {
            if (hat_r[k] > 0.f && r > hat_r[k]) ++out.outside_after;
            continue;
        }
        const V3 p = add(middle, mul(sub(at[i], middle), to / r));
        out.largest = std::max(out.largest, r - to);
        ++out.moved;
        if (hat_r[k] > 0.f && to > hat_r[k]) ++out.outside_after;
        for (std::size_t c = 0; c < 3; ++c) hair.model.vertices[i].position[c] = p[c];
    }
    return out;
}

std::optional<std::array<float, 2>> skate1_scalp_uv(const SkateTexture& diffuse) {
    const std::uint32_t w = diffuse.width, h = diffuse.height;
    if (!w || !h || diffuse.rgba.size() < std::size_t(w) * h * 4) return std::nullopt;
    // chamfer distance (in texels, 4-connected) from each opaque texel to the nearest see-through one; the map's edge counts as see-through
    std::vector<std::uint32_t> dist(std::size_t(w) * h);
    const auto at = [&](std::uint32_t x, std::uint32_t y) { return std::size_t(y) * w + x; };
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) {
            if (diffuse.rgba[at(x, y) * 4 + 3] < 200) { dist[at(x, y)] = 0; continue; }
            const std::uint32_t up = y ? dist[at(x, y - 1)] : 0, left = x ? dist[at(x - 1, y)] : 0;
            dist[at(x, y)] = std::min(up, left) + 1;
        }
    for (std::uint32_t y = h; y-- > 0;)
        for (std::uint32_t x = w; x-- > 0;) {
            auto& d = dist[at(x, y)];
            if (!d) continue;
            const std::uint32_t down = y + 1 < h ? dist[at(x, y + 1)] : 0, right = x + 1 < w ? dist[at(x + 1, y)] : 0;
            d = std::min(d, std::min(down, right) + 1);
        }
    const auto grey = [&](std::size_t i) {
        return float(diffuse.rgba[i * 4] * 77u + diffuse.rgba[i * 4 + 1] * 150u + diffuse.rgba[i * 4 + 2] * 29u) / 256.f;
    };
    std::uint32_t deepest = 0;
    double sum = 0.;
    std::size_t opaque = 0;
    for (std::size_t i = 0; i < dist.size(); ++i)
        if (dist[i]) { deepest = std::max(deepest, dist[i]); sum += grey(i); ++opaque; }
    if (!opaque) return std::nullopt;
    const float mean = float(sum / double(opaque));
    const std::uint32_t enough = std::max<std::uint32_t>(1, deepest - deepest / 4); // within the deepest quarter
    std::size_t best = 0;
    float best_off = 1e9f;
    for (std::size_t i = 0; i < dist.size(); ++i)
        if (dist[i] >= enough)
            if (const float off = std::abs(grey(i) - mean); off < best_off) { best_off = off; best = i; }
    return std::array<float, 2>{(float(best % w) + .5f) / float(w), (float(best / w) + .5f) / float(h)};
}

std::size_t add_scalp_layer(CasPartGeometry& hair, const CasPartGeometry& head, std::array<float, 2> solid_uv, float lift, float reach) {
    const auto& hv = head.model.vertices;
    const auto& hi = head.model.indices;
    auto& m = hair.model;
    if (hv.empty() || hi.size() < 3 || m.indices.size() < 3) return 0;
    const auto at = [](const SkateVertex& v) { return V3{v.position[0], v.position[1], v.position[2]}; };
    // the head's outward: away from the middle of its crown (the points above the ears)
    V3 centre{0.f, 0.f, 0.f};
    std::size_t crown = 0;
    float top = -1e9f;
    for (const auto& v : hv) top = std::max(top, v.position[1]);
    for (const auto& v : hv)
        if (v.position[1] > top - 0.12f) { centre = add(centre, at(v)); ++crown; }
    if (!crown) return 0;
    centre = mul(centre, 1.f / static_cast<float>(crown));
    const float ears = top - 0.11f; // the scalp: above the ears (Skate 1's temples ~1.64 on a 1.74 top)
    // the hair's triangles and points, for the rays and the nearest point's skin
    struct Card { V3 a, b, c; };
    std::vector<Card> cards;
    cards.reserve(m.indices.size() / 3);
    for (std::size_t i = 0; i + 2 < m.indices.size(); i += 3)
        cards.push_back({at(m.vertices[m.indices[i]]), at(m.vertices[m.indices[i + 1]]), at(m.vertices[m.indices[i + 2]])});
    const auto hits_hair = [&](const V3& from, const V3& dir) { // Moller-Trumbore, both faces, within `reach`
        for (const auto& c : cards) {
            const V3 e1 = sub(c.b, c.a), e2 = sub(c.c, c.a), p = cross(dir, e2);
            const float det = dot(e1, p);
            if (std::abs(det) < 1e-12f) continue;
            const float inv = 1.f / det;
            const V3 s = sub(from, c.a);
            const float u = dot(s, p) * inv;
            if (u < 0.f || u > 1.f) continue;
            const V3 q = cross(s, e1);
            const float v = dot(dir, q) * inv;
            if (v < 0.f || u + v > 1.f) continue;
            const float t = dot(e2, q) * inv;
            if (t > 0.f && t <= reach) return true;
        }
        return false;
    };
    // the scalp triangles under the hair: a ray out of the head from the triangle's middle meets a card within `reach` (Skate 1's cards
    // stand off the head at the front: a fringe 3-6 cm out), or a hair point lies within 2 cm of it (cards lying on the head)
    const std::size_t count = hi.size() / 3;
    std::vector<char> under(count, 0), scalp(count, 0);
    for (std::size_t t = 0; t < count; ++t) {
        const V3 a = at(hv[hi[t * 3]]), b = at(hv[hi[t * 3 + 1]]), c = at(hv[hi[t * 3 + 2]]);
        const V3 mid = mul(add(add(a, b), c), 1.f / 3.f);
        if (std::max({a[1], b[1], c[1]}) < top - 0.16f || mid[1] < ears) continue;
        V3 n = cross(sub(b, a), sub(c, a));
        const float len = std::sqrt(dot(n, n));
        if (len < 1e-12f) continue;
        n = mul(n, 1.f / len);
        if (dot(n, sub(mid, centre)) < 0.f) n = mul(n, -1.f);
        scalp[t] = 1;
        if (hits_hair(add(mid, mul(n, 0.001f)), n)) { under[t] = 1; continue; }
        for (const auto& v : m.vertices) {
            const V3 d = sub(at(v), mid);
            if (dot(d, d) < 0.02f * 0.02f) { under[t] = 1; break; }
        }
    }
    // one pass of tidying over the triangles' edge neighbours: a scalp triangle whose every neighbour is under the hair is too (a gap
    // between rays), one with none is not (a speck)
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::vector<std::size_t>> edges;
    for (std::size_t t = 0; t < count; ++t)
        if (scalp[t])
            for (int k = 0; k < 3; ++k) {
                const auto x = hi[t * 3 + static_cast<std::size_t>(k)], y = hi[t * 3 + static_cast<std::size_t>((k + 1) % 3)];
                edges[{std::min(x, y), std::max(x, y)}].push_back(t);
            }
    auto tidy = under;
    for (std::size_t t = 0; t < count; ++t) {
        if (!scalp[t]) continue;
        int neighbours = 0, covered = 0;
        for (int k = 0; k < 3; ++k) {
            const auto x = hi[t * 3 + static_cast<std::size_t>(k)], y = hi[t * 3 + static_cast<std::size_t>((k + 1) % 3)];
            for (const auto o : edges[{std::min(x, y), std::max(x, y)}])
                if (o != t) { ++neighbours; covered += under[o]; }
        }
        if (!under[t] && neighbours >= 3 && covered == neighbours) tidy[t] = 1;
        if (under[t] && neighbours > 0 && covered == 0) tidy[t] = 0;
    }
    if (std::find(tidy.begin(), tidy.end(), char(1)) == tidy.end()) return 0;
    // the head's own body-shape and face targets on the layer, under their names (the hair's target of that name if it has one, else a
    // new one, zero on the cards): the skater's weights move the layer with the head it wears, so it stays `lift` out of it. Without them
    // the face sliders / body shape moved the head out through the layer (dark slivers across the forehead).
    std::vector<int> follows(hair.morphs.size(), -1); // per hair target: the head target it takes on the layer
    for (std::size_t k = 0; k < head.morphs.size(); ++k) {
        const auto& t = head.morphs[k];
        if (t.position.size() != hv.size()) continue;
        const auto f = std::find_if(hair.morphs.begin(), hair.morphs.end(), [&](const CasMorphTarget& x) { return x.name == t.name; });
        if (f == hair.morphs.end()) {
            hair.morphs.push_back({t.name, std::vector<std::array<float, 3>>(m.vertices.size(), std::array<float, 3>{0.f, 0.f, 0.f})});
            follows.push_back(static_cast<int>(k));
        } else if (f->position.size() == m.vertices.size()) follows[static_cast<std::size_t>(f - hair.morphs.begin())] = static_cast<int>(k);
    }
    // the layer: the head's points `lift` out along its own (smooth) normals, shared between the layer's triangles, both UV sets on the solid
    // texel (Skate 3's hair programs read the cut-out through the second, TEXCOORD_1), skinned as the nearest hair point
    std::unordered_map<std::uint32_t, std::uint32_t> made;
    const std::size_t hair_points = m.vertices.size();
    const auto point = [&](std::uint32_t h) {
        if (const auto f = made.find(h); f != made.end()) return f->second;
        const auto& src = hv[h];
        V3 n{src.normal[0], src.normal[1], src.normal[2]};
        if (dot(n, n) < 1e-12f) n = sub(at(src), centre); // no normal: straight out from the crown's middle
        if (const float l = std::sqrt(dot(n, n)); l > 1e-12f) n = mul(n, 1.f / l);
        if (dot(n, sub(at(src), centre)) < 0.f) n = mul(n, -1.f);
        std::size_t nearest = 0;
        float best = 1e30f;
        for (std::size_t i = 0; i < hair_points; ++i) {
            const V3 d = sub(at(m.vertices[i]), at(src));
            if (const float dd = dot(d, d); dd < best) { best = dd; nearest = i; }
        }
        auto v = m.vertices[nearest];
        const V3 p = add(at(src), mul(n, lift));
        for (int c = 0; c < 3; ++c) { v.position[c] = p[c]; v.normal[c] = n[c]; }
        v.uv[0] = v.lightmap_uv[0] = solid_uv[0];
        v.uv[1] = v.lightmap_uv[1] = solid_uv[1];
        m.vertices.push_back(v);
        if (m.skin) {
            m.skin->joints.push_back(m.skin->joints[nearest]);
            m.skin->weights.push_back(m.skin->weights[nearest]);
        }
        if (!hair.coord_index.empty()) hair.coord_index.push_back(hair.coord_index[nearest]);
        if (!hair.authored_normal.empty()) hair.authored_normal.push_back({n[0], n[1], n[2]});
        for (std::size_t k = 0; k < hair.morphs.size(); ++k) {
            auto& morph = hair.morphs[k];
            if (morph.position.empty()) continue;
            const int from = follows[k];
            morph.position.push_back(from >= 0 ? head.morphs[static_cast<std::size_t>(from)].position[h] : std::array<float, 3>{0.f, 0.f, 0.f});
        }
        const auto index = static_cast<std::uint32_t>(m.vertices.size() - 1);
        made.emplace(h, index);
        return index;
    };
    std::size_t added = 0;
    for (std::size_t t = 0; t < count; ++t) {
        if (!tidy[t]) continue;
        std::uint32_t corner[3] = {hi[t * 3], hi[t * 3 + 1], hi[t * 3 + 2]};
        // facing out of the head, whatever the head's winding
        const V3 a = at(hv[corner[0]]), b = at(hv[corner[1]]), c = at(hv[corner[2]]);
        if (dot(cross(sub(b, a), sub(c, a)), sub(mul(add(add(a, b), c), 1.f / 3.f), centre)) < 0.f) std::swap(corner[1], corner[2]);
        for (const auto h : corner) m.indices.push_back(point(h));
        ++added;
    }
    return added;
}

void skate1_normal_to_skate3(SkateTexture& normal) {
    for (std::size_t i = 0; i + 3 < normal.rgba.size(); i += 4) {
        const auto x = normal.rgba[i], y = normal.rgba[i + 1];
        normal.rgba[i] = normal.rgba[i + 1] = normal.rgba[i + 2] = y; // y in green (red / blue copies, as Skate 3's maps have it)
        normal.rgba[i + 3] = x;                                       // x in alpha
    }
}

void skate1_gloss_to_diffuse_alpha(SkateTexture& diffuse, const SkateTexture& specular, float gloss_scale) {
    if (!diffuse.width || !diffuse.height || !specular.width || !specular.height || specular.rgba.size() < std::size_t(specular.width) * specular.height * 4) return;
    for (std::uint32_t y = 0; y < diffuse.height; ++y)
        for (std::uint32_t x = 0; x < diffuse.width; ++x) {
            // bilinear: the specular map is smaller (128 / 256 square against a 512 diffuse)
            const float u = (float(x) + .5f) * float(specular.width) / float(diffuse.width) - .5f;
            const float v = (float(y) + .5f) * float(specular.height) / float(diffuse.height) - .5f;
            const int x0 = std::clamp(int(std::floor(u)), 0, int(specular.width) - 1), y0 = std::clamp(int(std::floor(v)), 0, int(specular.height) - 1);
            const int x1 = std::min(x0 + 1, int(specular.width) - 1), y1 = std::min(y0 + 1, int(specular.height) - 1);
            const float fx = std::clamp(u - float(x0), 0.f, 1.f), fy = std::clamp(v - float(y0), 0.f, 1.f);
            const auto red = [&](int sx, int sy) { return float(specular.rgba[(std::size_t(sy) * specular.width + std::size_t(sx)) * 4]); };
            const float r = (red(x0, y0) * (1.f - fx) + red(x1, y0) * fx) * (1.f - fy) + (red(x0, y1) * (1.f - fx) + red(x1, y1) * fx) * fy;
            const std::size_t at = (std::size_t(y) * diffuse.width + x) * 4 + 3;
            if (at < diffuse.rgba.size()) diffuse.rgba[at] = static_cast<std::uint8_t>(std::clamp(std::lround(r * gloss_scale), 0l, 255l));
        }
}

std::optional<SkateTexture> load_foreign_cosmetic_thumbnail(std::string_view key, std::uint32_t width, std::uint32_t height) {
    if (!is_foreign_thumbnail(key) || !width || !height) return std::nullopt;
    const auto source = key.starts_with("skate2/") ? CosmeticSource::skate2 : key.starts_with("skate1/") ? CosmeticSource::skate1 : CosmeticSource::marquee;
    key.remove_prefix(key.find('/') + 1);
    const auto slash = key.find('/');
    if (slash != 16) return std::nullopt; // the material id
    std::uint64_t material = 0;
    for (const char c : key.substr(0, 16)) {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0) return std::nullopt;
        material = material << 4 | static_cast<std::uint64_t>(d);
    }
    const auto rest = std::string(key.substr(slash + 1));
    const auto sources = cas_sources();
    if (!sources) return std::nullopt;
    const ForeignCas* game = nullptr;
    for (const auto& f : sources->foreign) if (f.source == source) game = &f;
    if (!game) return std::nullopt;
    try {
        if (game->thumbnails)
            if (const auto bytes = game->thumbnails->read("data/fe/cas/" + rest + ".rx2")) {
                auto decoded = decode_rx2_ui_textures(*bytes, rest);
                if (!decoded.empty()) {
                    if (decoded.front().width == width && decoded.front().height == height) return std::move(decoded.front());
                    return fit_square(decoded.front(), width, height, false);
                }
            }
        // ==== foreign cosmetics ==== a Skate 1 item's picture built into the game (user 2026-12-01: "pack these icons directly into the
        // exe"): rendered by the game's cosmetic thumbnail tool, Graphics Overhaul off (tools/render_skate1_icons.py), 128 x 128 PNGs in
        // assets/art/skate1_cas_icons/<model>_<variant>.png, each an RCDATA resource "S1_<model>_<variant>" (tools/deck_viewer/CMakeLists.txt)
        // ==== marquee items ==== a marquee item's likewise (tools/render_skate1_icons.py --set marquee): assets/art/marquee_cas_icons/
        // <character>__<part>_<variant>.png, resources "MQ_<character>__<part>_<variant>"
        if (source == CosmeticSource::skate1 || source == CosmeticSource::marquee) {
            const auto slash_at = rest.find_last_of("/\\");
            const auto picture = (source == CosmeticSource::skate1 ? "S1_" : "MQ_") + (slash_at == std::string::npos ? rest : rest.substr(slash_at + 1));
            if (auto icon = decode_image_resource(picture)) {
                if (icon->width == width && icon->height == height) return icon;
                return fit_square(*icon, width, height, false);
            }
        }
        // its own picture: the diffuse map
        const auto m = sources->db->materials.find(material);
        if (m == sources->db->materials.end()) return std::nullopt;
        for (const auto& [channel, id] : m->second.textures)
            if (channel == "diffuse")
                if (const auto bytes = sources->read(cas_texture_path(id))) {
                    auto texture = decode_cas_texture(*bytes, rest);
                    return fit_square(texture, width, height, true);
                }
    } catch (const std::exception&) {}
    return std::nullopt;
}

namespace {

// marquee_deck_texture: a deck's triangles in its own frame. `at` per corner: s along the deck and t across it (-1 .. 1 over the deck),
// h up (metres, the grip side up); `face` 0 the grip, 1 the underside (the graphic), 2 the edge.
struct DeckFace {
    std::array<std::array<float, 3>, 3> at{};
    std::array<std::array<float, 2>, 3> uv{};
    int face = 2;
};
struct DeckFrame {
    int along = 0, across = 1, up = 2;
    float sign = 1.f; // the grip side: +1 when it is towards +up
    std::array<float, 3> centre{}, half{1.f, 1.f, 1.f};
};

// the deck's own points: those on the board's root joint (not the trucks, not the wheels); every point when none is
std::vector<bool> deck_points(const CasPartGeometry& g) {
    std::vector<bool> keep(g.model.vertices.size(), true);
    if (!g.model.skin || g.model.skin->joints.size() != keep.size() || g.model.skin->weights.size() != keep.size()) return keep;
    const auto& s = *g.model.skin;
    std::size_t kept = 0;
    for (std::size_t v = 0; v < keep.size(); ++v) {
        std::size_t best = 0;
        for (std::size_t k = 1; k < 4; ++k)
            if (s.weights[v][k] > s.weights[v][best]) best = k;
        const auto j = s.joints[v][best];
        keep[v] = j < s.joint_names.size() && lower(s.joint_names[j]).find("skateboard") != std::string::npos;
        kept += keep[v] ? 1 : 0;
    }
    if (!kept) std::fill(keep.begin(), keep.end(), true);
    return keep;
}

DeckFrame deck_frame(const CasPartGeometry& g, const std::vector<bool>& keep) {
    std::array<float, 3> low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    for (std::size_t v = 0; v < g.model.vertices.size(); ++v)
        if (keep[v])
            for (std::size_t a = 0; a < 3; ++a)
                low[a] = std::min(low[a], g.model.vertices[v].position[a]), high[a] = std::max(high[a], g.model.vertices[v].position[a]);
    DeckFrame f;
    std::array<float, 3> extent{};
    for (std::size_t a = 0; a < 3; ++a) {
        extent[a] = high[a] - low[a];
        f.centre[a] = 0.5f * (high[a] + low[a]);
        f.half[a] = std::max(0.5f * extent[a], 1e-4f);
    }
    f.along = static_cast<int>(std::max_element(extent.begin(), extent.end()) - extent.begin());
    f.up = static_cast<int>(std::min_element(extent.begin(), extent.end()) - extent.begin());
    f.across = 3 - f.along - f.up;
    double under = 0.0; // the trucks and wheels hang under the deck
    std::size_t n = 0;
    for (std::size_t v = 0; v < g.model.vertices.size(); ++v)
        if (!keep[v]) under += g.model.vertices[v].position[f.up] - f.centre[static_cast<std::size_t>(f.up)], ++n;
    f.sign = n && under > 0.0 ? -1.f : 1.f;
    return f;
}

// p's weights on the triangle a b c (2D); false when it is degenerate
bool deck_barycentric(const std::array<float, 2>& a, const std::array<float, 2>& b, const std::array<float, 2>& c, const std::array<float, 2>& p,
                      std::array<float, 3>& w) {
    const float d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
    if (std::abs(d) < 1e-12f) return false;
    w[0] = ((b[1] - c[1]) * (p[0] - c[0]) + (c[0] - b[0]) * (p[1] - c[1])) / d;
    w[1] = ((c[1] - a[1]) * (p[0] - c[0]) + (a[0] - c[0]) * (p[1] - c[1])) / d;
    w[2] = 1.f - w[0] - w[1];
    return true;
}

std::vector<DeckFace> deck_faces(const CasPartGeometry& g, const std::vector<bool>& keep, const DeckFrame& f) {
    const auto& vertices = g.model.vertices;
    const auto& indices = g.model.indices;
    std::vector<DeckFace> out;
    std::vector<float> up; // each face's normal, its up part
    const auto al = static_cast<std::size_t>(f.along), ac = static_cast<std::size_t>(f.across), u = static_cast<std::size_t>(f.up);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        if (!keep[indices[i]] || !keep[indices[i + 1]] || !keep[indices[i + 2]]) continue;
        DeckFace d;
        std::array<std::array<float, 3>, 3> p{};
        for (std::size_t c = 0; c < 3; ++c) {
            const auto& v = vertices[indices[i + c]];
            p[c] = {v.position[0], v.position[1], v.position[2]};
            d.at[c] = {(p[c][al] - f.centre[al]) / f.half[al], (p[c][ac] - f.centre[ac]) / f.half[ac], (p[c][u] - f.centre[u]) * f.sign};
            d.uv[c] = {v.uv[0], v.uv[1]};
        }
        const std::array<float, 3> e1{p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]}, e2{p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
        const std::array<float, 3> n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-12f) continue;
        up.push_back(n[u] * f.sign / len);
        out.push_back(d);
    }
    // Which side, not by the normal's sign: the decks' triangles are not wound one way, and a marquee deck carries its trucks' baseplates
    // under it (lying faces too). A face standing on end (its normal less than 60 degrees from level) is the edge; a lying one is the grip
    // when no other lying face is above its middle (deck_layer), else the underside (deck_spot reads the second face down there).
    for (std::size_t i = 0; i < out.size(); ++i) out[i].face = std::abs(up[i]) < 0.5f ? 2 : 0;
    std::vector<int> layer(out.size(), 0);
    for (std::size_t i = 0; i < out.size(); ++i)
        if (out[i].face != 2) {
            const std::array<float, 2> p{(out[i].at[0][0] + out[i].at[1][0] + out[i].at[2][0]) / 3.f, (out[i].at[0][1] + out[i].at[1][1] + out[i].at[2][1]) / 3.f};
            const float h = (out[i].at[0][2] + out[i].at[1][2] + out[i].at[2][2]) / 3.f;
            for (std::size_t k = 0; k < out.size() && !layer[i]; ++k) {
                if (k == i || out[k].face == 2) continue;
                std::array<float, 3> w{};
                const auto& d = out[k];
                if (deck_barycentric({d.at[0][0], d.at[0][1]}, {d.at[1][0], d.at[1][1]}, {d.at[2][0], d.at[2][1]}, p, w) && w[0] >= -1e-4f && w[1] >= -1e-4f &&
                    w[2] >= -1e-4f && w[0] * d.at[0][2] + w[1] * d.at[1][2] + w[2] * d.at[2][2] > h + 1e-4f)
                    layer[i] = 1;
            }
        }
    for (std::size_t i = 0; i < out.size(); ++i)
        if (out[i].face != 2) out[i].face = layer[i];
    return out;
}

// marquee_deck_texture: a deck's map spot at (s, t) on a face. The lying faces (grip and underside together) in a 32 x 32 grid over (s, t);
// the grip is the top lying face there, the underside the next one down (a truck's baseplate lower still); else the nearest face of that
// kind (its weights clamped).
class DeckLookup {
public:
    explicit DeckLookup(const std::vector<DeckFace>& faces) : faces_(faces), grid_(cells * cells) {
        for (std::size_t i = 0; i < faces.size(); ++i) {
            const auto& d = faces[i];
            of_face_[static_cast<std::size_t>(d.face)].push_back(i);
            if (d.face == 2) continue;
            const float s0 = std::min({d.at[0][0], d.at[1][0], d.at[2][0]}), s1 = std::max({d.at[0][0], d.at[1][0], d.at[2][0]});
            const float t0 = std::min({d.at[0][1], d.at[1][1], d.at[2][1]}), t1 = std::max({d.at[0][1], d.at[1][1], d.at[2][1]});
            for (int y = cell(t0); y <= cell(t1); ++y)
                for (int x = cell(s0); x <= cell(s1); ++x) grid_[static_cast<std::size_t>(y * cells + x)].push_back(i);
        }
    }
    std::optional<std::array<float, 2>> operator()(int face, float s, float t) const {
        auto f = static_cast<std::size_t>(face);
        if (of_face_[f].empty()) f = !of_face_[0].empty() ? 0 : !of_face_[1].empty() ? 1 : 2;
        if (of_face_[f].empty()) return std::nullopt;
        const std::array<float, 2> p{s, t};
        std::array<float, 3> w{};
        const auto uv_at = [](const DeckFace& d, std::array<float, 3> b) {
            for (auto& x : b) x = std::max(x, 0.f);
            const float sum = std::max(b[0] + b[1] + b[2], 1e-6f);
            return std::array<float, 2>{(b[0] * d.uv[0][0] + b[1] * d.uv[1][0] + b[2] * d.uv[2][0]) / sum,
                                        (b[0] * d.uv[0][1] + b[1] * d.uv[1][1] + b[2] * d.uv[2][1]) / sum};
        };
        if (f != 2) {
            struct Under { float h; std::size_t face; std::array<float, 3> w; };
            std::vector<Under> under; // the lying faces over (s, t), highest first
            for (const auto i : grid_[static_cast<std::size_t>(cell(t) * cells + cell(s))]) {
                const auto& d = faces_[i];
                if (deck_barycentric({d.at[0][0], d.at[0][1]}, {d.at[1][0], d.at[1][1]}, {d.at[2][0], d.at[2][1]}, p, w) && w[0] >= -1e-4f && w[1] >= -1e-4f &&
                    w[2] >= -1e-4f)
                    under.push_back({w[0] * d.at[0][2] + w[1] * d.at[1][2] + w[2] * d.at[2][2], i, w});
            }
            std::sort(under.begin(), under.end(), [](const Under& a, const Under& b) { return a.h > b.h; });
            // (two faces at one height are one surface split at a shared edge: the next one down is past them)
            std::size_t pick = 0;
            if (f == 1)
                while (pick < under.size() && under[pick].h > under.front().h - 1e-3f) ++pick;
            if (pick < under.size()) return uv_at(faces_[under[pick].face], under[pick].w);
        }
        std::size_t best = of_face_[f].front();
        float nearest = 1e30f;
        for (const auto i : of_face_[f]) {
            const auto& d = faces_[i];
            const float cs = (d.at[0][0] + d.at[1][0] + d.at[2][0]) / 3.f, ct = (d.at[0][1] + d.at[1][1] + d.at[2][1]) / 3.f;
            const float dist = (cs - s) * (cs - s) + (ct - t) * (ct - t);
            if (dist < nearest) nearest = dist, best = i;
        }
        const auto& d = faces_[best];
        if (f != 2 && deck_barycentric({d.at[0][0], d.at[0][1]}, {d.at[1][0], d.at[1][1]}, {d.at[2][0], d.at[2][1]}, p, w)) return uv_at(d, w);
        return uv_at(d, {1.f, 1.f, 1.f}); // an edge face stands on end over (s, t): its middle
    }

private:
    static constexpr int cells = 32;
    static int cell(float x) { return std::clamp(static_cast<int>((x + 1.05f) / 2.1f * cells), 0, cells - 1); }
    const std::vector<DeckFace>& faces_;
    std::vector<std::vector<std::size_t>> grid_;
    std::array<std::vector<std::size_t>, 3> of_face_;
};

std::array<float, 4> sample_bilinear(const SkateTexture& t, float u, float v) {
    std::array<float, 4> out{};
    if (!t.width || !t.height || t.rgba.size() < std::size_t(t.width) * t.height * 4) return out;
    u -= std::floor(u), v -= std::floor(v);
    const float x = u * static_cast<float>(t.width) - 0.5f, y = v * static_cast<float>(t.height) - 0.5f;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
    for (int k = 0; k < 4; ++k) {
        const int px = std::clamp(x0 + (k & 1), 0, static_cast<int>(t.width) - 1), py = std::clamp(y0 + (k >> 1), 0, static_cast<int>(t.height) - 1);
        const float w = ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
        const auto* s = &t.rgba[(static_cast<std::size_t>(py) * t.width + static_cast<std::size_t>(px)) * 4];
        for (std::size_t c = 0; c < 4; ++c) out[c] += w * s[c];
    }
    return out;
}

} // namespace

SkateTexture marquee_deck_texture(const SkateTexture& atlas, const CasPartGeometry& board, const CasPartGeometry& deck, std::uint32_t size) {
    const auto board_keep = deck_points(board), deck_keep = deck_points(deck);
    const auto from_frame = deck_frame(board, board_keep);
    auto to_frame = deck_frame(deck, deck_keep);
    if (to_frame.up == from_frame.up) to_frame.sign = from_frame.sign; // a deck alone has no trucks to tell its grip side: both boards share the rig's frame
    const auto from = deck_faces(board, board_keep, from_frame), to = deck_faces(deck, deck_keep, to_frame);
    const DeckLookup spot(from), to_spot(to);
    // the deck laid out; `turned`: the marquee deck read end for end (turned 180 degrees about its up)
    const auto lay = [&](bool turned) {
    SkateTexture out;
    out.name = atlas.name + "_deck";
    out.width = out.height = size;
    out.colour_space = atlas.colour_space;
    out.rgba.assign(static_cast<std::size_t>(size) * size * 4, 0);
    std::vector<std::uint8_t> done(static_cast<std::size_t>(size) * size, 0);
    const float side = static_cast<float>(size);
    for (const auto& d : to) {
        float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
        for (const auto& uv : d.uv) u0 = std::min(u0, uv[0]), u1 = std::max(u1, uv[0]), v0 = std::min(v0, uv[1]), v1 = std::max(v1, uv[1]);
        const int x0 = std::max(0, static_cast<int>(std::floor(u0 * side - 0.5f))), x1 = std::min(static_cast<int>(size) - 1, static_cast<int>(std::ceil(u1 * side)));
        const int y0 = std::max(0, static_cast<int>(std::floor(v0 * side - 0.5f))), y1 = std::min(static_cast<int>(size) - 1, static_cast<int>(std::ceil(v1 * side)));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                std::array<float, 3> w{};
                const std::array<float, 2> p{(static_cast<float>(x) + 0.5f) / side, (static_cast<float>(y) + 0.5f) / side};
                if (!deck_barycentric(d.uv[0], d.uv[1], d.uv[2], p, w) || w[0] < -1e-3f || w[1] < -1e-3f || w[2] < -1e-3f) continue;
                const float s = w[0] * d.at[0][0] + w[1] * d.at[1][0] + w[2] * d.at[2][0], t = w[0] * d.at[0][1] + w[1] * d.at[1][1] + w[2] * d.at[2][1];
                const auto uv = turned ? spot(d.face, -s, -t) : spot(d.face, s, t);
                if (!uv) continue;
                const auto c = sample_bilinear(atlas, (*uv)[0], (*uv)[1]);
                const auto at = static_cast<std::size_t>(y) * size + static_cast<std::size_t>(x);
                for (std::size_t k = 0; k < 4; ++k) out.rgba[at * 4 + k] = static_cast<std::uint8_t>(std::clamp(c[k] + 0.5f, 0.f, 255.f));
                done[at] = 1;
            }
    }
    // past the faces' edges: the colour beside them (eight steps out), the rest the deck's average (no seam where a mip reads past an edge)
    for (int pass = 0; pass < 8; ++pass) {
        auto next = done;
        for (std::uint32_t y = 0; y < size; ++y)
            for (std::uint32_t x = 0; x < size; ++x) {
                const auto at = static_cast<std::size_t>(y) * size + x;
                if (done[at]) continue;
                std::array<unsigned, 4> sum{};
                unsigned n = 0;
                const auto take = [&](std::uint32_t nx, std::uint32_t ny) {
                    const auto o = static_cast<std::size_t>(ny) * size + nx;
                    if (!done[o]) return;
                    for (std::size_t k = 0; k < 4; ++k) sum[k] += out.rgba[o * 4 + k];
                    ++n;
                };
                if (x > 0) take(x - 1, y);
                if (x + 1 < size) take(x + 1, y);
                if (y > 0) take(x, y - 1);
                if (y + 1 < size) take(x, y + 1);
                if (!n) continue;
                for (std::size_t k = 0; k < 4; ++k) out.rgba[at * 4 + k] = static_cast<std::uint8_t>(sum[k] / n);
                next[at] = 1;
            }
        done = std::move(next);
    }
    std::array<double, 4> mean{};
    std::size_t filled = 0;
    for (std::size_t i = 0; i < done.size(); ++i)
        if (done[i]) {
            for (std::size_t k = 0; k < 4; ++k) mean[k] += out.rgba[i * 4 + k];
            ++filled;
        }
    for (std::size_t i = 0; i < done.size(); ++i)
        if (!done[i])
            for (std::size_t k = 0; k < 4; ++k) out.rgba[i * 4 + k] = filled ? static_cast<std::uint8_t>(mean[k] / static_cast<double>(filled)) : 128;
    return out;
    };
    // Which way round: the graphic runs along the deck as its atlas holds it (upright, as Skate 3's decks' maps hold theirs: u along the
    // deck). Some marquee boards carry theirs end for end on the mesh (ai_skater_02's "ZERO" came out upside down beside "KROOKED" and
    // "BAKER"; a fit of the underside's coordinates does not tell, its baseplates and kicks muddle it): along the middle of the underside,
    // from 40 % of the way to one end to 40 % of the way to the other, the map's u grows one way on the marquee deck and the other on
    // Skate 3's: the deck is read turned 180 degrees about its up.
    const auto run = [](const DeckLookup& lookup) {
        const auto a = lookup(1, -0.4f, 0.f), b = lookup(1, 0.4f, 0.f);
        return a && b ? (*b)[0] - (*a)[0] : 0.f;
    };
    const float from_run = run(spot), to_run = run(to_spot);
    if (char* debug = nullptr; _dupenv_s(&debug, nullptr, "SKATE3_DECK_DEBUG") == 0 && debug && (std::free(debug), true))
        std::printf("DECK %s: the underside's u from end to end %.3f on the marquee deck, %.3f on Skate 3's\n", atlas.name.c_str(), from_run, to_run);
    return lay(from_run * to_run < 0.f);
}

// ==== griptape ==== (griptape.hpp) the deck map's texels under the grip faces, with a margin of 6 texels no other face reads
GripTexels deck_grip_texels(const CasPartGeometry& deck, std::uint32_t width, std::uint32_t height) {
    GripTexels out;
    out.width = width, out.height = height;
    out.on.assign(std::size_t(width) * height, 0);
    out.at.assign(out.on.size(), {0.f, 0.f});
    const auto keep = deck_points(deck);
    auto frame = deck_frame(deck, keep);
    out.aspect = frame.half[static_cast<std::size_t>(frame.along)] / frame.half[static_cast<std::size_t>(frame.across)];
    auto faces = deck_faces(deck, keep, frame);
    const auto middle = [&] { // the grip faces' mean v: the map's top half is the grip (a deck alone has no trucks to tell its up side by)
        float sum = 0.f, n = 0.f;
        for (const auto& d : faces) if (d.face == 0) for (const auto& uv : d.uv) sum += uv[1], n += 1.f;
        return n > 0.f ? sum / n : 1.f;
    };
    if (middle() > .5f) { frame.sign = -frame.sign; faces = deck_faces(deck, keep, frame); }
    std::vector<std::uint8_t> taken(out.on.size(), 0);
    for (const int pass : {0, 1}) // the grip, then what the other faces read (where both do, the grip keeps it)
        for (const auto& d : faces) {
            const bool grip = d.face == 0 && (d.uv[0][0] + d.uv[1][0] + d.uv[2][0]) / 3.f < .905f; // the rim's up-facing bevel reads the ply's strips (u > .91)
            if (grip != (pass == 0)) continue;
            const float w = static_cast<float>(width), h = static_cast<float>(height);
            const int x0 = std::max(0, static_cast<int>(std::floor(std::min({d.uv[0][0], d.uv[1][0], d.uv[2][0]}) * w - .5f)));
            const int x1 = std::min(static_cast<int>(width) - 1, static_cast<int>(std::ceil(std::max({d.uv[0][0], d.uv[1][0], d.uv[2][0]}) * w)));
            const int y0 = std::max(0, static_cast<int>(std::floor(std::min({d.uv[0][1], d.uv[1][1], d.uv[2][1]}) * h - .5f)));
            const int y1 = std::min(static_cast<int>(height) - 1, static_cast<int>(std::ceil(std::max({d.uv[0][1], d.uv[1][1], d.uv[2][1]}) * h)));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    std::array<float, 3> b{};
                    const std::array<float, 2> p{(static_cast<float>(x) + .5f) / w, (static_cast<float>(y) + .5f) / h};
                    if (!deck_barycentric(d.uv[0], d.uv[1], d.uv[2], p, b) || b[0] < -1e-3f || b[1] < -1e-3f || b[2] < -1e-3f) continue;
                    const auto at = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
                    if (pass) { taken[at] = 1; continue; }
                    out.on[at] = 1;
                    for (std::size_t k = 0; k < 2; ++k) out.at[at][k] = b[0] * d.at[0][k] + b[1] * d.at[1][k] + b[2] * d.at[2][k];
                    out.at[at][0] = -out.at[at][0]; // (seen from above a picture is not mirrored)
                }
        }
    for (int step = 0; step < 6; ++step) {
        const auto was = out.on;
        for (std::uint32_t y = 0; y < height; ++y)
            for (std::uint32_t x = 0; x < width; ++x) {
                const auto at = std::size_t(y) * width + x;
                if (was[at] || taken[at]) continue;
                for (const auto from : {x > 0 ? at - 1 : at, x + 1 < width ? at + 1 : at, y > 0 ? at - width : at, y + 1 < height ? at + width : at})
                    if (was[from]) { out.on[at] = 2; out.at[at] = out.at[from]; break; }
            }
    }
    // the eight bolt heads, where Skate 3's own deck maps draw them
    constexpr std::array<std::array<float, 2>, 8> bolts{{{199.5f, 201.5f}, {259.5f, 200.5f}, {200.5f, 312.5f}, {261.5f, 314.f},
                                                         {664.f, 197.f}, {723.5f, 197.5f}, {665.5f, 306.5f}, {724.f, 306.5f}}};
    for (std::uint32_t y = 0; y < height / 2; ++y)
        for (std::uint32_t x = 0; x < width; ++x)
            for (const auto& b : bolts) {
                const float dx = ((static_cast<float>(x) + .5f) / static_cast<float>(width) * 1024.f - b[0]) / 6.f;
                const float dy = ((static_cast<float>(y) + .5f) / static_cast<float>(height) * 1024.f - b[1]) / 12.5f;
                if (auto& on = out.on[std::size_t(y) * width + x]; on && dx * dx + dy * dy <= 1.f) on = 3;
            }
    return out;
}

} // namespace skate3::assets
