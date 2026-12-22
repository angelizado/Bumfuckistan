// SPDX-License-Identifier: GPL-3.0-only
// Create-A-Skater: a port of TU3's Sk8::FE::FrontEndState_CaC (FE state 15) and the part database / record / filters it reads.
// Every rule names its TU3 function; research/CREATE_A_SKATER.md has the evidence. HOST stand-ins are marked.
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/face_hair.hpp"
#include "skate3/assets/griptape.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/assets/apt_script.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/cas_unlock_policy.hpp"
#include "skate3/assets/fe_format.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/assets/native_unlock_save.hpp"
#include "skate3/assets/profile_save.hpp"
#include "skate3/assets/save_cac_recipe.hpp"
#include "skate3/assets/save_icon_state.hpp"
#include "skate3/assets/pause_submenus.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <fstream>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>

namespace skate3::assets::cac {
namespace {
constexpr std::array<const char*, slot_count> kSlotNames{
    "Arm", "Leg", "Hair", "Rostral", "Torso", "Feet", "Accessory", "Equipment", "Skeleton", "Organ", "Misc", "SkateBoard",
    "SkateTruck", "SkateWheel", "Beard", "Pants", "Underwear", "Sock", "Hat", "Belt", "Glasses", "WristItem", "InnerTorso",
    "OuterTorso", "Piercings", "Jewellery"};
std::vector<std::string> split(const std::string& line, char sep) {
    std::vector<std::string> out;
    std::size_t a = 0;
    for (;;) {
        const auto b = line.find(sep, a);
        out.push_back(line.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos) return out;
        a = b + 1;
    }
}
std::uint8_t flag_value(const std::string& v) {
    if (v == "-" || v.empty()) return missing8;
    std::string l = v;
    for (auto& c : l) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return (l == "true" || l == "yes" || l == "1") ? 1 : 0;
}
std::uint64_t hex64(std::string_view s) { return std::strtoull(std::string(s).c_str(), nullptr, 16); }
} // namespace

const char* slot_name(int slot) { return slot >= 0 && slot < slot_count ? kSlotNames[static_cast<std::size_t>(slot)] : "?"; }
std::string extra_slot_name(int slot, std::size_t k) { return std::string(slot_name(slot)) + "_" + std::to_string(k); } // ==== multi-select ==== (HOST)
std::vector<int> Record::worn(int slot) const {
    std::vector<int> out;
    if (installed[static_cast<std::size_t>(slot)] >= 0) {
        out.push_back(installed[static_cast<std::size_t>(slot)]);
        out.insert(out.end(), extras[static_cast<std::size_t>(slot)].begin(), extras[static_cast<std::size_t>(slot)].end());
    }
    return out;
}
void Record::set_worn(int slot, const std::vector<int>& parts) {
    installed[static_cast<std::size_t>(slot)] = parts.empty() ? -1 : parts.front();
    extras[static_cast<std::size_t>(slot)].assign(parts.empty() ? parts.end() : parts.begin() + 1, parts.end());
}

const std::string& PartDb::string(std::uint16_t id) const {
    static const std::string empty;
    return id < strings_.size() ? strings_[id] : empty;
}
std::uint16_t PartDb::index(std::string_view text) const {
    const auto i = ids_.find(std::string(text));
    return i == ids_.end() ? missing16 : i->second;
}
const Part* PartDb::find(std::string_view model, std::string_view material) const {
    const auto i = by_id_.find(std::string(model) + ':' + std::string(material));
    return i == by_id_.end() ? nullptr : &parts[static_cast<std::size_t>(i->second)];
}
PartDb::Gender PartDb::gender(const Part& p) const {
    const auto& g = text(p, Field::gender);
    return g == "female" ? female : g == "male" ? male : unisex;
}
std::uint16_t PartDb::wear_style_group(const Part& p) const { // GetWearStyleGroupID 0x82DDD020
    if (p.fields[style_subcategory] != missing16) return p.fields[style_subcategory];
    return p.slot == hat ? p.fields[material_variant_name] : missing16;
}
std::vector<int> PartDb::wear_style_parts(const Part& p) const { // GetAllPartsInWearStyleGroup 0x82DDB908
    const auto key = wear_style_group(p);
    if (key == missing16) return {p.index};
    std::vector<int> out;
    for (const int i : by_slot[static_cast<std::size_t>(p.slot)]) {
        const auto& c = parts[static_cast<std::size_t>(i)];
        if (c.fields[Field::gender] == p.fields[Field::gender] && wear_style_group(c) == key) out.push_back(i);
    }
    return out;
}
void PartDb::clear() {
    parts.clear();
    for (auto& s : by_slot) s.clear();
    strings_.clear();
    ids_.clear();
    by_id_.clear();
    undershirt_of_.clear();
    undershirt_source_.clear();
    mounted_ = {0};
    loaded_ = 0;
}
std::uint16_t PartDb::intern(const std::string& v) {
    if (v == "-" || v.empty()) return missing16;
    const auto [it, added] = ids_.try_emplace(v, static_cast<std::uint16_t>(strings_.size()));
    if (added) strings_.push_back(v);
    return it->second;
}
void PartDb::add(Part p) {
    // ==== foreign cosmetics ==== a custom pack's item (the Y filter's "Custom Cosmetics"), also one made on a Skate 2 / Skate 1 / marquee
    // model (user 2026-12-02: "allow any of the skate 1-2 or marquee available with the right code"): its part is a copy of that model's
    if (is_custom_cosmetic_material(hex64(p.material)) || is_custom_cosmetic_model(hex64(p.model))) p.source = CosmeticSource::custom;
    p.index = static_cast<int>(parts.size());
    by_slot[static_cast<std::size_t>(p.slot)].push_back(p.index);
    by_id_[p.model + ':' + p.material] = p.index;
    parts.push_back(std::move(p));
}
// ==== undershirt ==== (HOST, create_skater.hpp)
bool PartDb::undershirt_eligible(const Part& tee) const {
    if (tee.slot != outer_torso || tee.flag(is_skinned) || tee.source == CosmeticSource::skate1) return false; // (Skate 1's shirt UVs are its own)
    const auto& top = text(tee, top_type);
    if (top != "tshirt" && top != "ls_tshirt") return false;
    // a colour mask blank takes its colour from the top's colour row, which an undershirt has none of (a pack item is tinted whole
    // by its own colour, and starts in its own colours)
    if (tee.flag(is_colourizable) && !is_custom_cosmetic_material(hex64(tee.material))) return false;
    return gender(tee) != unisex;
}
int PartDb::undershirt_default(bool male) const {
    for (const int i : by_slot[inner_torso]) {
        const auto& p = parts[static_cast<std::size_t>(i)];
        const auto g = gender(p);
        if (p.flag(is_default) && (male ? g != female : g != Gender::male)) return i;
    }
    return -1;
}
std::size_t PartDb::add_undershirt_parts() {
    undershirt_of_.clear();
    undershirt_source_.clear();
    const int base_male = undershirt_default(true), base_female = undershirt_default(false);
    if (base_male < 0 && base_female < 0) return 0;
    std::size_t added = 0;
    const std::size_t count = parts.size();
    for (std::size_t i = 0; i < count; ++i) { // parts grows below: no reference into it is kept across add()
        if (!undershirt_eligible(parts[i])) continue;
        const int base = gender(parts[i]) == Gender::male ? base_male : base_female;
        if (base < 0) continue;
        Part inner = parts[static_cast<std::size_t>(base)]; // the retail inner torso's fit, cut and arms: only its picture changes
        inner.index = -1;
        inner.material = parts[i].material;
        inner.thumbnail = parts[i].thumbnail;
        inner.flags[is_default] = 0;
        const int tee = parts[i].index;
        if (const auto* same = find(inner.model, inner.material)) { // the same picture on another T-shirt model (a wear style shares its material)
            undershirt_of_[tee] = same->index;
            undershirt_source_.try_emplace(same->index, tee);
            continue;
        }
        add(std::move(inner));
        undershirt_of_[tee] = parts.back().index;
        undershirt_source_[parts.back().index] = tee;
        ++added;
    }
    return added;
}
const Part* PartDb::undershirt(const Part& tee) const {
    const auto i = undershirt_of_.find(tee.index);
    return i == undershirt_of_.end() ? nullptr : &parts[static_cast<std::size_t>(i->second)];
}
bool is_smoking_prop(const Part& p) { return p.slot == equipment && p.model == "534d024e704b62be"; } // ==== cigarette smoke ==== (HOST)
const Part* PartDb::undershirt_source(const Part& inner) const {
    const auto i = undershirt_source_.find(inner.index);
    return i == undershirt_source_.end() ? nullptr : &parts[static_cast<std::size_t>(i->second)];
}
bool PartDb::dlc_owned(const Part& p) const {
    const auto& id = text(p, dlc_id);
    if (id.empty()) return true;
    const int version = std::atoi(id.c_str()); // GetParts: ConvertAToI(DlcID) -> sub_825806C8
    return version <= loaded_ && std::find(mounted_.begin(), mounted_.end(), version) != mounted_.end();
}
namespace {
// tools/cas/cas_export.py's column names (FLAGS, STRINGS, FLOAT4): the cas_db ud names of Part's flags / fields / stamps
constexpr std::array<const char*, flag_count> kFlagNames{
    "IsColourizable", "IsDefault", "IsDefaultWearStyle", "IsLayeredType", "IsLogoable", "IsNecklaceRemoved", "IsSkinned",
    "IsTattooViewingChoice", "IsUsedInGame"};
constexpr std::array<const char*, field_count> kFieldNames{
    "AlternateMaterialName", "ArmModelRequired", "ArmModelType", "CostCategory", "CostumeID", "DeckColour", "DescriptionID",
    "DlcID", "EyebrowColour", "EyebrowStyle", "EyeColour", "FacialHairColour", "FacialHairStyle", "Gender", "HairlineShadowColour",
    "HairlineShadowStyle", "HairModelType", "HairStyle", "HatOrientation", "HatType", "InnerCutType", "InnerCutTypeRequired",
    "LegModelRequired", "LegModelType", "Location", "ManufacturerID", "MaterialVariantName", "ModelName", "OuterTorsoMaterial",
    "OuterTorsoModel", "RequiresHairlineShadowStyle", "RequiresHairModelType", "RequiresRemovalOfComponents",
    "RequiresSockStyle", "SkinNormal", "SkinTone", "SockStyle", "SponsorUnlock", "StyleSubcategory", "SupportsWristItem",
    "TattooCategory", "TopType", "Unlock", "WearStyle"};
constexpr std::array<const char*, 5> kStampNames{"StampBorderConstraint", "StampUVConstraintQ1", "StampUVConstraintQ2",
                                                 "StampUVConstraintQ3", "StampUVConstraintQ4"};
void read_float4(const std::string& v, std::array<float, 4>& s) {
    if (v == "-" || v.empty()) return;
    std::istringstream fs(v);
    char comma;
    fs >> s[0] >> comma >> s[1] >> comma >> s[2] >> comma >> s[3];
}
std::string hex16_id(std::uint64_t v) {
    char out[17];
    std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(v));
    return out;
}
} // namespace
bool PartDb::load(const CasDb& db, std::vector<int> mounted, int loaded) {
    clear();
    mounted_ = std::move(mounted);
    loaded_ = loaded;
    for (const auto asset : db.model_order) {
        if (foreign_model_source(asset) != CosmeticSource::skate3) continue; // ==== foreign cosmetics ==== merged models: add_foreign_parts
        const auto& m = db.models.at(asset);
        const int slot = static_cast<int>(std::find(kSlotNames.begin(), kSlotNames.end(), m.slot) - kSlotNames.begin());
        if (slot >= slot_count) continue;
        const auto lod0 = std::find_if(m.lods.begin(), m.lods.end(), [](const CasDbModel::Lod& l) { return l.index == 0; });
        if (lod0 == m.lods.end()) continue;
        for (const auto& inst : lod0->instances)
            for (const auto& [material, variant] : inst) {
                // ==== item codes ==== a custom pack's item on this model (apply_custom_cosmetics lists its material in LOD 0): its part is
                // add_custom_cosmetic_parts', not a game row (taken for one, it was hidden as an in-game variant and the item never listed)
                if (is_custom_cosmetic_material(material)) continue;
                std::unordered_map<std::string, std::string> f = m.attributes; // the model's ud, the material's non-empty ones over it
                if (const auto mat = db.materials.find(material); mat != db.materials.end())
                    for (const auto& [k, v] : mat->second.attributes)
                        if (!v.empty()) f[k] = v;
                if (f["ModelName"].empty()) f["ModelName"] = m.name;
                f["MaterialVariantName"] = variant;
                const auto value = [&](const char* k) {
                    const auto at = f.find(k);
                    std::string v = at == f.end() ? std::string() : at->second;
                    for (auto& c : v) if (c == '\t' || c == '\n') c = ' '; // cas_export.py cell()
                    return v;
                };
                Part p;
                p.slot = slot;
                p.model = hex16_id(asset);
                p.material = hex16_id(material);
                const auto cost = value("Cost");
                p.cost = cost.empty() ? 0xFFFFFFFFu : static_cast<std::uint32_t>(std::strtoul(cost.c_str(), nullptr, 10));
                for (int k = 0; k < flag_count; ++k) p.flags[static_cast<std::size_t>(k)] = flag_value(value(kFlagNames[static_cast<std::size_t>(k)]));
                for (int k = 0; k < field_count; ++k) p.fields[static_cast<std::size_t>(k)] = intern(value(kFieldNames[static_cast<std::size_t>(k)]));
                for (std::size_t k = 0; k < p.stamp.size(); ++k) read_float4(value(kStampNames[k]), p.stamp[k]);
                // GetThumbnailPath: feet use the skater's gender ('*'), gendered parts their own
                const auto gender = value("Gender");
                std::string thumb = (m.slot == "Feet" ? std::string("*/") : gender == "male" || gender == "female" ? gender + "/" : std::string()) +
                                    m.slot + "/" + m.name + "_" + variant;
                for (auto& c : thumb) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                p.thumbnail = thumb;
                add(std::move(p));
            }
    }
    return !parts.empty();
}
// ==== foreign cosmetics ==== (HOST, create_skater.hpp)
std::size_t PartDb::add_foreign_parts(const CasDb& db, std::span<const std::uint64_t> models, CosmeticSource source) {
    const char* prefix = source == CosmeticSource::skate1 ? "s1:" : source == CosmeticSource::marquee ? "mq:" : "s2:"; // ==== marquee items ====
    std::size_t added = 0;
    for (const auto asset : models) {
        const auto found = db.models.find(asset);
        if (found == db.models.end()) continue;
        const auto& m = found->second;
        const int slot = static_cast<int>(std::find(kSlotNames.begin(), kSlotNames.end(), m.slot) - kSlotNames.begin());
        if (slot >= slot_count) continue;
        const auto lod0 = std::find_if(m.lods.begin(), m.lods.end(), [](const CasDbModel::Lod& l) { return l.index == 0; });
        if (lod0 == m.lods.end()) continue;
        for (const auto& inst : lod0->instances)
            for (const auto& [material, variant] : inst) {
                // ==== item codes ==== a custom pack's item on this model (apply_custom_cosmetics lists its material in LOD 0): its part is
                // add_custom_cosmetic_parts', not a game row (taken for one, it was hidden as an in-game variant and the item never listed)
                if (is_custom_cosmetic_material(material)) continue;
                std::unordered_map<std::string, std::string> f = m.attributes; // the model's ud, the material's non-empty ones over it
                if (const auto mat = db.materials.find(material); mat != db.materials.end())
                    for (const auto& [k, v] : mat->second.attributes)
                        if (!v.empty()) f[k] = v;
                if (f["ModelName"].empty()) f["ModelName"] = m.name;
                f["MaterialVariantName"] = variant;
                const auto value = [&](const char* k) {
                    const auto at = f.find(k);
                    std::string v = at == f.end() ? std::string() : at->second;
                    for (auto& c : v) if (c == '\t' || c == '\n') c = ' ';
                    return v;
                };
                // a garment's skinned (bare) variant: never worn. ==== body base ==== a bare torso of its own, arms, legs, a head, eyes: body
                // skins of that game, worn only when the skater's body is that game's (Assembler::body; never in a list: no top type, no list
                // for those slots)
                if (flag_value(value("IsSkinned")) == 1 && slot == outer_torso && !value("TopType").empty()) continue;
                Part p;
                p.slot = slot;
                p.source = source;
                p.model = hex16_id(asset);
                p.material = hex16_id(material);
                p.head_mask = slot == equipment && !value("MarqueeHead").empty(); // ==== marquee items ==== the Deerman's balaclava
                const auto cost = value("Cost");
                p.cost = cost.empty() ? 0xFFFFFFFFu : static_cast<std::uint32_t>(std::strtoul(cost.c_str(), nullptr, 10));
                for (int k = 0; k < flag_count; ++k) p.flags[static_cast<std::size_t>(k)] = flag_value(value(kFlagNames[static_cast<std::size_t>(k)]));
                p.flags[is_default] = 0; // a slot's default part is Skate 3's
                // the part table's compiled spellings (research/CAS_PART_TABLE.md 3): on -> 1, off -> 0, no -> 0
                const auto spelled = [&](const char* k) {
                    auto v = value(k);
                    if (v == "on") v = "1";
                    else if (v == "off" || v == "no") v = "0";
                    return v;
                };
                for (int k = 0; k < field_count; ++k) {
                    std::string v = value(kFieldNames[static_cast<std::size_t>(k)]);
                    switch (k) {
                    case unlock: case sponsor_unlock: case dlc_id: case cost_category: case costume_id: case description_id: v.clear(); break; // never locked, never DLC
                    case hairline_shadow_style: case requires_hairline_shadow_style: case supports_wrist_item: v = spelled(kFieldNames[static_cast<std::size_t>(k)]); break;
                    case hair_style: if (!v.empty()) v = prefix + v; break; // a hair's hat variant is found among its own game's
                    case leg_model_required: // Skate 3's male legs are "knee" / "thigh", its "... down" legs are the women's: a man's short pants name the former
                    case leg_model_type:     // ==== body base ==== and Skate 2's male legs are named the same way
                        if (value("Gender") == "male") {
                            if (v == "knee down") v = "knee";
                            else if (v == "thigh down" || v == "mid_thigh_down") v = "thigh";
                        }
                        break;
                    case style_subcategory: {
                        // a wear-style group of the part's own game. ==== Skate 1 cuts ==== (user 2026-12-19: "if the asset shares the same
                        // texture make it just be different options") Skate 1's tops and pants group by the picture's name: its loose, tight
                        // and long tee (cargo shorts' hip and low cut) give each picture a material and texture of their own, named alike
                        if (source == CosmeticSource::skate1) v = m.slot == "OuterTorso" || m.slot == "Pants" ? variant : std::string();
                        if (v.empty() && m.slot == "Hat") v = variant; // hats group by their picture (GetWearStyleGroupID)
                        if (!v.empty()) v = prefix + v;
                        break;
                    }
                    default: break;
                    }
                    p.fields[static_cast<std::size_t>(k)] = intern(v);
                }
                const auto gender = value("Gender");
                std::string thumb = (m.slot == "Feet" ? std::string("*/") : gender == "male" || gender == "female" ? gender + "/" : std::string()) +
                                    m.slot + "/" + m.name + "_" + variant;
                for (auto& c : thumb) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                p.thumbnail = thumb;
                add(std::move(p));
                ++added;
            }
    }
    return added;
}
namespace {
// Big-endian, bounds-checked reads over the cas_db .recipe.
struct RecipeIn {
    std::span<const std::uint8_t> b;
    std::size_t at = 0;
    void need(std::size_t o, std::size_t n) const {
        if (o > b.size() || b.size() - o < n) throw std::runtime_error("cas_db recipe: truncated at " + std::to_string(o));
    }
    std::uint32_t u32_at(std::size_t o) const {
        need(o, 4);
        return std::uint32_t(b[o]) << 24 | std::uint32_t(b[o + 1]) << 16 | std::uint32_t(b[o + 2]) << 8 | b[o + 3];
    }
    std::uint16_t u16_at(std::size_t o) const { need(o, 2); return static_cast<std::uint16_t>(b[o] << 8 | b[o + 1]); }
    std::uint64_t u64_at(std::size_t o) const { return std::uint64_t(u32_at(o)) << 32 | u32_at(o + 4); }
    std::uint8_t u8() { need(at, 1); return b[at++]; }
    std::uint32_t u32() { const auto v = u32_at(at); at += 4; return v; }
    void skip(std::size_t n) { need(at, n); at += n; }
    void skip_str() { skip(u32()); }
    static std::size_t align16(std::size_t o) { return (o + 15) & ~std::size_t(15); }
};
} // namespace
bool PartDb::load_recipe(std::span<const std::uint8_t> recipe, std::vector<int> mounted, int loaded) {
    clear();
    mounted_ = std::move(mounted);
    loaded_ = loaded;
    RecipeIn in{recipe};
    // CharacterEntity::Unpack 0x82C277B0 (via LoadSchemaFromByteStream 0x82C2A1D8): the schema - the lists CharacterEntity::Pack
    // writes (save_cac_recipe.cpp): version, name, type, two words, then per component slot its models, LODs, material groups and
    // textures; hasCustomizations (0 in the database), padding to 4 and the byte count before it.
    in.u32();
    in.skip_str();
    in.skip(12);
    for (std::uint32_t lists = in.u32(); lists--;) {
        in.skip_str();
        for (std::uint32_t assets = in.u32(); assets--;) {
            in.skip(8);
            for (std::uint32_t lods = in.u32(); lods--;) {
                in.skip(17);
                for (std::uint32_t groups = in.u32(); groups--;)
                    for (std::uint32_t mats = in.u32(); mats--;) {
                        in.skip(8);
                        for (std::uint32_t tex = in.u32(); tex--;) { in.skip_str(); in.skip(8); }
                    }
            }
        }
    }
    if (in.u8() != 0) throw std::runtime_error("cas_db recipe: the database carries customizations");
    while (in.at % 4) in.skip(1);
    if (const auto size = in.u32(); size != in.at - 4) throw std::runtime_error("cas_db recipe: schema size mismatch");
    // CACPartDB::Initialize 0x82DDC668: the string container at the next 16-byte boundary (CACDBStringContainer::Init
    // 0x82DDD6E8: u32 count, count u32 file offsets - one below the container start is +0x10000 - and the NUL-terminated strings).
    const std::size_t strings_at = RecipeIn::align16(in.at);
    const auto count = in.u32_at(strings_at);
    if (count >= missing16) throw std::runtime_error("cas_db recipe: bad string count");
    std::size_t last = strings_at;
    strings_.reserve(count);
    for (std::uint32_t k = 0; k < count; ++k) {
        std::size_t o = in.u32_at(strings_at + 4 + 4 * std::size_t(k));
        if (o < strings_at) o += 0x10000;
        in.need(o, 1);
        const auto end = std::find(recipe.begin() + static_cast<std::ptrdiff_t>(o), recipe.end(), std::uint8_t{0});
        if (end == recipe.end()) throw std::runtime_error("cas_db recipe: unterminated string");
        strings_.emplace_back(recipe.begin() + static_cast<std::ptrdiff_t>(o), end);
        ids_.try_emplace(strings_.back(), static_cast<std::uint16_t>(k)); // the reverse lookup keeps the first (GetIndex 0x82DDD7D8)
        last = std::max(last, static_cast<std::size_t>(end - recipe.begin()));
    }
    // ... then the part container at the next 16-byte boundary: u32 count, u32 version (9: RawPartDataV6, Init_V6 0x82DDD178;
    // 8 is the older V5 layout, not in the retail files), the InternalPartsFileHeader (26 u32 per-PARTSLOT counts, 26 u32 first
    // indices; GetParts 0x82DDB830 walks [first, first + count)) and, at the next 16-byte boundary, the 208-byte records.
    const std::size_t container = RecipeIn::align16(last + 1);
    const auto n = in.u32_at(container), version = in.u32_at(container + 4);
    if (version != 9) throw std::runtime_error("cas_db recipe: part container version " + std::to_string(version) + " (only 9 is read)");
    std::array<std::uint32_t, slot_count> slot_count_of{}, slot_first{};
    std::uint64_t total = 0;
    for (std::size_t s = 0; s < slot_count; ++s) {
        slot_count_of[s] = in.u32_at(container + 8 + 4 * s);
        slot_first[s] = in.u32_at(container + 8 + 4 * (slot_count + s));
        total += slot_count_of[s];
        if (std::uint64_t(slot_first[s]) + slot_count_of[s] > n) throw std::runtime_error("cas_db recipe: bad part header");
    }
    if (total != n) throw std::runtime_error("cas_db recipe: part header counts do not add up");
    const std::size_t raw = RecipeIn::align16(container + 8 + 8 * slot_count);
    in.need(raw, std::size_t(n) * 208);
    // RawPartDataV6 (CACPart::SetUp 0x82DDE1B8): u64 model +0, u64 material +8, u32 cost +16, five float4 +20 (StampBorder-
    // Constraint, StampUVConstraintQ1..Q4), u8 ComponentType +100, nine u8 flags +101, 44 u16 string ids +110.
    std::vector<std::array<std::uint16_t, field_count>> fields(n);
    for (std::uint32_t k = 0; k < n; ++k)
        for (int f = 0; f < field_count; ++f) fields[k][static_cast<std::size_t>(f)] = in.u16_at(raw + 208 * std::size_t(k) + 110 + 2 * std::size_t(f));
    const auto index_of = [&](std::string_view s) { return index(s); };
    // The part hacks Init_V6 applies (applyPartHacks: CASSimManager 0x82543AE8 passes true; sub_82DDD2F8), per the header's slot ranges.
    const auto each = [&](int slot, auto&& f) {
        for (std::uint32_t k = slot_first[static_cast<std::size_t>(slot)], e = k + slot_count_of[static_cast<std::size_t>(slot)]; k < e; ++k)
            f(k, raw + 208 * std::size_t(k));
    };
    each(hair, [&](std::uint32_t k, std::size_t) { // a hair with no RequiresHairlineShadowStyle asks for "0"
        if (fields[k][requires_hairline_shadow_style] == missing16) fields[k][requires_hairline_shadow_style] = index_of("0");
    });
    each(rostral, [&](std::uint32_t k, std::size_t) { // a head with no HairlineShadowStyle has "0"
        if (fields[k][hairline_shadow_style] == missing16) fields[k][hairline_shadow_style] = index_of("0");
    });
    each(skate_board, [&](std::uint32_t k, std::size_t r) { // the After Dark Bloodshed deck: the dark clothing pack's unlock
        if (in.u32_at(r + 12) == 0x00080127u && in.u32_at(r + 4) == 0x8B8359DAu) {
            auto id = index_of("cac_dlc_unlock_dark_clothing_pack"); // AddExtaSring 0x82DDD990: the existing id, else a new one
            if (id == missing16) { strings_.emplace_back("cac_dlc_unlock_dark_clothing_pack"); id = static_cast<std::uint16_t>(strings_.size() - 1); ids_.try_emplace(strings_.back(), id); }
            fields[k][unlock] = id;
        }
    });
    each(outer_torso, [&](std::uint32_t k, std::size_t r) { // the Holborn long-sleeve tees: brand "analog"
        const auto material_low = in.u32_at(r + 12);
        if (material_low == 1521031u || material_low == 132646u) fields[k][manufacturer_id] = index_of("analog");
    });
    for (std::uint32_t k = 0; k < n; ++k) {
        const std::size_t r = raw + 208 * std::size_t(k);
        Part p;
        p.slot = recipe[r + 100];
        if (p.slot >= slot_count) throw std::runtime_error("cas_db recipe: bad ComponentType");
        p.model = hex16_id(in.u64_at(r));
        p.material = hex16_id(in.u64_at(r + 8));
        p.cost = in.u32_at(r + 16);
        for (std::size_t s = 0; s < p.stamp.size(); ++s)
            for (std::size_t c = 0; c < 4; ++c) p.stamp[s][c] = std::bit_cast<float>(in.u32_at(r + 20 + 16 * s + 4 * c));
        for (std::size_t f = 0; f < flag_count; ++f) p.flags[f] = recipe[r + 101 + f];
        p.fields = fields[k];
        // GetThumbnailPath 0x82604958: "<gender>\<slot>\<ModelName>_<MaterialVariantName>" lower case; feet take the skater's gender
        const auto& g = text(p, Field::gender);
        std::string thumb = (p.slot == feet ? std::string("*/") : g == "male" || g == "female" ? g + "/" : std::string()) + kSlotNames[static_cast<std::size_t>(p.slot)] +
                            "/" + text(p, model_name) + "_" + text(p, material_variant_name);
        for (auto& c : thumb) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        p.thumbnail = std::move(thumb);
        add(std::move(p));
    }
    return !parts.empty();
}
bool PartDb::load(const std::filesystem::path& file) {
    skate3::io::ifstream in(file);
    if (!in) return false;
    clear();
    std::string line;
    std::getline(in, line); // header
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto c = split(line, '\t');
        if (c.size() < 4 + flag_count + field_count + 5 + 1) continue;
        Part p;
        p.slot = static_cast<int>(std::find(kSlotNames.begin(), kSlotNames.end(), c[0]) - kSlotNames.begin());
        if (p.slot >= slot_count) continue;
        p.model = c[1];
        p.material = c[2];
        p.cost = c[3] == "-" ? 0xFFFFFFFFu : static_cast<std::uint32_t>(std::strtoul(c[3].c_str(), nullptr, 10));
        std::size_t k = 4;
        for (auto& f : p.flags) f = flag_value(c[k++]);
        for (auto& f : p.fields) f = intern(c[k++]);
        for (auto& s : p.stamp) read_float4(c[k++], s);
        p.thumbnail = c[k];
        add(std::move(p));
    }
    return !parts.empty();
}

bool AttribDb::load(const std::filesystem::path& file) {
    skate3::io::ifstream in(file);
    if (!in) return false;
    all_.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto c = split(line, '\t');
        if (c.size() < 5 || c[0] != "coll") continue;
        Collection r{c[1], c[2], c[3] == "-" ? "" : c[3], c[4] == "-" ? "" : c[4], {}};
        for (std::size_t i = 5; i < c.size(); ++i) {
            const auto eq = c[i].find('=');
            if (eq != std::string::npos) r.fields[field_key(c[i].substr(0, eq))] = c[i].substr(eq + 1);
        }
        all_.push_back(std::move(r));
    }
    index();
    return !all_.empty();
}
void AttribDb::index() {
    by_key_.clear();
    for (std::size_t i = 0; i < all_.size(); ++i) by_key_.emplace(all_[i].cls + '\n' + std::to_string(hex64(all_[i].key)), i);
}
std::uint64_t AttribDb::key_of(std::string_view name) {
    if (name.size() == 21 && name.starts_with("Hash_")) return hex64(name.substr(5));
    return attrib_hash64(name);
}
std::string AttribDb::field_key(std::string_view name) { return attrib_hex_name(key_of(name)); }
const Collection* AttribDb::find(std::string_view cls, std::string_view name) const {
    return by_key(cls, key_of(name)); // an Attrib collection key is the hash of its name
}
const Collection* AttribDb::by_key(std::string_view cls, std::uint64_t key) const {
    const auto at = by_key_.find(std::string(cls) + '\n' + std::to_string(key));
    return at == by_key_.end() ? nullptr : &all_[at->second];
}
std::vector<const Collection*> AttribDb::of_class(std::string_view cls) const {
    std::vector<const Collection*> out;
    for (const auto& c : all_) if (c.cls == cls) out.push_back(&c);
    return out;
}
std::string AttribDb::field(const Collection& c, std::string_view name) const {
    const auto key = field_key(name);
    for (const Collection* at = &c; at;) {
        if (const auto i = at->fields.find(key); i != at->fields.end()) return i->second;
        at = at->parent.empty() ? nullptr : find(at->cls, at->parent);
    }
    return {};
}

bool Record::load(const std::filesystem::path& file, const PartDb& db) {
    skate3::io::ifstream in(file);
    if (!in) return false;
    installed.fill(-1);
    for (auto& e : extras) e.clear();
    stamps.clear();
    tattoos.clear();
    smoke = true; // ==== cigarette smoke ==== a record without the line smokes
    character.clear(); // ==== full characters ====
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto c = split(line, '\t');
        if (c.empty()) continue;
        const auto num = [&](std::size_t i) { return i < c.size() ? std::atof(c[i].c_str()) : 0.0; };
        if (c[0] == "male") male = num(1) != 0.0;
        else if (c[0] == "part" && c.size() >= 4) {
            if (const auto* p = db.find(c[2], c[3])) installed[static_cast<std::size_t>(p->slot)] = p->index;
        } else if (c[0] == "extra" && c.size() >= 4) { // ==== multi-select ==== (HOST) a part worn beside the slot's first
            if (const auto* p = db.find(c[2], c[3]); p && multi_slot(p->slot) && installed[static_cast<std::size_t>(p->slot)] >= 0 && installed[static_cast<std::size_t>(p->slot)] != p->index &&
                std::find(extras[static_cast<std::size_t>(p->slot)].begin(), extras[static_cast<std::size_t>(p->slot)].end(), p->index) == extras[static_cast<std::size_t>(p->slot)].end())
                extras[static_cast<std::size_t>(p->slot)].push_back(p->index);
        } else if (c[0] == "truck") truck = static_cast<float>(num(1));
        else if (c[0] == "wheel") wheel = static_cast<float>(num(1));
        else if (c[0] == "stance") stance = static_cast<int>(num(1));
        else if (c[0] == "style") style = static_cast<int>(num(1));
        else if (c[0] == "posture") posture = static_cast<int>(num(1));
        else if (c[0] == "gestures" && c.size() >= 5) for (int i = 0; i < 4; ++i) gestures[static_cast<std::size_t>(i)] = static_cast<int>(num(1 + static_cast<std::size_t>(i)));
        else if (c[0] == "morph" && c.size() >= 3) { const auto z = static_cast<std::size_t>(num(1)); if (z < morphs.size()) morphs[z] = static_cast<float>(num(2)); }
        else if (c[0] == "colour" && c.size() >= 3) { const auto z = static_cast<std::size_t>(num(1)); if (z < colours.size()) colours[z] = c[2]; }
        else if (c[0] == "stamp" && c.size() == 4 && num(1) >= 0 && num(1) <= 4) set_stamp(static_cast<int>(num(1)), c[2], c[3]); // key, path, material
        else if (c[0] == "location" && c.size() >= 3) { const auto z = static_cast<std::size_t>(num(1)); if (z < locations.size()) locations[z] = static_cast<int>(num(2)); }
        else if (c[0] == "placement" && c.size() >= 6) {
            const auto z = static_cast<std::size_t>(num(1));
            if (z < placements.size()) for (std::size_t k = 0; k < 4; ++k) placements[z][k] = static_cast<float>(num(2 + k));
        } else if (c[0] == "topless") topless = num(1) != 0.0;
        else if (c[0] == "smoke") smoke = num(1) != 0.0; // ==== cigarette smoke ==== (HOST)
        else if (c[0] == "character" && c.size() >= 2 && full_character_hex(c[1])) character = c[1]; // ==== full characters ==== (HOST)
        else if (c[0] == "body" && c.size() >= 2) body = c[1];
        else if (c[0] == "tattoo" && c.size() >= 9 && (num(1) == 1.0 || num(1) == 2.0)) // ==== tattoos ==== (HOST) zone, location, placement, material, path
            tattoos.push_back({static_cast<int>(num(1)), static_cast<int>(num(2)), {static_cast<float>(num(3)), static_cast<float>(num(4)), static_cast<float>(num(5)), static_cast<float>(num(6))}, c[8], c[7]});
    }
    return true;
}
void Record::save(const std::filesystem::path& file, const PartDb& db) const {
    skate3::io::create_directories(file.parent_path());
    skate3::io::ofstream out(file);
    out << "male\t" << (male ? 1 : 0) << '\n';
    for (int s = 0; s < slot_count; ++s)
        if (const int i = installed[static_cast<std::size_t>(s)]; i >= 0)
            out << "part\t" << slot_name(s) << '\t' << db.parts[static_cast<std::size_t>(i)].model << '\t' << db.parts[static_cast<std::size_t>(i)].material << '\n';
    for (int s = 0; s < slot_count; ++s) // ==== multi-select ==== (HOST) the parts worn beside a slot's first
        for (const int i : extras[static_cast<std::size_t>(s)])
            out << "extra\t" << slot_name(s) << '\t' << db.parts[static_cast<std::size_t>(i)].model << '\t' << db.parts[static_cast<std::size_t>(i)].material << '\n';
    out << "truck\t" << truck << "\nwheel\t" << wheel << "\nstance\t" << stance << "\nstyle\t" << style << "\nposture\t" << posture << '\n';
    out << "gestures\t" << gestures[0] << '\t' << gestures[1] << '\t' << gestures[2] << '\t' << gestures[3] << '\n';
    for (std::size_t z = 0; z < morphs.size(); ++z) out << "morph\t" << z << '\t' << morphs[z] << '\n';
    for (std::size_t z = 0; z < colours.size(); ++z) if (!colours[z].empty()) out << "colour\t" << z << '\t' << colours[z] << '\n';
    for (const auto& s : stamps) out << "stamp\t" << s.key << '\t' << s.path << '\t' << s.material << '\n';
    for (std::size_t z = 0; z < locations.size(); ++z) out << "location\t" << z << '\t' << locations[z] << '\n';
    for (std::size_t z = 0; z < placements.size(); ++z)
        out << "placement\t" << z << '\t' << placements[z][0] << '\t' << placements[z][1] << '\t' << placements[z][2] << '\t' << placements[z][3] << '\n';
    out << "topless\t" << (topless ? 1 : 0) << '\n';
    if (!smoke) out << "smoke\t0\n"; // ==== cigarette smoke ==== (HOST) only when switched off: the default needs no line
    if (!character.empty()) out << "character\t" << character << '\n'; // ==== full characters ==== (HOST)
    out << "body\t" << body << '\n';
    for (const auto& t : tattoos) // ==== tattoos ==== (HOST)
        out << "tattoo\t" << t.zone << '\t' << t.location << '\t' << t.placement[0] << '\t' << t.placement[1] << '\t' << t.placement[2] << '\t'
            << t.placement[3] << '\t' << t.material << '\t' << t.path << '\n';
}
void Record::set_stamp(int key, std::string path, std::string material) { // Customizations::SetTextureStampInfo 0x82C2C9A0
    for (auto& s : stamps) if (s.key == key) { s.path = std::move(path); s.material = std::move(material); return; }
    if (stamps.size() < 5) stamps.push_back({key, std::move(path), std::move(material)});
}
} // namespace skate3::assets::cac

namespace skate3::assets {
using namespace cac;
namespace {
// FrontEndState_CaC's part filters (IFECACFilter vtables 0x82304308..0x82304710); the option table names one per option.
enum Filter : int {
    f_none, f_hats, f_feet, f_accessories, f_decks, f_trucks, f_wheels, f_pants, f_glasses, f_wrist, f_piercings, f_jewellery,
    f_tshirts, f_button_shirts, f_hoodies, f_jackets, f_sweaters, f_socks, f_ear_left, f_ear_right, f_brow_left, f_brow_right,
    f_nose_left, f_nose_middle, f_nose_right, f_lip,
    // set by SetScreenState for the Body Mods selectors
    f_hair_style, f_facial_hair_style, f_eyebrow_style, f_skin_normal,
    // the Filters menu (options 105..110)
    f_all, f_new, f_owned, f_brands, f_locked, f_dlc,
    f_belts, // ==== foreign cosmetics ==== (HOST) the Belts list of the Accessories menu (Skate 1 has belts; Skate 3's table has the slot, no list)
    f_props}; // ==== marquee items ==== (HOST) the Props list of the Accessories menu: the marquee characters' props (the Equipment slot)
constexpr std::uint64_t kGripCamera = 0xA9A4A1C434A3E055ull, kGripBody = 0xAD454A0ECD0E2EDFull; // ==== griptape ==== (HOST) the Decks list's
struct OptionDef {
    const char* title; const char* desc; int sub; Filter filter; const char* type;
    std::uint64_t morph_key, camera_key, body_key;
};
// FrontEndState_CaC option table (this+64, ctor 0x825F4B98), generated from the image (research/private/cas/gen_tables.py).
constexpr OptionDef kOptions[] = {
    {"ID_CAC_BACKALLEY_PETES_TITLE", "ID_CAC_BACKALLEY_PETES_DESC", 17, f_none, "option", 0, 0, 0}, // 0
    {"ID_CAC_SLAPPYS_MERCH_TITLE", "ID_CAC_SLAPPYS_MERCH_DESC", 1, f_none, "option", 0, 0, 0}, // 1
    {"ID_CAC_ACCESSORIES_TITLE", nullptr, 2, f_none, "", 0, 0, 0}, // 2
    {"ID_CAC_SKATEBOARDS_TITLE", nullptr, 3, f_none, "", 0, 0, 0}, // 3
    {"ID_CAC_HATS_TITLE", nullptr, 10, f_hats, "", 0, 0x256799DCA03F926Dull, 0xAD454A0ECD0E2EDFull}, // 4
    {"ID_CAC_TSHIRTS_TITLE", nullptr, 10, f_tshirts, "", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 5
    {"ID_CAC_BUTTONSHIRTS_TITLE", nullptr, 10, f_button_shirts, "", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 6
    {"ID_CAC_HOODIES_TITLE", nullptr, 10, f_hoodies, "", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 7
    {"ID_CAC_JACKETS_TITLE", nullptr, 10, f_jackets, "", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 8
    {"ID_CAC_SWEATERS_TITLE", nullptr, 10, f_sweaters, "", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 9
    {"ID_CAC_LEGS_TITLE", nullptr, 10, f_pants, "", 0, 0xDB2F5ED81CBD0EEBull, 0xAD454A0ECD0E2EDFull}, // 10
    {"ID_CAC_SHOES_TITLE", nullptr, 10, f_feet, "", 0, 0xBFA91A11EC028D11ull, 0xAD454A0ECD0E2EDFull}, // 11
    {"ID_CAC_SOCKS_TITLE", nullptr, 10, f_socks, "", 0, 0xBFA91A11EC028D11ull, 0xAD454A0ECD0E2EDFull}, // 12
    {"ID_CAC_GLASSES_TITLE", nullptr, 10, f_glasses, "", 0, 0x613E62F9184DD337ull, 0xAD454A0ECD0E2EDFull}, // 13
    {"ID_CAC_WRIST_TITLE", nullptr, 10, f_wrist, "", 0, 0x1B0120761B9612CBull, 0x91098B2B2461D2DCull}, // 14
    {"ID_CAC_BOARDS_TITLE", nullptr, 10, f_decks, "", 0, 0xA9A4A1C434A3E055ull, 0xAD454A0ECD0E2EDFull}, // 15
    {"ID_CAC_TRUCKS_TITLE", nullptr, 10, f_trucks, "", 0, 0xE0256CC5C0334E22ull, 0xAD454A0ECD0E2EDFull}, // 16
    {"ID_CAC_WHEELS_TITLE", nullptr, 10, f_wheels, "", 0, 0xCC37C25A08447470ull, 0x03B710C80E1AC13Eull}, // 17
    {"ID_CAC_BOARDGRAPHICS_TITLE", nullptr, 10, f_none, "", 0, 0, 0}, // 18
    {"ID_CAC_UPPER_BODY_TATTOO", nullptr, 4, f_none, "option", 0, 0, 0}, // 19
    {"ID_CAC_LOWER_BODY_TATTOO", nullptr, 5, f_none, "option", 0, 0, 0}, // 20
    {"ID_CAC_TATTOO_CATEGORY_01", nullptr, -1, f_none, "option", 0, 0, 0}, // 21
    {"ID_CAC_TATTOO_CATEGORY_02", nullptr, -1, f_none, "option", 0, 0, 0}, // 22
    {"ID_CAC_TATTOO_CATEGORY_03", nullptr, -1, f_none, "option", 0, 0, 0}, // 23
    {"ID_CAC_TATTOO_CATEGORY_04", nullptr, -1, f_none, "option", 0, 0, 0}, // 24
    {"ID_CAC_TATTOO_CATEGORY_05", nullptr, -1, f_none, "option", 0, 0, 0}, // 25
    {"ID_CAC_TATTOO_CATEGORY_06", nullptr, -1, f_none, "option", 0, 0, 0}, // 26
    {"ID_CAC_CUSTOMGRAPHIC_UPPERTATTOO_FRONT", nullptr, -1, f_none, "option", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 27
    {"ID_CAC_CUSTOMGRAPHIC_UPPERTATTOO_BACK", nullptr, -1, f_none, "option", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 28
    {"ID_CAC_CUSTOMGRAPHIC_UPPERTATTOO_LEFTARM", nullptr, -1, f_none, "option", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 29
    {"ID_CAC_CUSTOMGRAPHIC_UPPERTATTOO_RIGHTARM", nullptr, -1, f_none, "option", 0, 0x1CDBC33D837B77BFull, 0xAD454A0ECD0E2EDFull}, // 30
    {"ID_CAC_CUSTOMGRAPHIC_LOWERATTOO_LEFTLEG", nullptr, -1, f_none, "option", 0, 0xDB2F5ED81CBD0EEBull, 0xAD454A0ECD0E2EDFull}, // 31
    {"ID_CAC_CUSTOMGRAPHIC_LOWERATTOO_RIGHTLEG", nullptr, -1, f_none, "option", 0, 0xDB2F5ED81CBD0EEBull, 0xAD454A0ECD0E2EDFull}, // 32
    {"ID_CAC_PIERCINGS_TITLE", nullptr, 9, f_none, "", 0, 0, 0}, // 33
    {"ID_CAC_PIERCINGS_TITLE", nullptr, 10, f_piercings, "", 0, 0x613E62F9184DD337ull, 0xAD454A0ECD0E2EDFull}, // 34
    {"ID_CAC_PIERCINGS_LEFTEAR_TITLE", nullptr, 10, f_ear_left, "", 0, 0x1D2BD97F603C84CEull, 0xAD454A0ECD0E2EDFull}, // 35
    {"ID_CAC_PIERCINGS_RIGHTEAR_TITLE", nullptr, 10, f_ear_right, "", 0, 0x3D4379D38E4E834Eull, 0xAD454A0ECD0E2EDFull}, // 36
    {"ID_CAC_PIERCINGS_LEFTBROW_TITLE", nullptr, 10, f_brow_left, "", 0, 0x276832C2190BB63Eull, 0xAD454A0ECD0E2EDFull}, // 37
    {"ID_CAC_PIERCINGS_RIGHTBROW_TITLE", nullptr, 10, f_brow_right, "", 0, 0xBC0BD0D7B560DF0Full, 0xAD454A0ECD0E2EDFull}, // 38
    {"ID_CAC_PIERCINGS_LEFTNOSE_TITLE", nullptr, 10, f_nose_left, "", 0, 0xFCAAF08A6FA8BE00ull, 0xAD454A0ECD0E2EDFull}, // 39
    {"ID_CAC_PIERCINGS_MIDDLENOSE_TITLE", nullptr, 10, f_nose_middle, "", 0, 0xCF2B12526927BACAull, 0xAD454A0ECD0E2EDFull}, // 40
    {"ID_CAC_PIERCINGS_RIGHTNOSE_TITLE", nullptr, 10, f_nose_right, "", 0, 0xD99E3068BF713C37ull, 0xAD454A0ECD0E2EDFull}, // 41
    {"ID_CAC_PIERCINGS_LIP_TITLE", nullptr, 10, f_lip, "", 0, 0x3E90675C017CB7EBull, 0xAD454A0ECD0E2EDFull}, // 42
    {"ID_CAC_NECKLACES_TITLE", nullptr, 10, f_jewellery, "", 0, 0x3D35B410F999F142ull, 0xAD454A0ECD0E2EDFull}, // 43
    {"ID_CAC_RINGS_TITLE", nullptr, 10, f_accessories, "", 0, 0x3EAB49A431AB6160ull, 0x3EAB49A431AB6160ull}, // 44
    {"ID_CAC_FINISHED_TITLE", nullptr, -1, f_none, "", 0, 0, 0}, // 45
    {"ID_CAC_SKATE_STYLE_TITLE", "ID_CAC_SKATE_STYLE_DESC", 16, f_none, "option", 0, 0, 0}, // 46
    {"ID_CAC_LABEL_TRUCK_TIGHTNESS", "ID_CAC_LABEL_TRUCK_DESC", -1, f_none, "slider", 0, 0, 0}, // 47
    {"ID_CAC_LABEL_WHEEL_STIFFNESS", "ID_CAC_LABEL_WHEEL_DESC", -1, f_none, "slider", 0, 0, 0}, // 48
    {nullptr, "ID_CAC_SKATE_GESTURE_DESC", -1, f_none, "category", 0, 0, 0}, // 49
    {nullptr, "ID_CAC_SKATE_GESTURE_DESC", -1, f_none, "category", 0, 0, 0}, // 50
    {nullptr, "ID_CAC_SKATE_GESTURE_DESC", -1, f_none, "category", 0, 0, 0}, // 51
    {nullptr, "ID_CAC_SKATE_GESTURE_DESC", -1, f_none, "category", 0, 0, 0}, // 52
    {"ID_CAC_EDIT_POSTURE", "ID_CAC_EDIT_POSTURE_DESC", -1, f_none, "selector", 0, 0, 0}, // 53
    {"ID_CAC_EDIT_STYLE", "ID_CAC_EDIT_STYLE_DESC", -1, f_none, "selector", 0, 0, 0}, // 54
    {"ID_CAC_EDIT_STANCE", "ID_CAC_EDIT_STANCE_DESC", -1, f_none, "selector", 0, 0, 0}, // 55
    {"ID_CAC_CHOOSE_GENDER_TITLE", nullptr, -1, f_none, "", 0, 0, 0}, // 56
    {"ID_CAC_SKIN_TITLE", nullptr, 18, f_none, "", 0, 0xF38EB853CA514409ull, 0xAD454A0ECD0E2EDFull}, // 57
    {"ID_CAC_BODY_SHAPE_TITLE", nullptr, 19, f_none, "", 0, 0xF38EB853CA514409ull, 0xAD454A0ECD0E2EDFull}, // 58
    {"ID_CAC_HAIR_TITLE", nullptr, 20, f_none, "", 0, 0x379CADECE541E342ull, 0xAD454A0ECD0E2EDFull}, // 59
    {"ID_CAC_FACIAL_HAIR_TITLE", nullptr, 21, f_none, "", 0, 0x379CADECE541E342ull, 0xAD454A0ECD0E2EDFull}, // 60
    {"ID_CAC_FACE_MODIFICATION_TITLE", nullptr, 22, f_none, "", 0, 0x379CADECE541E342ull, 0xAD454A0ECD0E2EDFull}, // 61
    {"ID_CAC_SKIN_COLOUR_TITLE", nullptr, -1, f_none, "color", 0, 0, 0}, // 62
    {"ID_CAC_SKIN_TONE", nullptr, -1, f_none, "selector", 0, 0, 0}, // 63
    {"ID_CAC_BODY_SHAPE_SIZE", nullptr, -1, f_none, "morph", 0xEB261B591CB399D8ull, 0, 0}, // 64
    {"ID_CAC_HAIR_STYLE", nullptr, -1, f_none, "selector", 0, 0, 0}, // 65
    {"ID_CAC_HAIR_COLOUR", nullptr, -1, f_none, "color", 0, 0, 0}, // 66
    {"ID_CAC_FACIAL_HAIR_STYLE", nullptr, -1, f_none, "selector", 0, 0, 0}, // 67
    {"ID_CAC_FACIAL_HAIR_COLOUR", nullptr, -1, f_none, "color", 0, 0, 0}, // 68
    {"ID_CAC_EYES_TITLE", nullptr, 23, f_none, "", 0, 0x71124C3F5ACE75ADull, 0xAD454A0ECD0E2EDFull}, // 69
    {"ID_CAC_BROW_TITLE", nullptr, 24, f_none, "", 0, 0xDA7607873F42D5B9ull, 0xAD454A0ECD0E2EDFull}, // 70
    {"ID_CAC_NOSE_TITLE", nullptr, 25, f_none, "", 0, 0x7881F8CC4470218Cull, 0xAD454A0ECD0E2EDFull}, // 71
    {"ID_CAC_JAW_TITLE", nullptr, 26, f_none, "", 0, 0x0409DAAEC282E767ull, 0xAD454A0ECD0E2EDFull}, // 72
    {"ID_CAC_MOUTH_TITLE", nullptr, 27, f_none, "", 0, 0xAC1A6F462418A291ull, 0xAD454A0ECD0E2EDFull}, // 73
    {"ID_CAC_CHIN_TITLE", nullptr, 28, f_none, "", 0, 0xDD27EEB60DD0C9E0ull, 0xAD454A0ECD0E2EDFull}, // 74
    {"ID_CAC_PRESETS_TITLE", nullptr, 29, f_none, "", 0, 0x379CADECE541E342ull, 0xAD454A0ECD0E2EDFull}, // 75
    {"ID_CAC_EYES_COLOUR", nullptr, -1, f_none, "color", 0, 0, 0}, // 76
    {"ID_CAC_EYES_ROTATION", nullptr, -1, f_none, "morph", 0x04DD8C79ABFFA7E4ull, 0, 0}, // 77
    {"ID_CAC_EYES_WIDTH", nullptr, -1, f_none, "morph", 0x2219FCFA4A03AEE0ull, 0, 0}, // 78
    {"ID_CAC_EYES_HEIGHT", nullptr, -1, f_none, "morph", 0xC542298DAACD5888ull, 0, 0}, // 79
    {"ID_CAC_BROW_STYLE", nullptr, -1, f_none, "selector", 0, 0, 0}, // 80
    {"ID_CAC_BROW_PROFILE", nullptr, -1, f_none, "morph", 0xF98CEABC198C62FCull, 0, 0}, // 81
    {"ID_CAC_BROW_ROTATION", nullptr, -1, f_none, "morph", 0xB57F05BE07FE4BECull, 0, 0}, // 82
    {"ID_CAC_BROW_HEIGHT", nullptr, -1, f_none, "morph", 0x3EA0786699FA47D2ull, 0, 0}, // 83
    {"ID_CAC_NOSE_LENGTH", nullptr, -1, f_none, "morph", 0xA18A0D3B5DDBEAA6ull, 0, 0}, // 84
    {"ID_CAC_NOSE_WIDTH", nullptr, -1, f_none, "morph", 0x9393F61835060D99ull, 0, 0}, // 85
    {"ID_CAC_NOSE_HEIGHT", nullptr, -1, f_none, "morph", 0x54A62EF0F179231Full, 0, 0}, // 86
    {"ID_CAC_NOSE_CURVE", nullptr, -1, f_none, "morph", 0x7FDCD81E277766F5ull, 0, 0}, // 87
    {"ID_CAC_JAW_DEFINITION", nullptr, -1, f_none, "morph", 0x8B6347F8E0E5D70Eull, 0, 0}, // 88
    {"ID_CAC_JAW_ROUNDNESS", nullptr, -1, f_none, "morph", 0xAB558F0AA25F1C50ull, 0, 0}, // 89
    {"ID_CAC_MOUTH_WIDTH", nullptr, -1, f_none, "morph", 0xAFF9F08EE224E379ull, 0, 0}, // 90
    {"ID_CAC_MOUTH_HEIGHT", nullptr, -1, f_none, "morph", 0x2AA1BB01BA4DF6ACull, 0, 0}, // 91
    {"ID_CAC_MOUTH_FULLNESS", nullptr, -1, f_none, "morph", 0xE7761F83976A58A3ull, 0, 0}, // 92
    {"ID_CAC_MOUTH_SMILE", nullptr, -1, f_none, "morph", 0x4B46E3462A471296ull, 0, 0}, // 93
    {"ID_CAC_CHIN_LENGTH", nullptr, -1, f_none, "morph", 0x547DBF71B9128764ull, 0, 0}, // 94
    {nullptr, nullptr, -1, f_none, "category", 0, 0, 0}, // 95
    {"ID_CAC_MORPHING_UNDO", nullptr, -1, f_none, "option", 0, 0, 0}, // 96
    {"ID_CAC_MORPHING_UNDO", nullptr, -1, f_none, "option", 0, 0, 0}, // 97
    {"ID_CAC_WEARSTYLES_COLOUR", nullptr, -1, f_none, "color", 0, 0, 0}, // 98
    {"ID_CAC_WEARSTYLES_STYLE", nullptr, -1, f_none, "category", 0, 0, 0}, // 99
    {"ID_CAC_ADD_GRAPHIC", nullptr, 33, f_none, "option", 0, 0x59E2897F3EBC4957ull, 0xAD454A0ECD0E2EDFull}, // 100
    {"ID_CAC_BRANDGRAPHICS_TITLE", nullptr, 13, f_none, "option", 0, 0, 0}, // 101
    {"ID_CAC_TEAMGRAPHICS_TITLE", nullptr, 14, f_none, "option", 0, 0, 0}, // 102
    {"ID_CAC_ADD_GRAPHIC", nullptr, 12, f_none, "option", 0, 0x59E2897F3EBC4957ull, 0xAD454A0ECD0E2EDFull}, // 103
    {"ID_CAC_REMOVE_GRAPHIC", nullptr, -1, f_none, "option", 0, 0, 0}, // 104
    {"ID_CAC_FILTER_ALL", nullptr, -1, f_all, "", 0, 0, 0}, // 105
    {"ID_CAC_FILTER_NEW", nullptr, -1, f_new, "", 0, 0, 0}, // 106
    {"ID_CAC_FILTER_OWNED", nullptr, -1, f_owned, "", 0, 0, 0}, // 107
    {"ID_CAC_FILTER_BRANDS", nullptr, 32, f_brands, "", 0, 0, 0}, // 108
    {"ID_CAC_FILTER_LOCKED", nullptr, -1, f_locked, "", 0, 0, 0}, // 109
    {"ID_CAC_FILTER_DLC", nullptr, -1, f_dlc, "", 0, 0, 0}, // 110
    {"ID_CAC_CUSTOMGRAPHIC_SHIRT_FRONT", nullptr, -1, f_none, "option", 0, 0, 0}, // 111
    {"ID_CAC_CUSTOMGRAPHIC_SHIRT_BACK", nullptr, -1, f_none, "option", 0, 0, 0}, // 112
    {"ID_CAC_CUSTOMGRAPHIC_SHIRT_LEFTARM", nullptr, -1, f_none, "option", 0, 0, 0}, // 113
    {"ID_CAC_CUSTOMGRAPHIC_SHIRT_RIGHTARM", nullptr, -1, f_none, "option", 0, 0, 0}, // 114
    {"#Custom Logos", nullptr, 37, f_none, "option", 0, 0, 0}, // 115 HOST
    // ==== hex colours ==== (HOST, user 2026-11-28: "have proper hex selector instead of just preset colours") under a menu's colour
    // row: three sliders (the morph rows' look, 0..122) and the colour as #RRGGBB (a selector row's text; A types a code)
    {"#Hue", nullptr, -1, f_none, "morph", 0, 0, 0},        // 116 HOST
    {"#Saturation", nullptr, -1, f_none, "morph", 0, 0, 0}, // 117 HOST
    {"#Brightness", nullptr, -1, f_none, "morph", 0, 0, 0}, // 118 HOST
    {"#Colour Code", nullptr, -1, f_none, "selector", 0, 0, 0}, // 119 HOST
    // ==== undershirt ==== (HOST, user 2026-11-29) Edit Clothing of an open jacket / zip hoodie: opens the T-shirt list for the shirt
    // shown under it
    {"#Undershirt", "#Pick the T-shirt shown under this top", -1, f_none, "option", 0, 0, 0}, // 120 HOST
    // ==== foreign cosmetics ==== (HOST, user 2026-12-01: "if a skate 1/2 thing isn't in skate 3 like I think skate 1 has belts put a new category
    // together where U think it makes sense like belts in accessories") the Belts list, in Accessories, on the legs' camera
    {"#Belts", nullptr, 10, f_belts, "", 0, 0xDB2F5ED81CBD0EEBull, 0xAD454A0ECD0E2EDFull}, // 121 HOST
    // ==== body base ==== (HOST, user 2026-12-01: "allow in the body mods section to pick which body base you want skate 1 2 or 3") the
    // first row of Body Mods > Body Shape: the game whose head, arms, legs and skin the skater wears (CasSession::set_body)
    {"#Body", "#Wear Skate 3's, Skate 2's or Skate 1's body: the head, arms, legs and skin", -1, f_none, "selector", 0, 0, 0}, // 122 HOST
    // ==== marquee items ==== (HOST, user 2026-12-02: "we will be adding the custom shi like the cigerettes and backpacks") the Props list,
    // in Accessories: what the marquee characters hold and carry (Skate 3's Equipment slot, several at once), on the whole skater's camera
    {"#Props", nullptr, 10, f_props, "", 0, 0xAD454A0ECD0E2EDFull, 0xAD454A0ECD0E2EDFull}, // 123 HOST
    // ==== tattoos ==== (HOST, user 2026-12-03: "allow a person while on tattoo editor to just be able to drag a png in and it then be a
    // tattoo you can use that shows up in the list") the last tattoo category: the player's own pictures (the Custom Logos folder)
    {"#Custom Tattoos", "#Your own pictures: drop PNG or JPG files into the game window", -1, f_none, "option", 0, 0, 0}, // 124 HOST
    // ==== face hair ==== (HOST, user 2026-12-07: "make it so eyebrows have there own colour picker")
    {"ID_CAC_HAIR_COLOUR", nullptr, -1, f_none, "color", 0, 0, 0}, // 125 HOST
    // ==== griptape ==== (HOST, user 2026-12-07: "a colour picker exclusively for the griptape and also a graphics picker") the last row of
    // Skateboards and its menu's own rows (with the Colour sliders 116..119)
    {"#Griptape", nullptr, 38, f_none, "", 0, kGripCamera, kGripBody}, // 126 HOST
    {"#Colour", nullptr, -1, f_none, "color", 0, 0, 0},            // 127 HOST
    {"ID_CAC_ADD_GRAPHIC", nullptr, 12, f_none, "option", 0, 0, 0},     // 128 HOST
    {"ID_CAC_REMOVE_GRAPHIC", nullptr, -1, f_none, "option", 0, 0, 0},  // 129 HOST
    // ==== cigarette smoke ==== (HOST, user 2026-12-06: "make it so the smoke being on a option in edit skater") Edit Clothing of the
    // Props cigarette: its smoke on or off (Record::smoke)
    {"#Smoke", "#Smoke rising from the cigarette's lit end", -1, f_none, "selector", 0, 0, 0}, // 130 HOST (125 before Drifty's hair colour / griptape rows took 125..129)
    // ==== full characters ==== (HOST, user 2026-12-08: "a new complete section in body mods, where you can pick full characters that load
    // from a glb file") Body Mods' first row while a pack brings characters (or one is worn): the Characters grid (full_character.hpp)
    {"#Characters", "#Be a whole other character from a cosmetics pack: its own model and skeleton (your board stays)", 40, f_none, "option", 0,
     0xAD454A0ECD0E2EDFull, 0xAD454A0ECD0E2EDFull}, // 131 HOST
    // ==== face hair ==== (HOST, user 2026-12-10: "the eyebrow and beard thing are meant to be seperate from the hair in color") the Facial
    // Hair menu's colour row (with the Colour sliders 116..119): the beard's own colour
    {"#Colour", nullptr, -1, f_none, "color", 0, 0, 0}, // 132 HOST
};
constexpr int kOptionCount = static_cast<int>(std::size(kOptions));
struct MenuDef { const char* name; const char* title; int layout, shop, a_text, b_type; std::vector<int> options; };
// Menu records (0x8302FA10 + 48 m: name, title, movie SetState, shop, ButtonHelpTextA type, B type) and their option
// lists (0x83026778; the dynamic lists are rebuilt by SetScreenState).
const std::array<MenuDef, CasSession::FeState::menu_count> kMenus{{
    {"Shops", "ID_CAC_SHOPS_TITLE", 0, 0, 1, 2, {1, 0}},
    {"Slappys", "ID_CAC_MAINMENU_TITLE", 0, 1, 1, 2, {4, 5, 6, 7, 8, 9, 10, 11, 12, 2, 3}},
    {"Accessories", "ID_CAC_ACCESSORIES_TITLE", 0, 1, 1, 2, {13, 14, 43, 44, 121, 123}},
    {"Skateboards", "ID_CAC_SKATEBOARDS_TITLE", 0, 1, 1, 2, {15, 16, 17, 126}},
    {"TattooUpperRegions", "ID_CAC_UPPER_BODY_TATTOO", 0, 2, 1, 2, {27, 28, 29, 30}},
    {"TattooLowerRegions", "ID_CAC_LOWER_BODY_TATTOO", 0, 2, 1, 2, {31, 32}},
    // retail B type 0 (no way back: a tattoo was picked, or removed, to leave). ==== tattoos ==== (HOST) B Back: the adjust screen's A
    // now returns to the tattoo list, so this is the way out (pop puts the shirt / pants back)
    {"TattooCategories", "ID_CAC_TATTOOS_TITLE", 0, 2, 1, 2, {}},
    {"TattooUpperAdjust", "ID_CAC_GRAPHIC_ADJUST", 5, 2, 2, 3, {}},
    {"TattooLowerAdjust", "ID_CAC_GRAPHIC_ADJUST", 5, 2, 2, 3, {}},
    {"Piercings", "ID_CAC_PIERCINGS_TITLE", 0, 1, 1, 2, {35, 36, 37, 38, 39, 40, 41, 42}},
    {"PartThumbnails", "ID_CAC_THUMBNAILS_TITLE", 1, 1, 2, 2, {}},
    {"TattooThumbnails", "ID_CAC_THUMBNAILS_TITLE", 6, 1, 1, 2, {}},
    {"GraphicCategories", "ID_CAC_GRAPHICS_TITLE", 0, 1, 1, 2, {101, 102, 115}},
    {"BrandGraphicThumbnails", "ID_CAC_THUMBNAILS_TITLE", 6, 1, 1, 2, {}},
    {"TeamGraphicThumbnails", "ID_CAC_THUMBNAILS_TITLE", 6, 1, 1, 2, {}},
    {"EditSkaterMain", "ID_CAC_EDITSKATER_TITLE", 3, 0, 1, 1, {0, 1, 46, 47, 48}},
    {"EditSkaterStyle", "ID_CAC_SKATE_STYLE_TITLE", 2, 0, 2, 0, {49, 50, 51, 52, 55, 54, 53}},
    {"BackAlleyPete", "ID_CAC_BODY_MODIFICATION_TITLE", 0, 2, 1, 2, {56, 57, 59, 58, 75, 61, 60, 19, 20}}, // (rows: set_screen_state m_body_mods)
    {"Skin", "ID_CAC_SKIN_TITLE", 3, 2, 2, 0, {62, 116, 117, 118, 119, 96}},
    {"BodyShape", "ID_CAC_BODY_SHAPE_TITLE", 3, 2, 2, 0, {122, 64, 97}}, // ==== body base ==== (HOST) 122 Body first
    {"Hair", "ID_CAC_HAIR_TITLE", 3, 2, 2, 0, {65, 66, 116, 117, 118, 119, 96}},
    {"FacialHair", "ID_CAC_FACIAL_HAIR_TITLE", 3, 2, 2, 0, {67, 96}},
    {"FaceMod", "ID_CAC_FACE_MODIFICATION_TITLE", 0, 2, 2, 2, {69, 70, 71, 72, 73, 74}},
    {"Eyes", "ID_CAC_EYES_TITLE", 3, 2, 2, 0, {76, 116, 117, 118, 119, 77, 78, 79, 96}},
    {"Brow", "ID_CAC_BROW_TITLE", 3, 2, 2, 0, {80, 125, 116, 117, 118, 81, 82, 83, 96}}, // (rows: set_screen_state m_brow; nine fit, so no Colour Code)
    {"Nose", "ID_CAC_NOSE_TITLE", 3, 2, 2, 0, {84, 85, 86, 87, 96}},
    {"Jaw", "ID_CAC_JAW_TITLE", 3, 2, 2, 0, {88, 89, 96}},
    {"Mouth", "ID_CAC_MOUTH_TITLE", 3, 2, 2, 0, {90, 92, 93, 96}},
    {"Chin", "ID_CAC_CHIN_TITLE", 3, 2, 2, 0, {94, 96}},
    {"Presets", "ID_CAC_PRESETS_TITLE", 3, 2, 2, 0, {95}},
    {"WearStyles", "ID_CAC_WEAR_STYLES_TITLE", 3, 1, 2, 0, {98, 99}},
    {"Filters", "ID_CAC_FILTERS_TITLE", 0, 1, 1, 2, {}},
    {"BrandFilters", "ID_CAC_BRAND_FILTERS_TITLE", 0, 1, 1, 2, {}},
    {"ShirtGraphicLocation", "ID_CAC_SHIRT_GRAPHIC_LOCATION", 0, 1, 1, 0, {111, 112, 113, 114}},
    {"ShirtGraphicAdjust", "ID_CAC_GRAPHIC_ADJUST", 4, 1, 2, 3, {}},
    {"BoardGraphicAdjust", "ID_CAC_GRAPHIC_ADJUST", 4, 1, 2, 3, {}},
    {"HatGraphicAdjust", "ID_CAC_GRAPHIC_ADJUST", 4, 1, 2, 3, {}},
    {"CustomLogoThumbnails", "#Custom Logos", 6, 1, 1, 2, {}},
    {"Griptape", "#Griptape", 3, 1, 2, 2, {127, 116, 117, 118, 119, 128, 129}}, // ==== griptape ==== (HOST)
    {"GripGraphicAdjust", "ID_CAC_GRAPHIC_ADJUST", 4, 1, 2, 3, {}},
    {"CharacterThumbnails", "#Characters", 6, 2, 1, 2, {}}, // ==== full characters ==== (HOST) the Custom Logos grid's layout, in Body Mods
}};
enum MenuId : int {
    m_shops, m_slappys, m_accessories, m_skateboards, m_tattoo_upper, m_tattoo_lower, m_tattoo_categories, m_tattoo_upper_adjust,
    m_tattoo_lower_adjust, m_piercings, m_part_thumbs, m_tattoo_thumbs, m_graphic_categories, m_brand_graphics, m_team_graphics,
    m_main, m_style, m_body_mods, m_skin, m_body_shape, m_hair, m_facial_hair, m_face_mod, m_eyes, m_brow, m_nose, m_jaw, m_mouth,
    m_chin, m_presets, m_wear_styles, m_filters, m_brand_filters, m_shirt_location, m_shirt_adjust, m_board_adjust, m_hat_adjust,
    m_custom_logos, m_griptape, m_grip_adjust, m_characters};
constexpr int kCharactersOption = 131; // ==== full characters ==== (HOST) Body Mods > Characters
constexpr std::uint64_t kStanding = 0xAD454A0ECD0E2EDFull; // cac_camera / cac_body "standing"
constexpr std::uint64_t kTopsCamera = 0x1CDBC33D837B77BFull; // the cac_camera of the T-Shirts .. Sweaters lists (kOptions 5..9)
constexpr int kFaceHair = -1000; // ==== face hair ==== (HOST) kFaceHair - i: style i of face_hair_styles() in the Facial Hair row's list
constexpr int kRemove = -2;                                 // the remove entry of a part list (FrontEndState_CaC+6788)
// ==== tattoos ==== (HOST) a picture of the player's own in the Custom Tattoos list (stamps_): kLocalTattoo - its index in
// fe.local_graphics; and fe.tattoo_category while that list is shown
constexpr int kLocalTattoo = -1000;
constexpr int kCustomTattoos = -2;
constexpr int kCustomTattoosOption = 124;

// The unlocks UpdatePartsList hides until granted, built per list as the filters' Init does (only names the part database holds:
// CACDBStringContainer::GetIndex != 0xFFFF): Special Filter 0x825F33A0 over the names at 0x8302676C (cac_throwback_pack_inventory,
// cac_dlc_first_gear_pack_inventory; hidden unless granted as CLOTHING_SPONSOR or CLOTHING_UNLOCK) and Hidden When Locked
// 0x825F35A8 over cac_hidden_unlocks "default" (its CLOTHING_UNLOCK list Hash_398276A6376495EE, empty in the data, and its
// CLOTHING_SPONSOR list Hash_055CE908E1279D2D: cac_promo_drpepper1, cac_promo_ps3_invite; hidden unless granted in that
// category). CasSession::unlocked grants the PORT POLICY code-gated ones (cas_unlock_policy.hpp), so only the first two stay hidden.
std::vector<std::uint16_t> hidden_unlocks(const CasSession& s) {
    if (cac::g_unlock_everything) return {}; // UNLOCK EVERYTHING: nothing is hidden
    std::vector<std::uint16_t> out;
    const auto hide = [&](const std::string& name, bool granted) {
        const auto id = s.parts.index(name);
        if (id != cac::missing16 && !granted) out.push_back(id);
    };
    for (const std::string name : {"cac_throwback_pack_inventory", "cac_dlc_first_gear_pack_inventory"})
        hide(name, s.unlocked(unlock_clothing_sponsor, name) || s.unlocked(unlock_clothing, name));
    if (const auto* c = s.attrib.find("cac_hidden_unlocks", "default"))
        for (const auto& [field, category] : {std::pair{"Hash_398276A6376495EE", unlock_clothing}, std::pair{"Hash_055CE908E1279D2D", unlock_clothing_sponsor}}) {
            std::istringstream refs(s.attrib.field(*c, field));
            for (std::string ref; std::getline(refs, ref, '|');) { // class:key:name
                const auto name = ref.substr(ref.rfind(':') + 1);
                if (!name.empty()) hide(name, s.unlocked(category, name));
            }
        }
    return out;
}
std::string halify(std::string s) { // HALUtils::HALifyString
    for (auto& c : s) c = c == ' ' ? '_' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
float field_float(const AttribDb& db, const Collection& c, std::string_view name, float fallback = 0.f) {
    const auto v = db.field(c, name);
    return v.empty() ? fallback : static_cast<float>(std::atof(v.c_str()));
}
std::array<float, 4> field_vec(const AttribDb& db, const Collection& c, std::string_view name) {
    std::array<float, 4> out{};
    std::istringstream in(db.field(c, name));
    std::string part;
    for (std::size_t i = 0; i < 4 && std::getline(in, part, ','); ++i) out[i] = static_cast<float>(std::atof(part.c_str()));
    return out;
}
// cac_morph_params fields (zone, target order, target, range) by their hashes.
constexpr std::string_view kMorphZone = "Hash_3D15CA957C745188", kMorphTarget = "Hash_AAC0F30B119BD14F", kMorphMin = "Hash_0279ED3135F03661",
                           kMorphMax = "Hash_7680C10C0F43EB3E", kMorphDefault = "Hash_49E3727FEB2F6475",
                           kMorphChannel = "Hash_0D381DFA82C751E1"; // +4: the blend channel (weight index) of the target
// cac_colour fields: swatch RGBA, base RGB, highlight RGB, value string, sort order.
constexpr std::string_view kColourSwatch = "Hash_7827ED970A88B70C", kColourBase = "Hash_97462E6ABC78A423", kColourHighlight = "Hash_BC3B0D9B2DB64358",
                           kColourValue = "Hash_AB0E65FA2F485ED8", kColourOrder = "Hash_9C2DC17266699DD9";
// cac_colour_zone fields: COLOURIZED_SLOT, the colour family's parent, the zone's default colour.
constexpr std::string_view kZoneSlot = "Hash_97220B633B540525", kZoneDefault = "Hash_9EE25A772ECA5BD4", kZoneColour = "Hash_74DF44D2C52AFC68";
// Stamps (research/CREATE_A_SKATER.md "Stamps"; tables read from the image). Zone slots 0 shirt, 1 upper tattoo, 2 lower
// tattoo, 3 board, 4 hat: the region of each location (0x83044438 / 68 / 98 / C8 / F8), the region defaults {Rotate, Scale,
// TranslateX, TranslateY} for [male, female] (0x830442B8), the camera / body presentation key per location (0x83044528.. /
// 0x830445C8..), and the "no placement" sentinel the code writes.
constexpr int kStampRegion[5][4] = {{0, 4, 6, 9}, {1, 5, 7, 10}, {8, 11, -1, -1}, {2, -1, -1, -1}, {3, -1, -1, -1}};
constexpr std::array<float, 4> kStampDefault[12][2] = {
    {{0.f, 5.f, .25f, .25f}, {0.f, 5.f, .25f, .25f}},         {{0.f, 5.f, .25f, .25f}, {0.f, 5.f, .25f, .21f}},
    {{1.571f, 7.f, .25f, .25f}, {1.571f, 7.f, .25f, .25f}},   {{0.f, 5.f, .25f, .32f}, {0.f, 5.f, .25f, .32f}},
    {{0.f, 5.f, -.25f, .25f}, {0.f, 5.f, -.25f, .25f}},       {{0.f, 5.f, -.25f, .3f}, {0.f, 5.f, -.25f, .1f}},
    {{0.f, 7.f, .25f, -.15f}, {0.f, 7.f, .25f, -.15f}},       {{0.f, 7.f, .234f, -.15f}, {0.f, 7.f, .25f, -.15f}},
    {{0.f, 10.f, .17f, -.35f}, {0.f, 10.f, .19f, -.35f}},     {{0.f, 7.f, -.234f, -.15f}, {0.f, 7.f, -.25f, -.15f}},
    {{0.f, 7.f, -.25f, -.15f}, {0.f, 7.f, -.25f, -.15f}},     {{0.f, 10.f, -.17f, -.35f}, {0.f, 10.f, -.19f, -.35f}}};
constexpr std::uint64_t kStampCamera[5][4] = {
    {0x496CC99E42AD2C2Full, 0x3F111150D2AFE8B5ull, 0x4EC0B69C787D6BDAull, 0xA47411BBF4FCB5D5ull},
    {0x94ADE31AD9BCCBABull, 0x99D608AFAD331C62ull, 0xBB4783E9DB0E4647ull, 0x387F458990473B6Bull},
    {0xC8946ECFD41E5776ull, 0xB115E4069E2C5B1Eull, 0, 0}, {0xA9A4A1C434A3E055ull, 0, 0, 0}, {0x256799DCA03F926Dull, 0, 0, 0}};
constexpr std::uint64_t kStampBody[5][4] = {
    {0x4A663E264EABE260ull, 0xA3D6441668F00463ull, 0xBED40F6AC6664346ull, 0x862562BC11BB028Cull},
    {0x4A663E264EABE260ull, 0xA3D6441668F00463ull, 0xBED40F6AC6664346ull, 0x862562BC11BB028Cull},
    {0xDFAC4B4514810678ull, 0x8C38F0625AB9DFE7ull, 0, 0}, {0x4A663E264EABE260ull, 0, 0, 0}, {0x4A663E264EABE260ull, 0, 0, 0}};
constexpr std::array<float, 4> kNoPlacement{0.f, 1.f, -1.f, -1.f};
// stamp key (0 hat, 1 shirt, 2 board, 3 upper tattoo, 4 lower tattoo) <-> zone slot / the stamped part's slot (0x82545BE8)
constexpr int kKeyZone[5] = {4, 0, 3, 1, 2};
int stamp_key_of_slot(int slot) { return slot == hat ? 0 : slot == outer_torso ? 1 : slot == skate_board ? 2 : slot == arm ? 3 : slot == leg ? 4 : -1; }
} // namespace

// ======================================================================== CASAssembler (research/CREATE_A_SKATER.md "Assembler")
namespace {
using Player = std::array<int, slot_count>; // CASPartContainer: a part per PARTSLOT, -1 = kInvalidPartID
struct Assembler {
    const PartDb& db;
    // ==== body base ==== (HOST, user 2026-12-01: "allow in the body mods section to pick which body base you want skate 1 2 or 3") the game
    // whose body skins the skater wears (its head's: body_source). Every pick of a head, arms, legs, eyes or bare torso stays among that
    // game's parts; Skate 2's use Skate 3's words, so without it a Skate 2 head could be "the last head that matches" a Skate 3 skater's.
    CosmeticSource body = CosmeticSource::skate3;
    bool body_part(const Part& p) const { return p.source == body; }
    const Part* part(int i) const { return i >= 0 ? &db.parts[static_cast<std::size_t>(i)] : nullptr; }
    std::uint16_t id(std::string_view t) const { return db.index(t); }
    // GetRostralID 0x82DDCA28: the last head that matches (no break)
    // ==== body base ==== (HOST) `facial_colour`: the worn head's facial hair colour, for the closest head of another game's body
    int find_rostral(std::uint16_t gender_id, std::uint16_t tone, std::uint16_t hl_style, std::uint16_t hl_colour, std::uint16_t facial, std::uint16_t brow, bool ignore_hairline,
                     std::uint16_t facial_colour = missing16) const {
        int out = -1;
        for (const int i : db.by_slot[rostral]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (!body_part(p)) continue;
            bool ok = p.fields[gender] == gender_id && p.fields[skin_tone] == tone;
            if (!ignore_hairline) ok = ok && p.fields[hairline_shadow_style] == hl_style && p.fields[hairline_shadow_colour] == hl_colour;
            if (ok && p.fields[facial_hair_style] == facial && p.fields[eyebrow_style] == brow) out = i;
        }
        if (out < 0 && body != CosmeticSource::skate3) out = closest_rostral(gender_id, tone, hl_style, hl_colour, facial, brow, facial_colour);
        return out;
    }
    // ==== body base ==== (HOST) another game's head seldom matches in every field (Skate 1's have one brow, tones of their own, beard
    // colours apart from the hair's): the closest of the body's game, by tone first, then facial hair and its colour, brows, hairline
    // colour and style
    int closest_rostral(std::uint16_t gender_id, std::uint16_t tone, std::uint16_t hl_style, std::uint16_t hl_colour, std::uint16_t facial, std::uint16_t brow,
                        std::uint16_t facial_colour = missing16) const {
        int out = -1, best = -1;
        for (const int i : db.by_slot[rostral]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (!body_part(p) || p.fields[gender] != gender_id || p.fields[skin_tone] == missing16) continue;
            const int score = (p.fields[skin_tone] == tone ? 64 : 0) + (p.fields[facial_hair_style] == facial ? 32 : 0) +
                              (facial_colour != missing16 && p.fields[facial_hair_colour] == facial_colour ? 8 : 0) + (p.fields[eyebrow_style] == brow ? 4 : 0) +
                              (p.fields[hairline_shadow_colour] == hl_colour ? 2 : 0) + (p.fields[hairline_shadow_style] == hl_style ? 1 : 0);
            if (score > best) { best = score; out = i; }
        }
        return out;
    }
    // GetArmPartForTorso 0x82DDCBA0
    int arm_for_torso(const Part* torso, std::uint16_t tone, std::uint16_t normal) const {
        if (!torso || torso->fields[arm_model_required] == missing16) return -1;
        for (const int i : db.by_slot[arm]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (!body_part(p)) continue;
            if (p.fields[gender] == torso->fields[gender] && p.fields[arm_model_type] == torso->fields[arm_model_required] && p.fields[skin_tone] == tone && p.fields[skin_normal] == normal) return i;
        }
        // ==== body base ==== (HOST) another game's arms: any of its body types (Skate 1 has one), and Skate 1 has no forearm cut (its bicep
        // cut instead, under the sleeve)
        if (body != CosmeticSource::skate3) {
            const auto want = torso->fields[arm_model_required];
            for (const auto type : {want, want == id("forearm") ? id("bicept") : want})
                for (const int i : db.by_slot[arm]) {
                    const auto& p = db.parts[static_cast<std::size_t>(i)];
                    if (body_part(p) && p.fields[gender] == torso->fields[gender] && p.fields[arm_model_type] == type && p.fields[skin_tone] == tone) return i;
                }
        }
        return -1;
    }
    // ==== body base ==== (HOST) the body's eyes for the eyes worn (the same colour; Skate 1 has none: its heads carry their own)
    int eyes_for(const Part* eyes) const {
        if (!eyes || body == CosmeticSource::skate1) return -1;
        if (body_part(*eyes)) return eyes->index;
        int first = -1;
        for (const int i : db.by_slot[organ]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (!body_part(p) || p.fields[gender] != eyes->fields[gender]) continue;
            if (p.fields[eye_colour] == eyes->fields[eye_colour]) return i;
            if (first < 0) first = i;
        }
        return first;
    }
    // ==== body base ==== (HOST) the body's bare torso of that gender, tone and body type (the first skinned one, as RemovePart picks)
    int bare_torso_for(std::uint16_t gender_id, std::uint16_t tone, std::uint16_t normal) const {
        for (const int i : db.by_slot[outer_torso]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (body_part(p) && p.flag(is_skinned) && p.fields[gender] == gender_id) return alternate_skin(i, tone, normal);
        }
        return -1;
    }
    // GetAlternateSkinColourPartID 0x82DDBE88
    int alternate_skin(int skin, std::uint16_t tone, std::uint16_t normal) const {
        const Part* p = part(skin);
        if (!p) return skin;
        if (p->slot == rostral) {
            const int r = find_rostral(p->fields[gender], tone, p->fields[hairline_shadow_style], p->fields[hairline_shadow_colour], p->fields[facial_hair_style], p->fields[eyebrow_style], false);
            return r < 0 ? skin : r;
        }
        if (p->slot == arm || p->slot == leg || (p->slot == outer_torso && p->flag(is_skinned))) {
            int out = skin;
            for (const int i : db.by_slot[static_cast<std::size_t>(p->slot)]) { // the last match wins
                const auto& c = db.parts[static_cast<std::size_t>(i)];
                if (c.model == p->model && c.fields[gender] == p->fields[gender] && c.fields[skin_tone] == tone && c.fields[skin_normal] == normal) out = i;
            }
            // ==== body base ==== (HOST) Skate 1's skins have no body types: the tone alone
            if (out == skin && p->source != CosmeticSource::skate3 && p->fields[skin_tone] != tone)
                for (const int i : db.by_slot[static_cast<std::size_t>(p->slot)]) {
                    const auto& c = db.parts[static_cast<std::size_t>(i)];
                    if (c.model == p->model && c.fields[gender] == p->fields[gender] && c.fields[skin_tone] == tone) { out = i; break; }
                }
            return out;
        }
        return skin;
    }
    // GetDefaultPartID 0x82DDBBB8
    int default_part(int slot, bool male) const {
        for (const int i : db.by_slot[static_cast<std::size_t>(slot)]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            const auto g = db.gender(p);
            if (!(g == (male ? PartDb::male : PartDb::female) || g == PartDb::unisex) || !p.flag(is_default)) continue;
            if (db.wear_style_group(p) == missing16) return i;
            for (const int q : db.wear_style_parts(p)) if (db.parts[static_cast<std::size_t>(q)].flag(is_default_wear_style)) return q;
            return i;
        }
        return -1;
    }
    // GetHairModelByStyle 0x82DDC250: the first hair part as the fallback
    // ==== foreign cosmetics ==== (HOST) `colour`: the material of the hair being swapped. TU3's hair has one material per model, so the
    // first match is the one; Skate 1's full and hat cuts share several colour materials (blonde .. black): the same colour is kept.
    int hair_by_style(std::uint16_t style, std::uint16_t gender_id, std::uint16_t model_type, const std::string& colour = {}) const {
        if (model_type == id("none")) return -1;
        int first = -1;
        for (const int i : db.by_slot[hair]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (p.fields[hair_style] == style && p.fields[hair_model_type] == model_type && p.fields[gender] == gender_id) {
                if (colour.empty() || p.material == colour) return i;
                if (first < 0) first = i;
            }
        }
        if (first >= 0) return first;
        return db.by_slot[hair].empty() ? -1 : db.by_slot[hair].front();
    }
    bool hat_hair(const Part* p) const { return p && p->slot == hair && p->fields[hair_model_type] == id("hat"); } // IsHatHair 0x82DDC8C0
    // GetInGamePart 0x82DDBAD0 / GetDisplayOnlyPart 0x82DDC350
    int game_twin(int i, bool in_game) const {
        const Part* p = part(i);
        if (!p || p->flag(is_used_in_game) == in_game) return i;
        for (const int c : db.by_slot[static_cast<std::size_t>(p->slot)]) {
            const auto& q = db.parts[static_cast<std::size_t>(c)];
            if (q.source == p->source && q.fields[model_name] == p->fields[model_name] && q.fields[material_variant_name] == p->fields[alternate_material_name]) return c;
        }
        return i;
    }
    // GetLegForPants 0x82DDCCB8
    int leg_for_pants(const Part& pants_part, const Part* sock_part, std::uint16_t tone) const {
        const auto req = pants_part.fields[leg_model_required];
        if (req == missing16) return -1;
        for (const int i : db.by_slot[leg]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (!body_part(p)) continue;
            const bool sock_ok = sock_part ? p.fields[requires_sock_style] == sock_part->fields[sock_style]
                                           : (p.fields[requires_sock_style] == id("none") || p.fields[requires_sock_style] == missing16);
            if (p.fields[gender] == pants_part.fields[gender] && p.fields[leg_model_type] == req && sock_ok && p.fields[skin_tone] == tone) return i;
        }
        if (req == id("legs_tight") && sock_part)
            for (const int i : db.by_slot[leg]) {
                const auto& p = db.parts[static_cast<std::size_t>(i)];
                if (!body_part(p)) continue;
                if (p.fields[gender] == id("unisex") && p.fields[leg_model_type] == req && p.fields[requires_sock_style] == id("tiny")) return i;
            }
        // ==== body base ==== (HOST) another game's legs without the socks asked for (Skate 1's have none): the bare legs of that cut (the
        // socks then come off: sock_for_leg)
        if (body != CosmeticSource::skate3)
            for (const int i : db.by_slot[leg]) {
                const auto& p = db.parts[static_cast<std::size_t>(i)];
                if (body_part(p) && p.fields[gender] == pants_part.fields[gender] && p.fields[leg_model_type] == req && p.fields[skin_tone] == tone) return i;
            }
        return -1;
    }
    // GetSockForLeg 0x82DDCF10
    int sock_for_leg(const Part* leg_part, const Part* sock_part, bool& remove_leg) const {
        remove_leg = false;
        if (!leg_part || !sock_part || leg_part->fields[requires_sock_style] == missing16) return -1;
        const auto need = leg_part->fields[requires_sock_style];
        int r = sock_part->fields[sock_style] == need ? sock_part->index : -1;
        if (r < 0)
            for (const int i : db.by_slot[sock]) if (db.parts[static_cast<std::size_t>(i)].fields[sock_style] == need) { r = i; break; }
        if (r < 0) return -1;
        remove_leg = db.parts[static_cast<std::size_t>(r)].fields[sock_style] == id("tiny");
        return r;
    }
    // GetOuterTorsoRequired 0x82540AE0 / GetInnerTorsoRequired 0x82540BF8
    const Part* outer_required(const Part* outer, const Part* inner) const {
        if (outer || !inner) return outer;
        if (inner->slot == inner_torso) {
            const auto want_model = inner->fields[outer_torso_model];
            const auto want_mat = inner->fields[outer_torso_material] != missing16 ? inner->fields[outer_torso_material] : inner->fields[material_variant_name];
            for (const int i : db.by_slot[outer_torso]) {
                const auto& p = db.parts[static_cast<std::size_t>(i)];
                if (p.fields[model_name] == want_model && p.fields[material_variant_name] == want_mat) return &p;
            }
        }
        return part(default_part(outer_torso, db.gender(*inner) == PartDb::male));
    }
    const Part* inner_required(const Part* outer, const Part* inner) const {
        if (!outer) return nullptr;
        const auto need = outer->fields[inner_cut_type_required];
        if (need == missing16) return nullptr;
        if (!inner) inner = part(default_part(inner_torso, db.gender(*outer) == PartDb::male));
        if (!inner) return nullptr;
        if (inner->fields[inner_cut_type] == need) return inner;
        for (const int i : db.by_slot[inner_torso]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (p.material == inner->material && p.fields[inner_cut_type] == need) return &p;
        }
        return nullptr;
    }
    // Correct 0x8253F648: the outfit the character loads from the record
    void correct(Player& pl, Record& rec, std::uint16_t hair_colour, std::uint16_t tone, bool going_into_game) const {
        const auto normal = id(rec.body.empty() ? "average" : rec.body);
        // hair needed: 0 none, 1 hat hair, 2 full
        int hair_needed = 2;
        if (const Part* h = part(pl[hat])) {
            const auto req = h->fields[requires_hair_model_type];
            hair_needed = req == id("full") ? 2 : req != id("none") ? 1 : 0;
        }
        { // CorrectHair 0x82540538
            const Part* cur = part(pl[hair]);
            pl[hair] = -1;
            // ==== marquee items ==== (HOST, user 2026-12-21: "the skate 1/2 MQ hair to always go under the hat") a marquee cut has no hat
            // cut (GetHairModelByStyle's fallback put the first hair on); it stays, and the live skater presses it in under the hat
            // (cas_live_skater, assets::fit_hair_under_hat)
            const bool marquee_cut = cur && foreign_model_source(std::strtoull(cur->model.c_str(), nullptr, 16)) == CosmeticSource::marquee;
            if (hair_needed == 1 && cur && !hat_hair(cur) && !marquee_cut) {
                const Part* h = part(pl[hat]);
                const auto model = h && h->slot == hat ? h->fields[requires_hair_model_type] : id("none");
                cur = part(hair_by_style(cur->fields[hair_style], cur->fields[gender], model, cur->material));
            } else if (hair_needed == 2 && cur && hat_hair(cur)) {
                cur = part(hair_by_style(cur->fields[hair_style], cur->fields[gender], id("full"), cur->material));
            } else if (hair_needed == 0) cur = nullptr;
            if (cur) pl[hair] = cur->index;
        }
        if (const Part* r = part(pl[rostral])) { // CorrectRostral 0x825406E0
            const Part* h = part(pl[hair]);
            const auto hl_style = h ? h->fields[requires_hairline_shadow_style] : id("0");
            const bool ignore = r->fields[gender] == id("female") && !h;
            const int n = find_rostral(r->fields[gender], tone, hl_style, hair_colour, r->fields[facial_hair_style], r->fields[eyebrow_style], ignore,
                                       r->fields[facial_hair_colour]);
            if (n >= 0) pl[rostral] = n;
        }
        if (pl[organ] >= 0 || body == CosmeticSource::skate1) pl[organ] = eyes_for(part(pl[organ])); // ==== body base ==== (HOST) the body's eyes
        { // CorrectTorso 0x82540828
            const Part* o = outer_required(part(pl[outer_torso]), part(pl[inner_torso]));
            // ==== body base ==== (HOST) a bare torso of another game than the body's: the body's own
            if (o && o->flag(is_skinned) && !body_part(*o))
                if (const int b = bare_torso_for(o->fields[gender], tone, normal); b >= 0) o = part(b);
            // (HOST, user 2026-12-03: "taking your shirt off when female puts the male arms on") a bare torso (the whole-torso mesh, arms
            // included) of the other gender: the skater's own. The remove entry took the bare torso of the arms' gender, and the arms are a
            // man's while she wears a man's top (a Skate 2 or marquee one): his torso and arms on her
            if (const auto own = id(rec.male ? "male" : "female"); o && o->flag(is_skinned) && o->fields[gender] != own)
                if (const int b = bare_torso_for(own, tone, normal); b >= 0) o = part(b);
            const Part* in = inner_required(o, part(pl[inner_torso]));
            int a = arm_for_torso(in, tone, normal);
            if (a < 0) a = arm_for_torso(o, tone, normal);
            // ==== both genders ==== (HOST, user 2026-12-16) a Skate 3 top of the other gender (the Y filter's Both Genders): the skater's own
            // arms of the cut it asks for, where that gender has them (the host fits the top over them), not the top's gender's
            if (const auto own = id(rec.male ? "male" : "female"); o && (o->source == CosmeticSource::skate3 || o->source == CosmeticSource::marquee) && !o->flag(is_skinned) &&
                o->fields[gender] != own && o->fields[gender] != id("unisex"))
                for (const Part* t : {in, o}) {
                    if (!t) continue;
                    Part as_own = *t;
                    as_own.fields[gender] = own;
                    if (const int b = arm_for_torso(&as_own, tone, normal); b >= 0) { a = b; break; }
                }
            pl[outer_torso] = pl[inner_torso] = pl[arm] = -1;
            if (o) { if (o->flag(is_skinned)) if (const int alt = alternate_skin(o->index, tone, normal); alt >= 0) o = part(alt); pl[outer_torso] = o->index; }
            if (in) { if (in->flag(is_skinned)) if (const int alt = alternate_skin(in->index, tone, normal); alt >= 0) in = part(alt); pl[inner_torso] = in->index; }
            if (a >= 0) pl[arm] = a;
        }
        if (pl[jewellery] >= 0) { // necklace (0x82540430)
            const Part *in = part(pl[inner_torso]), *o = part(pl[outer_torso]);
            if ((in && in->flag(is_necklace_removed)) || (o && o->flag(is_necklace_removed))) pl[jewellery] = -1;
        }
        if (pl[wrist_item] >= 0) if (const Part* a = part(pl[arm]); a && a->fields[supports_wrist_item] != id("yes")) pl[wrist_item] = -1;
        { // legs from the pants (0x82DDCCB8)
            const Part *pa = part(pl[pants]), *so = part(pl[sock]);
            pl[leg] = -1;
            if (pa && pa->fields[leg_model_required] != missing16) pl[leg] = leg_for_pants(*pa, so, tone);
        }
        { // socks against the legs (0x82540D28)
            const Part *l = part(pl[leg]), *so = part(pl[sock]);
            if (l && so) {
                bool remove_leg = false;
                const int r = sock_for_leg(l, so, remove_leg);
                if (r < 0) pl[sock] = -1;
                else { pl[sock] = r; if (remove_leg) pl[leg] = -1; }
            } else if (!l && so) pl[sock] = -1;
        }
        pl[feet] = game_twin(pl[feet], going_into_game);
        pl[skate_board] = game_twin(pl[skate_board], going_into_game); // CorrectSkateboard 0x82540E20 (trucks untouched)
        pl[skate_wheel] = game_twin(pl[skate_wheel], going_into_game);
        for (int slot = 0; slot < slot_count; ++slot) { // CorrectRemovals 0x8253FD40
            const Part* p = part(pl[static_cast<std::size_t>(slot)]);
            if (!p || p->fields[requires_removal_of_components] == missing16) continue;
            std::istringstream tokens(db.string(p->fields[requires_removal_of_components]));
            for (std::string t; std::getline(tokens, t, ',');) {
                const auto at = std::find(kSlotNames.begin(), kSlotNames.end(), t);
                if (at != kSlotNames.end()) pl[static_cast<std::size_t>(at - kSlotNames.begin())] = -1;
            }
        }
        rec.installed[arm] = pl[arm]; rec.installed[leg] = pl[leg]; rec.installed[rostral] = pl[rostral]; // CorrectColours 0x8253FFA8
    }
};
// ==== body base ==== (HOST) the game whose body a record wears: its head's (Skate 3 without one)
CosmeticSource body_source(const PartDb& db, const Record& r) {
    const int h = r.installed[rostral];
    return h >= 0 && static_cast<std::size_t>(h) < db.parts.size() ? db.parts[static_cast<std::size_t>(h)].source : CosmeticSource::skate3;
}
Assembler body_assembler(const PartDb& db, const Record& r) { return Assembler{db, body_source(db, r)}; }
bool nullable_slot(int slot) { // CASAssembler::IsNullablePartSlot 0x82541008
    switch (slot) {
    case hair: case torso: case accessory: case organ: case misc: case beard: case underwear: case sock: case hat: case glasses: case wrist_item:
    case inner_torso: case piercings: case jewellery: return true;
    case belt: return true; // ==== foreign cosmetics ==== (HOST) a belt can be taken off
    case equipment: return true; // ==== marquee items ==== (HOST) and a prop put down
    default: return false;
    }
}
// The part a COLOURIZED_SLOT colours, -1 none: CASAssembler::CorrectColours 0x8253FFA8 (the record's apply-to parts, which the
// recipe's rgb blocks carry) and CorrectHair's SetCustomColourApplyToPartID(HAIR). Skin (2..5) always tints the head, arms and
// legs, and a bare (IsSkinned) torso; hat / top / socks / pants only when the part IsColourizable. Eye (6) and board (11)
// colours pick parts instead (CasSession::set_colour); eyebrow (7) and facial hair (8) colours tint no part.
// ==== every item recolourable ==== (HOST) hat / top / socks / pants / shoes take a colour whatever the part (one that is not
// IsColourizable is tinted whole, and only by a colour picked for it: record_profile_text); a deck that is not a colour deck (not
// IsColourizable: a graphic) or a pack deck, or any deck under a hex colour (the lightest colour deck, set_colour); the glasses,
// wrist item, trucks, wheels, necklace, ring and piercing their own slots (14..20).
int colour_target(const PartDb& db, const Player& pl, int colour_slot) {
    const auto part = [&](int slot) -> const Part* {
        const int i = pl[static_cast<std::size_t>(slot)];
        return i < 0 ? nullptr : &db.parts[static_cast<std::size_t>(i)];
    };
    const auto flagged = [&](int slot, Flag f) { const Part* p = part(slot); return p && p->flag(f); };
    switch (colour_slot) {
    case 0: return part(hat) ? hat : -1;
    case 1: return part(hair) ? hair : -1;
    case 2: return part(rostral) ? rostral : -1;
    case 3: return part(arm) ? arm : -1;
    case 4: return part(leg) ? leg : -1;
    case 5: return flagged(outer_torso, is_skinned) ? outer_torso : flagged(inner_torso, is_skinned) ? inner_torso : -1;
    case 9: return part(outer_torso) && !flagged(outer_torso, is_skinned) ? outer_torso : -1;
    case 10: return part(sock) ? sock : -1;
    case 12: return part(pants) ? pants : -1;
    case 11: { // ==== hex colours ==== (HOST) a deck that is not a colour deck takes a tint (a colour deck's colour is another deck)
        const Part* p = part(skate_board);
        return p && (!p->flag(is_colourizable) || is_custom_cosmetic_material(std::strtoull(p->material.c_str(), nullptr, 16))) ? skate_board : -1;
    }
    case shoes_colour_slot: return part(feet) ? feet : -1;
    case glasses_colour_slot: return part(glasses) ? glasses : -1;
    case wrist_colour_slot: return part(wrist_item) ? wrist_item : -1;
    case truck_colour_slot: return part(skate_truck) ? skate_truck : -1;
    case wheel_colour_slot: return part(skate_wheel) ? skate_wheel : -1;
    case necklace_colour_slot: return part(jewellery) ? jewellery : -1;
    case ring_colour_slot: return part(accessory) ? accessory : -1;
    case belt_colour_slot: return part(belt) ? belt : -1; // ==== foreign cosmetics ==== (HOST)
    case piercing_colour_slot: return part(piercings) ? piercings : -1;
    default: return -1;
    }
}
// CASSimManager::GetColourForZone 0x825388B8: the record's colour for the zone, else CASColourHelper::GetDefaultColourForZone.
const Collection* zone_colour(const AttribDb& attrib, const Record& r, int zone) {
    std::string name = r.colours[static_cast<std::size_t>(zone)];
    if (name.empty())
        for (const auto* z : attrib.of_class("cac_colour_zone"))
            if (std::atoi(attrib.field(*z, kZoneSlot).c_str()) == zone) {
                const auto d = attrib.field(*z, kZoneColour);
                if (const auto colon = d.rfind(':'); colon != std::string::npos) name = d.substr(colon + 1);
            }
    return name.empty() ? nullptr : attrib.find("cac_colour", name);
}
// ==== hex colours ==== (HOST) GetColourZoneForComponent 0x82541310: skin components 3..5 take the skin zone 2
// ==== face hair ==== (HOST) the brows' colour is one of the hair's
int colour_zone(int colour_slot) { return colour_slot >= 3 && colour_slot <= 5 ? 2 : colour_slot == brow_colour_slot || colour_slot == beard_colour_slot ? 1 : colour_slot; }
// The zone's default colour name (cac_colour_zone, GetDefaultColourForZone); "" for none
std::string zone_default_name(const AttribDb& attrib, int zone) {
    for (const auto* z : attrib.of_class("cac_colour_zone"))
        if (std::atoi(attrib.field(*z, kZoneSlot).c_str()) == zone) {
            const auto d = attrib.field(*z, kZoneColour);
            const auto colon = d.rfind(':');
            return colon == std::string::npos ? d : d.substr(colon + 1);
        }
    return {};
}
// The zone's cac_colour family (CasSession::colours_for_zone's), unsorted.
std::vector<const Collection*> zone_family(const AttribDb& attrib, int zone) {
    std::string family;
    for (const auto* z : attrib.of_class("cac_colour_zone"))
        if (std::atoi(attrib.field(*z, kZoneSlot).c_str()) == zone) {
            const auto d = attrib.field(*z, kZoneDefault);
            const auto colon = d.rfind(':');
            family = colon == std::string::npos ? std::string() : d.substr(colon + 1);
        }
    std::vector<const Collection*> out;
    if (!family.empty())
        for (const auto* c : attrib.of_class("cac_colour")) if (c->parent == family) out.push_back(c);
    return out;
}
// A preset's colour as the sliders, the code row and a hex colour's match see it: its base (the tint), or its swatch where it
// tints nothing (base black: the eyes' and decks' presets, which swap parts).
std::array<float, 3> preset_rgb(const std::array<float, 3>& base, const std::array<float, 4>& swatch) {
    if (base[0] + base[1] + base[2] > 1e-3f) return base;
    return {swatch[0], swatch[1], swatch[2]};
}
std::array<float, 3> preset_rgb(const AttribDb& attrib, const Collection& c) {
    const auto b = field_vec(attrib, c, kColourBase), s = field_vec(attrib, c, kColourSwatch);
    return preset_rgb({b[0], b[1], b[2]}, {s[0], s[1], s[2], s[3]});
}
// The zone's preset nearest a colour (preset_rgb): what a hex colour stands for where the game reads a colour's value string (hair /
// skin part correction, eye and deck part swaps) or saves its palette id. None for a zone without presets (the shoes).
const Collection* nearest_colour(const AttribDb& attrib, int zone, const std::array<float, 3>& rgb) {
    const Collection* best = nullptr;
    float best_d = 0.f;
    for (const auto* c : zone_family(attrib, zone)) {
        const auto b = preset_rgb(attrib, *c);
        float d = 0.f;
        for (int k = 0; k < 3; ++k) d += (b[std::size_t(k)] - rgb[std::size_t(k)]) * (b[std::size_t(k)] - rgb[std::size_t(k)]);
        if (!best || d < best_d) { best = c; best_d = d; }
    }
    return best;
}
// A record colour's base and highlight (Customizations::SetColourization's pair, i_modulateColor1 / 2): a cac_colour's own; a hex
// colour's base is the colour and its highlight keeps the nearest preset's highlight / base ratio (the two-tone look the presets
// are authored with). False for no colour.
bool colour_tones(const AttribDb& attrib, int zone, const std::string& name, std::array<float, 3>& base, std::array<float, 3>& highlight) {
    if (const auto rgb = hex_colour(name)) {
        base = highlight = *rgb;
        if (const auto* n = nearest_colour(attrib, zone, *rgb)) {
            const auto b = field_vec(attrib, *n, kColourBase), h = field_vec(attrib, *n, kColourHighlight);
            for (std::size_t k = 0; k < 3; ++k)
                highlight[k] = std::clamp(b[k] > 1e-3f ? (*rgb)[k] * h[k] / b[k] : (*rgb)[k] + h[k] - b[k], 0.f, 1.f);
        }
        return true;
    }
    const auto* c = name.empty() ? nullptr : attrib.find("cac_colour", name);
    if (!c) return false;
    const auto b = field_vec(attrib, *c, kColourBase), h = field_vec(attrib, *c, kColourHighlight);
    base = {b[0], b[1], b[2]};
    highlight = {h[0], h[1], h[2]};
    return true;
}
// A record colour as a cac_colour: its own, or a hex colour's nearest preset.
const Collection* colour_preset(const AttribDb& attrib, int colour_slot, const std::string& name) {
    if (name.empty()) return nullptr;
    if (const auto* c = attrib.find("cac_colour", name)) return c;
    const auto rgb = hex_colour(name);
    return rgb ? nearest_colour(attrib, colour_zone(colour_slot), *rgb) : nullptr;
}
// ==== face hair ==== (HOST) a head without a painted beard: what a style of face_hair.hpp goes on
bool clean_shaven(const PartDb& db, int head) { return head >= 0 && db.text(db.parts[static_cast<std::size_t>(head)], facial_hair_style) == "clean shaven"; }
// CASColourHelper::GetColourSlotForPartSlot (HOST: the shoes' 13 and the other shop items' 14..20)
int part_colour_slot(int part_slot) {
    switch (part_slot) {
    case hat: return 0;
    case outer_torso: return 9;
    case sock: return 10;
    case skate_board: return 11;
    case pants: return 12;
    case feet: return shoes_colour_slot;
    case glasses: return glasses_colour_slot;
    case wrist_item: return wrist_colour_slot;
    case skate_truck: return truck_colour_slot;
    case skate_wheel: return wheel_colour_slot;
    case jewellery: return necklace_colour_slot;
    case accessory: return ring_colour_slot;
    case piercings: return piercing_colour_slot;
    case belt: return belt_colour_slot; // ==== foreign cosmetics ==== (HOST)
    default: return -1;
    }
}
bool custom_part(const Part& p) { return is_custom_cosmetic_material(hex64(p.material)); }
// Two parts of the same pack item (the item and its wear styles)
bool same_custom_item(const PartDb& db, int a, int b) {
    if (a < 0 || b < 0) return false;
    const auto* x = custom_cosmetic_by_material(db.parts[static_cast<std::size_t>(a)].material);
    return x && x == custom_cosmetic_by_material(db.parts[static_cast<std::size_t>(b)].material);
}
// ==== every item recolourable ==== (HOST, user 2026-11-28: "make retail shi recolorable too so like EVERY item be recolorable") A
// part its colour row tints whole (map.frag's whole-item tint: it has no colour mask of its own): a pack item, and a retail part of
// a colour slot that is not IsColourizable (an IsColourizable one keeps the game's two-tone tint; a bare torso is skin). It starts
// in its own colours and takes only a colour picked for it.
bool whole_tint_part(const Part& p) {
    return part_colour_slot(p.slot) >= 0 && !p.flag(is_skinned) && (custom_part(p) || !p.flag(is_colourizable));
}
// One item: one pack item, or one wear-style group of a slot and gender (an item's styles keep the colour picked for it)
bool same_item(const PartDb& db, int a, int b) {
    if (a < 0 || b < 0) return false;
    if (a == b || same_custom_item(db, a, b)) return true;
    const auto& x = db.parts[static_cast<std::size_t>(a)];
    const auto& y = db.parts[static_cast<std::size_t>(b)];
    const auto g = db.wear_style_group(x);
    return g != missing16 && x.slot == y.slot && x.fields[gender] == y.fields[gender] && g == db.wear_style_group(y);
}
} // namespace

std::optional<std::array<float, 3>> cac::hex_colour(std::string_view name) {
    if (name.size() != 7 || name[0] != '#') return std::nullopt;
    std::array<float, 3> rgb{};
    for (std::size_t k = 0; k < 3; ++k) {
        unsigned v = 0;
        for (std::size_t d = 0; d < 2; ++d) {
            const char ch = name[1 + k * 2 + d];
            const int n = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
            if (n < 0) return std::nullopt;
            v = v * 16 + static_cast<unsigned>(n);
        }
        rgb[k] = static_cast<float>(v) / 255.f;
    }
    return rgb;
}
std::string cac::hex_colour_name(const std::array<float, 3>& rgb) {
    char s[8];
    std::snprintf(s, sizeof s, "#%02X%02X%02X", static_cast<unsigned>(std::lround(std::clamp(rgb[0], 0.f, 1.f) * 255.f)),
                  static_cast<unsigned>(std::lround(std::clamp(rgb[1], 0.f, 1.f) * 255.f)), static_cast<unsigned>(std::lround(std::clamp(rgb[2], 0.f, 1.f) * 255.f)));
    return s;
}

const std::array<CasSession::Gesture, 37>& CasSession::gestures() {
    static const std::array<Gesture, 37> table{{
        {"ID_GESTURE_AIRGUITAR", 0xBCACFFAA652FAC9Bull, "airguitar"}, {"ID_GESTURE_AIRPLANE", 0xB4689C41B8329176ull, "airplane"},
        {"ID_GESTURE_BOXING", 0x55C88E3F1634398Full, "boxing"}, {"ID_GESTURE_BRUCE", 0x6D66EA0B63A7440Eull, "bruce"},
        {"ID_GESTURE_CHECKTIME", 0xD823630C21BBFC7Dull, "checktime"}, {"ID_GESTURE_DEVIL", 0xD5DEF8F55620FB08ull, "devil"},
        {"ID_GESTURE_DOUBLE_GUN", 0xAD17A9A2283DD9CAull, "doublegun"}, {"ID_GESTURE_DUNNO", 0xB0DC570164161DF6ull, "dunno"},
        {"ID_GESTURE_FINGERWAG", 0xCF3D7CDC67C109EAull, "fingerwag"}, {"ID_GESTURE_FISTS", 0xE0A914A40BF94EF2ull, "fists"},
        {"ID_GESTURE_BICEPFLEX", 0x151E783EEA2F0CBEull, "flex"}, {"ID_GESTURE_FLIPTABLE", 0x60C67224E6FDCC28ull, "fliptable"},
        {"ID_GESTURE_FONZ", 0xD1396FDCA3740CF8ull, "fonz"}, {"ID_GESTURE_FREEDOM", 0xD85E25F874803D8Bull, "freedom"},
        {"ID_GESTURE_FU", 0x9A1F454A38F70280ull, "fu"}, {"ID_GESTURE_GETAWAY", 0xC807B0CB9B8E44B4ull, "getouttheway"},
        {"ID_GESTURE_GETOUTTAHERE", 0x6C53A0716D15EFE2ull, "getoutahere"}, {"ID_GESTURE_HANDCUFFS", 0x7CD55C9E294B931Dull, "handcuffs"},
        {"ID_GESTURE_PUMP_HI", 0xB0742355DC5B5C9Bull, "pumphigh"}, {"ID_GESTURE_PUMP_LO", 0xA93DD26DE9C84EA6ull, "pumplow"},
        {"ID_GESTURE_PREWIND", 0x62CB73DE4DD6FD86ull, "prewind"}, {"ID_GESTURE_PEACE", 0x362C06C263B593BDull, "peace"},
        {"ID_GESTURE_FINGERPOINT", 0x7138813FCD93E42Dull, "fingerpoint"}, {"ID_GESTURE_RAISEROOF", 0xE6A8E1C2514E0095ull, "raisetheroof"},
        {"ID_GESTURE_SHAKA", 0x79027F8466FFA848ull, "shaka"}, {"ID_GESTURE_SHRUG", 0x04883DF1614F6CA0ull, "shrug"},
        {"ID_GESTURE_SKY", 0x55A60F8BF2E662E8ull, "sky"}, {"ID_GESTURE_SNAP", 0xEAA19B768D9B222Full, "snap"},
        {"ID_GESTURE_SOULARCH", 0xF7B057149574EF35ull, "soularch"}, {"ID_GESTURE_SPOCK", 0x1EF1DE28802EA038ull, "spock"},
        {"ID_GESTURE_SURFSUP", 0xB5E67EC99EADFAE8ull, "surfsup"}, {"ID_GESTURE_SWINGHIGH", 0xF45B889FCD9831A7ull, "swinghigh"},
        {"ID_GESTURE_SWINGLOW", 0x4751C21A35429D0Bull, "swinglow"}, {"ID_GESTURE_THROWARMS", 0x130FF44033181BB6ull, "throwarms"},
        {"ID_GESTURE_THMB_DWN", 0x81C7C64D5290E218ull, "thumbsdown"}, {"ID_GESTURE_WINGS", 0xCB97CA0E1DDBDF14ull, "wings"},
        {"ID_GESTURE_YARDSALE", 0xBD81B91A70FB59B1ull, "yardsale"}}};
    return table;
}

// ==== saves ==== cac::Record <-> CACRecord (create_skater.hpp; research/SAVE_SKATER_TEAM_GRAPHICS.md section 3)
namespace {
std::string hex16(std::uint64_t v) { char b[20]; std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v)); return b; }
CacPartId part_id(const PartDb& db, int index) {
    if (index < 0) return {};
    const auto& p = db.parts[static_cast<std::size_t>(index)];
    return {hex64(p.model), hex64(p.material)};
}
// The part each colour slot tints (CASAssembler::CorrectColours 0x8253FFA8; CREATE_A_SKATER.md): -1 = none or not traced (the
// loaded part id stays). Slots 7, 8 and 11 never carry one in the samples.
constexpr std::array<int, 13> kColourPart{hat, hair, rostral, arm, leg, outer_torso, -1, -1, -1, outer_torso, sock, -1, pants};
// The part a stamp key is printed on (0 hat, 1 shirt, 2 board, 3 upper tattoo, 4 lower tattoo).
constexpr std::array<int, 5> kStampPart{hat, outer_torso, skate_board, arm, leg};
// An in-game twin a saved record holds (an older build listed Skate 1's worn decks beside their clean ones; user 2026-12-21): its
// display part, as Correct gives the Create-A-Skater screen (goingIntoGame false); going into the game swaps the worn one back in
void display_twins(const PartDb& db, Record& r) {
    const Assembler a{db};
    for (const int s : {feet, skate_board, skate_wheel}) r.installed[static_cast<std::size_t>(s)] = a.game_twin(r.installed[static_cast<std::size_t>(s)], false);
}
} // namespace

cac::Record cac::record_from_save(const CacRecordData& d, const PartDb& db, const AttribDb& attrib, const Record& defaults) {
    Record r = defaults;
    r.male = d.male;
    r.body = d.body().empty() ? "average" : d.body();
    r.installed.fill(-1);
    for (int s = 0; s < slot_count; ++s)
        if (const auto& id = d.installed[static_cast<std::size_t>(s)]; id.valid())
            if (const auto* p = db.find(hex16(id.model), hex16(id.material)); p && p->slot == s) r.installed[static_cast<std::size_t>(s)] = p->index;
    display_twins(db, r);
    r.truck = d.truck;
    r.wheel = d.wheel;
    r.stance = static_cast<int>(d.stance);
    r.style = static_cast<int>(d.style);
    r.posture = static_cast<int>(d.posture);
    for (std::size_t k = 0; k < 4; ++k) r.gestures[k] = static_cast<int>(d.gestures[k]);
    for (std::size_t z = 0; z < std::min<std::size_t>(19, d.custom.morphs.size()); ++z) r.morphs[z] = d.custom.morphs[z];
    for (std::size_t s = 0; s < 13; ++s) {
        const auto* c = d.colour_ids[s] == ~std::uint64_t(0) ? nullptr : attrib.by_key("cac_colour", d.colour_ids[s]);
        r.colours[s] = c ? c->name : std::string();
        // ==== hex colours ==== (HOST) a rendered colour that is not its palette entry's: a hex colour (record_to_save keeps the
        // nearest preset's id for the original game). Eyebrow and facial hair hold the hair's while they follow it.
        if (!c || s == 7 || s == 8) continue;
        for (const auto& e : d.custom.colours)
            if (e.slot == s) {
                const auto b = field_vec(attrib, *c, kColourBase);
                bool differs = false;
                for (std::size_t k = 0; k < 3; ++k) differs = differs || std::abs(b[k] - e.base[k]) > 1.5f / 255.f;
                if (differs) r.colours[s] = hex_colour_name(e.base);
                break;
            }
    }
    r.stamps.clear();
    for (const auto& st : d.custom.stamps)
        if (st.key <= 4 && (!st.user_gen || is_local_cas_graphic(st.path)))
            r.set_stamp(st.key, st.path, hex16(st.stamp_material));
    for (std::size_t z = 0; z < 5; ++z) r.locations[z] = d.custom.locations[z] == 0xFFFFFFFFu ? -1 : static_cast<int>(d.custom.locations[z]);
    r.placements = d.custom.placements;
    r.topless = d.custom.topless;
    return r;
}

bool cac::record_to_save(const Record& r, CacRecordData& d, const PartDb& db, const AttribDb& attrib) {
    const Record before = record_from_save(d, db, attrib, r);
    bool look = false;
    if (r.male != before.male) { d.male = d.custom.male = r.male; look = true; }
    if (r.body != before.body) { d.set_body(r.body); look = true; }
    std::array<bool, slot_count> part_changed{};
    for (std::size_t s = 0; s < slot_count; ++s) {
        if (r.installed[s] == before.installed[s]) continue;
        part_changed[s] = look = true;
        d.installed[s] = part_id(db, r.installed[s]);
        auto& owned = d.owned[s];
        if (d.installed[s].valid() && std::find(owned.begin(), owned.end(), d.installed[s]) == owned.end()) {
            std::size_t total = 0;
            for (const auto& list : d.owned) total += list.size();
            if (total < 6000) {
                owned.push_back(d.installed[s]);
                if (d.owned_pad.size() >= 16) d.owned_pad.resize(d.owned_pad.size() - 16); // one filler entry fewer
            }
        }
    }
    if (r.truck != before.truck) d.truck = r.truck;
    if (r.wheel != before.wheel) d.wheel = r.wheel;
    if (r.stance != before.stance) d.stance = static_cast<std::uint32_t>(r.stance);
    if (r.style != before.style) d.style = static_cast<std::uint32_t>(r.style);
    if (r.posture != before.posture) d.posture = static_cast<std::uint32_t>(r.posture);
    for (std::size_t k = 0; k < 4; ++k)
        if (r.gestures[k] != before.gestures[k]) d.gestures[k] = static_cast<std::uint32_t>(r.gestures[k]);
    if (d.custom.morphs.size() < 19) d.custom.morphs.resize(19, 0.f);
    for (std::size_t z = 0; z < 19; ++z)
        if (r.morphs[z] != before.morphs[z]) { d.custom.morphs[z] = r.morphs[z]; look = true; }
    // colours: the palette id (record) and the rendered values (Customizations) of every changed slot; eyebrow and facial hair
    // follow the hair colour while they showed it (SetColourForZone keeps them equal in 612 of 732 samples)
    const auto entry = [&](std::uint32_t slot) -> CacCustomizations::Colour& {
        for (auto& e : d.custom.colours) if (e.slot == slot) return e;
        auto& e = d.custom.colours.emplace_back();
        e.slot = slot;
        return e;
    };
    const auto paint = [&](CacCustomizations::Colour& e, std::uint32_t s) { // a preset's or a hex colour's pair (colour_tones)
        std::array<float, 3> b{}, h{};
        if (colour_tones(attrib, colour_zone(static_cast<int>(s)), r.colours[s], b, h)) { e.base = b; e.highlight = h; }
    };
    for (std::uint32_t s = 0; s < 13; ++s) {
        const auto* c = colour_preset(attrib, static_cast<int>(s), r.colours[s]); // a hex colour: its nearest preset's palette id
        const bool colour_changed = r.colours[s] != before.colours[s];
        const int tinted = kColourPart[s];
        if (colour_changed) {
            look = true;
            d.colour_ids[s] = c ? hex64(c->key) : ~std::uint64_t(0);
            const auto old = entry(s); // a copy: entry() may grow the list
            if (c) paint(entry(s), s);
            if (s == 1 && c)
                for (const std::uint32_t follower : {7u, 8u})
                    if (r.colours[follower] == before.colours[follower]) {
                        auto& f = entry(follower);
                        if (f.base == old.base && f.highlight == old.highlight) paint(f, 1);
                    }
        }
        if (tinted >= 0 && (colour_changed || part_changed[static_cast<std::size_t>(tinted)]))
            entry(s).part = part_id(db, r.installed[static_cast<std::size_t>(tinted)]);
    }
    // Stamps editable by this host. Legacy online entries stay unless the player replaces them.
    for (int k = 0; k < 5; ++k) {
        const auto* now = r.stamp(k);
        const auto* was = before.stamp(k);
        const auto slot = static_cast<std::size_t>(kStampPart[static_cast<std::size_t>(k)]);
        const bool local = now && is_local_cas_graphic(now->path);
        if ((now == nullptr) == (was == nullptr) && (!now || *now == *was) && !(local && part_changed[slot])) continue;
        look = true;
        auto& list = d.custom.stamps;
        const auto editable = [&](const CacCustomizations::Stamp& s) {
            return s.key == k && (!s.user_gen || is_local_cas_graphic(s.path));
        };
        if (!now) { std::erase_if(list, editable); continue; }
        auto at = std::find_if(list.begin(), list.end(), [&](const CacCustomizations::Stamp& s) { return s.key == k; });
        if (at == list.end()) {
            if (list.size() >= d.custom.stamp_max) continue;
            at = list.insert(list.end(), CacCustomizations::Stamp{});
        }
        at->path = now->path;
        at->user_gen = local;
        at->stamp_material = at->user_gen ? kCacInvalidPart : hex64(now->material);
        at->key = static_cast<std::uint8_t>(k);
        at->part = part_id(db, r.installed[slot]);
    }
    for (std::size_t z = 0; z < 5; ++z)
        if (r.locations[z] != before.locations[z]) { d.custom.locations[z] = r.locations[z] < 0 ? 0xFFFFFFFFu : static_cast<std::uint32_t>(r.locations[z]); look = true; }
    for (std::size_t z = 0; z < 5; ++z)
        if (r.placements[z] != before.placements[z]) { d.custom.placements[z] = r.placements[z]; look = true; }
    if (r.topless != before.topless) { d.custom.topless = r.topless; look = true; }
    return look;
}

bool CasSession::saved() const {
    std::error_code ec;
    if (from_save || skate3::io::exists(record_path, ec)) return true;
    if (!profile) return false;
    try {
        const auto cac = profile->skaters();
        return cac && cac->records[0] && cac->records[0]->unparsed.empty();
    } catch (const std::exception&) {
        return false;
    }
}

bool CasSession::switch_slot(int s) {
    if (s < 0 || s > 4 || !ensure_loaded() || !profile) return false;
    try {
        const auto cac = profile->skaters();
        if (!cac || !cac->records[static_cast<std::size_t>(s)] || !cac->records[static_cast<std::size_t>(s)]->unparsed.empty()) return false;
        Record defaults;
        defaults.morphs = default_morphs;
        record = record_from_save(*cac->records[static_cast<std::size_t>(s)], parts, attrib, defaults);
        undo = record;
        closet = {};
        preview = -1;
        cac_slot = s;
        load_closet(); // ==== closet ==== back at the player (slot 0): their other-gender outfit again (a teammate has none)
        dirty = false;
        ++revision;
        std::cout << "CAS_SAVE editing CAC slot " << s << " of " << profile->path().string() << '\n';
        return true;
    } catch (const std::exception& e) {
        std::cout << "CAS_SAVE slot " << s << " not read: " << e.what() << '\n';
        return false;
    }
}

// ==== closet ==== (HOST) the player's other-gender outfit beside their save (load_closet reads it back); the worn gender's file
// goes, its outfit is the record itself. The other gender's file is only ever replaced, never removed: an entry this session
// does not hold (create_skater.hpp) is still the player's outfit.
namespace {
const char* closet_name(bool male) { return male ? "closet-male.txt" : "closet-female.txt"; }
}
std::filesystem::path CasSession::closet_file(bool male) const {
    return (profile && !profile->path().empty() ? profile->path().parent_path() : record_path.parent_path()) / closet_name(male);
}
void CasSession::save_closet() const {
    std::error_code ec;
    const bool other = !record.male;
    if (const auto& o = closet[other ? 0 : 1]; o && o->male == other) {
        o->save(closet_file(other), parts);
        // (the file an older build kept beside record_path: read once by load_closet, then this one is the outfit)
        if (const auto old = record_path.parent_path() / closet_name(other); old != closet_file(other)) skate3::io::remove(old, ec);
    }
    skate3::io::remove(closet_file(record.male), ec);
    skate3::io::remove(record_path.parent_path() / closet_name(record.male), ec);
}
bool CasSession::load_closet() {
    if (cac_slot != 0) return false;
    const bool other = !record.male;
    auto& entry = closet[other ? 0 : 1];
    if (entry) return true;
    Record o;
    o.morphs = default_morphs;
    auto file = closet_file(other);
    if (!o.load(file, parts)) { // an older build's place
        file = record_path.parent_path() / closet_name(other);
        if (!o.load(file, parts)) return false;
    }
    if (o.male != other) return false;
    // a body part its file names that this run has not (a pack switched off) takes that gender's default part
    const Assembler a{parts};
    int filled = 0;
    for (const int s : {arm, feet, hair, organ, rostral})
        if (o.installed[static_cast<std::size_t>(s)] < 0)
            if (const int d = a.default_part(s, other); d >= 0) { o.installed[static_cast<std::size_t>(s)] = d; ++filled; }
    std::cout << "CAS_CLOSET the " << (other ? "male" : "female") << " outfit kept from an earlier visit (" << file.generic_string() << ")"
              << (filled ? ", " + std::to_string(filled) + " body part(s) at the default" : std::string()) << '\n';
    entry = std::move(o);
    return true;
}
void CasSession::save_record() {
    if (cac_slot == 0) record.save(record_path, parts); // (the readable mirror is the player's)
    if (cac_slot == 0) save_closet(); // ==== closet ====
    if (!profile) return;
    try {
        auto cac = profile->skaters().value_or(CacBackEndData{});
        auto& slot = cac.records[static_cast<std::size_t>(cac_slot)];
        if (!slot || !slot->unparsed.empty()) slot = CacRecordData::fresh(record.male);
        const bool prior_gender = slot->male;
        const auto old_parts = slot->installed;
        const bool look = record_to_save(record, *slot, parts, attrib);
        std::string recipe = "unchanged";
        if (look || slot->recipe.empty()) { // the game renders the recipe: rebuild it from the parts (save_cac_recipe.hpp)
            if (!recipe_db) recipe = "not rebuilt (no part database loaded): the game shows the old look until its own Edit Skater runs";
            else {
                auto hints = cac_recipe_hints(slot->recipe, *recipe_db);
                for (int s = 0; s < slot_count; ++s) // per-LOD shapes only carry over for unchanged parts
                    if (!(old_parts[static_cast<std::size_t>(s)] == slot->installed[static_cast<std::size_t>(s)])) hints.per_lod.erase(slot_name(s));
                if (!(old_parts[hat] == slot->installed[hat]) || !(old_parts[outer_torso] == slot->installed[outer_torso])) hints.per_lod.erase("Hair");
                if (auto rebuilt = build_cac_recipe(*slot, *recipe_db, hints)) { slot->recipe = std::move(*rebuilt); recipe = "rebuilt"; }
                else recipe = "kept: a part is not in the cas_db (DLC), the game shows the old look until its own Edit Skater runs";
            }
        }
        profile->set_skaters(cac);
        // FrontEndState_CaC::UpdateStatsAndAchievements 82603128 and PartCount 82DDF2E0.
        if (cac_slot == 0) { // (the player's statistics)
            auto& stats = profile->statistics();
            if (prior_gender != slot->male) stats.add(Statistic::gender_changes, 1.f);
            const auto board_count = slot->owned[skate_board].size() + (slot->installed[skate_board].valid() ? 1u : 0u);
            stats.set(Statistic::boards_owned, static_cast<float>(board_count));
        }
        profile->write();
        // CASShutdownOperation::OnCompleteImpl 82544828 requests the profile save only when the CAS record changed (+29 from
        // the record's changed byte, CASSimManager::Shutdown 825361A0): the centred icon only then.
        const bool edited = look || prior_gender != slot->male;
        if (edited) save_icon::notify_write();
        if (cac_slot == 0) from_save = true;
        std::cout << "CAS_SAVE slot " << cac_slot << " written to " << profile->path().string() << " (recipe " << recipe << ")"
                  << (edited ? "" : ", unchanged: no save icon") << '\n';
    } catch (const std::exception& e) {
        std::cout << "CAS_SAVE not written to the profile save: " << e.what() << '\n';
    }
}

// ==== foreign cosmetics ==== (HOST) the Y filter: one source on or off. At least one source that has items stays on.
bool CasSession::set_source(CosmeticSource source, bool on) {
    if (shown.has(source) == on) return false;
    auto next = shown;
    next.set(source, on);
    if (has.bits && !(next.bits & has.bits)) return false;
    if (!has.bits && !next.bits) return false;
    shown = next;
    ++filter_revision;
    if (shown_changed) shown_changed(shown);
    return true;
}

namespace {
std::string read_text(const std::filesystem::path& file) {
    skate3::io::ifstream in(file);
    std::string text;
    for (std::string line; std::getline(in, line);) text += line + '\n';
    return text;
}
// ==== skater setups ==== (HOST) the lines of a readable record (record.txt) that the profile save cannot hold, which apply_host_overlay
// reads: ==== multi-select ==== each multi-select slot's first part (its extras are worn only with it) and the extras ("part" / "extra");
// ==== hex colours ==== every "colour" line; ==== tattoos ==== the zones' own tattoo stamps (keys 3 / 4: the other tattoos are worn only
// with them) and the other tattoos ("tattoo").
std::string host_overlay_text(const PartDb& parts, const std::string& record_txt) {
    std::istringstream in(record_txt);
    std::string out;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto c = split(line, '\t');
        bool keep = (c.size() >= 3 && c[0] == "colour") || (c.size() >= 9 && c[0] == "tattoo") ||
                    (c.size() == 4 && c[0] == "stamp" && (c[1] == "3" || c[1] == "4")) || (c.size() >= 2 && c[0] == "smoke") ||
                    (c.size() >= 2 && c[0] == "character"); // ==== full characters ====
        if (c.size() >= 4 && (c[0] == "part" || c[0] == "extra")) {
            const auto* p = parts.find(c[2], c[3]);
            keep = p && multi_slot(p->slot);
        }
        if (keep) out += line + '\n';
    }
    return out;
}
// ==== hex colours ==== (HOST) the colours 13..20 (shoes and the other shop items): the profile save has no slot for them, the readable
// record keeps them. A hex colour of 0..12 it keeps too where the save holds that colour's nearest preset (a preset picked for an item
// tinted whole is stored as hex, and a hex within 1.5 / 255 of a preset reads back as the preset). ==== multi-select ==== (HOST) the same
// for the rings and necklaces worn beside a slot's first, ==== tattoos ==== (HOST) and for the tattoos worn beside a zone's own one.
// `text` is a readable record or its host_overlay_text; it goes over a record read from the save (the profile's skater, or a saved
// setup's: research/SKATER_SETUPS.md).
void apply_host_overlay(Record& record, const PartDb& parts, const AttribDb& attrib, const std::string& text) {
    std::istringstream txt(text);
    std::array<bool, slot_count> first_matches{}; // ==== multi-select ==== the readable record's first part of a slot is the save's
    std::map<int, std::string> txt_stamps;        // ==== tattoos ==== the readable record's own stamps (key -> path)
    std::vector<Record::Tattoo> txt_tattoos;
    for (std::string line; std::getline(txt, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto c = split(line, '\t');
        if (c.size() == 4 && c[0] == "stamp") { txt_stamps[std::atoi(c[1].c_str())] = c[2]; continue; }
        if (c.size() >= 9 && c[0] == "tattoo" && (c[1] == "1" || c[1] == "2")) {
            try {
                txt_tattoos.push_back({std::atoi(c[1].c_str()), std::atoi(c[2].c_str()),
                                       {std::stof(c[3]), std::stof(c[4]), std::stof(c[5]), std::stof(c[6])}, c[8], c[7]});
            } catch (const std::exception&) {} // a placement that is not a number: that tattoo is left off
            continue;
        }
        if (c.size() >= 4 && (c[0] == "part" || c[0] == "extra")) {
            // the save holds only a slot's first ring / necklace: the others of the readable record are worn with it as
            // long as it is still the save's (another save's record.txt adds nothing)
            if (const auto* p = parts.find(c[2], c[3]); p && multi_slot(p->slot)) {
                auto& ok = first_matches[static_cast<std::size_t>(p->slot)];
                auto& extra = record.extras[static_cast<std::size_t>(p->slot)];
                if (c[0] == "part") ok = record.installed[static_cast<std::size_t>(p->slot)] == p->index;
                else if (ok && record.installed[static_cast<std::size_t>(p->slot)] != p->index && std::find(extra.begin(), extra.end(), p->index) == extra.end())
                    extra.push_back(p->index);
            }
            continue;
        }
        if (c.size() >= 2 && c[0] == "smoke") { record.smoke = std::atoi(c[1].c_str()) != 0; continue; } // ==== cigarette smoke ====
        if (c.size() >= 2 && c[0] == "character") { if (full_character_hex(c[1])) record.character = c[1]; continue; } // ==== full characters ====
        if (c.size() < 3 || c[0] != "colour") continue;
        const int z = std::atoi(c[1].c_str());
        if (z < 0 || z >= colour_slot_count) continue;
        auto& now = record.colours[static_cast<std::size_t>(z)];
        if (z >= shoes_colour_slot) now = c[2];
        else if (hex_colour(c[2]) && z != 7 && z != 8)
            if (const auto* near = colour_preset(attrib, z, c[2]); now == c[2] || (near && near->name == now)) now = c[2];
    }
    // ==== tattoos ==== the save holds a zone's own tattoo only: the readable record's other tattoos of that zone are worn with it as long
    // as it is still the save's (another save's record.txt adds none)
    for (const auto& t : txt_tattoos) {
        const int key = t.zone == 1 ? 3 : 4;
        const auto* own = record.stamp(key);
        if (const auto at = txt_stamps.find(key); own && at != txt_stamps.end() && at->second == own->path) record.tattoos.push_back(t);
    }
}
} // namespace

bool CasSession::unlocked(std::uint32_t category, std::string_view name) const {
    if (cac::g_unlock_everything) return true; // UNLOCK EVERYTHING (cas_unlock_policy.hpp)
    if (category == unlock_clothing_sponsor && cac::port_code_gated_unlock(name)) return true; // PORT POLICY (cas_unlock_policy.hpp)
    const auto hash = native_unlock_name_hash(name);
    if (sources && sources->dlc_granted(category, hash)) return true; // a DLC's data/unlocks/*.unlock (LoadUnlocksFromFiles)
    if (profile) try {
        if (const auto granted = profile->unlocks()) return granted->contains(category, hash);
    } catch (const std::exception&) {}
    return false;
}

bool CasSession::ensure_loaded() {
    if (loaded) return true;
    if (!sources && open_sources) sources = open_sources();
    bool from_db = false; // ==== DLC ==== the cas_db TU3 picks (base + DLC packs), else the exported base list
    if (sources && sources->db) {
        std::vector<int> mounted;
        for (const auto& r : sources->recipes) mounted.push_back(r.version);
        // CACPartDB::Initialize: the part table of the .recipe the game loads; its .xml twin only if that file cannot be read
        const auto& name = sources->recipes[static_cast<std::size_t>(sources->chosen)].name;
        const char* from = ".recipe";
        try {
            if (!sources->part_recipe) throw std::runtime_error("not found");
            from_db = parts.load_recipe(*sources->part_recipe, mounted, sources->version());
        } catch (const std::exception& e) {
            std::cout << "CAS_PARTS " << name << ".recipe unreadable (" << e.what() << "): the part rows of its .xml twin instead\n";
            from_db = parts.load(*sources->db, mounted, sources->version());
            from = ".xml";
        }
        if (!recipe_db) recipe_db = sources->db;
        if (from_db)                                    // ==== foreign cosmetics ==== (HOST) the player's Skate 2 / Skate 1 items (foreign_cosmetics.hpp)
            for (const auto& f : sources->foreign) {
                const auto n = parts.add_foreign_parts(*sources->db, f.models, f.source);
                std::cout << "CAS_PARTS " << n << " " << f.game << " parts (" << f.models.size() << " models)\n";
            }
        if (from_db) add_custom_cosmetic_parts(parts); // ==== Custom Cosmetics ==== (HOST) the packs' items (custom_cosmetics.hpp)
        if (from_db) {                                  // ==== undershirt ==== (HOST) after the last part: a pack's tee can go under a jacket too
            const auto undershirts = parts.add_undershirt_parts();
            std::cout << "CAS_PARTS " << undershirts << " undershirt parts (a T-shirt's picture on the retail inner torso)\n";
        }
        has.bits = 0; // ==== foreign cosmetics ==== (HOST) the sources that have items (the Filter popup's rows)
        for (const auto& p : parts.parts) if (p.slot != inner_torso) has.set(p.source, true);
        if (!(shown.bits & has.bits)) { // the saved filter shows only games that are not set up any more (config.ini): show every source
            std::cout << "CAS_FILTER the saved filter (" << shown.text() << ") shows no source that has items: every source shown\n";
            shown.bits = cosmetic_sources_all;
        }
        std::size_t dlc = 0, listed = 0;
        for (const auto& p : parts.parts) if (!parts.text(p, dlc_id).empty()) { ++dlc; listed += parts.dlc_owned(p) ? 1 : 0; }
        std::cout << "CAS_PARTS part database " << name << from << ": " << parts.parts.size()
                  << " parts, " << dlc << " DLC parts (" << listed << " of installed packs)\n";
    }
    // the game's own data only: the part database from createacharacter.big (+ DLC), the Attrib collections from db.big (no
    // converted parts.txt / attrib.txt)
    if (!from_db) {
        std::cout << "CAS_PARTS no part database: Edit Skater needs the game's data/content/createacharacter.big\n";
        return false;
    }
    if (db_big.empty()) db_big = find_cas_game_file("big/db.big");
    try {
        if (db_big.empty() || !attrib.load_db_big(db_big)) {
            std::cout << "CAS_ATTRIB no cac_* collections: Edit Skater needs the game's data/big/db.big\n";
            return false;
        }
    } catch (const std::exception& e) {
        std::cout << "CAS_ATTRIB " << db_big.string() << " unreadable: " << e.what() << '\n';
        return false;
    }
    std::cout << "CAS_ATTRIB " << attrib.all().size() << " cac_* / sponsor collections from " << db_big.string() << '\n';
    // FrontEndState_CaC ctor: AttribSysUtils::GetCollections(sponsor) 0x828DA0D8 keeps the leaf collections (none names them as
    // parent), ordered by collection key: the Brands filter list
    const auto sponsors = attrib.of_class("sponsor");
    brands.clear();
    for (const auto* s : sponsors)
        if (std::none_of(sponsors.begin(), sponsors.end(), [&](const Collection* c) { return c->parent == s->name; })) brands.push_back(s);
    std::sort(brands.begin(), brands.end(), [](const Collection* a, const Collection* b) { return std::stoull(a->key, nullptr, 16) < std::stoull(b->key, nullptr, 16); });
    Record defaults;
    for (const auto* m : attrib.of_class("cac_morph_params")) { // CASMorphParams::GetDefaultSetting: the authored default
        const auto zone = attrib.field(*m, kMorphZone);
        if (!m->parent.empty() && !zone.empty()) {
            const auto z = static_cast<std::size_t>(std::atoi(zone.c_str()));
            if (z < defaults.morphs.size()) defaults.morphs[z] = field_float(attrib, *m, kMorphDefault);
        }
    }
    default_morphs = defaults.morphs; // ==== gender switch ==== InitializePlayer's
    bool have = false; // ==== saves ==== the profile's skater first (CAC slot 0 of SKATER.P)
    std::vector<std::tuple<int, std::string, std::string>> saved_parts; // slot, model, material as the record names them
    if (profile) try {
        if (const auto cac = profile->skaters(); cac && cac->records[0] && cac->records[0]->unparsed.empty()) {
            record = record_from_save(*cac->records[0], parts, attrib, defaults);
            have = from_save = true;
            for (int s = 0; s < slot_count; ++s)
                if (const auto& id = cac->records[0]->installed[static_cast<std::size_t>(s)]; id.valid())
                    saved_parts.emplace_back(s, hex16_id(id.model), hex16_id(id.material));
            std::cout << "CAS_SAVE skater read from " << profile->path().string() << " (CAC slot 0)\n";
        }
    } catch (const std::exception& e) {
        std::cout << "CAS_SAVE the profile's skater is not used: " << e.what() << '\n';
    }
    if (have) apply_host_overlay(record, parts, attrib, read_text(record_path)); // ==== hex colours ==== / ==== multi-select ==== / ==== tattoos ==== (HOST)
    if (!have && record.load(record_path, parts)) {
        skate3::io::ifstream txt(record_path);
        for (std::string line; std::getline(txt, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto c = split(line, '\t');
            if (c.size() < 4 || c[0] != "part") continue;
            const auto s = std::find(kSlotNames.begin(), kSlotNames.end(), c[1]) - kSlotNames.begin();
            if (s < slot_count) saved_parts.emplace_back(static_cast<int>(s), c[2], c[3]);
        }
        display_twins(parts, record);
        have = true;
    }
    // PORT POLICY (not TU3): a part the .xml lists but TU3's part table has not (the two pedestrian_low variants,
    // research/CAS_PART_TABLE.md) can only come from a record an older port build saved while it listed them. The slot takes its
    // default part (GetDefaultPartID, as a new player's), so the skater keeps a torso; Finish writes it into the save.
    for (const auto& [s, model, material] : saved_parts) {
        if (record.installed[static_cast<std::size_t>(s)] >= 0 || parts.find(model, material) || !sources || !sources->db) continue;
        // ==== foreign cosmetics ==== (HOST) an item of Skate 2 / Skate 1 whose game is no longer set up: the slot's default part
        if (foreign_model_source(std::strtoull(model.c_str(), nullptr, 16)) != CosmeticSource::skate3) {
            record.installed[static_cast<std::size_t>(s)] = Assembler{parts}.default_part(s, record.male);
            std::cout << "CAS_RECORD " << slot_name(s) << " " << model << " / " << material
                      << " is an item of another game that is not set up (config.ini skate2_data / skate1_data): the slot's default part instead\n";
            continue;
        }
        // ==== Custom Cosmetics ==== (HOST) an item of a cosmetics pack that is gone (switched off in the launcher, deleted): the
        // same, so the skater keeps a top / pants / deck
        if (is_custom_cosmetic_material(std::strtoull(material.c_str(), nullptr, 16))) {
            record.installed[static_cast<std::size_t>(s)] = Assembler{parts}.default_part(s, record.male);
            std::cout << "CAS_RECORD " << slot_name(s) << " custom cosmetic " << material
                      << " is not loaded (its pack is off or gone): the slot's default part instead\n";
            continue;
        }
        // ==== mesh wear styles ==== a pack's style of a retail item that is gone: the same variant in the game's own shape (its group's
        // default where it is one), else the slot's default part
        if (is_custom_cosmetic_model(std::strtoull(model.c_str(), nullptr, 16))) {
            int keep = -1;
            for (const int i : parts.by_slot[static_cast<std::size_t>(s)]) {
                const auto& q = parts.parts[static_cast<std::size_t>(i)];
                if (q.material != material || q.flag(is_used_in_game) || is_custom_cosmetic_model(std::strtoull(q.model.c_str(), nullptr, 16))) continue;
                if (keep < 0 || q.flag(is_default_wear_style)) keep = i;
                if (q.flag(is_default_wear_style)) break;
            }
            record.installed[static_cast<std::size_t>(s)] = keep >= 0 ? keep : Assembler{parts}.default_part(s, record.male);
            std::cout << "CAS_RECORD " << slot_name(s) << " wear style " << model << " / " << material << " is not loaded (its pack is off or gone): "
                      << (keep >= 0 ? "the same variant in its own shape" : "the slot's default part") << " instead\n";
            continue;
        }
        const auto m = sources->db->models.find(std::strtoull(model.c_str(), nullptr, 16));
        if (m == sources->db->models.end()) continue;
        const auto want = std::strtoull(material.c_str(), nullptr, 16);
        bool listed = false;
        for (const auto& l : m->second.lods)
            if (l.index == 0)
                for (const auto& inst : l.instances)
                    for (const auto& v : inst) listed = listed || v.first == want;
        if (!listed) continue;
        record.installed[static_cast<std::size_t>(s)] = Assembler{parts}.default_part(s, record.male);
        std::cout << "CAS_RECORD " << slot_name(s) << " " << m->second.name << " / " << material
                  << " is not in TU3's part table (an older build listed it): the slot's default part instead\n";
    }
    // The default skater: TU3's new-player recipe, miscload.big data/cacrecipes/SavedRecipeFallbackMale.bin, read as any saved
    // skater is (record_from_save). ==== retail direct ==== (2026-11-23) it replaces private/cas/profile.txt (cas_setup.py's edited
    // copy of the same preset: its hair, feet / deck / wheel variants and the slot-22 part differed); that file is only read when
    // the game data has no recipe.
    Record fallback = defaults;
    bool fallback_from_game = false;
    if (const auto misc = find_cas_game_file("big/miscload.big"); !misc.empty()) try {
        const BigArchive big(misc);
        if (const auto* e = big.find("data/cacrecipes/SavedRecipeFallbackMale.bin")) {
            const auto data = decode_cac_record(big.read(*e));
            if (cac_record_valid(data)) {
                fallback = record_from_save(data, parts, attrib, defaults);
                int worn = 0, resolved = 0;
                for (std::size_t s = 0; s < data.installed.size(); ++s) {
                    worn += data.installed[s].valid() ? 1 : 0;
                    resolved += data.installed[s].valid() && fallback.installed[s] >= 0 ? 1 : 0;
                }
                fallback_from_game = true;
                std::cout << "CAS_DEFAULT the default skater from miscload.big SavedRecipeFallbackMale.bin: " << resolved << " / " << worn
                          << " parts found\n";
            }
        }
    } catch (const std::exception& e) { std::cout << "CAS_DEFAULT SavedRecipeFallbackMale.bin not read: " << e.what() << '\n'; }
    if (!fallback_from_game) {
        skate3::io::ifstream profile_txt(record_path.parent_path() / "profile.txt");
        for (std::string line; std::getline(profile_txt, line);) {
            std::istringstream in(line);
            std::string tag, slot, model, material;
            if (in >> tag >> slot >> model >> material && tag == "select")
                if (const auto* p = parts.find(model, material)) fallback.installed[static_cast<std::size_t>(p->slot)] = p->index;
        }
        if (fallback.installed[rostral] >= 0) fallback.male = parts.gender(parts.parts[static_cast<std::size_t>(fallback.installed[rostral])]) != PartDb::female;
    }
    if (!have) record = fallback; // first run: the default skater (the saved record, when there is one, was read above)
    // ==== saves ==== A record missing a body part (a fresh profile's empty CAC slot 0, edited from nothing: only the worn clothes
    // listed) would build without a head, arms, skin or feet; a TU3 record always holds them (it starts from the fallback recipe).
    // Fill each empty body slot from the default skater (INFERRED: CACRecord::Init's own defaults are not recovered).
    {
        int filled = 0;
        for (const int s : {arm, feet, hair, organ, rostral})
            if (record.installed[static_cast<std::size_t>(s)] < 0 && fallback.installed[static_cast<std::size_t>(s)] >= 0) {
                record.installed[static_cast<std::size_t>(s)] = fallback.installed[static_cast<std::size_t>(s)];
                ++filled;
            }
        if (filled) std::cout << "CAS_SAVE " << filled << " empty body slot(s) filled from the default skater\n";
    }
    // A record without colours (the profile's default skater): the colours its parts were authored in (INFERRED - CACRecord::Init's
    // own defaults are not recovered): skin from the head's SkinTone, hair from its hairline colour, eyes from the eye part; the
    // body name from the arms (SetSkinNormal's string, "average" by default).
    const auto pick = [&](int colour_slot, int part_index, Field f) {
        auto& c = record.colours[static_cast<std::size_t>(colour_slot)];
        if (!c.empty() || part_index < 0) return;
        const auto& want = parts.text(parts.parts[static_cast<std::size_t>(part_index)], f);
        for (const auto& col : colours_for_zone(colour_slot)) if (!want.empty() && col.value == want) { c = col.name; return; }
    };
    pick(2, record.installed[rostral], skin_tone);
    pick(1, record.installed[rostral], hairline_shadow_colour);
    pick(6, record.installed[organ], eye_colour);
    if (record.installed[arm] >= 0) {
        const auto& body = parts.text(parts.parts[static_cast<std::size_t>(record.installed[arm])], skin_normal);
        if (!body.empty() && record.body == "average") record.body = body;
    }
    // ==== closet ==== (HOST) the other gender's outfit an earlier run kept (save_closet): the first switch wears it, as TU3's closet in
    // the save does
    load_closet();
    undo = record;
    morph_undo = record.morphs;
    loaded = true;
    return true;
}
std::string CasSession::colour_value(int colour_slot) const {
    if (colour_slot < 0 || static_cast<std::size_t>(colour_slot) >= record.colours.size()) return {};
    const auto* c = colour_preset(attrib, colour_slot, record.colours[static_cast<std::size_t>(colour_slot)]);
    return c ? attrib.field(*c, kColourValue) : std::string();
}
namespace {
// CasSession::colour_value for any record (the session's own record, or another CAC slot's: slot_profile_text)
std::string record_colour_value(const AttribDb& attrib, const Record& r, int colour_slot) {
    if (colour_slot < 0 || static_cast<std::size_t>(colour_slot) >= r.colours.size()) return {};
    const auto* c = colour_preset(attrib, colour_slot, r.colours[static_cast<std::size_t>(colour_slot)]);
    return c ? attrib.field(*c, kColourValue) : std::string();
}
// built()'s correction of a record: CASAssembler::Correct 0x8253F648 (HAIR / SKIN colours), then Correct's stamp tail
// (sub_8253F9D0): a hat / shirt / board graphic needs its slot's part, and that part IsLogoable
// ==== body base ==== (HOST) Skate 1's skin tone for a skater's skin colour: Skate 1 paints eight tones into its skins (00 cauc_light ..
// 07 african_dark), Skate 3 tints a light / dark one. The colour's place between the lightest and the darkest of the skin zone's presets
// (by luminance) picks the tone.
int skate1_tone(const AttribDb& attrib, const Record& r) {
    std::string name = r.colours[2];
    if (name.empty()) name = zone_default_name(attrib, 2);
    std::array<float, 3> base{}, highlight{};
    if (!colour_tones(attrib, 2, name, base, highlight)) return 0;
    const auto lum = [](const std::array<float, 3>& c) { return .299f * c[0] + .587f * c[1] + .114f * c[2]; };
    float lo = 1e9f, hi = -1e9f;
    for (const auto* c : zone_family(attrib, 2)) {
        const float l = lum(preset_rgb(attrib, *c));
        lo = std::min(lo, l);
        hi = std::max(hi, l);
    }
    if (hi <= lo) return 0;
    const float dark = std::clamp((hi - lum(base)) / (hi - lo), 0.f, 1.f);
    return std::clamp(static_cast<int>(std::lround(dark * 7.f)), 0, 7);
}
// ==== body base ==== (HOST) the head of `source`'s body nearest the one a record wears: the skin colour's tone (a Skate 1 body's own:
// skate1_tone), the hairline the hair asks for in the hair colour, the same facial hair (and its colour) and brows. Correct then takes the
// arms, legs, eyes and a bare torso from the head's game whenever the skater is built. -1 when that game has no head for the gender.
int body_head(const PartDb& parts, const AttribDb& attrib, const Record& r, CosmeticSource source) {
    const int h = r.installed[rostral];
    if (h < 0) return -1;
    const auto& head = parts.parts[static_cast<std::size_t>(h)];
    const Assembler a{parts, source};
    const auto tone = source == CosmeticSource::skate1 ? parts.index("s1:tone" + std::to_string(skate1_tone(attrib, r))) : parts.index(record_colour_value(attrib, r, 2));
    const int hair_part = r.installed[hair];
    const auto hl_style = hair_part >= 0 ? parts.parts[static_cast<std::size_t>(hair_part)].fields[requires_hairline_shadow_style] : parts.index("0");
    const auto hl_colour = parts.index(record_colour_value(attrib, r, 1));
    const int n = a.find_rostral(head.fields[gender], tone, hl_style, hl_colour, head.fields[facial_hair_style], head.fields[eyebrow_style], false, head.fields[facial_hair_colour]);
    return n >= 0 ? n : a.closest_rostral(head.fields[gender], tone, hl_style, hl_colour, head.fields[facial_hair_style], head.fields[eyebrow_style], head.fields[facial_hair_colour]);
}
// ==== body base ==== (HOST) a Skate 1 body has no eyes part (its heads carry them: Correct empties the slot), so a skater built with one
// and then given Skate 3's (or Skate 2's) head again needs eyes back: Skate 3's of its gender in the record's eye colour, else the default
int eyes_in_colour(const PartDb& parts, const AttribDb& attrib, const Record& r) {
    const auto want = record_colour_value(attrib, r, 6);
    const auto gender_of = r.male ? PartDb::male : PartDb::female;
    for (const int i : parts.by_slot[organ]) {
        const auto& p = parts.parts[static_cast<std::size_t>(i)];
        if (p.source == CosmeticSource::skate3 && parts.gender(p) == gender_of && !want.empty() && parts.text(p, eye_colour) == want) return i;
    }
    return Assembler{parts}.default_part(organ, r.male);
}
Record corrected_record(const PartDb& parts, const AttribDb& attrib, Record r, bool going_into_game) {
    Player pl = r.installed;
    const auto a = body_assembler(parts, r);
    // the skin tone: the skin colour's value (light / dark); a Skate 1 body's own tone for that colour (skate1_tone)
    const auto tone = a.body == CosmeticSource::skate1 ? parts.index("s1:tone" + std::to_string(skate1_tone(attrib, r))) : parts.index(record_colour_value(attrib, r, 2));
    a.correct(pl, r, parts.index(record_colour_value(attrib, r, 1)), tone, going_into_game);
    r.installed = pl;
    for (int slot = 0; slot < slot_count; ++slot) // ==== multi-select ==== (HOST) a slot Correct emptied (a top that takes the necklace off) has no others either
        if (multi_slot(slot) && r.installed[static_cast<std::size_t>(slot)] < 0) r.extras[static_cast<std::size_t>(slot)].clear();
    // ==== marquee items ==== (HOST, 2026-12-07) a mask over the whole head (Part::head_mask, the Deerman's balaclava among the props): no hair
    // under it (the hair came out through the mask as a big black shape); the record keeps the hair, so taking the mask off brings it back
    for (const int w : r.worn(equipment))
        if (w >= 0 && parts.parts[static_cast<std::size_t>(w)].head_mask) { r.installed[hair] = -1; break; }
    for (const int key : {0, 1, 2}) {
        const int i = r.installed[static_cast<std::size_t>(key == 0 ? hat : key == 1 ? outer_torso : skate_board)];
        if (i < 0 || !parts.parts[static_cast<std::size_t>(i)].flag(is_logoable)) r.remove_stamp(key);
    }
    return r;
}
// ==== foreign cosmetics ==== (HOST) record_from_save leaves a slot empty when its part is not in the database: an item of Skate 2 /
// Skate 1 whose game is not set up here takes the slot's default part instead (as ensure_loaded does for the saved skater), so a
// swapped-in setup keeps a top / pants / hair. Returns how many slots took one.
// ==== Custom Cosmetics ==== (user 2026-12-14: "saved skaters still seems a bit buggy") and so does an item of a cosmetics pack that
// is off or gone: a setup wearing one previewed and swapped in with that slot bare (no top / pants / hat / deck) until the next
// start, when ensure_loaded gave it the default.
int default_unloaded_foreign(const PartDb& parts, const CacRecordData& data, Record& r) {
    int n = 0;
    for (int s = 0; s < slot_count; ++s) {
        const auto& id = data.installed[static_cast<std::size_t>(s)];
        const bool other_game = foreign_model_source(id.model) != CosmeticSource::skate3;
        const bool pack = is_custom_cosmetic_material(id.material) || is_custom_cosmetic_model(id.model);
        if (r.installed[static_cast<std::size_t>(s)] >= 0 || !id.valid() || !(other_game || pack)) continue;
        int keep = -1; // a pack's wear style of a retail item: the same variant in the game's own shape (as ensure_loaded)
        if (!other_game && !is_custom_cosmetic_material(id.material))
            for (const int i : parts.by_slot[static_cast<std::size_t>(s)]) {
                const auto& q = parts.parts[static_cast<std::size_t>(i)];
                if (hex64(q.material) != id.material || q.flag(is_used_in_game) || is_custom_cosmetic_model(hex64(q.model))) continue;
                if (keep < 0 || q.flag(is_default_wear_style)) keep = i;
                if (q.flag(is_default_wear_style)) break;
            }
        r.installed[static_cast<std::size_t>(s)] = keep >= 0 ? keep : Assembler{parts}.default_part(s, r.male);
        std::cout << "CAS_RECORD " << slot_name(s) << " " << hex16(id.model) << " / " << hex16(id.material)
                  << (other_game ? " is an item of another game that is not set up (config.ini skate2_data / skate1_data)"
                                 : " is an item of a cosmetics pack that is not loaded (off or gone)")
                  << ": the slot's default part instead\n";
        ++n;
    }
    return n;
}
// ==== foreign cosmetics ==== (HOST) `r` (corrected) with the parts of the sources in `missing` changed for their slot's default part
// and corrected again; false when it wears none of them (CasSession::profile_text_without)
bool without_sources(const PartDb& parts, const AttribDb& attrib, Record& r, unsigned missing) {
    const auto gone = [&](int i) {
        return i >= 0 && (missing & foreign_source_bit(foreign_model_source(std::strtoull(parts.parts[static_cast<std::size_t>(i)].model.c_str(), nullptr, 16)))) != 0;
    };
    bool changed = false;
    // ==== body base ==== a body of a game that is missing: the nearest Skate 3 head; its arms, legs, eyes and bare torso follow it in
    // Correct (the same cut / colour of Skate 3's), not the slot's default
    if (gone(r.installed[rostral]))
        if (const int n = body_head(parts, attrib, r, CosmeticSource::skate3); n >= 0) {
            r.installed[rostral] = n;
            if (r.installed[organ] < 0) r.installed[organ] = eyes_in_colour(parts, attrib, r); // (a Skate 1 body's skater has none)
            changed = true;
        }
    for (int s = 0; s < slot_count; ++s) {
        auto& extras = r.extras[static_cast<std::size_t>(s)];
        const auto before = extras.size();
        std::erase_if(extras, gone);
        changed = changed || extras.size() != before;
        if (gone(r.installed[static_cast<std::size_t>(s)])) {
            const auto& p = parts.parts[static_cast<std::size_t>(r.installed[static_cast<std::size_t>(s)])];
            if (s == organ || s == arm || s == leg || (s == outer_torso && p.flag(is_skinned))) { changed = true; continue; } // ==== body base ==== Correct
            r.installed[static_cast<std::size_t>(s)] = Assembler{parts}.default_part(s, r.male);
            changed = true;
        }
    }
    if (changed) r = corrected_record(parts, attrib, std::move(r), true);
    return changed;
}
} // namespace

cac::Record CasSession::built(bool going_into_game) const {
    auto r = record;
    if (preview >= 0 && multi_slot(parts.parts[static_cast<std::size_t>(preview)].slot) && r.installed[static_cast<std::size_t>(parts.parts[static_cast<std::size_t>(preview)].slot)] >= 0) {
        // ==== multi-select ==== (HOST) a ring / necklace previewed in its list is worn with the others, not instead of them
        auto worn = r.worn(parts.parts[static_cast<std::size_t>(preview)].slot);
        if (std::find(worn.begin(), worn.end(), preview) == worn.end()) {
            worn.push_back(preview);
            r.set_worn(parts.parts[static_cast<std::size_t>(preview)].slot, worn);
        }
    } else if (preview >= 0) {
        const auto& p = parts.parts[static_cast<std::size_t>(preview)];
        auto& slot = r.installed[static_cast<std::size_t>(p.slot)];
        // ==== hex colours ==== (HOST) an item tinted whole previewed in the grid shows its own colours (the slot's colour is another
        // item's)
        if (whole_tint_part(p) && !same_item(parts, slot, preview))
            if (const int cs = part_colour_slot(p.slot); cs >= 0) r.colours[static_cast<std::size_t>(cs)].clear();
        slot = preview;
    }
    return corrected_record(parts, attrib, std::move(r), going_into_game);
}
namespace {
std::string record_profile_text(const PartDb& parts, const AttribDb& attrib, const Record& r);
} // namespace
std::string CasSession::profile_text(bool going_into_game) const { return record_profile_text(parts, attrib, built(going_into_game)); }
// The same choice as CreateSkaterScreen::remove(outer_torso) (CASSimManager::RemovePart 0x825377E0): the first skinned torso of the
// skater's gender, in the arm's skin tone and body; isTopless set; the shirt's graphic goes with the shirt.
// ==== gender switch ==== (HOST) The board's part of a record put back from `from`: the deck, trucks and wheels (and anything worn with
// them), their colours, the griptape's colour and picture, the board graphic (stamp key 2, zone slot 3) and the trucks' / wheels' feel.
static void keep_board(Record& rec, const Record& from) {
    for (const int slot : {skate_board, skate_truck, skate_wheel}) {
        rec.installed[static_cast<std::size_t>(slot)] = from.installed[static_cast<std::size_t>(slot)];
        rec.extras[static_cast<std::size_t>(slot)] = from.extras[static_cast<std::size_t>(slot)];
    }
    for (const int c : {11, truck_colour_slot, wheel_colour_slot, grip_colour_slot, grip_graphic_slot})
        rec.colours[static_cast<std::size_t>(c)] = from.colours[static_cast<std::size_t>(c)];
    std::erase_if(rec.stamps, [](const Record::Stamp& st) { return st.key == 2; });
    for (const auto& st : from.stamps) if (st.key == 2) rec.stamps.push_back(st);
    rec.locations[3] = from.locations[3];
    rec.placements[3] = from.placements[3];
    rec.truck = from.truck;
    rec.wheel = from.wheel;
}

void CasSession::new_player(bool male) {
    auto& rec = record;
    rec.male = male;
    const Assembler a{parts};
    for (int slot = 0; slot < slot_count; ++slot) rec.installed[static_cast<std::size_t>(slot)] = a.default_part(slot, male);
    for (auto& e : rec.extras) e.clear(); // ==== multi-select ==== (HOST)
    for (std::size_t c = 0; c < rec.colours.size(); ++c) rec.colours[c] = default_colour(static_cast<int>(c)); // each zone's default
    rec.morphs = default_morphs;
    rec.truck = rec.wheel = .7f;
    rec.stamps.clear(); // I: a new player carries no stamps
    rec.tattoos.clear(); // ==== tattoos ==== (HOST)
    rec.locations.fill(-1);
    rec.topless = false;
    rec.body = "average";
    if (const int arm_part = rec.installed[arm]; arm_part >= 0) { // the body name SetSkinNormal keeps (ensure_loaded's rule)
        const auto& body = parts.text(parts.parts[static_cast<std::size_t>(arm_part)], skin_normal);
        if (!body.empty()) rec.body = body;
    }
}

bool CasSession::dress_new_player(int part) {
    if (!loaded || part < 0 || static_cast<std::size_t>(part) >= parts.parts.size()) return false;
    const auto& p = parts.parts[static_cast<std::size_t>(part)];
    new_player(parts.gender(p) != PartDb::female);
    record.installed[static_cast<std::size_t>(p.slot)] = part;
    preview = -1;
    ++revision;
    return true;
}

// ==== body base ==== (HOST, create_skater.hpp)
CosmeticSource CasSession::body() const { return body_source(parts, record); }
std::vector<CosmeticSource> CasSession::body_sources() const {
    std::vector<CosmeticSource> out{CosmeticSource::skate3};
    const auto want = parts.index(record.male ? "male" : "female");
    for (const auto s : {CosmeticSource::skate2, CosmeticSource::skate1})
        for (const int i : parts.by_slot[rostral])
            if (const auto& p = parts.parts[static_cast<std::size_t>(i)]; p.source == s && p.fields[gender] == want && p.fields[skin_tone] != missing16) {
                out.push_back(s);
                break;
            }
    return out;
}
bool CasSession::set_body(CosmeticSource source) {
    const int h = record.installed[rostral];
    if (!loaded || h < 0) return false;
    const auto& head = parts.parts[static_cast<std::size_t>(h)];
    if (head.source == source) return false;
    const int n = body_head(parts, attrib, record, source);
    if (n < 0) return false;
    std::cout << "CAS_BODY " << slot_name(rostral) << " " << head.model << " / " << head.material << " -> " << parts.parts[static_cast<std::size_t>(n)].model << " / "
              << parts.parts[static_cast<std::size_t>(n)].material << " (" << cosmetic_source_title(source) << "'s body)\n";
    record.installed[rostral] = n;
    // eyes for a body that wears them (a record saved with Skate 1's body, which has none, comes back without)
    if (source != CosmeticSource::skate1 && record.installed[organ] < 0) record.installed[organ] = eyes_in_colour(parts, attrib, record);
    preview = -1;
    ++revision;
    return true;
}
bool CasSession::bare_torso() {
    const auto a = body_assembler(parts, record); // ==== body base ==== the body's own bare torso
    const Part* ref = a.part(record.installed[arm]);
    if (!ref) return false;
    const auto own = parts.index(record.male ? "male" : "female"); // the skater's gender, not the arms' (bare_torso_part)
    for (const int i : parts.by_slot[outer_torso]) {
        const auto& p = parts.parts[static_cast<std::size_t>(i)];
        if (!p.flag(is_skinned) || p.fields[gender] != own || !a.body_part(p)) continue;
        const int id = a.alternate_skin(i, ref->fields[skin_tone], ref->fields[skin_normal]);
        if (id < 0) return false;
        record.installed[outer_torso] = id;
        record.topless = true;
        record.remove_stamp(1);
        ++revision;
        return true;
    }
    return false;
}
namespace {
// The authored morph defaults, as ensure_loaded takes them (zones a save does not carry keep them).
Record morph_defaults(const AttribDb& attrib) {
    Record defaults;
    for (const auto* m : attrib.of_class("cac_morph_params")) {
        const auto zone = attrib.field(*m, kMorphZone);
        if (!m->parent.empty() && !zone.empty()) {
            const auto z = static_cast<std::size_t>(std::atoi(zone.c_str()));
            if (z < defaults.morphs.size()) defaults.morphs[z] = field_float(attrib, *m, kMorphDefault);
        }
    }
    return defaults;
}
} // namespace
std::optional<CacRecordData> CasSession::slot_record(int slot) const {
    if (!profile || slot < 0 || slot > 4) return std::nullopt;
    std::optional<CacBackEndData> cac;
    try { cac = profile->skaters(); } catch (const std::exception&) { return std::nullopt; }
    const auto& data = cac ? cac->records[static_cast<std::size_t>(slot)] : std::optional<CacRecordData>{};
    if (!data || !data->unparsed.empty() || !cac_record_valid(*data)) return std::nullopt;
    return data;
}
std::optional<std::string> CasSession::record_text(const CacRecordData& data, const std::string& host) const {
    if (!loaded || !data.unparsed.empty() || !cac_record_valid(data)) return std::nullopt;
    auto r = record_from_save(data, parts, attrib, morph_defaults(attrib));
    default_unloaded_foreign(parts, data, r); // ==== foreign cosmetics ====
    apply_host_overlay(r, parts, attrib, host); // ==== skater setups ==== (HOST) the stacked items and shop-item colours the save cannot hold
    return record_profile_text(parts, attrib, corrected_record(parts, attrib, std::move(r), true));
}
std::string CasSession::saved_host_text() const { return loaded ? host_overlay_text(parts, read_text(record_path)) : std::string(); }
std::string CasSession::profile_text_without(unsigned missing) const {
    if (!loaded || !missing) return {};
    auto r = built(true);
    return without_sources(parts, attrib, r, missing) ? record_profile_text(parts, attrib, r) : std::string();
}
std::optional<std::string> CasSession::record_text_without(const CacRecordData& data, unsigned missing) const {
    if (!loaded || !missing || !data.unparsed.empty() || !cac_record_valid(data)) return std::nullopt;
    auto r = record_from_save(data, parts, attrib, morph_defaults(attrib));
    default_unloaded_foreign(parts, data, r);
    r = corrected_record(parts, attrib, std::move(r), true);
    if (!without_sources(parts, attrib, r, missing)) return std::nullopt;
    return record_profile_text(parts, attrib, r);
}
std::optional<std::string> CasSession::slot_profile_text(int slot) const {
    if (!loaded) return std::nullopt;
    const auto data = slot_record(slot);
    return data ? record_text(*data) : std::nullopt;
}
bool CasSession::swap_in(const CacRecordData& data, const std::string& host) {
    if (!loaded || !profile || !data.unparsed.empty() || !cac_record_valid(data)) return false;
    try {
        auto cac = profile->skaters().value_or(CacBackEndData{});
        cac.records[0] = data;
        profile->set_skaters(cac);
        profile->write();
    } catch (const std::exception& e) {
        std::cout << "SKATER_SETUPS the swap was not written to the profile save: " << e.what() << '\n';
        return false;
    }
    // ==== closet ==== (HOST) a swap keeps the other gender's outfit; a skater of the other gender stores the one worn first, as a
    // gender switch does (StoreCurrentOutfitInCloset), so no skater the player dressed is lost to a swap
    load_closet();
    const Record worn = record;
    record = record_from_save(data, parts, attrib, morph_defaults(attrib));
    default_unloaded_foreign(parts, data, record); // ==== foreign cosmetics ==== a setup's item of a game not set up here
    apply_host_overlay(record, parts, attrib, host); // ==== skater setups ==== its stacked rings / necklaces / tattoos and shop-item colours
    record.save(record_path, parts); // the readable mirror is the swapped-in skater's now (else the last one's extras and colours would apply)
    undo = record;
    if (cac_slot == 0 && worn.male != record.male) {
        closet[worn.male ? 0 : 1] = worn;
        closet[record.male ? 0 : 1].reset();
    }
    if (cac_slot == 0) save_closet();
    preview = -1;
    from_save = true;
    dirty = false;
    ++revision;
    return true;
}
namespace {
std::string record_profile_text(const PartDb& parts, const AttribDb& attrib, const Record& r) {
    std::ostringstream out;
    for (int s = 0; s < slot_count; ++s)
        if (const int i = r.installed[static_cast<std::size_t>(s)]; i >= 0) {
            out << "select\t" << slot_name(s) << '\t' << parts.parts[static_cast<std::size_t>(i)].model << '\t' << parts.parts[static_cast<std::size_t>(i)].material << '\n';
            for (std::size_t k = 0; k < r.extras[static_cast<std::size_t>(s)].size(); ++k) { // ==== multi-select ==== (HOST) the others, as parts of their own
                const auto& x = parts.parts[static_cast<std::size_t>(r.extras[static_cast<std::size_t>(s)][k])];
                out << "select\t" << extra_slot_name(s, k + 1) << '\t' << x.model << '\t' << x.material << '\n';
            }
        }
    for (const auto* m : attrib.of_class("cac_morph_params")) { // a mesh target takes the weight of its blend channel
        // (cac_morph_params +4, Hash_0D38: CASMorphParams::Init 0x8253CA60 / GetTargetOrder 0x8253CF50, Morph_VMX 0x82794218
        // weight[channel]); the sliders write their zone (+8). Equal for every morph but nose length / height (crossed).
        const auto channel = attrib.field(*m, kMorphChannel), target = attrib.field(*m, kMorphTarget);
        if (m->parent.empty() || channel.empty() || target.empty()) continue;
        const auto z = static_cast<std::size_t>(std::atoi(channel.c_str()));
        if (z < r.morphs.size()) out << "scalar\tmorphs." << target << '\t' << r.morphs[z] << '\n';
    }
    out << "scalar\ttruck\t" << r.truck << "\nscalar\twheel\t" << r.wheel << "\nposture\t" << r.posture << '\n';
    for (std::size_t z = 0; z < r.colours.size(); ++z) if (!r.colours[z].empty()) out << "colour\t" << z << '\t' << r.colours[z] << '\n';
    for (int c = 0; c < static_cast<int>(r.colours.size()); ++c) { // the colourization each part takes: cac_colour base, highlight
        int target = colour_target(parts, r.installed, c);
        // ==== every item recolourable ==== (HOST) a colour deck under a hex colour (the lightest colour deck: set_colour) is tinted by it
        if (target < 0 && c == 11 && r.installed[skate_board] >= 0 && hex_colour(r.colours[11])) target = skate_board;
        if (target < 0) continue;
        // ==== body base ==== (HOST) Skate 1's skin maps are pale and its skin program tints them (characterskin.psh: cDiffuse x diffuse_tint,
        // a material setting); untinted they drew near white. The skin colour picked the map's tone (skate1_tone, its lightness): the tint
        // gives its hue at one brightness, so a dark tone is not darkened twice
        const bool skate1_skin = c >= 2 && c <= 5 && parts.parts[static_cast<std::size_t>(r.installed[static_cast<std::size_t>(target)])].source == CosmeticSource::skate1;
        const int zone = colour_zone(c); // GetColourZoneForComponent 0x82541310
        // ==== hex colours ==== (HOST) a preset or a hex colour; an item tinted whole (and any deck) takes only a colour picked for it
        // and says so ("whole": CasLiveSkater multiplies its whole image, not the program's colour mask)
        // ==== multi-select ==== (HOST) every ring / necklace worn takes the slot's colour (each as its own part, "Accessory_1" ...)
        const auto worn_parts = multi_slot(target) ? r.worn(target) : std::vector<int>{r.installed[static_cast<std::size_t>(target)]};
        for (std::size_t k = 0; k < worn_parts.size(); ++k) {
            std::string name = zone < static_cast<int>(r.colours.size()) ? r.colours[static_cast<std::size_t>(zone)] : std::string();
            const auto& worn = parts.parts[static_cast<std::size_t>(worn_parts[k])];
            const bool whole = whole_tint_part(worn) || target == skate_board;
            if (whole) {
                // only a colour picked for it: the UI stores those as hex (a preset too). A preset name is the zone's colour for the
                // items with a colour mask (the zone default of a new skater, or the last such item's: a save from the original game)
                // and leaves it in its own colours.
                if (!hex_colour(name)) name.clear();
            } else if (name.empty())
                if (const auto* d = zone_colour(attrib, r, zone)) name = d->name;
            std::array<float, 3> b{}, h{};
            if (!colour_tones(attrib, zone, name, b, h)) continue;
            if (skate1_skin) { // ==== body base ==== the hue of the skin colour at one brightness (the Skate 1 tone's map gives the lightness)
                const float lum = .299f * b[0] + .587f * b[1] + .114f * b[2];
                const float f = .72f / std::max(lum, .05f);
                for (std::size_t q = 0; q < 3; ++q) { b[q] = std::min(1.f, b[q] * f); h[q] = std::min(1.f, h[q] * f); }
            }
            out << "tint\t" << (k == 0 ? std::string(slot_name(target)) : extra_slot_name(target, k)) << '\t' << b[0] << ',' << b[1] << ',' << b[2] << '\t'
                << h[0] << ',' << h[1] << ',' << h[2] << (whole ? "\twhole" : "") << '\n';
        }
    }
    // ==== griptape ==== (HOST) written as lines an online peer of an older build accepts (an unknown line refuses the whole skater): the
    // colour and a game graphic as tint lines of parts there are none of, the player's own picture as a stamp_png line, which is never sent
    if (r.installed[skate_board] >= 0) {
        if (const auto c = hex_colour(r.colours[grip_colour_slot])) {
            const auto rgb = std::to_string((*c)[0]) + ',' + std::to_string((*c)[1]) + ',' + std::to_string((*c)[2]);
            out << "tint\tGripColour\t" << rgb << '\t' << rgb << '\n';
        }
        if (const auto g = parse_grip_graphic(r.colours[grip_graphic_slot])) {
            const auto& p = g->placement;
            if (g->local_png.empty()) out << "tint\tGripGraphic_" << hex16_id(g->material) << '\t' << p[0] << ',' << p[1] << ',' << p[2] << '\t' << p[3] << ",0,0\n";
            else out << "stamp_png\tGripGraphic\t0\t" << p[0] << '\t' << p[1] << '\t' << p[2] << '\t' << p[3] << "\t0\t" << g->local_png << '\t' << local_cas_graphic_revision(g->local_png) << '\n';
        }
    }
    // ==== face hair ==== (HOST, face_hair.hpp) the brows' own colour and a facial hair style beyond the game's, on Skate 3's heads. Written
    // as tint lines of slots no part has: an online peer of an older build accepts and ignores them (an unknown line refuses the skater)
    if (const int h = r.installed[rostral]; h >= 0 && parts.parts[static_cast<std::size_t>(h)].source == CosmeticSource::skate3) {
        std::array<float, 3> b{}, unused{};
        const auto line = [&](const std::string& slot) {
            out << "tint\t" << slot << '\t' << b[0] << ',' << b[1] << ',' << b[2] << '\t' << b[0] << ',' << b[1] << ',' << b[2] << '\n';
        };
        if (colour_tones(attrib, 1, r.colours[brow_colour_slot], b, unused)) line("FaceBrow");
        const auto& hair_colour = r.colours[1].empty() ? zone_default_name(attrib, 1) : r.colours[1];
        // (user 2026-12-10) the beard's own colour when one is picked: a new style's, or (FaceBeard) the game's beard the head is painted with
        const auto& beard_colour = r.colours[beard_colour_slot].empty() ? hair_colour : r.colours[beard_colour_slot];
        if (find_face_hair_style(r.colours[face_hair_slot]) && r.male && clean_shaven(parts, h)) {
            if (colour_tones(attrib, 1, beard_colour, b, unused)) line("FaceHair_" + r.colours[face_hair_slot]);
        } else if (r.male && !clean_shaven(parts, h) && !r.colours[beard_colour_slot].empty() && colour_tones(attrib, 1, r.colours[beard_colour_slot], b, unused))
            line("FaceBeard");
    }
    // ==== Custom Cosmetics meshes ==== (HOST) a top with its own shape shows the body's skin wherever it does not cover the torso
    // (an off-shoulder neckline, a cropped hem): the bare torso of the skater's gender in the arms' skin tone and body (the choice
    // CasSession::bare_torso makes), which CasLiveSkater trims to what no other part covers
    bool torso_skin = false; // a "skin" line went out: the bare skin part (OuterTorsoSkin) is built
    if (const int top = r.installed[outer_torso]; top >= 0) {
        const auto& worn = parts.parts[static_cast<std::size_t>(top)];
        const bool shaped = custom_cosmetic_shape(hex64(worn.model), hex64(worn.material)).has_value(); // its mesh, or a mesh wear style's
        const auto a = body_assembler(parts, r); // ==== body base ==== the body's own bare torso
        const auto own = parts.index(r.male ? "male" : "female"); // the skater's gender, not the arms' (bare_torso_part)
        if (const Part* ref = shaped ? a.part(r.installed[arm]) : nullptr)
            for (const int i : parts.by_slot[outer_torso]) {
                const auto& p = parts.parts[static_cast<std::size_t>(i)];
                if (!p.flag(is_skinned) || p.fields[gender] != own || !a.body_part(p)) continue;
                if (const int bare = a.alternate_skin(i, ref->fields[skin_tone], ref->fields[skin_normal]); bare >= 0) {
                    out << "skin\t" << slot_name(outer_torso) << '\t' << parts.parts[static_cast<std::size_t>(bare)].model << '\t'
                        << parts.parts[static_cast<std::size_t>(bare)].material << '\n';
                    torso_skin = true;
                }
                break;
            }
    }
    // ==== tattoos ==== (HOST, user 2026-12-03: "allow multi tattoo") the zones' other tattoos first, as stamp lines of the part their
    // zone's own goes on (and of the skin a shaped top leaves bare, as below): a reader takes the last stamp line of a part as its stamp
    // and, where an earlier one is of the same tattoo zone, that one as another tattoo (CasLiveSkater draws those on the part's tattoo
    // chart, assets::cas_tattoo_chart). A reader that knows only one stamp per part keeps the zone's own (online: an older build).
    for (const auto& t : r.tattoos) {
        if (t.zone != 1 && t.zone != 2) continue;
        const int slot = t.zone == 2 ? leg : r.topless ? outer_torso : arm;
        const bool local = is_local_cas_graphic(t.path);
        const auto line = [&](std::string_view slot_text) {
            const auto& p = t.placement;
            out << (local ? "stamp_png\t" : "stamp\t") << slot_text << '\t' << t.material << '\t' << p[0] << '\t' << p[1] << '\t' << p[2] << '\t'
                << p[3] << '\t' << t.zone;
            if (local) out << '\t' << t.path << '\t' << local_cas_graphic_revision(t.path);
            out << '\n';
        };
        line(slot_name(slot));
        if (t.zone == 1 && !r.topless && torso_skin) line(std::string(slot_name(outer_torso)) + "Skin");
    }
    // the stamps: the part each one decorates (key -> slot; the upper tattoo on the torso while topless), the stamp's Misc
    // material id, its zone's placement and the zone slot; cas_build.py gives the part the stamp sheet as i_decal and the
    // placement's i_customGraphic map (the set redraws the zone live from the record, map.frag)
    for (const auto& s : r.stamps) {
        if (s.key < 0 || s.key > 4) continue;
        static constexpr int kKeySlot[5] = {hat, outer_torso, skate_board, arm, leg};
        const int slot = s.key == 3 && r.topless ? outer_torso : kKeySlot[s.key];
        const auto& p = r.placements[static_cast<std::size_t>(kKeyZone[s.key])];
        const bool local = is_local_cas_graphic(s.path);
        out << (local ? "stamp_png\t" : "stamp\t") << slot_name(slot) << '\t' << s.material << '\t'
            << p[0] << '\t' << p[1] << '\t' << p[2] << '\t' << p[3] << '\t' << kKeyZone[s.key];
        if (local) out << '\t' << s.path << '\t' << local_cas_graphic_revision(s.path);
        out << '\n';
        // ==== Custom Cosmetics meshes ==== (HOST, user 2026-12-03: "the skin exposed on the crop tops don't allow custom tattoos on the
        // stomach/back area") the upper tattoo goes on the arms while a top is on, the bare torso only when topless; the skin a shaped
        // top leaves bare is that bare torso (its model, its tattoo chart), so it takes the upper tattoo too, as the torso would
        if (s.key == 3 && !r.topless && torso_skin) {
            out << (local ? "stamp_png\t" : "stamp\t") << slot_name(outer_torso) << "Skin\t" << s.material << '\t' << p[0] << '\t' << p[1] << '\t'
                << p[2] << '\t' << p[3] << '\t' << kKeyZone[s.key];
            if (local) out << '\t' << s.path << '\t' << local_cas_graphic_revision(s.path);
            out << '\n';
        }
    }
    // ==== full characters ==== (HOST) the picked character: CasLiveSkater builds the skater from its glb (the board from the parts above)
    if (!r.character.empty()) out << "character\t" << r.character << '\n';
    out << "male\t" << (r.male ? 1 : 0) << "\ncorrected\n"; // tools/cas/cas_build.py builds these parts as they are
    return out.str();
}
} // namespace
std::vector<cac::Colour> CasSession::colours_for_zone(int colour_slot) const {
    if (colour_slot == brow_colour_slot || colour_slot == beard_colour_slot) colour_slot = 1; // ==== face hair ==== (HOST) the hair's presets
    if (colour_slot == grip_colour_slot) { // ==== griptape ==== (HOST) no zone of the game's: the deck's own grip (no colour, shown as its grey), then tape colours, kept as hex
        std::vector<Colour> grip;
        for (const char* name : {"#44484D", "#1C1C1C", "#E6E6E6", "#B3201E", "#E0701A", "#E8C522", "#3F9B3A", "#2A5FC4", "#6B35B0", "#E05A9C"}) {
            Colour c;
            if (!grip.empty()) c.name = c.value = name;
            c.base = c.highlight = *hex_colour(name);
            c.swatch = {c.base[0], c.base[1], c.base[2], 1.f};
            c.order = static_cast<int>(grip.size());
            grip.push_back(std::move(c));
        }
        return grip;
    }
    // CASColourHelper::GetColoursAvailableForZone: the cac_colour family under the zone's default colour, by sort order.
    std::vector<Colour> out;
    std::string family;
    for (const auto* z : attrib.of_class("cac_colour_zone"))
        if (std::atoi(attrib.field(*z, kZoneSlot).c_str()) == colour_slot) {
            const auto d = attrib.field(*z, kZoneDefault);
            const auto colon = d.rfind(':');
            family = colon == std::string::npos ? std::string() : d.substr(colon + 1);
        }
    if (family.empty()) return out;
    for (const auto* c : attrib.of_class("cac_colour")) {
        if (c->parent != family) continue;
        Colour col;
        col.name = c->name;
        col.value = attrib.field(*c, kColourValue);
        col.swatch = field_vec(attrib, *c, kColourSwatch);
        const auto b = field_vec(attrib, *c, kColourBase), h = field_vec(attrib, *c, kColourHighlight);
        col.base = {b[0], b[1], b[2]};
        col.highlight = {h[0], h[1], h[2]};
        col.order = std::atoi(attrib.field(*c, kColourOrder).c_str());
        out.push_back(std::move(col));
    }
    std::stable_sort(out.begin(), out.end(), [](const Colour& a, const Colour& b) { return a.order < b.order; });
    return out;
}
std::string CasSession::default_colour(int colour_slot) const {
    const int zone = colour_slot >= 3 && colour_slot <= 5 ? 2 : colour_slot;
    for (const auto* z : attrib.of_class("cac_colour_zone"))
        if (std::atoi(attrib.field(*z, kZoneSlot).c_str()) == zone) {
            const auto d = attrib.field(*z, kZoneColour);
            const auto colon = d.rfind(':');
            return colon == std::string::npos ? d : d.substr(colon + 1);
        }
    return {};
}
// ==== face hair ==== (HOST, user 2026-12-10: "the eyebrow and beard thing are meant to be seperate from the hair in color")
void CasSession::keep_face_colours() {
    if (body() != CosmeticSource::skate3) return;
    const auto hair = record.colours[1].empty() ? default_colour(1) : record.colours[1];
    if (hair.empty()) return;
    if (record.colours[brow_colour_slot].empty()) record.colours[brow_colour_slot] = hair;
    const int head = record.installed[rostral];
    const bool beard = record.male && head >= 0 && (!clean_shaven(parts, head) || find_face_hair_style(record.colours[face_hair_slot]));
    if (beard && record.colours[beard_colour_slot].empty()) record.colours[beard_colour_slot] = hair;
}
void CasSession::set_colour(int colour_slot, const std::string& name) {
    record.colours[static_cast<std::size_t>(colour_slot)] = name;
    const auto* c = colour_preset(attrib, colour_slot, name); // a hex colour: its nearest preset (HOST)
    const auto value = c ? attrib.field(*c, kColourValue) : std::string(); // CASColourHelper::GetCASColourName
    auto& installed = record.installed;
    if (colour_slot == 6 && installed[organ] >= 0) { // CACPartDB::GetAlternateEyeColourPartID 0x82DDC078: this gender's eyes in the colour
        const auto& cur = parts.parts[static_cast<std::size_t>(installed[organ])];
        if (parts.text(cur, eye_colour) != value)
            for (const int i : parts.by_slot[organ]) {
                const auto& p = parts.parts[static_cast<std::size_t>(i)];
                // ==== body base ==== (HOST) among the eyes of the game the worn eyes are of
                if (p.fields[gender] == cur.fields[gender] && p.source == cur.source && parts.text(p, eye_colour) == value) { installed[organ] = i; break; }
            }
    }
    // ==== hex colours ==== (HOST) a deck tinted whole (a pack deck, a graphic deck) keeps itself and takes the colour as a tint
    // (colour_target 11)
    if (colour_slot == 11 && installed[skate_board] >= 0 && whole_tint_part(parts.parts[static_cast<std::size_t>(installed[skate_board])])) return;
    if (colour_slot == 11) { // CACPartDB::GetAlternateBoardColourPartID 0x82DDC160: the first logoable CAS-only deck in the colour
        // ==== every item recolourable ==== (HOST) a hex colour: the lightest colour deck, which the colour then tints (exact)
        std::string want = value;
        if (hex_colour(name)) {
            float best = -1.f;
            for (const auto* z : zone_family(attrib, 11)) {
                const auto rgb = preset_rgb(attrib, *z);
                if (rgb[0] + rgb[1] + rgb[2] > best) { best = rgb[0] + rgb[1] + rgb[2]; want = attrib.field(*z, kColourValue); }
            }
        }
        int deck = -1;           // (kInvalidPartID when none, as SetInstalledPartID then stores)
        for (const int i : parts.by_slot[skate_board]) {
            const auto& p = parts.parts[static_cast<std::size_t>(i)];
            if (!p.flag(is_used_in_game) && p.flag(is_logoable) && parts.text(p, deck_colour) == want) { deck = i; break; }
        }
        installed[skate_board] = deck;
    }
}

// ======================================================================== popups
ConfirmPopup::ConfirmPopup(std::shared_ptr<const AptMovieContext> movie) : RetailScreen(std::move(movie), "CasPopup", {"Popup"}) {}
void ConfirmPopup::on_open() {
    armed_ = shown_ = false;
    queue_state(0);
}
// The movie hides its clip and plays its dim ramp (intro, frames 1..23) before ScreenManager.IntroComplete. Retail shows the popup
// (dim and box) whole on the frame the ramp would start (user's side-by-side capture: one frame 141 -> 7), so the intro runs to
// IntroComplete within that first update (I: the Apt catch-up that does this in retail was not traced).
void ConfirmPopup::update(double seconds) {
    if (!shown_) {
        if (auto* p = player()) {
            for (int n = 0; n < 64 && !ready(); ++n) p->advance();
            flush_states();
            p->root().set_visible(true);
        }
        shown_ = true;
    }
    RetailScreen::update(seconds);
}
bool ConfirmPopup::on_input(FeInput in) {
    if (in == FeInput::back) {
        if (!cancelable) return false;
        auto c = chosen; if (c) c(-1); return true;
    }
    if (in == FeInput::select) armed_ = true; // the picker also reports OnMenuSelect while it is built: only A picks
    update_input(key_of(in));
    return false;
}
std::optional<AptValue> ConfirmPopup::native(std::string_view object, std::string_view method, std::span<const AptValue> args) {
    if (object == "Game" && method == "OnMenuSelect") {
        if (!armed_) return AptValue{};
        const int i = args.size() > 1 ? static_cast<int>(args[1].to_number()) : 0;
        auto c = chosen;
        close();
        if (c) c(i);
        return AptValue{};
    }
    if (object != "Popup") return std::nullopt;
    if (method == "GetDescription") return AptValue::of(description);
    if (method == "GetNumOptions") return AptValue::of(static_cast<int>(options.size()));
    if (method == "GetOption") {
        const int i = args.empty() ? 0 : static_cast<int>(args[0].to_number());
        return AptValue::of(i >= 0 && static_cast<std::size_t>(i) < options.size() ? options[static_cast<std::size_t>(i)] : std::string("#"));
    }
    if (method == "IsPopupCancelable") return AptValue::of(cancelable);
    return std::nullopt;
}

// ======================================================================== the FE state
CreateSkaterScreen::CreateSkaterScreen(std::shared_ptr<const AptMovieContext> movie, CasSession& session)
    : RetailScreen(std::move(movie), "CreateSkater", {}), s_(session) {}
void CreateSkaterScreen::render(std::vector<render::UiVertex>& v, std::vector<render::UiBatch>& b) const {
    slider_bars_.clear(); // ==== hex colours ==== colour_bar puts back the ones drawn now
    RetailScreen::render(v, b);
    if (popup_screen && popup_screen->is_open()) popup_screen->render(v, b);
    if (hex_popup && hex_popup->is_open()) hex_popup->render(v, b); // ==== hex colours ==== the typed colour code, over the menu
}

void CreateSkaterScreen::on_prepare() {
    if (!s_.ensure_loaded()) events.push_back("CreateSkater: no part database / Attrib collections (the game data: content/createacharacter.big, big/db.big)");
}
void CreateSkaterScreen::on_open() { // OnEnter 0x825FB0F8, then SetScreenState(EditSkaterMain)
    s_.active = true;
    blurb_hidden_ = false; // ==== hex colours ==== a new movie shows its own
    if (!resume || stack_.empty()) {
        s_.fe.unlimited_logo_scaling = read_local_cas_unlimited_scaling();
        for (std::size_t m = 0; m < menus_.size(); ++m) menus_[m] = {0, 0, kMenus[m].options};
        if (!local_cas_graphics_enabled()) std::erase(menus_[m_graphic_categories].options, 115); // HOST: Custom Logos only with its mod on
        extra_filter_ = f_all;
        s_.fe.both_genders = false; // ==== both genders ==== (HOST) off at every start: retail's lists
        preset_ = 0; // the preset instance starts on custom
        stack_.assign(1, m_main), s_.camera_pan = 0.f;
        s_.undo = s_.record;
        s_.morph_undo = s_.record.morphs;
        s_.fe.search.clear(); // ==== menu search ==== every Edit Skater starts unfiltered
        s_.fe.search_menu = -1;
    }
    resume = false;
    set_screen_state(top());
}

int CreateSkaterScreen::option_at(int menu, int index) const {
    const auto& o = menus_[static_cast<std::size_t>(menu)].options;
    return index >= 0 && static_cast<std::size_t>(index) < o.size() ? o[static_cast<std::size_t>(index)] : -1;
}
bool CreateSkaterScreen::stamp_menu(int menu) const {
    return menu == m_tattoo_thumbs || menu == m_brand_graphics || menu == m_team_graphics || menu == m_custom_logos;
}
const std::string* CreateSkaterScreen::local_graphic_at(int index) const {
    const auto& list = s_.fe.local_graphics;
    return index >= 0 && static_cast<std::size_t>(index) < list.size() ? &list[static_cast<std::size_t>(index)] : nullptr;
}
const std::string* CreateSkaterScreen::local_tattoo(int entry) const {
    if (entry > kLocalTattoo) return nullptr;
    const auto k = static_cast<std::size_t>(kLocalTattoo - entry);
    return k < s_.fe.local_graphics.size() ? &s_.fe.local_graphics[k] : nullptr;
}
void CreateSkaterScreen::local_graphics_changed() {
    if (top() == m_custom_logos || top() == m_tattoo_categories || top() == m_tattoo_thumbs) refresh_local_graphics_ = true;
}
void CreateSkaterScreen::local_graphic_imported(std::string_view reference) {
    if (!is_local_cas_graphic(reference)) return;
    local_graphics_changed();
    ++imported_logo_count_;
    last_imported_logo_ = reference.substr(local_cas_graphic_prefix.size());
    // ==== tattoos ==== (HOST, user 2026-12-03: "while on tattoo editor ... drag a png in and it then be a tattoo you can use that shows up
    // in the list") dropped in the tattoo screens it is one of the Custom Tattoos (the same pictures as Custom Logos); a moving one too
    // (user 2026-12-10: "add support for GIFs and mp4s ... on all custom like logos tattoos": a zone's tattoo plays, its other tattoos
    // on the part's chart show their first frame)
    if (std::find(stack_.begin(), stack_.end(), m_tattoo_categories) != stack_.end()) imported_tattoo_ = reference;
    import_popup_delay_ = .15; // group the filenames from one Explorer drop
}
void CreateSkaterScreen::delete_highlighted_logo() {
    if (!is_open() || top() != m_custom_logos || popup || s_.swapping()) return;
    const auto* highlighted = local_graphic_at(menus_[m_custom_logos].current);
    if (!highlighted) return;
    const auto reference = *highlighted;
    const auto filename = reference.substr(local_cas_graphic_prefix.size());
    show_popup(Popup{"ID_COMMON_WARNING_TITLE", "#Delete " + filename + " from Custom Logos?",
        {"ID_COMMON_YES", "ID_COMMON_NO"}, [this, reference](int choice) {
            if (choice != 0) return;
            if (!delete_local_cas_graphic(reference)) {
                show_popup(Popup{"ID_COMMON_WARNING_TITLE", "#Could not delete this graphic", {"ID_COMMON_OK"}, {}});
                return;
            }
            const auto matches = [&](const cac::Record::Stamp& stamp) { return stamp.path == reference; };
            std::erase_if(s_.undo.stamps, matches);
            if (s_.fe.saved_shirt_stamp && matches(*s_.fe.saved_shirt_stamp)) s_.fe.saved_shirt_stamp.reset();
            if (std::erase_if(s_.record.stamps, matches)) changed();
            if (const auto g = parse_grip_graphic(s_.record.colours[grip_graphic_slot]); g && g->local_png == reference) { // ==== griptape ====
                s_.record.colours[grip_graphic_slot].clear();
                changed();
            }
            local_graphics_changed();
        }});
}
void CreateSkaterScreen::toggle_logo_scaling() {
    const bool enabled = !s_.fe.unlimited_logo_scaling;
    if (write_local_cas_unlimited_scaling(enabled)) s_.fe.unlimited_logo_scaling = enabled;
    else show_popup(Popup{"ID_COMMON_WARNING_TITLE", "#Could not save the scaling setting", {"ID_COMMON_OK"}, {}});
}
void CreateSkaterScreen::update_logo_footer() {
    auto* movie = player();
    if (!movie || !is_open()) return;
    auto& root = movie->root();
    if (auto* old = root.child("customLogoControls")) movie->remove(*old); // the earlier free-standing hint line
    const bool multi = multi_list(); // ==== multi-select ==== (HOST) the ring / necklace lists show an X hint too
    // ==== foreign cosmetics ==== (HOST) a part list shows Y Filter when it holds items of more than one source
    const bool filter = top() == m_part_thumbs && !picking_undershirt() && open_filter && (list_sources_.count() > 1 || banner_ == 0); // ==== both genders ==== Merchandise always
    const bool tattoo = top() == m_tattoo_thumbs; // ==== tattoos ==== (HOST) A Toggle, X Adjust
    if (top() != m_custom_logos && !multi && !filter && !tattoo) {
        logo_buttons_shown_ = false; logo_buttons_stale_ = false; logo_buttons_multi_ = false; logo_buttons_filter_ = false; logo_buttons_tattoo_ = false;
        return;
    }
    if (logo_buttons_shown_ && !logo_buttons_stale_ && logo_buttons_unlimited_ == s_.fe.unlimited_logo_scaling && logo_buttons_multi_ == multi &&
        logo_buttons_filter_ == filter && logo_buttons_tattoo_ == tattoo) return;
    logo_buttons_stale_ = false;
    // The strip is createskater's mCreateSkater.panel (UpdateButtonHelp: ClearButtonItems, AddButtonItem("B", text),
    // AddButtonItem("A", text), RefreshButtonHelp). Rebuild it the same way and append X and Y after A, the order retail's
    // spawnskater uses for its X item, so the extra hints get the same icons, font, spacing and row as Select / Back.
    AptInstance* panel = root.find("mCreateSkater.panel");
    if (!panel) {
        const auto search = [&](auto& self, AptInstance& at) -> AptInstance* {
            if (at.name() == "mCreateSkater") if (auto* p = at.child("panel")) return p;
            AptInstance* found = nullptr;
            at.for_each_child([&](AptInstance& child) { if (!found) found = self(self, child); });
            return found;
        };
        panel = search(search, root);
    }
    if (!panel) return;
    const auto& m = kMenus[tattoo ? m_tattoo_thumbs : multi || filter ? m_part_thumbs : m_custom_logos];
    const char* b_text = m.b_type == 1 ? "ID_CAC_EXIT" : m.b_type == 2 ? "ID_COMMON_BACK" : m.b_type == 3 ? "ID_CAC_CHANGE_GRAPHIC" : "#";
    const char* a_text = multi || tattoo ? "#Toggle" : m.a_text == 1 ? "ID_COMMON_SELECT" : m.a_text == 2 ? "ID_COMMON_ACCEPT" : "#";
    const auto item = [&](const char* button, std::string text) {
        const AptValue args[] = {AptValue::of(button), AptValue::of(std::move(text))};
        movie->call_method(AptValue::of(panel), "AddButtonItem", args);
    };
    movie->call_method(AptValue::of(panel), "ClearButtonItems", {});
    if (std::string_view(b_text) != "#") item("B", b_text);
    if (std::string_view(a_text) != "#") item("A", a_text);
    if (tattoo) item("X", "#Adjust");
    else if (multi) item("X", "#Colour");
    else if (!filter) {
        item("X", "#Delete");
        item("Y", s_.fe.unlimited_logo_scaling ? "#Unlimited: On" : "#Unlimited: Off");
    }
    if (filter) item("Y", "#Filter");
    movie->call_method(AptValue::of(panel), "RefreshButtonHelp", {});
    movie->flush_actions();
    logo_buttons_shown_ = true;
    logo_buttons_unlimited_ = s_.fe.unlimited_logo_scaling;
    logo_buttons_multi_ = multi;
    logo_buttons_filter_ = filter;
    logo_buttons_tattoo_ = tattoo;
}
void CreateSkaterScreen::push(int menu) {
    if (menu == s_.fe.search_menu) end_search(); // ==== menu search ==== a list entered again starts unfiltered
    stack_.push_back(menu);
    menus_[static_cast<std::size_t>(menu)].current = menus_[static_cast<std::size_t>(menu)].window = 0;
    set_screen_state(menu);
}
void CreateSkaterScreen::pop_to(int menu) {
    while (!stack_.empty() && top() != menu) stack_.pop_back();
    if (stack_.empty()) stack_.push_back(menu);
    set_screen_state(menu);
}
void CreateSkaterScreen::pop() {
    const int from = top();
    if (stack_.size() > 1) stack_.pop_back();
    if (from == m_part_thumbs) { s_.preview = -1; s_.camera_key = kStanding; changed(true, false); } // ClearPreview, the default camera
    if (from == m_part_thumbs && s_.fe.undershirt_top >= 0) { // ==== undershirt ==== (HOST) back to the top's Edit Clothing, as it was
        current_part_ = s_.fe.undershirt_top;
        s_.fe.undershirt_top = -1;
        part_filter_ = s_.fe.undershirt_filter;
        thumbs_title_ = s_.fe.undershirt_title;
        menus_[m_part_thumbs].current = s_.fe.undershirt_grid_current;
        menus_[m_part_thumbs].window = s_.fe.undershirt_grid_window;
        s_.camera_key = kTopsCamera;
    }
    if (from == m_griptape) leave_griptape();
    if (from == m_style) s_.record.gestures = gesture_slots_;
    if (from == m_tattoo_categories) { // ==== tattoos ==== (HOST) leaving the tattoo screens: the shirt / pants back on, as A in the adjust screen did
        if (s_.fe.shirt_hidden) toggle_shirt();
        if (s_.fe.pants_swapped) toggle_pants();
    }
    if (from != m_shirt_adjust && from != m_board_adjust && from != m_hat_adjust && from != m_tattoo_upper_adjust && from != m_tattoo_lower_adjust &&
        from != m_brand_graphics && from != m_team_graphics && from != m_custom_logos && from != m_tattoo_thumbs && from != m_grip_adjust)
        s_.body_key = kStanding;
    set_screen_state(top());
}
void CreateSkaterScreen::changed(bool appearance, bool swap) { // revision: the built skater differs
    if (appearance) { ++s_.revision; if (swap) s_.swap_revision = s_.revision; }
    s_.dirty = true;
}

bool CreateSkaterScreen::filter_slot(int f, int slot) const {
    switch (f) {
    case f_hats: return slot == hat;
    case f_feet: return slot == feet;
    case f_accessories: return slot == accessory;
    case f_decks: return slot == skate_board;
    case f_trucks: return slot == skate_truck;
    case f_wheels: return slot == skate_wheel;
    case f_pants: return slot == pants;
    case f_glasses: return slot == glasses;
    case f_wrist: return slot == wrist_item;
    case f_belts: return slot == belt; // ==== foreign cosmetics ==== (HOST)
    case f_props: return slot == equipment; // ==== marquee items ==== (HOST)
    case f_piercings: case f_ear_left: case f_ear_right: case f_brow_left: case f_brow_right: case f_nose_left: case f_nose_middle: case f_nose_right: case f_lip:
        return slot == piercings;
    case f_jewellery: return slot == jewellery;
    case f_tshirts: case f_button_shirts: case f_hoodies: case f_jackets: case f_sweaters: return slot == outer_torso;
    case f_socks: return slot == sock;
    case f_hair_style: return slot == hair;
    case f_facial_hair_style: case f_eyebrow_style: return slot == rostral;
    case f_skin_normal: return current_part_ >= 0 && slot == s_.parts.parts[static_cast<std::size_t>(current_part_)].slot;
    default: return false;
    }
}
bool CreateSkaterScreen::accept(int f, const Part& p) const {
    const auto& db = s_.parts;
    const auto field = [&](Field k) -> const std::string& { return db.text(p, k); };
    const Part* cur = current_part_ >= 0 ? &db.parts[static_cast<std::size_t>(current_part_)] : nullptr;
    switch (f) {
    case f_tshirts: return field(top_type) == "tshirt" || field(top_type) == "ls_tshirt";
    case f_button_shirts: return field(top_type) == "buttonshirt";
    case f_hoodies: return field(top_type) == "hoody";
    case f_jackets: return field(top_type) == "jacket";
    case f_sweaters: return field(top_type) == "sweater";
    case f_socks: return field(sock_style) != "tiny";
    case f_ear_left: return field(location) == "ear_left";
    case f_ear_right: return field(location) == "ear_right";
    case f_brow_left: return field(location) == "brow_left";
    case f_brow_right: return field(location) == "brow_right";
    case f_nose_left: return field(location) == "nose_left";
    case f_nose_middle: return field(location) == "nose_middle";
    case f_nose_right: return field(location) == "nose_right";
    case f_lip: return field(location) == "lip"; // Lip Piercings: no part of the game carries a lip location (I); ==== props ==== a pack's do
    case f_hair_style: return field(hair_model_type) == "full";
    case f_eyebrow_style: case f_facial_hair_style: { // 0x825F3DA8 / 0x825F3F38: heads like the current one but this style
        if (!cur || p.source != cur->source) return false; // ==== body base ==== (HOST) the heads of the body's game
        const auto same = [&](Field k) { return p.fields[k] == cur->fields[k]; };
        if (!same(gender) || !same(skin_tone) || !same(hairline_shadow_colour) || !same(hairline_shadow_style)) return false;
        if (f == f_facial_hair_style) return same(eyebrow_style);
        if (!same(facial_hair_style)) return false;
        return !(s_.record.male && field(eyebrow_style) == "style7");
    }
    case f_skin_normal: return cur && p.source == cur->source && p.fields[skin_tone] == cur->fields[skin_tone];
    case f_new: return false;    // NewFilter: nothing is new without a career save (HOST)
    case f_owned: return true;   // OwnedFilter: costs are not charged (every unlocked part is owned, HOST)
    case f_locked: return false; // LockedFilter: every progression unlock is unlocked (HOST)
    case f_dlc: return field(dlc_id) != "";
    case f_brands: return p.fields[manufacturer_id] == s_.fe.brand; // the brand filter: ManufacturerID == the sponsor's name
    default: return !p.flag(is_used_in_game); // the slot filters 0x825F3230
    }
}
void CreateSkaterScreen::update_parts_list(bool by_source) { // UpdatePartsList 0x82603480 -> CASSimManager::GetParts 0x825368A8
    parts_.clear();
    const auto& db = s_.parts;
    const auto hidden = hidden_unlocks(s_);
    const auto is_hidden = [&](std::uint16_t id) { return id != missing16 && std::find(hidden.begin(), hidden.end(), id) != hidden.end(); };
    list_sources_.bits = 0;
    for (int slot = 0; slot < slot_count; ++slot) {
        if (!filter_slot(part_filter_, slot)) continue;
        for (const int i : db.by_slot[static_cast<std::size_t>(slot)]) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            if (!db.dlc_owned(p)) continue; // GetParts: a DLC part of a pack that is not installed
            if (p.flag(is_used_in_game) || !accept(part_filter_, p)) continue;
            if (picking_undershirt() && !db.undershirt(p)) continue; // ==== undershirt ==== (HOST) only the T-shirts one can be worn under
            const auto g = db.gender(p);
            // ==== both genders ==== (HOST, user 2026-12-16) the Y filter's Both Genders row: Merchandise lists the other gender's items
            // too (not Body Mods). Both skeletons bind alike; a worn part brings its own gender's arms / legs (GetArmPartForTorso)
            // ==== marquee items ==== (HOST, user 2026-12-19: "i just want all the marque items for women too") a woman's lists hold
            // every marquee item, always (hair, clothes, hats); a man's keep their own gender's
            const bool both = (s_.fe.both_genders && banner_ == 0) || (!s_.record.male && p.source == CosmeticSource::marquee);
            if (!both && (s_.record.male ? g == PartDb::female : g == PartDb::male)) continue;
            if (is_hidden(p.fields[unlock]) || is_hidden(p.fields[sponsor_unlock])) continue;
            if (extra_filter_ != f_all && !accept(extra_filter_, p)) continue;
            parts_.push_back(i);
            list_sources_.set(p.source, true);
        }
    }
    // ==== foreign cosmetics ==== (HOST) the Y filter: a source switched off shows no item, in an item grid that holds items of more than one
    // source; a list of one source's items only (Body Mods' tattoos: Skate 3's) is never emptied by it, and the selector screens (Hair's
    // Style, Facial Hair, brows, body shape: no Y there) list every source
    if (by_source && list_sources_.count() > 1) std::erase_if(parts_, [&](int i) { return !s_.shown.has(db.parts[static_cast<std::size_t>(i)].source); });
    // PruneWearStyles 0x82539188: decks, pants, hats and shirts keep one entry per wear-style group - its IsDefaultWearStyle member
    // where it has one, else its first member, moved to the end (first-seen order)
    std::vector<int> pruned;
    if (!parts_.empty()) {
        const int slot = db.parts[static_cast<std::size_t>(parts_.front())].slot;
        // ==== props ==== (HOST) in the other lists a pack item's wear styles ("style_of": headphones on the head / round the neck)
        // fold the same way; the game's own parts there keep every entry (their groups were never folded)
        const bool retail_folded = slot == skate_board || slot == pants || slot == hat || slot == outer_torso;
        const bool any_pack_styles = !retail_folded && std::any_of(parts_.begin(), parts_.end(), [&](int i) {
            const auto& p = db.parts[static_cast<std::size_t>(i)];
            return custom_part(p) && !p.flag(is_default_wear_style);
        });
        if (!retail_folded && !any_pack_styles) pruned = parts_;
        else {
            std::vector<std::uint16_t> seen;
            std::vector<int> kept;
            for (const int i : parts_) {
                const auto& p = db.parts[static_cast<std::size_t>(i)];
                const auto k = db.wear_style_group(p);
                if (k == missing16 || (!retail_folded && !custom_part(p))) { pruned.push_back(i); continue; }
                if (std::find(seen.begin(), seen.end(), k) == seen.end()) {
                    seen.push_back(k);
                    if (!p.flag(is_default_wear_style)) { kept.push_back(i); continue; }
                    pruned.push_back(i);
                    continue;
                }
                if (!p.flag(is_default_wear_style)) continue;
                const auto q = std::find_if(kept.begin(), kept.end(), [&](int x) { return db.wear_style_group(db.parts[static_cast<std::size_t>(x)]) == k; });
                if (q != kept.end()) { kept.erase(q); pruned.push_back(i); }
            }
            pruned.insert(pruned.end(), kept.begin(), kept.end());
        }
    }
    parts_ = std::move(pruned);
    sort_parts(parts_);
}
void CreateSkaterScreen::sort_parts(std::vector<int>& list) const { // SortPartList 0x826035F0
    // by brand (ManufacturerID, "no_brand" when untagged; strcmp order - ties keep the database order, INFERRED: TU3's
    // eastl::quick_sort is not stable); then colourizable / logoable parts go to the front (each inserted at the front, so in
    // reverse), the "skate" brand and the unbranded to the end.
    const auto& db = s_.parts;
    const auto brand = [&](int i) { const auto& b = db.text(db.parts[static_cast<std::size_t>(i)], manufacturer_id); return b.empty() ? std::string("no_brand") : b; };
    std::stable_sort(list.begin(), list.end(), [&](int a, int b) { return std::strcmp(brand(a).c_str(), brand(b).c_str()) < 0; });
    std::vector<int> styled, skate, unbranded, rest;
    for (const int i : list) {
        const auto& p = db.parts[static_cast<std::size_t>(i)];
        if (p.flag(is_colourizable) || p.flag(is_logoable)) styled.push_back(i);
        else if (brand(i) == "skate") skate.push_back(i);
        else if (brand(i) == "no_brand") unbranded.push_back(i);
        else rest.push_back(i);
    }
    list.assign(styled.rbegin(), styled.rend());
    list.insert(list.end(), rest.begin(), rest.end());
    list.insert(list.end(), skate.begin(), skate.end());
    list.insert(list.end(), unbranded.begin(), unbranded.end());
    // ==== foreign cosmetics ==== (HOST) each game's items together: Skate 3's, then Skate 2's, then Skate 1's
    std::stable_sort(list.begin(), list.end(), [&](int a, int b) {
        return static_cast<int>(db.parts[static_cast<std::size_t>(a)].source) < static_cast<int>(db.parts[static_cast<std::size_t>(b)].source);
    });
    // ==== Custom Cosmetics ==== (HOST) the packs' items first in their grid, in pack order, so a player finds them at once
    std::stable_partition(list.begin(), list.end(), [&](int i) {
        return i >= 0 && is_custom_cosmetic_material(std::strtoull(db.parts[static_cast<std::size_t>(i)].material.c_str(), nullptr, 16));
    });
}
std::vector<int> CreateSkaterScreen::wear_alternates(int part) const { // CASSimManager::GetWearStyleAlternates 0x82538D38
    std::vector<int> out;
    if (part < 0) return out;
    const auto& db = s_.parts;
    const auto& p = db.parts[static_cast<std::size_t>(part)];
    out.push_back(part); // the part itself first
    const bool is_hat = p.slot == hat;
    if (p.fields[style_subcategory] == missing16 && !is_hat) return out;
    const auto key = is_hat && p.fields[style_subcategory] == missing16 ? p.fields[material_variant_name] : p.fields[style_subcategory];
    for (const int i : db.by_slot[static_cast<std::size_t>(p.slot)]) { // WearStyleFilter (vtable 0x822FE954) through GetParts
        const auto& c = db.parts[static_cast<std::size_t>(i)];
        if (i == part || !db.dlc_owned(c) || c.flag(is_used_in_game) || c.fields[gender] != p.fields[gender]) continue;
        const bool match = is_hat ? (c.fields[style_subcategory] != missing16 ? c.fields[style_subcategory] == key : c.fields[material_variant_name] == key)
                                  : c.fields[style_subcategory] == key;
        if (match) out.push_back(i);
    }
    return out;
}
// ==== undershirt ==== (HOST, create_skater.hpp PartDb::add_undershirt_parts)
bool CreateSkaterScreen::wants_undershirt(const Part& top) const {
    return top.slot == outer_torso && top.fields[inner_cut_type_required] != missing16;
}
int CreateSkaterScreen::worn_undershirt_tee() const {
    const int inner = s_.record.installed[inner_torso];
    if (inner < 0) return -1;
    const Part* tee = s_.parts.undershirt_source(s_.parts.parts[static_cast<std::size_t>(inner)]);
    return tee ? tee->index : -1;
}
int CreateSkaterScreen::undershirt_preview(int entry) const {
    const auto& db = s_.parts;
    int inner = -1;
    if (entry == kRemove) inner = db.undershirt_default(s_.record.male);
    else if (entry >= 0)
        if (const Part* u = db.undershirt(db.parts[static_cast<std::size_t>(entry)])) inner = u->index;
    if (inner < 0) return -1;
    const int worn = s_.record.installed[inner_torso];
    if (inner == worn) return -1;
    if (entry >= 0) { // a wear style of the T-shirt that is worn is the same picture
        const auto group = wear_alternates(entry);
        const int tee = worn_undershirt_tee();
        if (tee >= 0 && std::find(group.begin(), group.end(), tee) != group.end()) return -1;
    }
    return inner;
}
void CreateSkaterScreen::choose_undershirt(int entry) {
    const auto& db = s_.parts;
    int inner = -1;
    if (entry == kRemove) inner = db.undershirt_default(s_.record.male);
    else if (entry >= 0)
        if (const Part* u = db.undershirt(db.parts[static_cast<std::size_t>(entry)])) inner = u->index;
    if (inner < 0) return;
    s_.record.installed[inner_torso] = inner;
    s_.preview = -1;
    changed();
    pop(); // Edit Clothing of the top again (pop gives it its part back)
    s_.camera_key = kTopsCamera;
}
// ==== multi-select ==== (HOST, create_skater.hpp multi_slot)
bool CreateSkaterScreen::multi_list() const {
    if (top() != m_part_thumbs || picking_undershirt()) return false;
    for (int sl = 0; sl < slot_count; ++sl)
        if (filter_slot(part_filter_, sl)) return multi_slot(sl);
    return false;
}
void CreateSkaterScreen::toggle_worn(int part) {
    auto& rec = s_.record;
    const auto& p = s_.parts.parts[static_cast<std::size_t>(part)];
    auto worn = rec.worn(p.slot);
    // a selected one turns off; ==== props ==== (HOST) so does the item worn in another of its wear styles (its grid entry is its default)
    if (const auto at = std::find_if(worn.begin(), worn.end(), [&](int w) { return same_item(s_.parts, w, part); }); at != worn.end())
        worn.erase(at);
    else {
        // the first one worn starts in its own colours, as a newly worn item does (wear); the next ones take the slot's colour
        if (worn.empty() && whole_tint_part(p))
            if (const int cs = part_colour_slot(p.slot); cs >= 0) rec.colours[static_cast<std::size_t>(cs)].clear();
        worn.push_back(part);
    }
    rec.set_worn(p.slot, worn);
    toggled_part_ = part;
    s_.preview = -1;
    changed();
    set_screen_state(top()); // the list again, its check marks
}
void CreateSkaterScreen::remove_listed() {
    auto& rec = s_.record;
    int slot = -1;
    for (int sl = 0; sl < slot_count; ++sl)
        if (filter_slot(part_filter_, sl)) slot = sl;
    if (slot < 0) return;
    auto worn = rec.worn(slot);
    // the lot: every ring / necklace worn; ==== props ==== (HOST) a list of one place (Left Ear ...) only its own
    std::erase_if(worn, [&](int w) { return accept(part_filter_, s_.parts.parts[static_cast<std::size_t>(w)]); });
    rec.set_worn(slot, worn);
    s_.preview = -1;
    changed();
    set_screen_state(top());
}
// ==== item codes ==== (HOST, create_skater.hpp)
int CreateSkaterScreen::highlighted_part() const {
    if (!is_open() || top() != m_part_thumbs) return -1;
    // (user 2026-12-06: "when hovering over a model tshirt to remove, then pressing control c should copy the shirtless model") the remove
    // entry of a top or pants list: the part taking it off puts on (the bare torso, the white shorts), the one its preview shows; any
    // other list's remove entry takes the item off and leaves nothing to copy
    if (current_part_ == kRemove && !picking_undershirt()) {
        if (filter_slot(part_filter_, outer_torso)) return bare_torso_part();
        if (filter_slot(part_filter_, pants)) return bare_pants_part();
        return -1;
    }
    if (current_part_ < 0 || static_cast<std::size_t>(current_part_) >= s_.parts.parts.size()) return -1;
    return current_part_;
}
std::string CreateSkaterScreen::item_code(int p) const {
    if (p < 0 || static_cast<std::size_t>(p) >= s_.parts.parts.size()) return {};
    const auto& part = s_.parts.parts[static_cast<std::size_t>(p)];
    std::string variant = part.material;
    if (const auto* c = custom_cosmetic_by_material(part.material)) { // a pack's item: the retail variant it was made from
        char hex[17];
        std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(c->base_material));
        variant = hex;
    }
    return "0x" + part.model + ":0x" + variant;
}
std::string CreateSkaterScreen::item_name(int p) const {
    if (p < 0 || static_cast<std::size_t>(p) >= s_.parts.parts.size()) return {};
    const auto key = part_description(p);
    if (key.starts_with("#")) return key.substr(1);
    if (!localize) return key;
    std::string out;
    for (const char16_t c : localize(key)) out.push_back(c < 0x80 ? static_cast<char>(c) : '?');
    return out;
}
std::string CreateSkaterScreen::part_status(int part) const { // GetPartStatus 0x825FF5E8
    if (part < 0) return "none";
    const auto& db = s_.parts;
    const auto& p = db.parts[static_cast<std::size_t>(part)];
    if (multi_slot(p.slot)) // ==== multi-select ==== (HOST) any of the ones worn (==== props ==== in any of its wear styles)
        for (const int w : s_.record.worn(p.slot))
            if (same_item(db, w, part)) return "owned";
    // ==== undershirt ==== (HOST) in the undershirt list the T-shirt shown under the top is the worn one
    const int worn = picking_undershirt() ? worn_undershirt_tee() : s_.record.installed[static_cast<std::size_t>(p.slot)];
    if (worn == part) return "owned";
    if (worn >= 0) for (const int alt : wear_alternates(worn)) if (alt == part) return "owned";
    if (accept(f_locked, p)) return "locked";
    if (accept(f_dlc, p)) return "dlc";
    if (is_custom_cosmetic_thumbnail(p.thumbnail)) return "dlc"; // ==== Custom Cosmetics ==== its icon: the S3CE mark (shape_override)
    if (p.source == CosmeticSource::skate2 || p.source == CosmeticSource::skate1 || p.source == CosmeticSource::marquee) return "dlc"; // ==== foreign cosmetics ==== its icon: S2 / S1 / MQ (shape_override)
    return "none";
}

// ==== Custom Cosmetics ==== (HOST) A thumbnail tile (mThumbnails.mThumb<n>) holds its picture (an ImageRenderComponent named by its
// image index, loaded by Game.ImageRenderer_Load from CAC_GetThumbnailFileName) and its status icon, mIcon, which the movie puts on
// the frame labelled with CAC_GetInfoPanelType ("owned" tick, "locked", "dlc", "new"). On a custom item's tile in the "dlc" state
// the icon's shapes are replaced by the S3CE mark: drawn once (for mIcon's first shape) over the box the glyph occupies, the rest
// left out; the tile's own transform and fades apply (draw.place, draw.alpha).
bool CreateSkaterScreen::shape_override(const AptInstance& inst, const CustomControlDraw& draw) const {
    if (colour_bar(inst, draw)) return true; // ==== hex colours ==== the sliders' gradient bars and knobs
    if (!custom_item_icon && !game_item_badges) return false;
    static const bool trace = [] { // HOST diagnostic: SKATE3_CAS_ICON_TRACE=1 logs the tile shapes seen (once each) and the badges drawn
        char* e = nullptr; std::size_t n = 0;
        const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_ICON_TRACE") == 0 && e && *e;
        std::free(e);
        return on;
    }();
    const auto note = [&](std::string_view why) {
        if (!trace) return;
        std::string chain;
        for (const AptInstance* at = &inst; at; at = at->parent()) chain += (chain.empty() ? "" : "<") + at->name() + "#" + std::to_string(at->current_frame());
        if (chain.find("mThumb") == std::string::npos) return;
        static std::set<std::string> seen;
        if (seen.insert(chain + std::string(why)).second) std::cout << "CAS_ICON_CHAIN " << why << ' ' << chain << '\n';
    };
    const AptInstance* icon = inst.parent();
    for (int up = 0; icon && icon->name() != "mIcon" && up < 6; ++up) icon = icon->parent();
    if (!icon || icon->name() != "mIcon" || !icon->parent()) { note("no-mIcon"); return false; }
    { // the "dlc" segment: from its label to the next state's label (the glyph animates, frame 15 on)
        const auto dlc = icon->frame_of_label("dlc");
        std::uint32_t end = icon->frame_count();
        for (const char* label : {"none", "owned", "locked", "new"})
            if (const auto f = icon->frame_of_label(label); f && dlc && *f > *dlc) end = std::min(end, *f);
        if (!dlc || icon->current_frame() < *dlc || icon->current_frame() >= end) {
            note(dlc ? "not-dlc-frame(dlc=" + std::to_string(*dlc) + ".." + std::to_string(end) + ")" : std::string("no-dlc-label"));
            return false;
        }
    }
    std::string asset; // the tile's picture
    const std::function<void(const AptInstance&)> find = [&](const AptInstance& at) {
        if (!asset.empty()) return;
        if (at.script)
            if (const auto type = at.script->props.find("_type"); type != at.script->props.end() && type->second.kind == AptValue::Kind::string &&
                                                                type->second.text == "ImageRenderComponent")
                if (const auto a = image_assets_.find(at.name()); a != image_assets_.end()) { asset = a->second; return; }
        at.for_each_child(find);
    };
    find(*icon->parent());
    const auto slash = asset.find_last_of("\\/");
    // the badge: a custom item's S3CE mark, or a Skate 2 / Skate 1 item's "S2" / "S1" text (its picture is "fe\cas\skate2\..." / "fe\cas\skate1\...")
    const std::optional<AptTextureBinding>* badge = nullptr;
    std::string_view label; // set: typed in the movie's font instead of the S3CE texture
    if (custom_item_icon && !asset.empty() && is_custom_cosmetic_thumbnail(slash == std::string::npos ? asset : asset.substr(slash + 1))) badge = &custom_item_icon;
    else if (game_item_badges) {
        auto folders = asset;
        std::replace(folders.begin(), folders.end(), '\\', '/');
        if (folders.find("/skate2/") != std::string::npos) label = "S2";
        else if (folders.find("/skate1/") != std::string::npos) label = "S1";
        else if (folders.find("/marquee/") != std::string::npos) label = "MQ"; // ==== marquee items ====
    }
    if (!badge && label.empty()) {
        note("not-custom(" + asset + ")");
        return false;
    }
    const AptInstance* first = nullptr; // mIcon's lowest shape draws the mark; the others are dropped
    const std::function<void(const AptInstance&)> lowest = [&](const AptInstance& at) {
        if (first) return;
        if (at.movie().geometry && at.movie().geometry->shape(static_cast<std::int32_t>(at.character_id()))) { first = &at; return; }
        at.for_each_child(lowest);
    };
    icon->for_each_child(lowest);
    if (&inst != first) return true;
    const auto* shape = inst.movie().geometry->shape(static_cast<std::int32_t>(inst.character_id()));
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const auto& e : shape->elements)
        for (const auto& v : e.positions) { x0 = std::min(x0, v.x); y0 = std::min(y0, v.y); x1 = std::max(x1, v.x); y1 = std::max(y1, v.y); }
    if (x1 < x0) return true;
    const float cx = (x0 + x1) * .5f, cy = (y0 + y1) * .5f, half = std::max(x1 - x0, y1 - y0) * .5f;
    if (trace)
        std::cout << "CAS_ICON " << icon->parent()->name() << ' ' << asset << " shape " << inst.character_id() << " box " << x0 << ',' << y0
                  << ' ' << x1 << ',' << y1 << " elements " << shape->elements.size() << '\n';
    const std::uint32_t start = static_cast<std::uint32_t>(draw.vertices.size());
    if (!label.empty()) { // ==== foreign cosmetics ==== the game's name in the movie's own font (the Futura bitmap font the tile text uses), light blue, fitted to the glyph's box
        const AptFontBinding* font = nullptr;
        for (const AptInstance* at = &inst; at && !font; at = at->parent()) {
            const auto& fonts = at->movie().fonts;
            for (const char* family : {"Futura Std Medium", "Futura Std Heavy"})
                if (const auto it = fonts.find(family); it != fonts.end()) { font = &it->second; break; }
            if (!font && !fonts.empty()) {
                const auto it = fonts.find(at->movie().fallback_font);
                font = &(it != fonts.end() ? it : fonts.begin())->second;
            }
        }
        if (!font) return true;
        const auto& metrics = font->metrics;
        const float em = metrics.size > 0.f ? (metrics.weight >= 700.f ? metrics.size - 1.f : metrics.size) * 96.f / 72.f : std::max(1.f, metrics.line_height);
        constexpr float reference = 100.f; // laid out at this height, then fitted
        const float scale = font->native_layout ? reference * font->native_layout->scale_x : reference / em;
        const float scale_y = font->native_layout ? reference * font->native_layout->scale_y : scale;
        const float atlas_w = static_cast<float>(std::max(1u, font->atlas.width)), atlas_h = static_cast<float>(std::max(1u, font->atlas.height));
        struct Quad { float x0, y0, x1, y1, u0, v0, u1, v1; };
        std::vector<Quad> quads;
        float pen = 0.f, ink_x0 = 1e9f, ink_y0 = 1e9f, ink_x1 = -1e9f, ink_y1 = -1e9f;
        for (const char ch : label) {
            const auto* g = metrics.mapped_glyph(static_cast<std::uint16_t>(ch));
            if (!g) continue;
            const float gx = pen + g->x_offset * scale, gy = metrics.ascent * scale_y + g->y_offset * scale_y;
            quads.push_back({gx, gy, gx + g->width * scale, gy + g->height * scale_y, g->u / atlas_w, g->v / atlas_h, (g->u + g->width) / atlas_w, (g->v + g->height) / atlas_h});
            ink_x0 = std::min(ink_x0, quads.back().x0); ink_x1 = std::max(ink_x1, quads.back().x1);
            ink_y0 = std::min(ink_y0, quads.back().y0); ink_y1 = std::max(ink_y1, quads.back().y1);
            pen += g->advance * scale;
        }
        if (quads.empty() || ink_x1 <= ink_x0 || ink_y1 <= ink_y0) return true;
        const float fit = std::min(2.f * half * 1.0f / (ink_x1 - ink_x0), 2.f * half * 0.52f / (ink_y1 - ink_y0)); // user 2026-12-01: "make the font smaller thats a little big": about half the glyph box's height
        const float mx = (ink_x0 + ink_x1) * .5f, my = (ink_y0 + ink_y1) * .5f;
        const float tint[3]{165.f / 255.f, 220.f / 255.f, 1.f};
        for (const auto& q : quads) {
            const auto corner_at = [&](float x, float y, float u, float v) {
                render::UiVertex vertex;
                draw.place(cx + (x - mx) * fit, cy + (y - my) * fit, vertex);
                vertex.uv[0] = u; vertex.uv[1] = v;
                for (int k = 0; k < 3; ++k) vertex.colour[k] = tint[k];
                vertex.colour[3] = std::clamp(draw.alpha, 0.f, 1.f);
                vertex.texture = font->atlas.slot;
                draw.vertices.push_back(vertex);
            };
            corner_at(q.x0, q.y0, q.u0, q.v0); corner_at(q.x1, q.y0, q.u1, q.v0); corner_at(q.x1, q.y1, q.u1, q.v1);
            corner_at(q.x0, q.y0, q.u0, q.v0); corner_at(q.x1, q.y1, q.u1, q.v1); corner_at(q.x0, q.y1, q.u0, q.v1);
        }
        draw.batches.push_back(render::UiBatch{start, static_cast<std::uint32_t>(quads.size() * 6), false});
        return true;
    }
    const auto corner = [&](float u, float v) {
        render::UiVertex vertex;
        draw.place(cx - half + 2.f * half * u, cy - half + 2.f * half * v, vertex);
        vertex.uv[0] = u; vertex.uv[1] = v;
        for (int k = 0; k < 3; ++k) vertex.colour[k] = 1.f;
        vertex.colour[3] = std::clamp(draw.alpha, 0.f, 1.f);
        vertex.texture = (*badge)->slot;
        draw.vertices.push_back(vertex);
    };
    corner(0.f, 0.f); corner(1.f, 0.f); corner(1.f, 1.f);
    corner(0.f, 0.f); corner(1.f, 1.f); corner(0.f, 1.f);
    draw.batches.push_back(render::UiBatch{start, 6, false});
    return true;
}

std::vector<const Collection*> CreateSkaterScreen::presets() const { // GetCollections(cac_presets): the leaf presets by key
    const auto all = s_.attrib.of_class("cac_presets");
    std::vector<const Collection*> out;
    for (const auto* p : all)
        if (std::none_of(all.begin(), all.end(), [&](const Collection* c) { return c->parent == p->name; })) out.push_back(p);
    std::sort(out.begin(), out.end(), [](const Collection* a, const Collection* b) { return std::stoull(a->key, nullptr, 16) < std::stoull(b->key, nullptr, 16); });
    return out;
}
bool CreateSkaterScreen::preset_male(const Collection& c) const { return s_.attrib.field(c, "male") == "1"; } // sub_825E7BF0
int CreateSkaterScreen::preset_number(const Collection& c) const { return std::atoi(s_.attrib.field(c, "Hash_0DF636FBCE4D41B0").c_str()); } // sub_825E7C48
std::vector<int> CreateSkaterScreen::stamp_parts(bool brand, bool team, bool tattoo, const Collection* category) const {
    // sub_8253E4D8 over the Misc parts (GetParts slot 10) by MaterialVariantName: RemovePlaceholderStamps 0x8253EC90 drops
    // "logoEmpty"; "logo_" only for brand lists, "team_logo_" only for team lists; tattoo lists keep the category's tattoos
    // (TattooCategory = its number, or no category when the category's flag Hash_4E26F3294AAED961 is set: category1), other
    // lists drop "tattoo_"; "team_brand_logo_" never.
    std::vector<int> out;
    const auto& db = s_.parts;
    const auto starts = [](const std::string& s, std::string_view p) { return s.compare(0, p.size(), p) == 0; };
    for (const int i : db.by_slot[misc]) {
        const auto& p = db.parts[static_cast<std::size_t>(i)];
        const auto& name = db.text(p, material_variant_name);
        if (name.find("logoEmpty") != std::string::npos) continue;
        if (!brand && starts(name, "logo_")) continue;
        if (!team && starts(name, "team_logo_")) continue;
        if (tattoo) {
            if (category) {
                const auto& own = db.text(p, tattoo_category);
                if (own.empty() ? std::atoi(s_.attrib.field(*category, "Hash_4E26F3294AAED961").c_str()) == 0
                                : _stricmp(own.c_str(), s_.attrib.field(*category, "Hash_C283F7484D8204B6").c_str()) != 0)
                    continue;
            }
        } else if (starts(name, "tattoo_")) continue;
        if (starts(name, "team_brand_logo_")) continue;
        out.push_back(i);
    }
    return out;
}
void CreateSkaterScreen::set_screen_state(int menu) { // SetScreenState 0x82600AF8
    static const bool trace = [] { // HOST diagnostic: SKATE3_CAS_TRACE=1 logs each screen with the record's stamps / other tattoos
        char* e = nullptr; std::size_t n = 0;
        const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_TRACE") == 0 && e && *e;
        std::free(e);
        return on;
    }();
    if (trace) {
        std::cout << "CAS_TRACE screen " << menu << " (stack " << stack_.size() << ") revision " << s_.revision << " topless " << s_.record.topless
                  << " shirt_hidden " << s_.fe.shirt_hidden << " stamps";
        for (const auto& st : s_.record.stamps) std::cout << ' ' << st.key << ':' << st.path;
        std::cout << " tattoos " << s_.record.tattoos.size() << " locations " << s_.record.locations[1] << ',' << s_.record.locations[2] << '\n';
    }
    // ==== menu search ==== the search ends with its list (backed out of, or left for Merchandise after a pick)
    if (s_.fe.search_menu >= 0 && std::find(stack_.begin(), stack_.end(), s_.fe.search_menu) == stack_.end()) end_search();
    const auto& db = s_.parts;
    const int old_banner = banner_;
    auto& options = menus_[static_cast<std::size_t>(menu)].options;
    const auto installed = [&](int slot) { return s_.record.installed[static_cast<std::size_t>(slot)]; };
    switch (menu) {
    case m_body_mods:
        banner_ = 1;
        options = {56, 57, 59, 58, 75, 61};
        // ==== full characters ==== (HOST) Characters first, while a pack brings one (or the skater is one)
        if (!s_.record.character.empty() || !full_characters().empty()) options.insert(options.begin(), kCharactersOption);
        if (s_.record.male) options.push_back(60); // facial hair: males only
        options.insert(options.end(), {19, 20});
        // ==== props ==== (HOST, user 2026-12-04) the game's Piercings menu after the tattoos, when a pack brings piercings (Skate 3
        // ships none and no menu of the game opens it)
        if (!db.by_slot[piercings].empty()) options.push_back(33);
        s_.camera_key = s_.body_key = kStanding;
        break;
    case m_main:
        banner_ = 2;
        stack_.assign(1, m_main), s_.camera_pan = 0.f;
        s_.camera_key = s_.body_key = kStanding;
        break;
    case m_style:
        gesture_slots_ = s_.record.gestures;
        gesture_list_.clear();
        for (int g = 0; g < 37; ++g) gesture_list_.push_back(g); // unlocked gestures (every gesture: HOST unlock policy)
        break;
    case m_wear_styles: {
        options.clear();
        const Part* cur = current_part_ >= 0 ? &db.parts[static_cast<std::size_t>(current_part_)] : nullptr;
        // ==== every item recolourable ==== (HOST) every item of a colour slot: the zone's presets (when it has any) and the sliders
        if (cur && part_colour_slot(cur->slot) >= 0 && (cur->flag(is_colourizable) || whole_tint_part(*cur))) {
            if (!s_.colours_for_zone(part_colour_slot(cur->slot)).empty()) options.push_back(98);
            for (const int row : {116, 117, 118, 119}) options.push_back(row); // ==== hex colours ====
        }
        if (cur && cur->slot != skate_board && wear_alternates(current_part_).size() > 1) {
            const auto alts = wear_alternates(current_part_);
            int on = installed(cur->slot);
            if (multi_slot(cur->slot)) // ==== props ==== (HOST) the style of this item that is worn
                for (const int w : s_.record.worn(cur->slot)) if (same_item(db, w, current_part_)) on = w;
            wear_index_ = static_cast<int>(std::find(alts.begin(), alts.end(), on) - alts.begin());
            if (wear_index_ >= static_cast<int>(alts.size())) wear_index_ = 0;
            options.push_back(99);
        }
        if (cur && cur->flag(is_logoable)) { // add graphic (shirt: the location first), then always remove graphic
            options.push_back(cur->slot == outer_torso ? 100 : 103);
            options.push_back(104);
        }
        // ==== undershirt ==== (HOST) the worn wear style decides (a jacket's open style asks for an undershirt, its closed one does not)
        if (cur && cur->slot == outer_torso && installed(outer_torso) >= 0 && wants_undershirt(db.parts[static_cast<std::size_t>(installed(outer_torso))]))
            options.push_back(120);
        if (cur && is_smoking_prop(*cur)) options.push_back(130); // ==== cigarette smoke ==== (HOST) the Smoke row, last
        break;
    }
    case m_part_thumbs: {
        update_parts_list(true);
        int slot = -1;
        for (int sl = 0; sl < slot_count; ++sl) if (filter_slot(part_filter_, sl)) slot = sl;
        if (slot >= 0 && picking_undershirt()) {
            // ==== undershirt ==== (HOST) the T-shirt the worn undershirt shows first (its wear-style group's entry), and the retail white
            // undershirt as the first entry (the list's remove entry: nothing to take off here, it puts the plain one back)
            const int tee = worn_undershirt_tee();
            const auto at = tee < 0 ? parts_.end() : std::find_if(parts_.begin(), parts_.end(), [&](int i) {
                const auto group = wear_alternates(i);
                return std::find(group.begin(), group.end(), tee) != group.end();
            });
            if (at != parts_.end()) { const int worn = *at; parts_.erase(at); parts_.insert(parts_.begin(), worn); }
            parts_.insert(parts_.begin(), kRemove);
        } else if (slot >= 0) {
            const int worn = installed(slot);
            const auto at = std::find(parts_.begin(), parts_.end(), worn);
            // ==== take a top off ==== (HOST, user 2026-11-29: "we are still missing the buttons on normal shirts n shi to take them off so
            // if you have a shirt on you just cant take it off") the top lists get the remove entry too: it gives the bare torso
            // (remove(outer_torso): isTopless), as the tattoo flow's shirt toggle does
            const bool nullable = slot == hat || slot == glasses || slot == wrist_item || slot == accessory || slot == jewellery || slot == piercings ||
                                  slot == sock || slot == belt || slot == outer_torso || slot == pants; // CASAssembler::IsNullablePartSlot 0x82541008 (I until the spec)
            if (at != parts_.end() && !multi_slot(slot)) { parts_.erase(at); parts_.insert(parts_.begin(), worn); } // the worn part first (multi-select lists keep their order)
            if (nullable) parts_.insert(parts_.begin(), kRemove);
        }
        apply_search(menu, parts_); // ==== menu search ====
        { // ==== DLC ==== what the list holds (scripted checks): DLC parts and the PORT POLICY code-gated ones, by list position
            std::ostringstream dlc, code;
            std::size_t n_dlc = 0, n_code = 0;
            for (std::size_t k = 0; k < parts_.size(); ++k) {
                if (parts_[k] < 0) continue;
                const auto& p = s_.parts.parts[static_cast<std::size_t>(parts_[k])];
                if (!s_.parts.text(p, dlc_id).empty()) { if (n_dlc++ < 12) dlc << ' ' << k; }
                if (port_code_gated_unlock(s_.parts.text(p, sponsor_unlock))) {
                    ++n_code;
                    code << ' ' << k << '=' << s_.parts.text(p, model_name) << '/' << s_.parts.text(p, material_variant_name);
                }
            }
            std::cout << "CAS_LIST " << (thumbs_title_ ? thumbs_title_ : "") << ": " << parts_.size() << " entries; " << n_dlc << " DLC (at" << dlc.str()
                      << (n_dlc > 12 ? " ..." : "") << "); " << n_code << " PORT POLICY code-gated (at" << code.str() << ")\n";
        }
        preview_pending_ = false;
        preview_timer_ = 0.0;
        break;
    }
    case m_tattoo_categories:
        options.clear(); // option 21 + i per entry of cac_tattoo_category_order "categories"
        if (const auto* order = s_.attrib.find("cac_tattoo_category_order", "default")) {
            const auto list = s_.attrib.field(*order, "categories");
            const int n = list.empty() ? 0 : static_cast<int>(std::count(list.begin(), list.end(), '|')) + 1;
            for (int i = 0; i < n; ++i) options.push_back(21 + i);
        }
        if (local_cas_graphics_enabled()) options.push_back(kCustomTattoosOption); // ==== tattoos ==== (HOST) the player's own pictures (Custom Logos mod)
        break;
    case m_tattoo_thumbs: { // sub_8253E3D8: the category's tattoos (no user-generated stamps offline), the remove entry first
        if (s_.fe.tattoo_category == kCustomTattoos) { // ==== tattoos ==== (HOST) the player's pictures (moving ones too, 2026-12-10)
            s_.fe.local_graphics = local_cas_graphics();
            stamps_ = {kRemove};
            for (std::size_t k = 0; k < s_.fe.local_graphics.size(); ++k) stamps_.push_back(kLocalTattoo - static_cast<int>(k));
            apply_search(menu, stamps_);
            s_.camera_key = s_.fe.tattoo_lower ? 0x369493F5528C6161ull : 0x732BFDDF02869F89ull;
            break;
        }
        const Collection* category = nullptr;
        if (const auto* order = s_.attrib.find("cac_tattoo_category_order", "default")) {
            std::istringstream refs(s_.attrib.field(*order, "categories"));
            int k = 0;
            for (std::string ref; std::getline(refs, ref, '|'); ++k)
                if (k == s_.fe.tattoo_category) category = s_.attrib.find("cac_tattoo_categories", ref.substr(ref.rfind(':') + 1));
        }
        stamps_ = stamp_parts(false, false, true, category);
        stamps_.insert(stamps_.begin(), kRemove);
        apply_search(menu, stamps_); // ==== menu search ====
        // the zone's own camera (cac_stamp_zone Hash_6BCC8ED2FE4DA46F): upper_tattoo / lower_tattoo
        s_.camera_key = s_.fe.tattoo_lower ? 0x369493F5528C6161ull : 0x732BFDDF02869F89ull;
        break;
    }
    case m_tattoo_upper_adjust: case m_tattoo_lower_adjust: case m_shirt_adjust: case m_board_adjust: case m_hat_adjust: {
        // the location's body and camera; a board / hat graphic without a location takes location 0 and its defaults
        const int zone = adjust_zone(menu);
        if ((zone == 3 || zone == 4) && s_.record.locations[static_cast<std::size_t>(zone)] == -1) {
            s_.record.locations[static_cast<std::size_t>(zone)] = 0;
            default_placement(zone);
        }
        show_location(zone);
        break;
    }
    case m_brand_graphics: { // sub_8253E4D8(brand), sorted by MaterialVariantName (comparator 0x82535188)
        stamps_ = stamp_parts(true, false, false, nullptr);
        std::sort(stamps_.begin(), stamps_.end(), [&](int a, int b) {
            return db.text(db.parts[static_cast<std::size_t>(a)], material_variant_name) < db.text(db.parts[static_cast<std::size_t>(b)], material_variant_name);
        });
        apply_search(menu, stamps_); // ==== menu search ====
        break;
    }
    case m_team_graphics:
        stamps_ = stamp_parts(false, true, false, nullptr);
        apply_search(menu, stamps_); // ==== menu search ====
        break;
    case m_graphic_categories: // ==== griptape ==== (HOST) asked each time: Custom Logos turned on while Edit Skater is open is listed too
        options = kMenus[menu].options;
        if (!local_cas_graphics_enabled()) std::erase(options, 115);
        break;
    case m_characters: { // ==== full characters ==== (HOST) None, then every pack's characters (the grid opens on the one worn: select)
        auto& list = s_.fe.characters;
        list.assign(1, 0);
        for (const auto& c : full_characters()) list.push_back(c.id);
        const auto worn = parse_full_character(s_.record.character);
        if (worn && std::find(list.begin(), list.end(), *worn) == list.end()) list.push_back(*worn); // (its pack gone: still listed)
        auto& row = menus_[m_characters];
        row.current = std::clamp(row.current, 0, static_cast<int>(list.size()) - 1);
        row.window = std::clamp(row.window, 0, row.current);
        break;
    }
    case m_custom_logos: {
        s_.fe.local_graphics = local_cas_graphics();
        auto& row = menus_[m_custom_logos];
        row.current = std::clamp(row.current, 0, std::max(0, static_cast<int>(s_.fe.local_graphics.size()) - 1));
        row.window = std::clamp(row.window, 0, row.current);
        break;
    }
    case m_hair: {
        current_part_ = installed(hair);
        part_filter_ = f_hair_style;
        update_parts_list();
        if (s_.record.male) parts_.insert(parts_.begin(), kRemove); // bald
        const auto at = std::find(parts_.begin(), parts_.end(), current_part_);
        selector_index_ = at == parts_.end() ? 0 : static_cast<int>(at - parts_.begin());
        break;
    }
    case m_facial_hair: case m_brow: {
        current_part_ = installed(rostral);
        part_filter_ = menu == m_brow ? f_eyebrow_style : f_facial_hair_style;
        update_parts_list();
        // ==== face hair ==== (HOST) after the game's eight: the new styles, Skate 2's and Skate 1's (each with its game set up), on Skate
        // 3's heads; the brows' colour rows there too
        const bool skate3_head = s_.body() == CosmeticSource::skate3;
        int worn = current_part_;
        if (menu == m_facial_hair && skate3_head && s_.record.male) {
            const auto set_up = [&](CosmeticSource source) {
                return std::any_of(db.by_slot[rostral].begin(), db.by_slot[rostral].end(), [&](int i) { return db.parts[static_cast<std::size_t>(i)].source == source; });
            };
            const bool skate2 = set_up(CosmeticSource::skate2), skate1 = set_up(CosmeticSource::skate1);
            const auto styles = face_hair_styles();
            for (std::size_t i = 0; i < styles.size(); ++i) {
                if ((styles[i].art == FaceHairArt::skate2 && !skate2) || (styles[i].art == FaceHairArt::skate1 && !skate1)) continue;
                parts_.push_back(kFaceHair - static_cast<int>(i));
                if (s_.record.colours[face_hair_slot] == styles[i].id && clean_shaven(db, current_part_)) worn = parts_.back();
            }
        }
        if (menu == m_brow) options = skate3_head ? std::vector<int>{80, 125, 116, 117, 118, 81, 82, 83, 96} : std::vector<int>{80, 81, 82, 83, 96};
        // (user 2026-12-10) the beard's own colour: the colour row and its sliders under the style
        if (menu == m_facial_hair) options = skate3_head && s_.record.male ? std::vector<int>{67, 132, 116, 117, 118, 119, 96} : std::vector<int>{67, 96};
        const auto at = std::find(parts_.begin(), parts_.end(), worn);
        selector_index_ = at == parts_.end() ? 0 : static_cast<int>(at - parts_.begin());
        break;
    }
    case m_body_shape: {
        current_part_ = installed(arm) >= 0 ? installed(arm) : installed(outer_torso);
        part_filter_ = f_skin_normal;
        update_parts_list();
        const auto at = std::find(parts_.begin(), parts_.end(), current_part_);
        selector_index_ = at == parts_.end() ? 0 : static_cast<int>(at - parts_.begin());
        break;
    }
    case m_slappys:
        menus_[m_filters].options = {105, 106, 107, 108, 109, 110};
        banner_ = 0;
        s_.camera_key = s_.body_key = kStanding;
        break;
    default: break;
    }
    // ==== hex colours ==== (HOST) a menu with the Colour sliders shows no info panel: its rows reach down where the panel sits
    // (Hair 7 rows, Eyes 9; the morph layout shows every row)
    const bool old_rows = colour_rows_;
    colour_rows_ = std::find(options.begin(), options.end(), 116) != options.end();
    if (old_banner != banner_ || old_rows != colour_rows_) queue_state(51);
    queue_state(kMenus[menu].layout);
}

std::string CreateSkaterScreen::item_text(int index) const { // GetItemText 0x825FF018
    const int menu = top();
    if (menu == m_brand_filters) { // the sponsor's halId
        const auto& brands = s_.brands;
        return index >= 0 && static_cast<std::size_t>(index) < brands.size() ? s_.attrib.field(*brands[static_cast<std::size_t>(index)], "halId") : "#";
    }
    const int o = option_at(menu, index);
    if (o == 56) return s_.record.male ? "ID_CAC_CHOOSE_GENDER_MALE" : "ID_CAC_CHOOSE_GENDER_FEMALE";
    if (o >= 49 && o <= 52) { // the gesture rows' title is the gesture of that direction (UpdateGestureButtons)
        const int g = gesture_slots_[static_cast<std::size_t>(o == 49 ? 0 : o == 50 ? 3 : o == 51 ? 2 : 1)];
        return g >= 0 && g < 37 ? CasSession::gestures()[static_cast<std::size_t>(g)].label : "#";
    }
    if (o == 95) return string_value(index);
    return o >= 0 && kOptions[o].title ? kOptions[o].title : "#";
}
std::string CreateSkaterScreen::description(int index) const { // GetDescriptionText 0x825FF160
    const int menu = top();
    if (menu == m_characters) { // ==== full characters ==== (HOST) the character's name and pack
        const auto& list = s_.fe.characters;
        if (index < 0 || static_cast<std::size_t>(index) >= list.size()) return "#";
        if (!list[static_cast<std::size_t>(index)]) return "#None: your own skater, as you dressed them";
        const auto c = full_character(list[static_cast<std::size_t>(index)]);
        return c ? "#" + c->name + " (" + c->pack_name + ")" : "#A character whose pack is not installed";
    }
    // ==== full characters ==== (HOST) the rows a character hides, while one is worn
    if (!s_.record.character.empty() && ((menu == m_slappys && option_at(menu, index) != 3) || menu == m_accessories ||
                                         (menu == m_body_mods && option_at(menu, index) != kCharactersOption)))
        return "#Hidden under your character: pick None in Body Mods > Characters to change it";
    if (menu == m_part_thumbs) {
        const int p = index >= 0 && static_cast<std::size_t>(index) < parts_.size() ? parts_[static_cast<std::size_t>(index)] : -1;
        if (p == kRemove) return picking_undershirt() ? "#Plain white undershirt" : "ID_CAC_REMOVE_PART"; // ==== undershirt ==== (HOST)
        if (p < 0) return "#";
        return part_description(p);
    }
    if (menu == m_tattoo_thumbs) { // the placeholder, else the stamp's mLocalizedID ID_CAC_PART_<MODEL>_<VARIANT> (sub_8253DEA0)
        const int p = index >= 0 && static_cast<std::size_t>(index) < stamps_.size() ? stamps_[static_cast<std::size_t>(index)] : -1;
        if (const auto* local = local_tattoo(p)) return "#" + local->substr(local_cas_graphic_prefix.size()); // ==== tattoos ==== (HOST)
        if (p == kRemove && s_.fe.tattoo_category == kCustomTattoos && stamps_.size() == 1) return "#Drop PNG or JPG files into the game window";
        if (p < 0) return "ID_CAC_REMOVE_TATTOO";
        const auto& part = s_.parts.parts[static_cast<std::size_t>(p)];
        auto key = "ID_CAC_PART_" + s_.parts.text(part, model_name) + "_" + s_.parts.text(part, material_variant_name);
        for (auto& c : key) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return key;
    }
    if (menu == m_custom_logos) {
        if (const auto* reference = local_graphic_at(index))
            return "#" + reference->substr(local_cas_graphic_prefix.size());
        return "#Drop a PNG, JPG, GIF or MP4 here";
    }
    if (menu == m_graphic_categories && option_at(menu, index) == 115) return "#Drop PNG, JPG, GIF or MP4 files into the game window";
    if (menu == m_brand_graphics || menu == m_team_graphics) return "ID_CUSTOM_LOGO";
    const int o = option_at(menu, index);
    return o >= 0 && kOptions[o].desc ? kOptions[o].desc : "#";
}
std::string CreateSkaterScreen::part_description(int p) const {
    // WearStyleHandler::GetCASPartDescriptionHALID 0x82605528: the first ID_CAC_PART_<MODEL>_<MATERIAL> of the part's wear-style
    // group that is localized, else ID_CAC_COMPONENT_TYPE_<SLOT>
    const auto& part = s_.parts.parts[static_cast<std::size_t>(p)];
    if (const auto* c = custom_cosmetic_by_material(part.material)) return "#" + c->name; // ==== Custom Cosmetics ==== its own name
    // 0x825FF160: the material id's low word (CACPart +4 -> pMaterialID) of the Holborn long-sleeve tees
    const auto low = part.material.size() >= 8 ? std::strtoul(part.material.substr(part.material.size() - 8).c_str(), nullptr, 16) : 0ul;
    if (low == 1521031ul || low == 132646ul) return "#Bryant";
    const auto upper = [](std::string t) { for (auto& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return t; };
    for (const int g : s_.parts.wear_style_parts(part)) {
        const auto& q = s_.parts.parts[static_cast<std::size_t>(g)];
        const auto key = upper("ID_CAC_PART_" + s_.parts.text(q, model_name) + "_" + s_.parts.text(q, material_variant_name));
        if (localize && localize(key) != std::u16string(key.begin(), key.end())) return key;
    }
    // ==== foreign cosmetics ==== an item of Skate 2 / Skate 1 the game's text does not name: its model and picture in words
    if (part.source == CosmeticSource::skate2 || part.source == CosmeticSource::skate1)
        return "#" + foreign_item_name(s_.parts.text(part, model_name), s_.parts.text(part, material_variant_name));
    if (part.source == CosmeticSource::marquee) return "#" + marquee_item_name(s_.parts.text(part, model_name)); // ==== marquee items ====
    return upper(std::string("ID_CAC_COMPONENT_TYPE_") + slot_name(part.slot));
}

// ==== foreign cosmetics ==== (HOST) Hair's Style selector names a Skate 2 / Skate 1 cut: Skate 3's name of the style when its text has
// one (ID_CAC_HAIRSTYLE_<STYLE>), else the style's own word; then the game. (Skate 1's cuts are coloured by the colour row as Skate 3's are.)
std::string CreateSkaterScreen::foreign_hair_label(const Part& part) const {
    const auto& db = s_.parts;
    auto style = db.text(part, hair_style);
    if (const auto colon = style.find(':'); colon != std::string::npos) style.erase(0, colon + 1);
    const auto words = [](std::string s) {
        std::string out;
        bool start = true;
        for (const char c : s) {
            if (c == '_' || c == ' ') { if (!out.empty() && out.back() != ' ') out += ' '; start = true; continue; }
            out += static_cast<char>(start ? std::toupper(static_cast<unsigned char>(c)) : std::tolower(static_cast<unsigned char>(c)));
            start = false;
        }
        return out;
    };
    std::string name = words(style);
    const auto key = halify("ID_CAC_HAIRSTYLE_" + style);
    if (localize)
        if (const auto text = localize(key); !text.empty() && text != std::u16string(key.begin(), key.end())) name = fe_utf8(text);
    return "#" + name + (part.source == CosmeticSource::skate1 ? " (Skate 1)" : " (Skate 2)");
}

// ==== menu search ==== (HOST, menu_search.hpp)
bool CreateSkaterScreen::search_list(int menu) {
    return menu == m_part_thumbs || menu == m_tattoo_thumbs || menu == m_brand_graphics || menu == m_team_graphics;
}
bool CreateSkaterScreen::searchable() const { return is_open() && !popup && !s_.swapping() && search_list(top()); }
std::u16string CreateSkaterScreen::search_text(int menu, int p) const {
    if (const auto* local = local_tattoo(p)) { // ==== tattoos ==== (HOST) a picture of the player's: its file name
        const auto name = local->substr(local_cas_graphic_prefix.size());
        return std::u16string(name.begin(), name.end());
    }
    if (p < 0) return {}; // the remove entry: not found by a search
    const auto shown = [&](const std::string& key) -> std::u16string {
        if (key.starts_with("#")) return std::u16string(key.begin() + 1, key.end());
        return localize ? localize(key) : std::u16string(key.begin(), key.end());
    };
    const auto& part = s_.parts.parts[static_cast<std::size_t>(p)];
    std::u16string text;
    if (menu == m_part_thumbs) {
        text = shown(part_description(p)); // the name under the thumbnail
        // and the brand: its ManufacturerID and the sponsor's shown name (the logo beside the thumbnail)
        const auto& brand = s_.parts.text(part, manufacturer_id);
        if (!brand.empty()) {
            text += u' ';
            text += std::u16string(brand.begin(), brand.end());
            const auto at = std::find_if(s_.brands.begin(), s_.brands.end(), [&](const Collection* c) { return s_.attrib.field(*c, "name") == brand; });
            if (at != s_.brands.end()) { text += u' '; text += shown(s_.attrib.field(**at, "halId")); }
        }
        return text;
    }
    // a stamp: a tattoo's ID_CAC_PART_ name where the text table has one (none of TU3's tattoos do: the grid shows no names), and
    // every stamp's MaterialVariantName in words (tattoo_tribal02_mat: tattoo tribal02 mat)
    if (menu == m_tattoo_thumbs) {
        auto key = "ID_CAC_PART_" + s_.parts.text(part, model_name) + "_" + s_.parts.text(part, material_variant_name);
        for (auto& c : key) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (const auto name = shown(key); name != std::u16string(key.begin(), key.end())) text = name + u' ';
    }
    for (const char c : s_.parts.text(part, material_variant_name)) text += c == '_' ? u' ' : static_cast<char16_t>(static_cast<unsigned char>(c));
    return text;
}
void CreateSkaterScreen::apply_search(int menu, std::vector<int>& list) {
    s_.fe.unsearched_menu = menu;
    s_.fe.unsearched = list;
    if (s_.fe.search_menu != menu || s_.fe.search.empty()) return;
    const auto words = search_words(s_.fe.search);
    std::erase_if(list, [&](int p) { return !search_matches(search_text(menu, p), words); });
}
void CreateSkaterScreen::end_search() { // the list's row from before the search back
    if (s_.fe.search_menu >= 0) {
        auto& rec = menus_[static_cast<std::size_t>(s_.fe.search_menu)];
        rec.current = s_.fe.search_from_current;
        rec.window = s_.fe.search_from_window;
    }
    s_.fe.search.clear();
    s_.fe.search_menu = -1;
}
void CreateSkaterScreen::set_search(std::string words) {
    const auto first = words.find_first_not_of(' ');
    words = first == std::string::npos ? std::string() : words.substr(first, words.find_last_not_of(' ') - first + 1);
    const int menu = top();
    if (!searchable() || s_.fe.unsearched_menu != menu) return;
    auto& rec = menus_[static_cast<std::size_t>(menu)];
    if (words.empty()) {
        if (s_.fe.search_menu != menu) return;
        end_search();
        events.push_back("cas search cleared");
    } else {
        const auto want = search_words(words);
        const auto found = std::count_if(s_.fe.unsearched.begin(), s_.fe.unsearched.end(), [&](int p) { return search_matches(search_text(menu, p), want); });
        if (found == 0) { // (the event names the first entries' text: what a list is found by)
            play_sound("FE sound 0x4CC8B818");
            std::string seen;
            for (std::size_t k = 0, n = 0; k < s_.fe.unsearched.size() && n < 4; ++k)
                if (const auto t = search_text(menu, s_.fe.unsearched[k]); !t.empty()) { seen += (n++ ? ", \"" : " (\"") + fe_utf8(t) + "\""; }
            events.push_back("cas search \"" + words + "\": nothing" + (seen.empty() ? std::string() : seen + " ...)"));
            return;
        }
        if (s_.fe.search_menu != menu) { // a new search (another list's ends: Edit Clothing's graphics over a searched list)
            end_search();
            s_.fe.search_from_current = rec.current;
            s_.fe.search_from_window = rec.window;
        }
        s_.fe.search = words;
        s_.fe.search_menu = menu;
        rec.current = rec.window = 0;
        events.push_back("cas search \"" + words + "\": " + std::to_string(found) + " of " + std::to_string(s_.fe.unsearched.size()));
    }
    set_screen_state(menu); // the list built again (filtered) and the movie's list state queued
    flush_states();
}

std::string CreateSkaterScreen::option_type(int index) const { // GetOptionType 0x825FF4C8
    const int menu = top();
    if (menu == m_part_thumbs) {
        const int p = index >= 0 && static_cast<std::size_t>(index) < parts_.size() ? parts_[static_cast<std::size_t>(index)] : -1;
        return p == kRemove ? "none" : part_status(p);
    }
    if (stamp_menu(menu) || menu == m_characters) return "none"; // ==== full characters ==== (HOST) a grid of pictures
    const int o = option_at(menu, index);
    return o >= 0 ? kOptions[o].type : "";
}
std::string CreateSkaterScreen::thumbnail(int index) const { // GetThumbnailFileName 0x825FF7D0 / GetThumbnailPath 0x82604958
    if (top() == m_characters) { // ==== full characters ==== (HOST) None's remove picture, a character's own (the pack's "thumbnail")
        const auto& list = s_.fe.characters;
        if (index < 0 || static_cast<std::size_t>(index) >= list.size()) return "no_image";
        if (!list[static_cast<std::size_t>(index)]) return "fe\\cas\\general\\remove";
        return "fe\\cas\\" + std::string(custom_cosmetic_thumbnail_prefix) + hex16_id(list[static_cast<std::size_t>(index)]);
    }
    if (top() == m_custom_logos) {
        if (const auto* reference = local_graphic_at(index)) return "fe/cas/" + *reference;
        return "no_image";
    }
    if (stamp_menu(top())) { // a stamp: "fe/cas/logos/logo_object_%s" (0x8223AE60) with its MaterialVariantName
        const int p = index >= 0 && static_cast<std::size_t>(index) < stamps_.size() ? stamps_[static_cast<std::size_t>(index)] : -1;
        if (p == kRemove) return "fe\\cas\\general\\remove";
        if (const auto* local = local_tattoo(p)) return "fe/cas/" + *local; // ==== tattoos ==== (HOST) as Custom Logos shows it
        return p < 0 ? "no_image" : "fe/cas/logos/logo_object_" + s_.parts.text(s_.parts.parts[static_cast<std::size_t>(p)], material_variant_name);
    }
    if (top() != m_part_thumbs) return "no_image";
    const int p = index >= 0 && static_cast<std::size_t>(index) < parts_.size() ? parts_[static_cast<std::size_t>(index)] : -1;
    if (p == kRemove) return "fe\\cas\\general\\remove";
    if (p < 0) return "no_image";
    const auto& part = s_.parts.parts[static_cast<std::size_t>(p)];
    auto t = part.thumbnail;
    if (t.starts_with("*/")) t = (s_.record.male ? "male" : "female") + t.substr(1);
    // ==== foreign cosmetics ==== "<game>/<material>/<gender>/<slot>/<name>": the host's thumbnail pool reads Skate 2's own picture (or
    // makes one from the item's diffuse map)
    if (part.source == CosmeticSource::skate2 || part.source == CosmeticSource::skate1 || part.source == CosmeticSource::marquee) // ==== marquee items ====
        t = std::string(part.source == CosmeticSource::skate2 ? "skate2/" : part.source == CosmeticSource::skate1 ? "skate1/" : "marquee/") + part.material + "/" + t;
    std::replace(t.begin(), t.end(), '/', '\\');
    return "fe\\cas\\" + t;
}
int CreateSkaterScreen::colour_slot(int option) const { // sub_82603E98: option -> COLOURIZED_SLOT
    switch (option) {
    case 62: return 2; // skin
    case 66: return 1; // hair
    case 68: return 8; // facial hair
    case 76: return 6; // eye
    case 125: return brow_colour_slot; // ==== face hair ====
    case 132: return beard_colour_slot; // ==== face hair ==== (user 2026-12-10)
    case 127: return grip_colour_slot; // ==== griptape ====
    case 98: {         // CASColourHelper::GetColourSlotForPartSlot
        if (current_part_ < 0) return -1;
        return part_colour_slot(s_.parts.parts[static_cast<std::size_t>(current_part_)].slot);
    }
    default: return -1;
    }
}
int CreateSkaterScreen::colour_index(int option) const { // GetColourIndex 0x82603F38
    const int slot = colour_slot(option);
    if (slot < 0) return 0;
    const auto colours = s_.colours_for_zone(slot);
    // ==== face hair ==== brows without a colour of their own show the hair's
    const bool follows_hair = (slot == brow_colour_slot || slot == beard_colour_slot) && s_.record.colours[static_cast<std::size_t>(slot)].empty();
    const auto& chosen = s_.record.colours[static_cast<std::size_t>(follows_hair ? 1 : slot)];
    for (std::size_t i = 0; i < colours.size(); ++i) if (colours[i].name == chosen) return static_cast<int>(i);
    if (const auto rgb = hex_colour(chosen)) { // ==== hex colours ==== the preset it is, else the nearest preset
        // (user 2026-12-09: "in edit skater the preset colors gets stuck when selecting it seems to 3 at a time then get stuck") a
        // preset picked for an item tinted whole is kept as its hex, and a preset brighter than white in a channel (the clothing
        // yellow) is clamped there: compared with its own unclamped colour it was nearer another preset, so the next press picked it
        // again. The preset whose hex this is comes first; the nearest is measured on the clamped colours, as the hex holds them.
        for (std::size_t i = 0; i < colours.size(); ++i)
            if (hex_colour_name(preset_rgb(colours[i].base, colours[i].swatch)) == chosen) return static_cast<int>(i);
        int best = 0;
        float best_d = 1e9f;
        for (std::size_t i = 0; i < colours.size(); ++i) {
            const auto c = preset_rgb(colours[i].base, colours[i].swatch); // as nearest_colour matches
            float d = 0.f;
            for (std::size_t k = 0; k < 3; ++k) { const float e = std::clamp(c[k], 0.f, 1.f) - (*rgb)[k]; d += e * e; }
            if (d < best_d) { best_d = d; best = static_cast<int>(i); }
        }
        return best;
    }
    return 0;
}
// ==== hex colours ==== (HOST, user 2026-11-28: "select off the default colors when im not on it cause im scrolling left on the hue
// and its still tryna pick a default color") The swatch the colour row highlights (GetIntegerValue; the movie puts its item<n> on
// the selected frame, -1 selects none): the record's preset, or the preset a hex colour is exactly (a preset picked for an item
// tinted whole is kept as its hex); none for any other hex colour, or for an item tinted whole still in its own colours (a
// preset name there is the zone's, not its). The eyes keep the nearest: their colour is that preset's eye part.
int CreateSkaterScreen::shown_colour_index(int option) const {
    const int slot = colour_slot(option);
    if (slot < 0) return 0;
    const auto& chosen = s_.record.colours[static_cast<std::size_t>(slot)];
    if (slot == 6) return colour_index(option);
    if (!hex_colour(chosen)) {
        const bool whole = option == 98 && current_part_ >= 0 && whole_tint_part(s_.parts.parts[static_cast<std::size_t>(current_part_)]);
        return whole ? -1 : colour_index(option);
    }
    const auto colours = s_.colours_for_zone(slot);
    for (std::size_t i = 0; i < colours.size(); ++i)
        if (hex_colour_name(preset_rgb(colours[i].base, colours[i].swatch)) == chosen) return static_cast<int>(i);
    return -1;
}
namespace {
std::array<float, 3> rgb_to_hsv(const std::array<float, 3>& c) {
    const float mx = std::max({c[0], c[1], c[2]}), mn = std::min({c[0], c[1], c[2]}), d = mx - mn;
    float h = 0.f;
    if (d > 1e-6f) {
        if (mx == c[0]) h = std::fmod((c[1] - c[2]) / d + 6.f, 6.f);
        else if (mx == c[1]) h = (c[2] - c[0]) / d + 2.f;
        else h = (c[0] - c[1]) / d + 4.f;
        h /= 6.f;
    }
    return {h, mx > 1e-6f ? d / mx : 0.f, mx};
}
std::array<float, 3> hsv_to_rgb(const std::array<float, 3>& hsv) {
    const float h = std::fmod(std::clamp(hsv[0], 0.f, 1.f) * 6.f, 6.f), s = std::clamp(hsv[1], 0.f, 1.f), v = std::clamp(hsv[2], 0.f, 1.f);
    const float c = v * s, x = c * (1.f - std::abs(std::fmod(h, 2.f) - 1.f)), m = v - c;
    std::array<float, 3> rgb{};
    switch (static_cast<int>(h)) {
    case 0: rgb = {c, x, 0.f}; break;
    case 1: rgb = {x, c, 0.f}; break;
    case 2: rgb = {0.f, c, x}; break;
    case 3: rgb = {0.f, x, c}; break;
    case 4: rgb = {x, 0.f, c}; break;
    default: rgb = {c, 0.f, x}; break;
    }
    for (auto& k : rgb) k += m;
    return rgb;
}
} // namespace
int CreateSkaterScreen::menu_colour_slot(int menu) const {
    if (menu == m_wear_styles) return colour_slot(98); // the edited part's (also without a preset row)
    for (const int o : menus_[static_cast<std::size_t>(menu)].options)
        if (o >= 0 && std::string_view(kOptions[o].type) == "color") return colour_slot(o);
    return -1;
}
std::array<float, 3> CreateSkaterScreen::colour_rgb(int slot) const {
    if (slot < 0 || static_cast<std::size_t>(slot) >= s_.record.colours.size()) return {1.f, 1.f, 1.f};
    const auto& name = s_.record.colours[static_cast<std::size_t>(slot)];
    if ((slot == brow_colour_slot || slot == beard_colour_slot) && name.empty()) return colour_rgb(1); // ==== face hair ==== the hair's until one is picked
    if (const auto rgb = hex_colour(name)) return *rgb;
    if (slot == grip_colour_slot) return {.8f, .16f, .16f}; // ==== griptape ==== none picked: where the sliders start (any of them shows at once)
    std::string preset = name;
    const bool pack_item = current_part_ >= 0 && part_colour_slot(s_.parts.parts[static_cast<std::size_t>(current_part_)].slot) == slot &&
                           whole_tint_part(s_.parts.parts[static_cast<std::size_t>(current_part_)]); // an item tinted whole
    if (pack_item && preset == s_.default_colour(slot)) preset.clear(); // the zone default: the item's own colours
    if (preset.empty() && !pack_item) preset = s_.default_colour(slot); // an item tinted whole without a colour: its own (white)
    if (const auto* c = preset.empty() ? nullptr : s_.attrib.find("cac_colour", preset)) return preset_rgb(s_.attrib, *c);
    return {1.f, 1.f, 1.f};
}
std::array<float, 3>& CreateSkaterScreen::colour_hsv(int slot) const {
    const auto& name = s_.record.colours[static_cast<std::size_t>(slot)];
    if (!hsv_dirty_ && (slot != hsv_slot_ || name != hsv_for_)) { // another colour: the sliders follow it
        hsv_ = rgb_to_hsv(colour_rgb(slot));
        hsv_slot_ = slot;
        hsv_for_ = name;
    }
    return hsv_;
}
void CreateSkaterScreen::commit_hsv() {
    if (!hsv_dirty_ || hsv_slot_ < 0) return;
    hsv_dirty_ = false;
    hsv_ticks_ = 0;
    const auto name = hex_colour_name(hsv_to_rgb(hsv_));
    hsv_for_ = name; // the hue stays where the slider left it (a grey has none of its own)
    if (s_.record.colours[static_cast<std::size_t>(hsv_slot_)] == name) return;
    if (hsv_slot_ == 1) s_.keep_face_colours(); // ==== face hair ==== (user 2026-12-10)
    s_.set_colour(hsv_slot_, name);
    changed();
}
// Per FE tick on a slider row: the value moves as the morph sliders' do (cac_fe_morph_settings threshold / step, the stick or the
// d-pad held), the shown value at once; the colour goes into the record when the stick is let go and every kColourCommitTicks
// while it is held. Also while a rebuild is pending (the value moves, the colour waits).
// ==== hex colours ==== (HOST) every 2 ticks since a recolour is drawn in place (CasLiveSkater::retinted, no rebuild); it was
// every 12 while each colour rebuilt the skater.
constexpr int kColourCommitTicks = 2, kBrowCommitTicks = 12, // ==== face hair ==== the brows' colour rebuilds the head's maps
              kGripCommitTicks = 4, kGripAdjustTicks = 2, // ==== griptape ==== a grip colour paints the deck's map again (CasLiveSkater::grip_map)
              kGripStillTicks = 36; // ==== moving grip ==== 0.6 s still after the sticks let a moving grip picture go (FeState::grip_still)
constexpr int commit_ticks(int slot) { return slot == brow_colour_slot || slot == beard_colour_slot ? kBrowCommitTicks : slot == grip_colour_slot ? kGripCommitTicks : kColourCommitTicks; }
bool CreateSkaterScreen::colour_sliders(float left_x, float dpad_x) {
    const int menu = top();
    if (kMenus[menu].layout != 3) return false;
    const int o = option_at(menu, menus_[static_cast<std::size_t>(menu)].current);
    if (o < 116 || o > 118) return false;
    const int slot = menu_colour_slot(menu);
    if (slot < 0) return true;
    const auto* settings = s_.attrib.find("cac_fe_morph_settings", "default");
    const float threshold = settings ? field_float(s_.attrib, *settings, "Hash_2A501F561E088458", .1f) : .1f;
    const float step = settings ? field_float(s_.attrib, *settings, "Hash_2D4497B70742FD97", .01f) : .01f;
    const int dir = (left_x > threshold || dpad_x > threshold) ? 1 : (left_x < -threshold || dpad_x < -threshold) ? -1 : 0;
    morph_sound_ = dir != 0;
    if (dir != 0) {
        auto& value = colour_hsv(slot)[static_cast<std::size_t>(o - 116)];
        value = std::clamp(value + static_cast<float>(dir) * step, 0.f, 1.f);
        hsv_dirty_ = drag_moved_ = true;
        ++hsv_ticks_;
        queue_state(50); // UpdateItemValue: the slider and the code row
        flush_states();
    }
    if (hsv_dirty_ && !s_.swapping() && (dir == 0 || hsv_ticks_ >= commit_ticks(slot))) {
        const bool released = dir == 0;
        commit_hsv();
        if (released) { set_screen_state(top()); drag_moved_ = false; } // the code row (and the presets' pick) follow once let go
        else queue_state(50);
        flush_states();
    } else if (dir == 0 && !hsv_dirty_ && std::exchange(drag_moved_, false)) { // let go just after a 12-tick step put it in
        set_screen_state(top());
        flush_states();
    }
    return true;
}
void CreateSkaterScreen::open_hex_entry(int slot) {
    if (slot < 0) return;
    if (!hex_popup) { events.push_back("CreateSkater: no popup/sk8popup movie, a colour code cannot be typed"); return; }
    hex_popup->title_id = "#Colour code RRGGBB (now " + hex_colour_name(colour_rgb(slot)) + ")";
    hex_popup->initial_text = [] { return std::string(); };
    hex_popup->max_length = 7;
    hex_popup->valid_characters = "#0123456789abcdefABCDEF";
    hex_popup->accepted = [this, slot](const std::string& text) { typed_hex_ = std::make_pair(slot, text); };
    hex_popup->open();
}
// The slider rows are the morph rows' look: mMorphmenu.mItem<n> (n counted from the menu's first shown row) holds the line
// mMorphLine (one textured shape, local 2..238 x 0..9) and the knob mKnob drawn over it. In their place each Colour slider gets
// a bar showing what it does (Hue: every hue at full saturation and brightness; Saturation: grey to the full colour at the
// current brightness; Brightness: black to the colour at full brightness) and a knob at the slider's value, filled with the
// current colour (outlined blue on the highlighted row). The movie's own knob is left out. Each bar's place is kept for the mouse.
bool CreateSkaterScreen::colour_bar(const AptInstance& inst, const CustomControlDraw& draw) const {
    const AptInstance* part = inst.parent();
    if (!part || (part->name() != "mMorphLine" && part->name() != "mKnob")) return false;
    const AptInstance* item = part->parent();
    if (!item || !item->name().starts_with("mItem") || !item->parent() || item->parent()->name() != "mMorphmenu") return false;
    const int menu = top();
    if (kMenus[menu].layout != 3) return false;
    const auto& rec = menus_[static_cast<std::size_t>(menu)];
    const int row = rec.window + std::atoi(item->name().c_str() + 5);
    const int o = option_at(menu, row);
    const int slot = o >= 116 && o <= 118 ? menu_colour_slot(menu) : -1;
    if (slot < 0) return false;
    if (part->name() == "mKnob") return true; // drawn with the bar
    const auto hsv = colour_hsv(slot);
    const float alpha = std::clamp(draw.alpha, 0.f, 1.f);
    const auto quad = [&](float x0, float y0, float x1, float y1, const std::array<float, 3>& left, const std::array<float, 3>& right, float a) {
        const auto start = static_cast<std::uint32_t>(draw.vertices.size());
        const auto corner = [&](float x, float y, const std::array<float, 3>& c) {
            render::UiVertex v;
            draw.place(x, y, v);
            for (std::size_t k = 0; k < 3; ++k) v.colour[k] = c[k];
            v.colour[3] = a * alpha;
            v.texture = std::numeric_limits<std::uint32_t>::max(); // untextured
            draw.vertices.push_back(v);
        };
        corner(x0, y0, left); corner(x1, y0, right); corner(x1, y1, right);
        corner(x0, y0, left); corner(x1, y1, right); corner(x0, y1, left);
        draw.batches.push_back(render::UiBatch{start, 6, false});
    };
    constexpr float x0 = 4.f, x1 = 236.f, y0 = .5f, y1 = 8.5f; // the bar, over the line
    constexpr std::array<float, 3> black{0.f, 0.f, 0.f}, white{1.f, 1.f, 1.f}, glow{.35f, .78f, 1.f};
    quad(x0 - 1.5f, y0 - 1.5f, x1 + 1.5f, y1 + 1.5f, black, black, .75f);
    switch (o) {
    case 116: // RGB is linear in hue between the six primaries and secondaries
        for (int k = 0; k < 6; ++k)
            quad(x0 + (x1 - x0) * static_cast<float>(k) / 6.f, y0, x0 + (x1 - x0) * static_cast<float>(k + 1) / 6.f, y1,
                 hsv_to_rgb({static_cast<float>(k) / 6.f, 1.f, 1.f}), hsv_to_rgb({static_cast<float>(k + 1) / 6.f, 1.f, 1.f}), 1.f);
        break;
    case 117: quad(x0, y0, x1, y1, hsv_to_rgb({hsv[0], 0.f, hsv[2]}), hsv_to_rgb({hsv[0], 1.f, hsv[2]}), 1.f); break;
    default: quad(x0, y0, x1, y1, black, hsv_to_rgb({hsv[0], hsv[1], 1.f}), 1.f); break;
    }
    const float at = x0 + (x1 - x0) * std::clamp(hsv[static_cast<std::size_t>(o - 116)], 0.f, 1.f);
    quad(at - 5.5f, -5.5f, at + 5.5f, 14.5f, black, black, .8f);
    quad(at - 4.f, -4.f, at + 4.f, 13.f, row == rec.current ? glow : white, row == rec.current ? glow : white, 1.f);
    quad(at - 2.5f, -2.5f, at + 2.5f, 11.5f, hsv_to_rgb(hsv), hsv_to_rgb(hsv), 1.f);
    render::UiVertex a, b, c, d; // the mouse's band: the bar's length, a row's height around it
    draw.place(x0, -14.f, a); draw.place(x1, 23.f, b); draw.place(x0, 23.f, c); draw.place(x1, -14.f, d);
    slider_bars_.push_back({menu, row, std::min({a.position[0], b.position[0], c.position[0], d.position[0]}),
                            std::max({a.position[0], b.position[0], c.position[0], d.position[0]}),
                            std::min({a.position[1], b.position[1], c.position[1], d.position[1]}),
                            std::max({a.position[1], b.position[1], c.position[1], d.position[1]})});
    return true;
}
// A menu with the Colour sliders shows every row (the morph layout does not scroll), down where mSelection's description box
// sits: its text (mBlurb) and backing (the unnamed clip of character 75, holding the box shape 74) are hidden while such a menu
// is up (Hair has 7 rows, Eyes 9), every frame (the movie's own transitions may show them), and given back their visibility after.
void CreateSkaterScreen::hide_blurb(bool hide) {
    if (!hide && !blurb_hidden_) return;
    auto* movie = player();
    if (!movie) return;
    AptInstance* selection = nullptr;
    const std::function<void(AptInstance&, int)> look = [&](AptInstance& at, int depth) {
        if (selection || depth > 4) return;
        if (at.name() == "mSelection") { selection = &at; return; }
        at.for_each_child([&](AptInstance& c) { look(c, depth + 1); });
    };
    look(movie->root(), 0);
    if (!selection) return;
    std::array<AptInstance*, 2> parts{};
    selection->for_each_child([&](AptInstance& c) {
        if (c.name() == "mBlurb") parts[0] = &c;
        else if (c.name().empty() && c.character_id() == 75) parts[1] = &c;
    });
    for (std::size_t k = 0; k < parts.size(); ++k) {
        if (!parts[k]) continue;
        if (hide) {
            if (!blurb_hidden_) blurb_shown_[k] = parts[k]->visible();
            parts[k]->set_visible(false);
        } else parts[k]->set_visible(blurb_shown_[k]);
    }
    blurb_hidden_ = hide;
}
// Per tick, before the stick: a press on a bar highlights its row (SetScreenState, as a typed colour redraws the rows) and the
// value follows the pointer along the bar while the button is held; the colour goes into the record every kColourCommitTicks
// while it moves and when the button is let go, as with the stick.
bool CreateSkaterScreen::pointer_on_slider() const {
    if (drag_row_ >= 0) return true;
    const int menu = top();
    if (kMenus[menu].layout != 3) return false;
    for (const auto& b : slider_bars_)
        if (b.menu == menu && pointer_[0] >= b.x0 - .03f && pointer_[0] <= b.x1 + .03f && pointer_[1] >= b.y0 && pointer_[1] <= b.y1) return true;
    return false;
}
bool CreateSkaterScreen::mouse_sliders() {
    const bool pressed = pointer_down_ && !pointer_was_down_;
    pointer_was_down_ = pointer_down_;
    const int menu = top();
    const auto bar = [&](int row) -> const SliderBar* {
        for (const auto& b : slider_bars_) if (b.menu == menu && b.row == row) return &b;
        return nullptr;
    };
    if (drag_row_ < 0) {
        if (!pressed || kMenus[menu].layout != 3) return false;
        const float pad = .03f; // a little past either end still counts (0 or 1)
        for (const auto& b : slider_bars_)
            if (b.menu == menu && pointer_[0] >= b.x0 - pad && pointer_[0] <= b.x1 + pad && pointer_[1] >= b.y0 && pointer_[1] <= b.y1)
                drag_row_ = b.row;
        if (drag_row_ < 0) return false;
        drag_menu_ = menu;
        auto& rec = menus_[static_cast<std::size_t>(menu)];
        if (rec.current != drag_row_) {
            commit_hsv();
            rec.current = drag_row_;
            set_screen_state(menu);
            flush_states();
        }
    } else if (!pointer_down_ || menu != drag_menu_) { // let go: the colour goes in (while a rebuild runs, colour_sliders puts it in after)
        drag_row_ = -1;
        if (std::exchange(drag_moved_, false) && menu == drag_menu_ && !(hsv_dirty_ && s_.swapping())) {
            commit_hsv();            // (nothing when it already went in at the last 12-tick step)
            set_screen_state(top()); // the code row and the presets' pick follow
            flush_states();
        }
        return false;
    }
    const int o = option_at(menu, drag_row_);
    const int slot = o >= 116 && o <= 118 ? menu_colour_slot(menu) : -1;
    const auto* b = bar(drag_row_);
    if (slot < 0 || !b) return true;
    // the bar's own ends are its band's x0 / x1 (colour_bar places both from local x 4 and 236)
    const float value = std::clamp((pointer_[0] - b->x0) / std::max(1e-6f, b->x1 - b->x0), 0.f, 1.f);
    auto& v = colour_hsv(slot)[static_cast<std::size_t>(o - 116)];
    if (std::abs(v - value) > 1e-4f) {
        v = value;
        hsv_dirty_ = drag_moved_ = true;
        queue_state(50); // UpdateItemValue: the row's value
        flush_states();
    }
    if (hsv_dirty_ && !s_.swapping() && ++hsv_ticks_ >= commit_ticks(slot)) {
        commit_hsv();
        queue_state(50);
        flush_states();
    }
    return true;
}
float CreateSkaterScreen::morph_value(int zone) const { // CASMorphParams::Normalize: (v - min) / (max - min)
    for (const auto* m : s_.attrib.of_class("cac_morph_params")) {
        if (m->parent.empty() || std::atoi(s_.attrib.field(*m, kMorphZone).c_str()) != zone) continue;
        const float lo = field_float(s_.attrib, *m, kMorphMin), hi = field_float(s_.attrib, *m, kMorphMax, 1.f);
        return hi > lo ? std::clamp((s_.record.morphs[static_cast<std::size_t>(zone)] - lo) / (hi - lo), 0.f, 1.f) : 0.f;
    }
    return 0.f;
}
void CreateSkaterScreen::apply_morph(int zone, float normalized) { // CASSimManager::ApplyMorph 0x82536B10
    for (const auto* m : s_.attrib.of_class("cac_morph_params")) {
        if (m->parent.empty() || std::atoi(s_.attrib.field(*m, kMorphZone).c_str()) != zone) continue;
        const float lo = field_float(s_.attrib, *m, kMorphMin), hi = field_float(s_.attrib, *m, kMorphMax, 1.f);
        s_.record.morphs[static_cast<std::size_t>(zone)] = lo + std::clamp(normalized, 0.f, 1.f) * (hi - lo);
        changed(true, false); // the pres side moves the live blend weights (0xDD61B118), no reassembly
        return;
    }
}
int CreateSkaterScreen::integer_value(int index) const { // GetIntegerValue 0x825FFB18 (morph layout only)
    const int menu = top();
    if (kMenus[menu].layout != 3) return 0;
    const int o = option_at(menu, index);
    if (o == 47) return static_cast<int>(std::floor(s_.record.truck * 10.f + .5f));
    if (o == 48) return static_cast<int>(std::floor(s_.record.wheel * 10.f + .5f));
    if (o < 0) return 0;
    if (o >= 116 && o <= 118) { // ==== hex colours ==== the sliders
        const int slot = menu_colour_slot(menu);
        return slot < 0 ? 0 : static_cast<int>(std::floor(colour_hsv(slot)[static_cast<std::size_t>(o - 116)] * 122.f + .5f));
    }
    if (std::string_view(kOptions[o].type) == "morph") {
        const auto* m = s_.attrib.by_key("cac_morph_params", kOptions[o].morph_key);
        if (!m) return 0;
        const int zone = std::atoi(s_.attrib.field(*m, kMorphZone).c_str());
        float v = morph_value(zone);
        if (o == 64) v = std::clamp(.5f * morph_value(0) + .5f * (1.f - morph_value(1)), 0.f, 1.f); // 0x825FB490: fat above, thin below the middle (I: combined)
        return static_cast<int>(std::floor(v * 122.f + .5f));
    }
    if (std::string_view(kOptions[o].type) == "color") return shown_colour_index(o);
    return 0;
}
std::string CreateSkaterScreen::string_value(int index) const { // GetStringValue 0x825FFE08
    const int o = option_at(top(), index);
    const auto& db = s_.parts;
    const auto list_part = [&]() -> int {
        return selector_index_ >= 0 && static_cast<std::size_t>(selector_index_) < parts_.size() ? parts_[static_cast<std::size_t>(selector_index_)] : -1;
    };
    switch (o) {
    case 47: return s_.record.truck < .35f ? "ID_CAC_EDIT_TRUCKS_LOOSE" : s_.record.truck <= .75f ? "ID_CAC_EDIT_TRUCKS_MEDIUM" : "ID_CAC_EDIT_TRUCKS_TIGHT";
    case 48: return s_.record.wheel < .35f ? "ID_CAC_EDIT_WHEELS_SOFT" : s_.record.wheel <= .75f ? "ID_CAC_EDIT_WHEELS_MEDIUM" : "ID_CAC_EDIT_WHEELS_HARD";
    case 49: case 50: case 51: case 52: {
        const int g = gesture_slots_[static_cast<std::size_t>(o == 49 ? 0 : o == 50 ? 3 : o == 51 ? 2 : 1)];
        return g >= 0 && g < 37 ? CasSession::gestures()[static_cast<std::size_t>(g)].label : "#";
    }
    case 53: { static constexpr std::array<const char*, 4> k{"ID_CAC_LABEL_POSTURE_1", "ID_CAC_LABEL_POSTURE_2", "ID_CAC_LABEL_POSTURE_3", "ID_CAC_LABEL_POSTURE_4"};
               return s_.record.posture >= 0 && s_.record.posture < 4 ? k[static_cast<std::size_t>(s_.record.posture)] : "#"; }
    case 54: { static constexpr std::array<const char*, 4> k{"ID_CAC_LABEL_STYLE_NORMAL", "ID_CAC_LABEL_STYLE_LOOSE", "ID_CAC_LABEL_STYLE_GONZO", "ID_CAC_LABEL_STYLE_AGGRESSIVE"};
               return s_.record.style >= 0 && s_.record.style < 4 ? k[static_cast<std::size_t>(s_.record.style)] : "#"; }
    case 55: return s_.record.stance != 0 ? "ID_CAC_STANCE_REGULAR" : "ID_CAC_STANCE_GOOFY";
    case 63: { const int p = list_part(); if (p < 0) return "#SkinToneNotTaggedError";
               const auto& v = db.text(db.parts[static_cast<std::size_t>(p)], skin_normal); return v.empty() ? "#SkinToneNotTaggedError" : halify("ID_CAC_SKINTONE_" + v); }
    case 65: { const int p = list_part(); if (p == kRemove) return "ID_CAC_HAIRSTYLE_BALD"; if (p < 0) return "#";
               const auto& part = db.parts[static_cast<std::size_t>(p)];
               if (part.source == CosmeticSource::skate2 || part.source == CosmeticSource::skate1) return foreign_hair_label(part); // ==== foreign cosmetics ====
               if (part.source == CosmeticSource::marquee) return "#" + marquee_item_name(db.text(part, model_name)); // ==== marquee items ====
               return halify("ID_CAC_HAIRSTYLE_" + db.text(part, hair_style)); }
    case 67: { const int p = list_part();
               if (p <= kFaceHair) return std::string("#") + face_hair_styles()[static_cast<std::size_t>(kFaceHair - p)].label; // ==== face hair ====
               if (p < 0) return "#FacialHairStyleNotTaggedError";
               const auto& v = db.text(db.parts[static_cast<std::size_t>(p)], facial_hair_style); return v.empty() ? "#FacialHairStyleNotTaggedError" : halify("ID_CAC_FACIAL_HAIR_" + v); }
    case 80: { const int p = list_part(); if (p < 0) return "#BrowStyleNotTaggedError";
               const auto& v = db.text(db.parts[static_cast<std::size_t>(p)], eyebrow_style); return v.empty() ? "#BrowStyleNotTaggedError" : halify("ID_CAC_EYEBROW_" + v); }
    case 95: // the current preset's title (number 0: custom)
        for (const auto* p : presets())
            if ((preset_male(*p) == s_.record.male || preset_number(*p) == 0) && preset_number(*p) == preset_) return s_.attrib.field(*p, "Hash_D0D7CE67D4A27FD6");
        return "ID_CAC_PRESET_CUSTOM";
    case 99: { // ==== props ==== (HOST) the styles of a pack item made of entries of its own ("style_of": "AirPod (left)",
        // "Headphones (around the neck)") by their names; the game's styles (and a print's on the game's other models) by number
        const auto alts = wear_alternates(current_part_);
        std::vector<const CustomCosmetic*> own;
        for (const int a : alts) own.push_back(custom_cosmetic_by_material(db.parts[static_cast<std::size_t>(a)].material));
        const bool named = !own.empty() && std::all_of(own.begin(), own.end(), [](const auto* c) { return c && !c->name.empty(); }) &&
                           std::set<const CustomCosmetic*>(own.begin(), own.end()).size() == own.size();
        if (named && wear_index_ >= 0 && static_cast<std::size_t>(wear_index_) < own.size()) return "#" + own[static_cast<std::size_t>(wear_index_)]->name;
        return "ID_CAC_WEAR_STYLE_OPTION_" + std::to_string(wear_index_ + 1);
    }
    case 119: { // ==== hex colours ==== the colour as #RRGGBB (the sliders' while they move)
        const int slot = menu_colour_slot(top());
        if (slot < 0) return "#";
        if (slot == grip_colour_slot && s_.record.colours[grip_colour_slot].empty() && !hsv_dirty_) return "#Original"; // ==== griptape ====
        return "#" + hex_colour_name(hsv_dirty_ && slot == hsv_slot_ ? hsv_to_rgb(hsv_) : colour_rgb(slot));
    }
    case 122: return std::string("#") + cosmetic_source_title(s_.body()); // ==== body base ====
    case 130: return s_.record.smoke ? "#On" : "#Off"; // ==== cigarette smoke ====
    default: return "#";
    }
}

void CreateSkaterScreen::wear(int part) { // CASSimManager::WearPart 0x825375C0: the record takes it, Correct sorts the rest
    if (part < 0) return;
    const auto& p = s_.parts.parts[static_cast<std::size_t>(part)];
    // ==== hex colours ==== (HOST) a newly worn item tinted whole starts in its own colours; its wear styles keep the colour picked
    // for it
    if (whole_tint_part(p) && !same_item(s_.parts, s_.record.installed[static_cast<std::size_t>(p.slot)], part))
        if (const int cs = part_colour_slot(p.slot); cs >= 0) s_.record.colours[static_cast<std::size_t>(cs)].clear();
    s_.record.installed[static_cast<std::size_t>(p.slot)] = part;
    if (p.slot == outer_torso) s_.record.topless = false; // Customizations isTopless (+112)
    s_.preview = -1;
    changed();
}
// the first skinned torso of the skater's gender, in the arm's tone / body (the same choice CasSession::bare_torso makes)
int CreateSkaterScreen::bare_pants_part() const {
    const auto* p = s_.record.male ? s_.parts.find("a0e50e9ccc8ba75b", "00000c7f03e38817") : s_.parts.find("ddc34edd2879190d", "000023ad03e38817");
    return p ? p->index : -1;
}
int CreateSkaterScreen::bare_torso_part() const {
    const auto& rec = s_.record;
    const auto a = body_assembler(s_.parts, rec); // ==== body base ==== the body's own bare torso
    const Part* ref = a.part(rec.installed[arm]);
    if (!ref) ref = a.part(s_.undo.installed[outer_torso]);
    // the skater's gender, not the arms' (HOST, user 2026-12-03: "taking your shirt off when female puts the male arms on": under a man's
    // top, a Skate 2 or marquee one, her arms are a man's); the arms give the tone and body (Correct takes the record's in any case)
    const auto own = s_.parts.index(rec.male ? "male" : "female");
    if (ref)
        for (const int i : s_.parts.by_slot[outer_torso]) {
            const auto& p = s_.parts.parts[static_cast<std::size_t>(i)];
            if (p.flag(is_skinned) && p.fields[gender] == own && a.body_part(p)) return a.alternate_skin(i, ref->fields[skin_tone], ref->fields[skin_normal]);
        }
    return -1;
}
void CreateSkaterScreen::remove(int slot, bool discard) { // CASSimManager::RemovePart 0x825377E0
    auto& rec = s_.record;
    const auto a = body_assembler(s_.parts, rec); // ==== body base ====
    if (discard && slot == hair) // bald: the head without a hairline shadow
        if (const Part* r = a.part(rec.installed[rostral]))
            rec.installed[rostral] = a.find_rostral(r->fields[gender], r->fields[skin_tone], s_.parts.index("0"), r->fields[hairline_shadow_colour], r->fields[facial_hair_style], r->fields[eyebrow_style], false);
    const int before = rec.installed[static_cast<std::size_t>(slot)];
    rec.installed[static_cast<std::size_t>(slot)] = -1;
    if (!nullable_slot(slot)) { // a default (or the undo point's) part
        int id = -1;
        if (slot == outer_torso) id = bare_torso_part(); // bare torso
        else if (slot == pants) id = bare_pants_part();  // ==== take pants off ==== (HOST) the white retro shorts
        else id = a.default_part(slot, rec.male);
        if (id < 0) id = s_.undo.installed[static_cast<std::size_t>(slot)];
        rec.installed[static_cast<std::size_t>(slot)] = id;
        // ==== take pants off ==== (HOST) the shorts start in their own colours, as a newly worn item does (wear)
        if (slot == pants && id >= 0 && whole_tint_part(s_.parts.parts[static_cast<std::size_t>(id)]) && !same_item(s_.parts, before, id))
            if (const int cs = part_colour_slot(pants); cs >= 0) rec.colours[static_cast<std::size_t>(cs)].clear();
    }
    if (slot == outer_torso) rec.topless = true; // Customizations isTopless (+112)
    s_.preview = -1;
    changed();
}

void CreateSkaterScreen::step_value(int o, int dir) { // ReceiveInput 0x825FC7E8, left / right on value rows
    auto& r = s_.record;
    const auto cycle_list = [&](bool remove_allowed, int slot) {
        if (parts_.empty()) return;
        const int n = static_cast<int>(parts_.size());
        selector_index_ = ((selector_index_ + dir) % n + n) % n;
        const int p = parts_[static_cast<std::size_t>(selector_index_)];
        if (o == 67) s_.record.colours[face_hair_slot].clear(); // ==== face hair ==== (HOST) a game's own style, or the one picked now
        if (p <= kFaceHair) { // on the clean shaven head
            s_.record.colours[face_hair_slot] = face_hair_styles()[static_cast<std::size_t>(kFaceHair - p)].id;
            for (const int c : parts_) if (clean_shaven(s_.parts, c)) { wear(c); current_part_ = c; break; }
            return;
        }
        if (p == kRemove && remove_allowed) remove(slot, true);
        else if (p >= 0) { wear(p); current_part_ = p; }
    };
    switch (o) {
    case 47: r.truck = std::clamp(r.truck + .1f * static_cast<float>(dir), 0.f, 1.f); changed(false); break;
    case 48: r.wheel = std::clamp(r.wheel + .1f * static_cast<float>(dir), 0.f, 1.f); changed(false); break;
    case 49: case 50: case 51: case 52: {
        auto& slot = gesture_slots_[static_cast<std::size_t>(o == 49 ? 0 : o == 50 ? 3 : o == 51 ? 2 : 1)];
        if (gesture_list_.empty()) break;
        auto at = std::find(gesture_list_.begin(), gesture_list_.end(), slot);
        int i = at == gesture_list_.end() ? 0 : static_cast<int>(at - gesture_list_.begin());
        const int n = static_cast<int>(gesture_list_.size());
        i = ((i + dir) % n + n) % n;
        slot = gesture_list_[static_cast<std::size_t>(i)];
        s_.gesture_request = slot; // PlayGestureAnimation
        break;
    }
    case 53: r.posture = ((r.posture + dir) % 4 + 4) % 4; changed(false); break; // posture (sub_82539688 re-poses)
    case 54: r.style = ((r.style + dir) % 4 + 4) % 4; changed(false); break;
    case 55: r.stance = r.stance == 0 ? 1 : 0; changed(false); break;
    case 130: r.smoke = !r.smoke; changed(false); break; // ==== cigarette smoke ==== (HOST) On / Off (the model stays as built)
    case 63: cycle_list(false, -1); break;                 // skin tone (SetSkinNormal)
    case 65: cycle_list(true, hair); break;                // hair style (bald removes the hair)
    case 67: case 80: cycle_list(false, -1); break;        // facial hair / brow style: another head
    case 122: { // ==== body base ==== (HOST) the next game with a body for the skater (Skate 3, Skate 2, Skate 1), wrapping
        const auto bodies = s_.body_sources();
        if (bodies.size() < 2) break;
        const auto at = std::find(bodies.begin(), bodies.end(), s_.body());
        const int n = static_cast<int>(bodies.size()), i = at == bodies.end() ? 0 : static_cast<int>(at - bodies.begin());
        if (s_.set_body(bodies[static_cast<std::size_t>(((i + dir) % n + n) % n)])) changed();
        break;
    }
    case 95: { // facial presets (ReceiveInput 0x825FD3BC..5E0): preset numbers 0..the gender's highest, wrapping both ways
        // (left from 0 -> the highest, mr r29,r28 at 0x825FD478; right from the highest -> 0); 0 (custom) restores the undo point
        int highest = 0;
        for (const auto* p : presets()) if (preset_male(*p) == r.male) highest = std::max(highest, preset_number(*p));
        const int next = preset_ + dir < 0 ? highest : preset_ + dir > highest ? 0 : preset_ + dir;
        preset_ = next;
        if (next == 0) { // RestoreToLastUndoPoint (parts and colours; the morphs stay)
            r.installed = s_.undo.installed;
            r.colours = s_.undo.colours;
            s_.preview = -1;
            changed();
            break;
        }
        const Collection* preset = nullptr;
        for (const auto* p : presets()) if ((preset_male(*p) == r.male || preset_number(*p) == 0) && preset_number(*p) == next) { preset = p; break; }
        if (!preset) break;
        // sub_82604208: Hash_9FC1E6E6BACC7ECB (cac_morph_params ref, normalized value bits) per morph, global_fat / global_thin
        // skipped; then Hash_08C2C7A755AF4140 (cac_colour_zone ref, cac_colour ref) pairs through SetColourForZone
        const auto refs = [&](std::string_view field) {
            std::vector<std::vector<std::uint32_t>> out;
            std::istringstream items(s_.attrib.field(*preset, field));
            for (std::string item; std::getline(items, item, '|');) {
                auto& w = out.emplace_back();
                std::istringstream ws(item);
                for (std::string x; std::getline(ws, x, ',');) w.push_back(static_cast<std::uint32_t>(std::strtoul(x.c_str(), nullptr, 10)));
            }
            return out;
        };
        const auto key = [](const std::vector<std::uint32_t>& w, std::size_t at) { return (static_cast<std::uint64_t>(w[at]) << 32) | w[at + 1]; };
        for (const auto& w : refs("Hash_9FC1E6E6BACC7ECB")) {
            if (w.size() < 7) continue;
            const auto* m = s_.attrib.by_key("cac_morph_params", key(w, 2));
            if (!m || m->name == "global_fat" || m->name == "global_thin") continue;
            float v;
            std::memcpy(&v, &w[6], 4);
            apply_morph(std::atoi(s_.attrib.field(*m, kMorphZone).c_str()), v);
        }
        for (const auto& w : refs("Hash_08C2C7A755AF4140")) {
            if (w.size() < 12) continue;
            const auto* zone = s_.attrib.by_key("cac_colour_zone", key(w, 2));
            const auto* colour = s_.attrib.by_key("cac_colour", key(w, 8));
            if (zone && colour) s_.set_colour(std::atoi(s_.attrib.field(*zone, kZoneSlot).c_str()), colour->name);
        }
        changed();
        break;
    }
    case 99: { // wear styles: the next alternate of the edited part
        const auto alts = wear_alternates(current_part_);
        if (alts.empty()) break;
        const int n = static_cast<int>(alts.size());
        wear_index_ = ((wear_index_ + dir) % n + n) % n;
        const int pick = alts[static_cast<std::size_t>(wear_index_)];
        if (const int sl = s_.parts.parts[static_cast<std::size_t>(pick)].slot; multi_slot(sl)) {
            // ==== props ==== (HOST) a multi-select list's item (headphones among the props): its style in its place, the others stay
            auto worn = s_.record.worn(sl);
            const auto at = std::find_if(worn.begin(), worn.end(), [&](int w) { return same_item(s_.parts, w, pick); });
            if (at != worn.end()) *at = pick;
            else worn.push_back(pick);
            s_.record.set_worn(sl, worn);
            s_.preview = -1;
            changed();
            break;
        }
        wear(pick);
        // ==== undershirt ==== (HOST) a style that opens the top adds the Undershirt row, one that closes it takes it away
        if (wants_undershirt(s_.parts.parts[static_cast<std::size_t>(alts[static_cast<std::size_t>(wear_index_)])]) !=
            (std::find(menus_[m_wear_styles].options.begin(), menus_[m_wear_styles].options.end(), 120) != menus_[m_wear_styles].options.end()))
            set_screen_state(top());
        break;
    }
    default:
        if (o >= 0 && std::string_view(kOptions[o].type) == "color") { // clamped, not wrapped
            const int slot = colour_slot(o);
            const auto colours = s_.colours_for_zone(slot);
            if (slot < 0 || colours.empty()) break;
            // (HOST) with no swatch highlighted (an item tinted whole in its own colours, a colour off the sliders) the first press
            // goes onto the row at the nearest swatch (the first when there is nothing to be near), not one past it
            const int was = colour_index(o);
            const int step = shown_colour_index(o) < 0 ? 0 : dir;
            const int i = std::clamp(was + step, 0, static_cast<int>(colours.size()) - 1);
            const auto& pick = colours[static_cast<std::size_t>(i)];
            // ==== hex colours ==== (HOST) a preset for an item tinted whole is kept as its colour (hex): its zone default stays a
            // real pick
            const bool pack_item = o == 98 && current_part_ >= 0 && whole_tint_part(s_.parts.parts[static_cast<std::size_t>(current_part_)]);
            if (slot == 1) s_.keep_face_colours(); // ==== face hair ==== (user 2026-12-10)
            s_.set_colour(slot, pack_item ? hex_colour_name(preset_rgb(pick.base, pick.swatch)) : pick.name);
            changed();
            if (menu_colour_slot(top()) == slot) set_screen_state(top()); // ==== hex colours ==== the sliders and code follow
        }
        break;
    }
    queue_state(50); // the movie's UpdateItemValue
}

void CreateSkaterScreen::select(int index) { // OnMenuSelect 0x825FE3C0
    const int menu = top();
    const int o = option_at(menu, index);
    menus_[static_cast<std::size_t>(menu)].current = index;
    commit_hsv(); // ==== hex colours ==== a slider's colour not yet in the record
    if (o == 119) { open_hex_entry(menu_colour_slot(menu)); return; } // ==== hex colours ==== A on the code row: type one
    // ==== full characters ==== (HOST) a character is the whole look: Merchandise's clothes and accessories and Body Mods' rows have
    // nothing to change on it (its board does: Skateboards stays open). They say so instead of opening (the menu has no greyed row).
    if (!s_.record.character.empty() && o >= 0 && o != kCharactersOption &&
        ((menu == m_slappys && o != 3) || menu == m_accessories || menu == m_body_mods)) {
        const auto c = full_character(parse_full_character(s_.record.character).value_or(0));
        show_popup(Popup{"#Characters", "#Your skater is " + (c ? c->name : std::string("a character")) +
                                            ", which is the whole look. Pick None in Body Mods > Characters to change this.",
                         {"ID_COMMON_OK"}, {}});
        return;
    }
    // ==== cigarette smoke ==== (HOST) A on the Smoke row confirms Edit Clothing like its other rows (the wear-styles case below), leaving
    // Smoke as it is; left / right switch it. (It used to switch Smoke on A, so A never left the menu: user 2026-12-06, "clicking on
    // cigereete to change the style doesnt allow you to confirm it, so it just softlocked you in that menu".)
    if (o == 120 && menu == m_wear_styles && current_part_ >= 0) { // ==== undershirt ==== (HOST) the normal T-shirt list, to pick the shirt under this top
        s_.fe.undershirt_top = current_part_;
        s_.fe.undershirt_filter = part_filter_; // the list under Edit Clothing is given back as it was (pop)
        s_.fe.undershirt_title = thumbs_title_;
        for (auto it = stack_.rbegin(); it != stack_.rend(); ++it)
            if (*it == m_part_thumbs) { s_.fe.undershirt_grid_current = menus_[m_part_thumbs].current; s_.fe.undershirt_grid_window = menus_[m_part_thumbs].window; break; }
        part_filter_ = f_tshirts;
        thumbs_title_ = "#Undershirt";
        s_.camera_key = kTopsCamera;
        s_.body_key = kStanding;
        push(m_part_thumbs);
        // the highlight starts on the T-shirt worn under the top (not the plain white entry before it, whose preview would take it off)
        if (const int tee = worn_undershirt_tee(); tee >= 0)
            for (std::size_t k = 1; k < parts_.size(); ++k)
                if (const auto group = wear_alternates(parts_[k]); std::find(group.begin(), group.end(), tee) != group.end()) {
                    menus_[m_part_thumbs].current = static_cast<int>(k);
                    break;
                }
        return;
    }
    if (menu == m_filters && o >= 105 && o <= 110 && kOptions[o].sub < 0) { extra_filter_ = kOptions[o].filter; pop(); return; }
    if (menu == m_brand_filters) { // 0x825FE4EC: the brand filter takes the sponsor's name, then PopToScreenState(part thumbnails)
        if (index >= 0 && static_cast<std::size_t>(index) < s_.brands.size()) {
            s_.fe.brand = s_.parts.index(s_.attrib.field(*s_.brands[static_cast<std::size_t>(index)], "name"));
            extra_filter_ = f_brands;
        }
        pop_to(m_part_thumbs);
        return;
    }
    if (menu == m_tattoo_categories) {
        s_.fe.tattoo_category = option_at(menu, index) == kCustomTattoosOption ? kCustomTattoos : index; // ==== tattoos ==== (HOST)
        push(m_tattoo_thumbs);
        return;
    }
    if ((menu == m_tattoo_upper && o >= 27 && o <= 30) || (menu == m_tattoo_lower && (o == 31 || o == 32))) {
        // retail asked first when a tattoo was already placed (ID_CAC_UPPER / LOWER_TATTOO_CHANGE_CONFIRMATION): one tattoo per zone.
        // ==== tattoos ==== (HOST) tattoos stack now, so nothing is replaced and there is nothing to ask
        begin_tattoo(menu == m_tattoo_lower, o);
        return;
    }
    if (menu == m_shirt_location && o >= 111 && o <= 114) { // the shirt graphic's location with its table defaults, then Graphic Categories
        s_.record.locations[0] = o - 111;
        default_placement(0);
        show_location(0);
        push(m_graphic_categories);
        return;
    }
    if (menu == m_graphic_categories && for_griptape()) s_.fe.stamp_zone = 3; // ==== griptape ==== (the board's)
    else if (menu == m_graphic_categories && current_part_ >= 0) // rows 101 / 102: the first cac_stamp_zone of the edited part's slot
        s_.fe.stamp_zone = kKeyZone[std::max(0, stamp_key_of_slot(s_.parts.parts[static_cast<std::size_t>(current_part_)].slot))];
    if (o == 56) { // Gender: ID_CAC_GENDERSWITCH_CONFIRMATION, then CASSimManager::SwitchGender
        show_popup(Popup{"ID_COMMON_WARNING_TITLE", "ID_CAC_GENDERSWITCH_CONFIRMATION", {"ID_COMMON_YES", "ID_COMMON_NO"}, [this](int choice) {
            if (choice != 0) return;
            // ==== gender switch ==== CASSwitchGenderOperation's record step 0x82546418 (RECOVERED, research/BUGFIX_NOV20.md 5):
            // StoreCurrentOutfitInCloset(male ? 0 : 1); the other gender's closet outfit back (SwitchToOutfit) when it holds one,
            // else CASPlayerInitializer::InitializePlayer 0x8253D470 for that gender (GetDefaultPartID for every slot - the board
            // too -, every colour zone at its default, the authored morphs, truck / wheel 0.7), stored in its slot. So the skin
            // colour, the board and the clothes change with the gender, and switching back gives the first outfit again.
            auto& rec = s_.record;
            const std::size_t from = rec.male ? 0 : 1, to = 1 - from;
            s_.closet[from] = rec;
            const bool male = !rec.male;
            const Record board = rec; // ==== gender switch ==== (HOST) the board stays (below)
            s_.load_closet(); // ==== closet ==== (HOST) an entry this session does not hold yet, from the player's save folder
            const bool had_outfit = s_.closet[to].has_value();
            if (const auto& stored = s_.closet[to]) { // SwitchToOutfit: the outfit's look; truck / wheel / gestures / posture stay
                rec.installed = stored->installed;
                rec.extras = stored->extras; // ==== multi-select ==== (HOST)
                rec.colours = stored->colours;
                rec.morphs = stored->morphs;
                rec.body = stored->body;
                rec.stamps = stored->stamps;
                rec.tattoos = stored->tattoos; // ==== tattoos ==== (HOST)
                rec.locations = stored->locations;
                rec.placements = stored->placements;
                rec.topless = stored->topless;
                rec.stance = stored->stance;
                rec.style = stored->style;
                rec.male = male;
            } else {
                s_.new_player(male);
            }
            // ==== gender switch ==== (HOST, user 2026-12-09: "switching genders resets trucks and wheels") The board is not the
            // skater's: it stays as it was set up (the deck, trucks and wheels, their colours, the griptape, the board graphic and the
            // trucks' / wheels' feel), where TU3's InitializePlayer gives the other gender's default board and an outfit stored in the
            // closet the board it had then.
            keep_board(rec, board);
            if (!had_outfit) s_.closet[to] = rec;
            s_.preview = -1;
            changed();
            set_screen_state(top());
        }});
        return;
    }
    if (o == 96) { s_.record.installed = s_.undo.installed; s_.record.extras = s_.undo.extras; s_.record.colours = s_.undo.colours; s_.preview = -1; changed(); set_screen_state(menu); return; } // RestoreToLastUndoPoint
    if (o == 129) { // ==== griptape ==== (HOST) remove graphic
        if (!s_.record.colours[grip_graphic_slot].empty()) { s_.record.colours[grip_graphic_slot].clear(); changed(); }
        return;
    }
    if (o == 97) { s_.record.morphs = s_.morph_undo; changed(true, false); set_screen_state(menu); return; } // RestoreMorphsToLastUndoPoint
    if (o == 104) { // remove graphic: the location cleared, the sentinel placement, RemoveStamp, then back to Merchandise
        const int key = current_part_ >= 0 ? stamp_key_of_slot(s_.parts.parts[static_cast<std::size_t>(current_part_)].slot) : -1;
        if (key >= 0 && key <= 2) {
            s_.record.locations[static_cast<std::size_t>(kKeyZone[key])] = -1;
            set_placement(kKeyZone[key], kNoPlacement);
            s_.record.remove_stamp(key);
            changed();
        }
        pop_to(m_slappys);
        return;
    }
    if (o >= 0 && kOptions[o].sub >= 0) {
        if (kOptions[o].sub == m_part_thumbs) {
            part_filter_ = kOptions[o].filter;
            thumbs_title_ = kOptions[o].title;
            if (kOptions[o].camera_key) s_.camera_key = kOptions[o].camera_key;
            if (kOptions[o].body_key) s_.body_key = kOptions[o].body_key;
        } else {
            if (kOptions[o].camera_key) s_.camera_key = kOptions[o].camera_key;
            if (kOptions[o].body_key) s_.body_key = kOptions[o].body_key;
        }
        if (kOptions[o].sub == m_griptape) { // ==== griptape ==== (HOST) the skater turned round: the board is held with its underside to the front
            grip_rotation_ = s_.rotation;
            s_.rotation = 3.14159265f;
            s_.camera_pan = .48f;
        }
        if (menu == m_body_mods || menu == m_main) { s_.undo = s_.record; s_.morph_undo = s_.record.morphs; } // the undo point
        push(kOptions[o].sub);
        if (kOptions[o].sub == m_characters) { // ==== full characters ==== (HOST) the grid opens on the character worn (None when none)
            const auto worn = parse_full_character(s_.record.character);
            auto& row = menus_[m_characters];
            row.current = row.window = 0;
            for (std::size_t i = 0; i < s_.fe.characters.size(); ++i)
                if (worn && s_.fe.characters[i] == *worn) row.current = static_cast<int>(i);
            set_screen_state(m_characters);
        }
        // ==== take a top / pants off ==== (HOST) these lists open on the item that is worn, not on the remove entry before it (whose
        // preview would take it off at once)
        if (kOptions[o].sub == m_part_thumbs && parts_.size() > 1 && parts_[0] == kRemove)
            for (const int worn_slot : {static_cast<int>(outer_torso), static_cast<int>(pants)})
                if (filter_slot(part_filter_, worn_slot) && parts_[1] == s_.record.installed[static_cast<std::size_t>(worn_slot)]) menus_[m_part_thumbs].current = 1;
        return;
    }
    // A on a value / morph menu accepts it (the end of OnMenuSelect): back to the menu above
    switch (menu) {
    case m_style: s_.record.gestures = gesture_slots_; changed(false); back(); return;
    case m_skin: case m_body_shape: case m_hair: case m_facial_hair: case m_presets: pop_to(m_body_mods); return;
    case m_eyes: case m_brow: case m_nose: case m_jaw: case m_mouth: case m_chin: pop_to(m_face_mod); return;
    case m_griptape: pop(); return; // ==== griptape ====
    case m_wear_styles: // ==== multi-select ==== (HOST) Edit Clothing opened from a ring / necklace list goes back to it
        if (current_part_ >= 0 && multi_slot(s_.parts.parts[static_cast<std::size_t>(current_part_)].slot) && stack_.size() >= 2 && stack_[stack_.size() - 2] == m_part_thumbs) {
            pop();
            // pop stands the skater up; the list's own camera and body (the ring list raises the hand) are given back
            const int sl = s_.parts.parts[static_cast<std::size_t>(current_part_)].slot;
            const int want = sl == accessory ? f_accessories : sl == equipment ? f_props : sl == wrist_item ? f_wrist : f_jewellery;
            for (const auto& option : kOptions)
                if (option.filter == want && option.sub == m_part_thumbs) { s_.camera_key = option.camera_key; s_.body_key = option.body_key; }
        } else pop_to(m_slappys);
        return;
    default: return;
    }
}
// ==== tattoos ==== (HOST, user 2026-12-03: "allow multi tattoo, like I can with cosmetics") the tattoo list toggles, as the rings' does: A on
// a tattoo not worn at the location picked adds it there (the zone's own tattoo, if any, joins the others first: the new one takes the
// zone's slot, the one SKATER.P holds and the adjust screen moves live) and opens its adjust screen; A on one worn there takes it off; the
// remove entry takes off every tattoo at the location. A zone whose own tattoo went takes the last of its others back into the slot.
namespace {
std::string tattoo_path(const PartDb& db, int p, const std::string* local) {
    if (local) return *local;
    return p >= 0 ? db.text(db.parts[static_cast<std::size_t>(p)], material_variant_name) : std::string();
}
} // namespace
bool CreateSkaterScreen::tattoo_worn(int p) const {
    const auto path = tattoo_path(s_.parts, p, local_tattoo(p));
    if (path.empty()) return false;
    const auto& r = s_.record;
    const int zone = s_.fe.tattoo_lower ? 2 : 1, loc = s_.fe.tattoo_location;
    if (const auto* own = r.stamp(zone == 1 ? 3 : 4); own && own->path == path && r.locations[static_cast<std::size_t>(zone)] == loc) return true;
    return std::any_of(r.tattoos.begin(), r.tattoos.end(), [&](const Record::Tattoo& t) { return t.zone == zone && t.location == loc && t.path == path; });
}
void CreateSkaterScreen::select_tattoo(int index) {
    const int p = index >= 0 && static_cast<std::size_t>(index) < stamps_.size() ? stamps_[static_cast<std::size_t>(index)] : -1;
    auto& r = s_.record;
    const bool lower = s_.fe.tattoo_lower != 0;
    const int zone = lower ? 2 : 1, key = lower ? 4 : 3, loc = s_.fe.tattoo_location;
    const auto z = static_cast<std::size_t>(zone);
    const auto promote = [&] { // the zone's slot from the last of its other tattoos (the save holds one per zone)
        if (r.stamp(key)) return;
        r.locations[z] = -1;
        for (auto it = r.tattoos.end(); it != r.tattoos.begin();) {
            --it;
            if (it->zone != zone) continue;
            r.set_stamp(key, it->path, it->material);
            r.locations[z] = it->location;
            r.placements[z] = it->placement;
            r.tattoos.erase(it);
            return;
        }
    };
    const auto* own = r.stamp(key);
    const bool own_here = own && r.locations[z] == loc;
    const auto refresh = [&] { changed(); set_screen_state(top()); };
    if (p == kRemove) { // every tattoo at the location
        if (own_here) { r.remove_stamp(key); r.locations[z] = -1; }
        std::erase_if(r.tattoos, [&](const Record::Tattoo& t) { return t.zone == zone && t.location == loc; });
        promote();
        refresh();
        return;
    }
    const auto* local = local_tattoo(p);
    const auto path = tattoo_path(s_.parts, p, local);
    if (path.empty()) return;
    if (local && !load_local_cas_graphic(*local, 32, 32)) {
        show_popup(Popup{"ID_COMMON_WARNING_TITLE", "#Could not open this picture", {"ID_COMMON_OK"}, {}});
        return;
    }
    if (own_here && own->path == path) { r.remove_stamp(key); r.locations[z] = -1; promote(); refresh(); return; } // worn here: off
    if (const auto at = std::find_if(r.tattoos.begin(), r.tattoos.end(), [&](const Record::Tattoo& t) { return t.zone == zone && t.location == loc && t.path == path; });
        at != r.tattoos.end()) { r.tattoos.erase(at); refresh(); return; }
    if (own && r.locations[z] >= 0) r.tattoos.push_back({zone, r.locations[z], r.placements[z], own->path, own->material}); // joins the others
    r.set_stamp(key, path, local ? hex16(kCacInvalidPart) : s_.parts.parts[static_cast<std::size_t>(p)].material);
    r.locations[z] = loc;
    changed();
    default_placement(zone);
    push(lower ? m_tattoo_lower_adjust : m_tattoo_upper_adjust); // codes 10 / 9
}
void CreateSkaterScreen::adjust_tattoo(int index) {
    const int p = index >= 0 && static_cast<std::size_t>(index) < stamps_.size() ? stamps_[static_cast<std::size_t>(index)] : -1;
    if (p == kRemove || !tattoo_worn(p)) return;
    auto& r = s_.record;
    const bool lower = s_.fe.tattoo_lower != 0;
    const int zone = lower ? 2 : 1, key = lower ? 4 : 3, loc = s_.fe.tattoo_location;
    const auto z = static_cast<std::size_t>(zone);
    const auto path = tattoo_path(s_.parts, p, local_tattoo(p));
    const auto* own = r.stamp(key);
    if (!own || own->path != path || r.locations[z] != loc) { // one of the others: it takes the zone's slot (the one the adjust screen moves)
        const auto at = std::find_if(r.tattoos.begin(), r.tattoos.end(), [&](const Record::Tattoo& t) { return t.zone == zone && t.location == loc && t.path == path; });
        if (at == r.tattoos.end()) return;
        const Record::Tattoo picked = *at;
        r.tattoos.erase(at);
        if (own && r.locations[z] >= 0) r.tattoos.push_back({zone, r.locations[z], r.placements[z], own->path, own->material});
        r.set_stamp(key, picked.path, picked.material);
        r.locations[z] = picked.location;
        r.placements[z] = picked.placement;
        changed();
    }
    push(lower ? m_tattoo_lower_adjust : m_tattoo_upper_adjust);
}
// ==== griptape ==== (HOST, user 2026-12-07: "i just want the same stuff from the clothing graphics dropper including drop in pngs") Add
// Graphic goes through the clothes' own lists (Brand Graphics, Team Graphics, Custom Logos) to an Adjust Graphic screen
bool CreateSkaterScreen::for_griptape() const { return std::find(stack_.begin(), stack_.end(), m_griptape) != stack_.end(); }
void CreateSkaterScreen::place_grip_graphic(const GripGraphic& g) {
    auto& kept = s_.record.colours[grip_graphic_slot];
    if (auto text = grip_graphic_text(g); text != kept) { kept = std::move(text); changed(); }
}
void CreateSkaterScreen::adjust_grip_graphic(float turn, float size, float along, float across) {
    const bool moving = turn != 0.f || size != 0.f || along != 0.f || across != 0.f;
    if (!moving && grip_ticks_ == 0) return;
    if (!grip_edit_) grip_edit_ = parse_grip_graphic(s_.record.colours[grip_graphic_slot]);
    if (!grip_edit_) return;
    // ==== moving grip ==== a GIF / video stays still while it moves (each step would otherwise rebuild the board and start its player
    // again: the user's fps drop) and plays again kGripStillTicks after the sticks let go (analog)
    if (moving && is_local_cas_video(grip_edit_->local_png)) { s_.fe.grip_still = true; grip_still_ticks_ = kGripStillTicks; }
    auto& p = grip_edit_->placement;
    // (Unlimited, the Custom Logos list's Y, frees a custom logo here as it does on clothes: adjust_stamp)
    p = checked_grip_placement({p[0] + turn, p[1] * std::exp(size), p[2] + along, p[3] + across},
                               !grip_edit_->local_png.empty() && s_.fe.unlimited_logo_scaling);
    if (moving && ++grip_ticks_ < kGripAdjustTicks) return;
    if (s_.swapping()) return; // (the first picture's board is still being built)
    grip_ticks_ = 0;
    place_grip_graphic(*grip_edit_);
    if (!moving) grip_edit_.reset();
}
void CreateSkaterScreen::leave_griptape() {
    s_.camera_key = kStanding;
    s_.rotation = grip_rotation_;
    s_.camera_pan = 0.f;
}
void CreateSkaterScreen::select_thumbnail(int index) { // CAC_OnThumbnailSelect 0x825FD9F0
    if (top() == m_tattoo_thumbs) { select_tattoo(index); return; } // ==== tattoos ==== (HOST) several at once
    if (top() == m_characters) { // ==== full characters ==== (HOST) A wears the character (None: the record's own look again), then back
        const auto& list = s_.fe.characters;
        if (index < 0 || static_cast<std::size_t>(index) >= list.size()) return;
        const auto id = list[static_cast<std::size_t>(index)];
        if (id && !full_character(id)) { // listed only because it is worn
            show_popup(Popup{"#Characters", "#This character's pack is not installed", {"ID_COMMON_OK"}, {}});
            return;
        }
        const std::string next = id ? hex16_id(id) : std::string();
        if (next != s_.record.character) {
            s_.record.character = next;
            s_.preview = -1;
            changed();
        }
        menus_[m_characters].current = index;
        pop_to(m_body_mods);
        return;
    }
    if (stamp_menu(top())) { // a stamp: ApplyStamp (the character reloads), then the op-completion handler sub_825FAAF0
        const int menu = top();
        const int p = menu != m_custom_logos && index >= 0 && static_cast<std::size_t>(index) < stamps_.size()
            ? stamps_[static_cast<std::size_t>(index)] : -1;
        const auto* local = menu == m_custom_logos ? local_graphic_at(index) : nullptr;
        auto& r = s_.record;
        // (the tattoo list, with its remove placeholder that took the zone's one tattoo off and went back to Body Mods: select_tattoo)
        if (p < 0 && !local) return;
        if (for_griptape()) { // ==== griptape ====
            GripGraphic g;
            if (local) {
                // (a moving picture goes on too, user 2026-12-10: "on all custom": the grip is painted into the deck's map, so it shows the
                // picture's first frame)
                if (!load_local_cas_graphic(*local, 32, 32)) {
                    show_popup(Popup{"ID_COMMON_WARNING_TITLE", "#Could not open this graphic", {"ID_COMMON_OK"}, {}});
                    return;
                }
                g.local_png = *local;
            } else g.material = hex64(s_.parts.parts[static_cast<std::size_t>(p)].material);
            if (const auto had = parse_grip_graphic(r.colours[grip_graphic_slot])) g.placement = had->placement; // (as a deck's or a hat's stays)
            place_grip_graphic(g);
            grip_edit_.reset();
            grip_ticks_ = 0;
            push(m_grip_adjust);
            return;
        }
        const int slot = current_part_ >= 0 ? s_.parts.parts[static_cast<std::size_t>(current_part_)].slot : -1;
        const int key = stamp_key_of_slot(slot);
        if (key < 0) return;
        if (local) {
            if (!load_local_cas_graphic(*local, 32, 32)) {
                show_popup(Popup{"ID_COMMON_WARNING_TITLE", "#Could not open this graphic", {"ID_COMMON_OK"}, {}});
                return;
            }
            r.set_stamp(key, *local, hex16(kCacInvalidPart));
        } else {
            const auto& stamp = s_.parts.parts[static_cast<std::size_t>(p)];
            r.set_stamp(key, s_.parts.text(stamp, material_variant_name), stamp.material);
        }
        changed();
        if (slot == skate_board) push(m_board_adjust); // code 11
        else if (slot == hat) push(m_hat_adjust);           // code 12
        else if (slot == outer_torso) push(m_shirt_adjust); // code 8
        return;
    }
    if (top() != m_part_thumbs) return;
    const int p = index >= 0 && static_cast<std::size_t>(index) < parts_.size() ? parts_[static_cast<std::size_t>(index)] : -1;
    if (picking_undershirt()) { choose_undershirt(p); return; } // ==== undershirt ==== (HOST) the T-shirt goes under the top, not on it
    if (multi_list()) { // ==== multi-select ==== (HOST) an item turns on or off, the list stays
        if (p == kRemove) remove_listed();
        else if (p >= 0) toggle_worn(p);
        return;
    }
    if (p == kRemove) {
        for (int slot = 0; slot < slot_count; ++slot) if (filter_slot(part_filter_, slot)) remove(slot, false);
        pop_to(m_slappys);
        return;
    }
    if (p < 0) return;
    const auto& part = s_.parts.parts[static_cast<std::size_t>(p)];
    wear(p);
    current_part_ = p;
    // a colourizable, logoable or multi-style part opens Edit Clothing; anything else returns to Merchandise
    // ==== every item recolourable ==== (HOST) so does every item tinted whole (its colour rows)
    if (part.flag(is_colourizable) || whole_tint_part(part) || part.flag(is_logoable) || wear_alternates(p).size() > 1 || wants_undershirt(part)) { push(m_wear_styles); return; }
    queue_state(53);
    pop_to(m_slappys);
}
int CreateSkaterScreen::adjust_zone(int menu) const {
    return menu == m_shirt_adjust ? 0 : menu == m_tattoo_upper_adjust ? 1 : menu == m_tattoo_lower_adjust ? 2 : menu == m_board_adjust ? 3 : menu == m_hat_adjust ? 4 : -1;
}
void CreateSkaterScreen::begin_tattoo(bool lower, int option) { // sub_825FE0E0 (upper) / sub_825FE280 (lower)
    auto& r = s_.record;
    const int zone = lower ? 2 : 1;
    s_.fe.tattoo_lower = lower ? 1 : 0;
    s_.fe.stamp_zone = zone; // tattooupper 0x48A4C0A51F96FF17 / tattoolower 0xB1FDC7DC52BFA174
    current_part_ = r.installed[static_cast<std::size_t>(lower ? leg : r.topless ? outer_torso : arm)];
    // retail set the zone's location here and cleared its placement (the one tattoo moved). ==== tattoos ==== (HOST) the location is
    // only remembered: the tattoos already worn stay where they are, a tattoo picked in the list goes to this location (select_tattoo)
    s_.fe.tattoo_location = lower ? (option == 31 ? 0 : 1) : option - 27;
    show_location(zone, s_.fe.tattoo_location);
    if (lower ? !s_.fe.pants_swapped : !s_.fe.shirt_hidden) { if (lower) toggle_pants(); else toggle_shirt(); }
    push(m_tattoo_categories);
}
void CreateSkaterScreen::show_location(int zone) { show_location(zone, s_.record.locations[static_cast<std::size_t>(zone)]); }
void CreateSkaterScreen::show_location(int zone, int loc) { // body (sub_82539688 + turntable reset) and camera for a location of the zone
    if (zone < 0 || zone > 4 || loc < 0 || loc > 3 || !kStampCamera[zone][loc]) return;
    s_.body_key = kStampBody[zone][loc];
    s_.camera_key = kStampCamera[zone][loc];
    s_.rotation = 0.f;
}
void CreateSkaterScreen::set_placement(int zone, const std::array<float, 4>& placement) { // sub_82536FA0 (+ cMsgPresCASGraphicAdjust)
    s_.record.placements[static_cast<std::size_t>(zone)] = placement;
    changed(false); // live: the set draws the zone's i_customGraphic from the record each frame (no rebuild), as TU3 does
}
void CreateSkaterScreen::default_placement(int zone) {
    const int loc = s_.record.locations[static_cast<std::size_t>(zone)];
    const int region = loc >= 0 && loc < 4 ? kStampRegion[zone][loc] : -1;
    if (region >= 0) set_placement(zone, kStampDefault[region][s_.record.male ? 0 : 1]);
}
void CreateSkaterScreen::adjust_stamp(int zone, int axis, float delta) { // sub_82536C40 -> 0x82C2E698
    auto& r = s_.record;
    const int loc = r.locations[static_cast<std::size_t>(zone)];
    const int region = loc >= 0 && loc < 4 ? kStampRegion[zone][loc] : -1;
    if (region < 0) return;
    // the stamped body part supplies the allowed rectangle; an upper tattoo moves only on the arms or with the torso bare
    if (zone == 1 && !(r.topless || loc >= 2)) return;
    const int target = r.installed[static_cast<std::size_t>(zone == 0 ? outer_torso : zone == 1 ? (r.topless ? outer_torso : arm) : zone == 2 ? leg : zone == 3 ? skate_board : hat)];
    if (target < 0) return;
    static constexpr int kZoneKey[5] = {1, 3, 4, 2, 0};
    const auto* stamp = r.stamp(kZoneKey[zone]);
    const bool custom = stamp && is_local_cas_graphic(stamp->path);
    // ==== tattoos ==== (HOST, user 2026-12-03: "remove the scale limit too that skate 3 has") a tattoo scales and moves freely: no
    // smallest size, no largest (the region's rectangle it had to fit in), as a custom logo does with unlimited scaling
    if (zone == 1 || zone == 2 || (custom && s_.fe.unlimited_logo_scaling)) {
        auto p = r.placements[static_cast<std::size_t>(zone)];
        if (axis == 1) p[1] *= std::exp(delta * .16f); // inverse scale, so equal stick time changes size by equal ratios
        else p[static_cast<std::size_t>(axis)] += delta;
        const float translation_factor = std::max(4.f, 8.f * (std::abs(p[2]) + std::abs(p[3])));
        if (p[1] >= std::numeric_limits<float>::min() && p[1] <= std::numeric_limits<float>::max() / translation_factor)
            set_placement(zone, p);
        return;
    }
    const int q = region <= 3 ? 0 : region <= 5 ? 1 : region <= 8 ? 2 : 3; // StampUVConstraintQ1..Q4
    const auto& uv = s_.parts.parts[static_cast<std::size_t>(target)].stamp[static_cast<std::size_t>(1 + q)];
    static constexpr std::array<float, 4> kQuadrant[4] = {{.5f, 0.f, 0.f, .5f}, {.5f, 0.f, .5f, 1.f}, {1.f, .5f, 0.f, .5f}, {1.f, .5f, .5f, 1.f}};
    const bool unset = uv[0] == 0.f && uv[1] == 0.f && uv[2] == 0.f && uv[3] == 0.f;
    const std::array<float, 4> rect = unset ? kQuadrant[q] : std::array<float, 4>{1.f - uv[1], 1.f - uv[0], uv[2], uv[3]}; // (f2, f3, f4, f5)
    // the stamp's StampBorderConstraint (its Misc part, by MaterialVariantName); default (1, 0, 0, 1)
    std::array<float, 4> border{1.f, 0.f, 0.f, 1.f};
    if (const auto* st = stamp)
        for (const int i : s_.parts.by_slot[misc])
            if (s_.parts.text(s_.parts.parts[static_cast<std::size_t>(i)], material_variant_name) == st->path) {
                const auto& b = s_.parts.parts[static_cast<std::size_t>(i)].stamp[0];
                if (b[0] != 0.f || b[1] != 0.f || b[2] != 0.f || b[3] != 0.f) border = b;
                break;
            }
    // ==== board graphics ==== (HOST, user 2026-12-12: "scale ranges on board graphics the boundaries limit movement too much") on the deck
    // only the middle quarter of the graphic (its border box shrunk to a quarter about its centre) has to stay inside the deck's area: it
    // hangs off an edge by up to 3/8 of its size and grows to four times the size that fitted. It can also be made smaller (kBoardSmallest).
    const bool board = zone == 3;
    if (board) {
        const float cu = (border[2] + border[3]) * .5f, cv = (border[0] + border[1]) * .5f;
        border = {cv + (border[0] - cv) * .25f, cv + (border[1] - cv) * .25f, cu + (border[2] - cu) * .25f, cu + (border[3] - cu) * .25f};
    }
    const float smallest = board ? 40.f : 15.f; // (the placement's scale is inverse: larger is smaller)
    const float v_gain = cas_stamp_v_gain(custom);
    // Map chart UV to stamp UV using the same vertical gain as the material.
    // the fit test 0x82C2EBD8 takes the border corners back into the chart: x in [f4, f5], y in [f3, f2]
    const auto corners = [&](const std::array<float, 4>& p, std::array<float, 4>& x, std::array<float, 4>& y) {
        const float c = std::cos(p[0]), n = std::sin(p[0]);
        const float us[4] = {border[3], border[2], border[2], border[3]}, vs[4] = {border[0], border[0], border[1], border[1]};
        for (int k = 0; k < 4; ++k) {
            const float a = (us[k] - .5f) / p[1], b = (vs[k] - .5f) / (v_gain * p[1]);
            x[static_cast<std::size_t>(k)] = (c * a + n * b) - p[2] + .5f;
            y[static_cast<std::size_t>(k)] = (-n * a + c * b) - p[3] + .5f;
        }
    };
    const auto fits = [&](const std::array<float, 4>& p) {
        std::array<float, 4> x{}, y{};
        corners(p, x, y);
        for (int k = 0; k < 4; ++k) if (x[static_cast<std::size_t>(k)] < rect[2] || x[static_cast<std::size_t>(k)] > rect[3] || y[static_cast<std::size_t>(k)] < rect[1] || y[static_cast<std::size_t>(k)] > rect[0]) return false;
        return true;
    };
    auto p = r.placements[static_cast<std::size_t>(zone)];
    if (axis >= 0 && axis <= 3) p[static_cast<std::size_t>(axis)] += delta;
    if (custom) p[1] = std::clamp(p[1], .001f, smallest);
    else if (axis == 1 && p[1] > smallest) p[1] = smallest;
    if (board && p[1] < .05f) p[1] = .05f; // (the shrunk box no longer bounds the size from above)
    if (!fits(p)) { // push the translation back inside by the overshoot + 0.001 (X, then Y), then grow Scale x1.001 until it fits
        std::array<float, 4> x{}, y{};
        corners(p, x, y);
        const auto [x0, x1] = std::minmax_element(x.begin(), x.end());
        if (*x0 < rect[2] && *x1 <= rect[3]) p[2] -= rect[2] - *x0 + .001f; // (I: the sign bookkeeping of 0x82C2E698)
        else if (*x1 > rect[3] && *x0 >= rect[2]) p[2] += *x1 - rect[3] + .001f;
        corners(p, x, y);
        const auto [y0, y1] = std::minmax_element(y.begin(), y.end());
        if (*y0 < rect[1] && *y1 <= rect[0]) p[3] -= rect[1] - *y0 + .001f;
        else if (*y1 > rect[0] && *y0 >= rect[1]) p[3] += *y1 - rect[0] + .001f;
        for (int n = 0; n < 20000 && !fits(p); ++n) p[1] *= 1.001f;
    }
    set_placement(zone, p);
}
void CreateSkaterScreen::toggle_shirt() { // sub_825FB718: take the shirt off for an upper tattoo, or put it (and its graphic) back
    auto& r = s_.record;
    auto& fe = s_.fe;
    if (fe.shirt_hidden) { // code 15 / 16: the saved shirt, its location, placement and graphic
        fe.shirt_hidden = false;
        if (fe.saved_torso >= 0) { r.installed[outer_torso] = fe.saved_torso; r.topless = false; }
        if (fe.saved_shirt_stamp) {
            r.locations[0] = fe.saved_shirt_location;
            r.placements[0] = fe.saved_shirt_placement;
            r.set_stamp(1, fe.saved_shirt_stamp->path, fe.saved_shirt_stamp->material);
            fe.saved_shirt_stamp.reset();
        }
        changed();
        return;
    }
    if (r.topless) return;
    fe.shirt_hidden = true;
    fe.saved_torso = r.installed[outer_torso];
    if (const auto* s = r.stamp(1)) {
        fe.saved_shirt_stamp = *s;
        fe.saved_shirt_location = r.locations[0];
        fe.saved_shirt_placement = r.placements[0];
    }
    remove(outer_torso, false); // RemovePart(23): isTopless
}
void CreateSkaterScreen::toggle_pants() { // sub_825FB8C8: the white retro shorts for a lower tattoo, or the saved pants back
    auto& r = s_.record;
    auto& fe = s_.fe;
    if (fe.pants_swapped) {
        fe.pants_swapped = false;
        if (fe.saved_pants >= 0) r.installed[pants] = fe.saved_pants;
        changed();
        return;
    }
    fe.pants_swapped = true;
    fe.saved_pants = r.installed[pants];
    // the "Male / Female Tattoo Pants" filters (IsTattooViewingChoice) match no shipped part, so TU3 takes its fallback ids
    if (const int shorts = bare_pants_part(); shorts >= 0) wear(shorts);
}
void CreateSkaterScreen::back() { // 0x825FC768
    if (stack_.size() <= 1) finish();
    else pop();
}
void CreateSkaterScreen::finish() { // Finish 0x82603290: ID_CAC_EXIT_CAC_CONFIRMATION, then save and leave
    show_popup(Popup{"ID_COMMON_WARNING_TITLE", "ID_CAC_EXIT_CAC_CONFIRMATION", {"ID_COMMON_YES", "ID_COMMON_NO"}, [this](int choice) {
        if (choice == 0) finish_now();
    }});
}
void CreateSkaterScreen::finish_now() {
    if (hex_popup && hex_popup->is_open()) hex_popup->close();
    if (popup_screen && popup_screen->is_open()) popup_screen->close();
    popup.reset();
    commit_hsv();
    save_icon::set_central(true); // FrontEndState_CaC::Shutdown 82603358: FrontEndManager+0x1A0 = 1, the save icon is centred
    s_.save_record();
    s_.preview = -1;
    s_.active = false;
    if (finished) finished();
    close();
}
void CreateSkaterScreen::popup_choice(int option) {
    if (!popup) return;
    auto chosen = std::move(popup->chosen);
    popup.reset();
    if (chosen) chosen(option);
    flush_states();
}
void CreateSkaterScreen::show_popup(Popup p) { // StateManagerFrontEndBase::OpenPopup
    popup = std::move(p);
    events.push_back("CreateSkater: popup " + popup->text);
    if (!popup_screen) return; // no popup movie: A answers the first option, B cancels (on_input)
    popup_screen->description = popup->text;
    popup_screen->options = popup->options;
    popup_screen->chosen = [this](int option) { popup_choice(option < 0 ? 1 : option); };
    popup_screen->open();
}

bool CreateSkaterScreen::on_input(FeInput in) { // ReceiveInput 0x825FC7E8
    if (s_.swapping()) return false; // FE+6144: a swap is pending, every key is taken
    if (hex_popup && hex_popup->is_open()) { if (hex_popup->input(in)) hex_popup->close(); return false; } // ==== hex colours ==== A / B
    if (in == FeInput::back) commit_hsv();
    if (popup) {
        if (popup_screen && popup_screen->is_open()) { if (popup_screen->input(in)) popup_screen->close(); }
        else if (in == FeInput::select) popup_choice(0);
        else if (in == FeInput::back) popup_choice(1);
        return false;
    }
    const int menu = top();
    if (menu == m_custom_logos) {
        if (in == FeInput::option) { delete_highlighted_logo(); return false; }
        if (in == FeInput::legend) { toggle_logo_scaling(); set_screen_state(menu); return false; }
    }
    if (menu == m_tattoo_thumbs && in == FeInput::option) { adjust_tattoo(menus_[static_cast<std::size_t>(menu)].current); return false; } // ==== tattoos ====
    if (menu == m_grip_adjust && (in == FeInput::select || in == FeInput::back || in == FeInput::legend)) { // ==== griptape ==== A keeps it, B Change Graphic, Y Reset
        auto g = grip_edit_ ? grip_edit_ : parse_grip_graphic(s_.record.colours[grip_graphic_slot]);
        grip_edit_.reset();
        grip_ticks_ = 0;
        if (g && in == FeInput::legend) g->placement = GripGraphic::start;
        const bool held = std::exchange(s_.fe.grip_still, false); // ==== moving grip ==== plays again at once
        grip_still_ticks_ = 0;
        if (g) place_grip_graphic(*g);
        if (held) changed();
        if (in == FeInput::select) pop_to(m_griptape);
        else if (in == FeInput::back) back();
        return false;
    }
    if (const int zone = adjust_zone(menu); zone >= 0) { // the graphic / tattoo adjust screens (ReceiveInput keys 2, 4, 5)
        if (in == FeInput::select) { // A keeps it: Merchandise, or Body Mods with the shirt / pants back on
            // ==== tattoos ==== (HOST) a tattoo goes back to its list instead, for the next one (the clothes come back on leaving the
            // tattoo screens, pop from Tattoo Categories)
            if ((zone == 1 || zone == 2) && std::find(stack_.begin(), stack_.end(), m_tattoo_thumbs) != stack_.end()) pop_to(m_tattoo_thumbs);
            else if (zone == 1 || zone == 2) {
                pop_to(m_body_mods);
                if (s_.fe.shirt_hidden) toggle_shirt();
                if (s_.fe.pants_swapped) toggle_pants();
            } else pop_to(m_slappys);
            return false;
        }
        if (in == FeInput::legend) { default_placement(zone); return false; } // key 4 (Y, "Reset"): the table default
        if (in == FeInput::option) { if (zone == 1) toggle_shirt(); else if (zone == 2) toggle_pants(); return false; } // key 5 (X)
    }
    if (in == FeInput::legend && menu == m_part_thumbs && !picking_undershirt() && open_filter && (list_sources_.count() > 1 || banner_ == 0)) { // ==== foreign cosmetics ==== (HOST) Y: the Filter popup
        open_filter();
        return false;
    }
    if (in == FeInput::option && multi_list()) { // ==== multi-select ==== (HOST) X: Edit Clothing (the slot's colour) for the highlighted item, else a worn one
        int target = current_part_;
        if (target < 0)
            for (int sl = 0; sl < slot_count && target < 0; ++sl)
                if (filter_slot(part_filter_, sl)) { const auto w = s_.record.worn(sl); if (!w.empty()) target = w.front(); }
        if (target >= 0) { current_part_ = target; push(m_wear_styles); }
        return false;
    }
    if (in == FeInput::back) {
        if (kMenus[menu].b_type >= 1) back(); // B only where the menu shows a B button
        return false;
    }
    if (in == FeInput::left || in == FeInput::right) {
        const int o = option_at(menu, menus_[static_cast<std::size_t>(menu)].current);
        if (kMenus[menu].layout == 2 || kMenus[menu].layout == 3) {
            const auto type = o >= 0 ? std::string_view(kOptions[o].type) : std::string_view();
            if (type != "morph") { step_value(o, in == FeInput::right ? 1 : -1); return false; }
            // morph rows: ReceiveInput leaves them to the movie; OnUpdate moves the value while the stick is held (analog)
        }
    }
    update_input(key_of(in));
    return false;
}
void CreateSkaterScreen::analog(float left_x, float dpad_x, float left_trigger, float right_trigger, float left_y, float right_x,
                                float right_y, float shoulders) { // OnUpdate 0x825FBAE8, once per 60 Hz FE tick (dT 16, no time scaling)
    if (!ready() || popup || (hex_popup && hex_popup->is_open())) { drag_row_ = -1; pointer_was_down_ = pointer_down_; return; }
    // sub_82536818(0, +-trigger) -> handler 0x8253B618: turn += body rate * value, the rate being the cac_body field read by
    // SetBodyState 0x82532800 (0.1 rad for every body). (HOST, user 2026-12-09: "in edit skater pretty much all the time you can
    // rotate the player, sometimes in ours you cant") The turn comes first: before 2026-12-09 it came after the returns below, so
    // the skater did not turn on a Colour slider row, while the mouse held a slider, or while a part was being rebuilt (every
    // highlight in an item list rebuilds the skater).
    const auto* body = s_.attrib.by_key("cac_body", s_.body_key);
    const float rate = body ? field_float(s_.attrib, *body, "Hash_165367CDE7FF6727", .1f) : .1f;
    if (left_trigger >= .02f) s_.rotation += left_trigger * rate;
    if (right_trigger >= .02f) s_.rotation -= right_trigger * rate;
    // ==== moving grip ==== the cooldown after the sticks let a moving grip picture go (adjust_grip_graphic sets it again while they
    // move it, after this); also counted down off the Adjust screen, so leaving it any way lets the picture play
    if (s_.fe.grip_still && --grip_still_ticks_ <= 0) {
        s_.fe.grip_still = false;
        grip_still_ticks_ = 0;
        changed();
    }
    if (mouse_sliders()) return; // ==== hex colours ==== (HOST) the mouse on a Colour slider's bar
    if (colour_sliders(left_x, dpad_x)) return; // ==== hex colours ==== (HOST) the Colour sliders
    if (s_.swapping()) return;
    const int menu = top();
    if (menu == m_grip_adjust) { // ==== griptape ==== the same sticks; the board stands on its tail: up on the screen is along it
        const auto held = [](float v) { return std::abs(v) > .01f ? v : 0.f; };
        adjust_grip_graphic(held(shoulders) * -.02f, held(left_y) * .025f, held(right_y) * -.035f, held(right_x) * -.02f);
        return;
    }
    if (const int zone = adjust_zone(menu); zone >= 0) { // the adjust screens, per frame without dT: LB - RB rotate, L-stick Y
        if (std::abs(shoulders) > .01f) adjust_stamp(zone, 0, shoulders * .01f);   // scale, R-stick translate (sub_82536C40)
        if (std::abs(left_y) > .01f) adjust_stamp(zone, 1, left_y * -.1f);
        if (std::abs(right_x) > .01f) adjust_stamp(zone, 2, right_x * -.005f);
        if (std::abs(right_y) > .01f) adjust_stamp(zone, 3, right_y * .005f);
        return;
    }
    if (kMenus[menu].layout != 3) return;
    const int o = option_at(menu, menus_[static_cast<std::size_t>(menu)].current);
    if (o < 0 || std::string_view(kOptions[o].type) != "morph") return;
    const auto* settings = s_.attrib.find("cac_fe_morph_settings", "default");
    const float threshold = settings ? field_float(s_.attrib, *settings, "Hash_2A501F561E088458", .1f) : .1f;
    const float step = settings ? field_float(s_.attrib, *settings, "Hash_2D4497B70742FD97", .01f) : .01f;
    const int dir = (left_x > threshold || dpad_x > threshold) ? 1 : (left_x < -threshold || dpad_x < -threshold) ? -1 : 0;
    morph_sound_ = dir != 0;
    if (dir == 0) return;
    const auto* m = s_.attrib.by_key("cac_morph_params", kOptions[o].morph_key);
    if (!m) return;
    if (o == 64) { // Body Shape Size (0x825FB5B8): above the middle drives fat, below drives thin
        float v = std::clamp(.5f * morph_value(0) + .5f * (1.f - morph_value(1)), 0.f, 1.f) + static_cast<float>(dir) * step;
        v = std::clamp(v, 0.f, 1.f);
        if (v >= .5f) { apply_morph(1, 0.f); apply_morph(0, std::clamp((v - .5f) * 2.f, 0.f, 1.f)); }
        else { apply_morph(1, std::clamp(-(v * 2.f - 1.f), 0.f, 1.f)); apply_morph(0, 0.f); }
    } else {
        const int zone = std::atoi(s_.attrib.field(*m, kMorphZone).c_str());
        apply_morph(zone, std::clamp(morph_value(zone) + static_cast<float>(dir) * step, 0.f, 1.f));
    }
    queue_state(50);
    flush_states();
}
void CreateSkaterScreen::update(double seconds) {
    RetailScreen::update(seconds);
    if (filter_revision_ != s_.filter_revision) { // ==== foreign cosmetics ==== (HOST) the Y filter changed: an open part list is built again
        filter_revision_ = s_.filter_revision;
        if (is_open() && top() == m_part_thumbs && !s_.swapping()) {
            auto& list = menus_[m_part_thumbs];
            list.current = list.window = 0;
            set_screen_state(m_part_thumbs);
            flush_states();
            events.push_back("cas filter: " + s_.shown.text() + (s_.fe.both_genders ? ", both genders" : ""));
        }
    }
    update_logo_footer();
    hide_blurb(colour_rows_ && kMenus[top()].layout == 3); // ==== hex colours ====
    if (popup_screen && popup_screen->is_open()) popup_screen->update(seconds);
    if (hex_popup && hex_popup->is_open()) hex_popup->update(seconds); // ==== hex colours ====
    if (typed_hex_ && !(hex_popup && hex_popup->is_open()) && !s_.swapping()) { // the accepted code, once the popup has gone
        auto text = typed_hex_->second;
        const int slot = typed_hex_->first;
        typed_hex_.reset();
        text.erase(std::remove(text.begin(), text.end(), '#'), text.end());
        if (text.size() == 3) text = std::string{text[0], text[0], text[1], text[1], text[2], text[2]}; // #RGB
        if (const auto rgb = hex_colour("#" + text); rgb && slot >= 0) {
            const auto name = hex_colour_name(*rgb);
            hsv_dirty_ = false;
            hsv_slot_ = -1; // the sliders follow the typed colour
            if (s_.record.colours[static_cast<std::size_t>(slot)] != name) {
                if (slot == 1) s_.keep_face_colours(); // ==== face hair ==== (user 2026-12-10)
                s_.set_colour(slot, name);
                changed();
            }
            set_screen_state(top()); // every row again: the sliders, the code (UpdateItemValue redraws only the highlighted one)
            flush_states();
        } else events.push_back("CreateSkater: \"" + text + "\" is not a colour code (RRGGBB)");
    }
    if (hsv_dirty_ && !s_.swapping()) { // left a slider row while moving: the colour still goes in
        const int menu = top();
        const int o = kMenus[menu].layout == 3 ? option_at(menu, menus_[static_cast<std::size_t>(menu)].current) : -1;
        if (o < 116 || o > 118) commit_hsv();
    }
    if (refresh_local_graphics_ && !popup && !s_.swapping()) {
        refresh_local_graphics_ = false;
        if (top() == m_custom_logos) { set_screen_state(m_custom_logos); flush_states(); }
        else if ((top() == m_tattoo_categories || top() == m_tattoo_thumbs) && !imported_tattoo_.empty()) {
            // ==== tattoos ==== (HOST) the picture dropped: the Custom Tattoos list, on it (A puts it on)
            if (s_.fe.search_menu == m_tattoo_thumbs) end_search();
            s_.fe.tattoo_category = kCustomTattoos;
            if (top() == m_tattoo_thumbs) set_screen_state(m_tattoo_thumbs);
            else push(m_tattoo_thumbs);
            auto& list = menus_[m_tattoo_thumbs];
            for (std::size_t i = 0; i < stamps_.size(); ++i)
                if (const auto* local = local_tattoo(stamps_[i]); local && *local == imported_tattoo_) {
                    list.current = static_cast<int>(i);
                    list.window = std::clamp(list.window, 0, list.current);
                }
            set_screen_state(m_tattoo_thumbs);
            flush_states();
        } else if (top() == m_tattoo_thumbs && s_.fe.tattoo_category == kCustomTattoos) { set_screen_state(m_tattoo_thumbs); flush_states(); }
    }
    if (imported_logo_count_ && (import_popup_delay_ -= seconds) <= 0.0 && !popup && !s_.swapping()) {
        const bool tattoo = !imported_tattoo_.empty();
        const char* list = tattoo ? "Custom Tattoos" : "Custom Logos";
        const auto description = imported_logo_count_ == 1
            ? "#Added " + last_imported_logo_ + " to " + list + "."
            : "#Added " + std::to_string(imported_logo_count_) + (tattoo ? " pictures to " : " graphics to ") + list + ".";
        imported_logo_count_ = 0;
        imported_tattoo_.clear();
        show_popup(Popup{tattoo ? "#Custom Tattoos" : "#Custom Logos", description, {"ID_COMMON_OK"}, {}});
    }
    if (preview_pending_ && top() == m_part_thumbs) { // OnUpdate: preview the highlighted part after 500 ms
        preview_timer_ += seconds;
        // the 32nd 60 Hz tick (the dT 16 sum first passes 500, cmpwi 500 at 0x825FBDD8); one shot, and dropped while a swap is
        // pending (CASSimManager::PreviewItem)
        if (preview_timer_ > 31.5 / 60.0) preview_pending_ = false;
        if (preview_timer_ > 31.5 / 60.0 && !s_.swapping()) {
            const int p = current_part_;
            // PreviewPart 0x825FEEA0: nothing to preview when the part is (a wear style of) what is worn
            int worn = -1;
            if (p >= 0) worn = s_.record.installed[static_cast<std::size_t>(s_.parts.parts[static_cast<std::size_t>(p)].slot)];
            const auto alts = wear_alternates(worn);
            int next = p < 0 || p == worn || std::find(alts.begin(), alts.end(), p) != alts.end() ? -1 : p;
            if (p >= 0 && multi_slot(s_.parts.parts[static_cast<std::size_t>(p)].slot)) { // ==== multi-select ==== (HOST) previewed unless worn (built() wears it with the others)
                const auto w = s_.record.worn(s_.parts.parts[static_cast<std::size_t>(p)].slot);
                if (p == toggled_part_) next = -1; // turned on / off a moment ago: the skater already shows the result
                else {
                    toggled_part_ = -1;
                    next = std::find(w.begin(), w.end(), p) != w.end() ? -1 : p;
                }
            }
            if (picking_undershirt()) next = undershirt_preview(p); // ==== undershirt ==== (HOST) the entry shows under the top
            else if (p == kRemove && (filter_slot(part_filter_, outer_torso) || filter_slot(part_filter_, pants))) { // ==== take a top / pants off ==== (HOST)
                const int slot = filter_slot(part_filter_, outer_torso) ? outer_torso : pants; // the remove entry shows the bare torso / the shorts
                const int bare = slot == outer_torso ? bare_torso_part() : bare_pants_part();
                if (bare >= 0 && bare != s_.record.installed[slot]) next = bare;
            }
            if (next != s_.preview) { s_.preview = next; ++s_.revision; }
        }
    }
}

std::optional<AptValue> CreateSkaterScreen::native(std::string_view object, std::string_view method, std::span<const AptValue> args) {
    if (object == "Audio") { if (method == "PlaySound" && !args.empty()) play_sound(args[0].to_string()); return AptValue{}; }
    if (object != "Game") return std::nullopt;
    if (method == "SwatchRenderer_SetColour" && args.size() >= 4) { // swatch_renderer.apt: (ImageIndex, red, green, blue), 0..1
        const auto byte = [&](std::size_t i) { return static_cast<std::uint32_t>(std::clamp(args[i].to_number(), 0.0, 1.0) * 255.0 + .5); };
        const std::uint32_t rgba = byte(1) << 24 | byte(2) << 16 | byte(3) << 8 | 0xFFu;
        if (const auto* t = solid_texture ? solid_texture(rgba) : nullptr) images_[AptScript::number_to_string(args[0].to_number())] = t;
        return AptValue{};
    }
    if (method == "SwatchRenderer_FreeIndex") { if (!args.empty()) images_.erase(AptScript::number_to_string(args[0].to_number())); return AptValue{}; }
    const auto arg = [&](std::size_t i) { return i < args.size() ? static_cast<int>(args[i].to_number()) : 0; };
    const int menu = top();
    auto& rec = menus_[static_cast<std::size_t>(menu)];
    if (method == "CAC_GetTitleText") {
        if (!s_.fe.search.empty() && menu == s_.fe.search_menu) { // ==== menu search ==== the list's title and the words
            const std::string title = menu == m_part_thumbs ? (thumbs_title_ ? thumbs_title_ : "") : kMenus[menu].title;
            const auto shown = title.starts_with("#") ? title.substr(1) : localize ? fe_utf8(localize(title)) : title;
            return AptValue::of("#" + shown + ": " + s_.fe.search);
        }
        if (menu == m_part_thumbs) return AptValue::of(thumbs_title_);
        if (menu == m_wear_styles && current_part_ >= 0 && s_.parts.parts[static_cast<std::size_t>(current_part_)].slot == skate_board) return AptValue::of("ID_CUSTOM_EDITDECK");
        return AptValue::of(kMenus[menu].title);
    }
    if (method == "CAC_GetFilterText" || method == "CAC_GetReceiptBalance") return AptValue::of(method == "CAC_GetFilterText" ? "#" : "");
    if (method == "CAC_GetNumItems") {
        if (menu == m_part_thumbs) return AptValue::of(static_cast<int>(parts_.size()));
        if (menu == m_custom_logos) return AptValue::of(static_cast<int>(std::max<std::size_t>(1, s_.fe.local_graphics.size())));
        if (menu == m_characters) return AptValue::of(static_cast<int>(s_.fe.characters.size())); // ==== full characters ==== (HOST)
        if (stamp_menu(menu)) return AptValue::of(static_cast<int>(stamps_.size())); // 0x825A73D8: the 400-byte stamp list
        if (menu == m_brand_filters) return AptValue::of(static_cast<int>(s_.brands.size()));
        return AptValue::of(static_cast<int>(rec.options.size()));
    }
    if (method == "CAC_GetCurrentMenuIndex") return AptValue::of(rec.current);
    if (method == "CAC_GetCurrentMenuMinWindowIndex") return AptValue::of(rec.window);
    if (method == "CAC_UpdateMenuIndices") { rec.current = arg(0); rec.window = arg(1); return AptValue{}; }
    if (method == "CAC_GetItemText") return AptValue::of(item_text(arg(0)));
    if (method == "CAC_GetDescriptionText") return AptValue::of(description(arg(0)));
    if (method == "CAC_GetItemUnlockHALID") return AptValue::of("#");
    if (method == "CAC_GetInfoPanelType") { // 0x825A74F0
        if (colour_rows_) return AptValue::of("noblurb"); // ==== hex colours ==== (HOST) room for the Colour rows
        // (the tattoo grid's tiles ask for no status icon: only the highlighted entry's info panel is asked, so a worn tattoo has no tick)
        if (banner_ == 1) return AptValue::of("petes");
        if (banner_ == 2) return AptValue::of("blurb");
        if (menu == m_part_thumbs) {
            const int i = arg(0);
            const int p = i >= 0 && static_cast<std::size_t>(i) < parts_.size() ? parts_[static_cast<std::size_t>(i)] : -1;
            return AptValue::of(p == kRemove ? std::string("blurb") : part_status(p));
        }
        return AptValue::of("noblurb");
    }
    if (method == "CAC_GetOptionType") return AptValue::of(option_type(arg(0)));
    if (method == "CAC_IsPartNew") return AptValue::of(false);
    if (method == "CAC_GetThumbnailFileName") return AptValue::of(thumbnail(arg(0)));
    if (method == "CAC_GetSponsorLogoFileName") { // 0x825FFA38: the brand's sponsor logo
        if (menu != m_part_thumbs) return AptValue::of("no_image");
        const int i = arg(0);
        const int p = i >= 0 && static_cast<std::size_t>(i) < parts_.size() ? parts_[static_cast<std::size_t>(i)] : -1;
        if (p < 0) return AptValue::of("no_image");
        auto brand = s_.parts.text(s_.parts.parts[static_cast<std::size_t>(p)], manufacturer_id);
        if (brand.empty()) brand = "no_brand";
        // sub_82604070: the first brand (leaf sponsor, by key) whose name equals the ManufacturerID
        const auto at = std::find_if(s_.brands.begin(), s_.brands.end(), [&](const Collection* c) { return s_.attrib.field(*c, "name") == brand; });
        const auto logo = at != s_.brands.end() ? s_.attrib.field(**at, "Hash_FF4850A86FD9E4C9") : std::string();
        return AptValue::of(logo.empty() ? std::string("no_image") : logo);
    }
    if (method == "CAC_GetIntegerValue") return AptValue::of(integer_value(arg(0)));
    if (method == "CAC_GetStringValue") return AptValue::of(string_value(arg(0)));
    if (method == "CAC_GetColours") { // 0x825A77D8: r, g, b per colour (the swatch)
        std::vector<AptValue> v;
        for (const auto& c : s_.colours_for_zone(colour_slot(option_at(menu, arg(0)))))
            for (int k = 0; k < 3; ++k) v.push_back(AptValue::of(static_cast<double>(c.swatch[static_cast<std::size_t>(k)])));
        return array(std::move(v));
    }
    if (method == "CAC_GetBannerType") return AptValue::of(banner_ == 0 ? "slappys" : banner_ == 1 ? "petes" : "none");
    if (method == "CAC_GetButtonHelpTextA") {
        const int a = kMenus[menu].a_text;
        const int o = option_at(menu, rec.current);
        if (a == 1) return AptValue::of(menu == m_main && (o == 47 || o == 48) ? "#" : "ID_COMMON_SELECT");
        return AptValue::of(a == 2 ? "ID_COMMON_ACCEPT" : "#");
    }
    if (method == "CAC_GetButtonHelpTextB") {
        logo_buttons_stale_ = true; // the movie's UpdateButtonHelp is rebuilding the panel strip (A / B only)
        static constexpr std::array<const char*, 4> k{"#", "ID_CAC_EXIT", "ID_COMMON_BACK", "ID_CAC_CHANGE_GRAPHIC"};
        return AptValue::of(k[static_cast<std::size_t>(std::clamp(kMenus[menu].b_type, 0, 3))]);
    }
    if (method == "OnMenuHilight") { // 0x825FEDB8
        const int i = arg(1);
        rec.current = i;
        if (menu == m_part_thumbs) {
            current_part_ = i >= 0 && static_cast<std::size_t>(i) < parts_.size() ? parts_[static_cast<std::size_t>(i)] : -1;
            preview_pending_ = true;
            preview_timer_ = 0.0;
        } else if (menu == m_style) {
            const int o = option_at(menu, i);
            if (o >= 49 && o <= 52) s_.gesture_request = gesture_slots_[static_cast<std::size_t>(o == 49 ? 0 : o == 50 ? 3 : o == 51 ? 2 : 1)];
        }
        return AptValue{};
    }
    if (method == "OnMenuSelect") { select(arg(1)); return AptValue{}; }
    if (method == "CAC_OnThumbnailSelect") { select_thumbnail(arg(0)); return AptValue{}; }
    if (method == "OnMenuGetItemEnabled") return AptValue::of(true);
    return std::nullopt;
}

} // namespace skate3::assets
