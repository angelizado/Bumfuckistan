// SPDX-License-Identifier: GPL-3.0-only
// ==== Custom Cosmetics (HOST, Community Edition) ==== custom_cosmetics.hpp. research/modding/CUSTOM_COSMETICS.md.
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/io/long_path.hpp"

#include "skate3/assets/skater_model.hpp"
#include "skate3/assets/ropa.hpp"

#include <algorithm>
#include <deque>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <iterator>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <tuple>
#include <variant>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <wincodec.h>
#include <wrl/client.h>
#endif

namespace skate3::assets {
namespace {

// ------------------------------------------------------------------ a small JSON reader (info.json)
struct Json {
    std::variant<std::nullptr_t, bool, double, std::string, std::vector<Json>, std::map<std::string, Json>> v;
    const std::string* str() const { return std::get_if<std::string>(&v); }
    const std::vector<Json>* arr() const { return std::get_if<std::vector<Json>>(&v); }
    const std::map<std::string, Json>* obj() const { return std::get_if<std::map<std::string, Json>>(&v); }
    const Json* at(const std::string& k) const {
        const auto* o = obj();
        if (!o) return nullptr;
        const auto i = o->find(k);
        return i == o->end() ? nullptr : &i->second;
    }
};
class JsonReader {
public:
    explicit JsonReader(std::string_view t) : t_(t) {}
    Json document() {
        if (t_.size() >= 3 && static_cast<unsigned char>(t_[0]) == 0xEF && static_cast<unsigned char>(t_[1]) == 0xBB &&
            static_cast<unsigned char>(t_[2]) == 0xBF) at_ = 3; // UTF-8 BOM
        Json j = value(0);
        space();
        if (at_ != t_.size()) fail("text after the JSON value");
        return j;
    }
private:
    [[noreturn]] void fail(const std::string& why) const {
        std::size_t line = 1;
        for (std::size_t i = 0; i < at_ && i < t_.size(); ++i) line += t_[i] == '\n';
        throw std::runtime_error("info.json line " + std::to_string(line) + ": " + why);
    }
    void space() { while (at_ < t_.size() && (t_[at_] == ' ' || t_[at_] == '\t' || t_[at_] == '\r' || t_[at_] == '\n')) ++at_; }
    bool eat(char c) { space(); if (at_ < t_.size() && t_[at_] == c) { ++at_; return true; } return false; }
    void expect(char c) { if (!eat(c)) fail(std::string("expected '") + c + "'"); }
    Json value(int depth) {
        if (depth > 32) fail("nested too deeply");
        space();
        if (at_ >= t_.size()) fail("unexpected end");
        const char c = t_[at_];
        if (c == '{') {
            ++at_;
            std::map<std::string, Json> o;
            if (eat('}')) return {o};
            do {
                space();
                if (at_ >= t_.size() || t_[at_] != '"') fail("expected a key");
                auto k = string();
                expect(':');
                o[std::move(k)] = value(depth + 1);
            } while (eat(','));
            expect('}');
            return {std::move(o)};
        }
        if (c == '[') {
            ++at_;
            std::vector<Json> a;
            if (eat(']')) return {a};
            do a.push_back(value(depth + 1)); while (eat(','));
            expect(']');
            return {std::move(a)};
        }
        if (c == '"') return {string()};
        if (t_.substr(at_, 4) == "true") { at_ += 4; return {true}; }
        if (t_.substr(at_, 5) == "false") { at_ += 5; return {false}; }
        if (t_.substr(at_, 4) == "null") { at_ += 4; return {nullptr}; }
        if (c == '-' || (c >= '0' && c <= '9')) {
            const auto start = at_;
            while (at_ < t_.size() && std::strchr("+-0123456789.eE", t_[at_])) ++at_;
            return {std::strtod(std::string(t_.substr(start, at_ - start)).c_str(), nullptr)};
        }
        fail("unexpected character");
    }
    void utf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    }
    std::uint32_t hex4() {
        if (at_ + 4 > t_.size()) fail("short \\u escape");
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const char h = t_[at_++];
            v = v * 16 + (h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : (fail("bad \\u escape"), 0));
        }
        return v;
    }
    std::string string() {
        ++at_; // the opening quote
        std::string out;
        while (true) {
            if (at_ >= t_.size()) fail("unterminated string");
            const char c = t_[at_++];
            if (c == '"') return out;
            if (c != '\\') { out += c; continue; }
            if (at_ >= t_.size()) fail("unterminated string");
            switch (const char e = t_[at_++]) {
            case '"': case '\\': case '/': out += e; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                std::uint32_t cp = hex4();
                if (cp >= 0xD800 && cp < 0xDC00 && t_.substr(at_, 2) == "\\u") {
                    at_ += 2;
                    const auto lo = hex4();
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                utf8(out, cp);
                break;
            }
            default: fail("bad escape");
            }
        }
    }
    std::string_view t_;
    std::size_t at_ = 0;
};

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
std::string trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return std::string(s);
}
std::string hex16(std::uint64_t v) {
    char out[17];
    std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(v));
    return out;
}
std::uint64_t fnv1a64(std::string_view s) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (const char c : s) { h ^= static_cast<std::uint8_t>(c); h *= 0x100000001b3ull; }
    return h;
}
// "0x9ca4448c26d404ce" or 16 hex digits -> the id; nullopt for anything else.
std::optional<std::uint64_t> parse_id(std::string_view s) {
    if (s.starts_with("0x") || s.starts_with("0X")) s.remove_prefix(2);
    else if (s.size() != 16) return std::nullopt;
    if (s.empty() || s.size() > 16) return std::nullopt;
    std::uint64_t v = 0;
    for (const char c : s) {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return std::nullopt;
        v = v * 16 + static_cast<std::uint64_t>(d);
    }
    return v;
}
std::string text_field(const Json& j, const char* key) {
    const auto* v = j.at(key);
    if (!v) return {};
    if (const auto* s = v->str()) return trim(*s);
    throw std::runtime_error(std::string("\"") + key + "\" must be text");
}
bool image_name(const std::filesystem::path& p) {
    const auto e = lower(p.extension().string());
    return e == ".png" || e == ".jpg" || e == ".jpeg";
}
// A pack file named in info.json: under mod/ first (the .sce layout), then the pack folder. Never outside the pack.
std::filesystem::path pack_file(const std::filesystem::path& root, const std::string& name, const char* what, bool image = true) {
    const std::filesystem::path rel = std::filesystem::path(std::u8string(name.begin(), name.end())).lexically_normal();
    if (name.empty() || rel.is_absolute() || rel.has_root_name() || rel.has_root_directory() || rel.empty() ||
        rel.begin()->string() == "..")
        throw std::runtime_error(std::string(what) + " \"" + name + "\" must be a file inside the pack");
    if (image && !image_name(rel)) throw std::runtime_error(std::string(what) + " \"" + name + "\" must be a .png or .jpg");
    std::error_code ec;
    for (const auto& base : {root / "mod", root}) {
        const auto p = base / rel;
        if (skate3::io::is_regular_file(p, ec)) return p;
    }
    throw std::runtime_error(std::string(what) + " \"" + name + "\" is not in the pack (looked in mod/ and the pack folder)");
}

// ------------------------------------------------------------------ aliases
// The retail model names (createacharacter cas_db .xml <mod n=...>) each alias stands for; the first the game data has wins.
// Picked from the base game's cas_db (research/modding/CUSTOM_COSMETICS.md lists them with their ids and slots).
#define CE_MODELS(name, ...) constexpr std::string_view name[] = {__VA_ARGS__}
CE_MODELS(m_skateboard, "skateboard");
CE_MODELS(m_deck, "skateboard");
CE_MODELS(m_wheels, "skatewheel");
CE_MODELS(m_trucks, "skatetruck");
CE_MODELS(m_shortsleeve_male, "shortsleeve_tshirt_medium_hem_male");
CE_MODELS(m_shortsleeve_female, "shortsleeve_tshirt_female");
CE_MODELS(m_longsleeve_male, "longsleeve_tshirt_low_hem_male");
CE_MODELS(m_longsleeve_female, "longsleeve_shirt_female");
CE_MODELS(m_tanktop_male, "tanktop");
CE_MODELS(m_tanktop_female, "tanktop_long_female");
CE_MODELS(m_polo_male, "shortsleeve_polo_shirt_male");
CE_MODELS(m_polo_female, "shortsleeve_polo_female");
CE_MODELS(m_buttonshirt_male, "shortsleeve_buttonup_shirt_closed_male");
CE_MODELS(m_buttonshirt_female, "shortsleeve_buttonup_shirt_closed_female");
CE_MODELS(m_longsleeve_buttonshirt_male, "shirt_ls_buttonup_male");
CE_MODELS(m_longsleeve_buttonshirt_female, "shirt_ls_buttonup_female");
CE_MODELS(m_hoodie_male, "hoodie_baggy_pullover_male");
CE_MODELS(m_hoodie_female, "hoodie_hooddown_pullover");
CE_MODELS(m_zip_hoodie_male, "hoodie_zipup_male");
CE_MODELS(m_zip_hoodie_female, "hoodie_zipup_female");
CE_MODELS(m_sweater_male, "sweater_pullover_male");
CE_MODELS(m_sweater_female, "sweater_pullover_female");
CE_MODELS(m_jacket_male, "track_jacket_closed_male");
CE_MODELS(m_jacket_female, "track_jacket_closed");
CE_MODELS(m_windbreaker_male, "windbreaker_closed_male");
CE_MODELS(m_jeans_male, "denim_straight_leg_pants_male");
CE_MODELS(m_jeans_female, "straight_leg_denim_pants_female");
CE_MODELS(m_skinny_jeans_male, "denim_tight_pants_male");
CE_MODELS(m_skinny_jeans_female, "denim_tight_famle");
CE_MODELS(m_baggy_jeans_male, "jeans_straight_leg_baggy_low_waistline_male1");
CE_MODELS(m_cargo_pants_male, "cargo_pants_male");
CE_MODELS(m_sweatpants_female, "wide_sweat_pants_female");
CE_MODELS(m_shorts_male, "long_shorts_male");
CE_MODELS(m_shorts_female, "shorts_denimfrayed_female");
CE_MODELS(m_cargo_shorts_male, "cargo_shorts1_male");
CE_MODELS(m_cargo_shorts_female, "cargo_shorts_female");
CE_MODELS(m_cap_male, "fitted_cap_male");
CE_MODELS(m_cap_female, "fitted_cap_female");
CE_MODELS(m_cap_backwards_male, "fitted_cap_male_4_backward");
CE_MODELS(m_cap_backwards_female, "fitted_cap_female_4_backward");
CE_MODELS(m_snapback_male, "new_era_hat_male");
CE_MODELS(m_snapback_female, "new_era_female");
CE_MODELS(m_trucker_hat_male, "trucker_cap_male");
CE_MODELS(m_trucker_hat_female, "trucker_cap_female");
CE_MODELS(m_beanie_male, "beanie_hat_male");
CE_MODELS(m_beanie_female, "beanie_hat_female");
CE_MODELS(m_bucket_hat_male, "bucket_hat_male");
CE_MODELS(m_bucket_hat_female, "bucket_hat_female");
CE_MODELS(m_helmet_male, "helmet_generic_male");
CE_MODELS(m_helmet_female, "helmet_generic_female");
CE_MODELS(m_shoes, "skate_shoes");
CE_MODELS(m_hightops, "sk8_hi");
CE_MODELS(m_socks_male, "regular_socks");
CE_MODELS(m_socks_female, "regular_socks_female");
CE_MODELS(m_knee_socks_male, "kneehigh_socks");
CE_MODELS(m_knee_socks_female, "kneehigh_socks_female");
// ==== marquee items ==== (user 2026-12-02: "expose the cigerette and blackpack by name in the custom cosmetics") two of Skate 3's
// marquee props (marquee.big, foreign_cosmetics.hpp open_marquee_cas: in the cas_db before the packs are read, under their own names)
CE_MODELS(m_cigarette, "dan_drehobl__cigarette_prop");
CE_MODELS(m_backpack, "mike_prop__bag_mike");
// ==== item sections ==== (user 2026-12-02: "add all those like wrist and all the other sections that are missing") a stock item of each
// Edit Skater list that had no alias: Wrist Items, Rings, Necklaces, Glasses and the undershirt
CE_MODELS(m_wristband, "wristband_leather");
CE_MODELS(m_watch_male, "watch_nixon_0");
CE_MODELS(m_watch_female, "watch_plexi");
CE_MODELS(m_bracelet_female, "bracelets_bead_flag");
CE_MODELS(m_ring_male, "ring_regular_77ee18");
CE_MODELS(m_ring_female, "ring_08rr18_female"); // (ring_regular_77ee18_female has no textured variant)
CE_MODELS(m_necklace_male, "necklace_leather_male");
CE_MODELS(m_necklace_female, "necklace_leather_female");
CE_MODELS(m_chain_male, "necklaces_long_silver_chain_male");
CE_MODELS(m_chain_female, "necklace_long_silver_chain_female");
CE_MODELS(m_pendant_male, "pendant_dogtag_male");
CE_MODELS(m_pendant_female, "pendant_dogtag_female");
CE_MODELS(m_glasses_male, "glasses_0_fullframe_male");
CE_MODELS(m_glasses_female, "glasses_0_fullframe_female");
CE_MODELS(m_sunglasses_male, "aviator_sunglasses_male");
CE_MODELS(m_sunglasses_female, "aviator_sunglasses_female");
// ==== props ==== (HOST) the heads: what a piercing, earbuds or headphones stand on (their skeleton binds and face shapes)
CE_MODELS(m_head_female, "female_thin_head");
CE_MODELS(m_head_male, "head_mesh");
CE_MODELS(m_undershirt_male, "shortsleeve_tshirt_medium_hem_inner_male");
CE_MODELS(m_undershirt_female, "shortsleeve_tshirt_medium_inner_female");
#undef CE_MODELS

constexpr CustomCosmeticAlias kAliases[] = {
    {"skateboard", "SkateBoard", "the stock deck (grip on top, graphic underneath)", m_skateboard},
    {"deck", "SkateBoard", "the same as skateboard", m_deck},
    {"wheels", "SkateWheel", "the stock wheels", m_wheels},
    {"trucks", "SkateTruck", "the stock trucks", m_trucks},
    {"shortsleeve_male", "OuterTorso", "short-sleeve T-shirt (male)", m_shortsleeve_male},
    {"shortsleeve_female", "OuterTorso", "short-sleeve T-shirt (female)", m_shortsleeve_female},
    {"longsleeve_male", "OuterTorso", "long-sleeve T-shirt (male)", m_longsleeve_male},
    {"longsleeve_female", "OuterTorso", "long-sleeve T-shirt (female)", m_longsleeve_female},
    {"tanktop_male", "OuterTorso", "tank top (male)", m_tanktop_male},
    {"tanktop_female", "OuterTorso", "tank top (female)", m_tanktop_female},
    {"polo_male", "OuterTorso", "polo shirt (male)", m_polo_male},
    {"polo_female", "OuterTorso", "polo shirt (female)", m_polo_female},
    {"buttonshirt_male", "OuterTorso", "short-sleeve button shirt (male)", m_buttonshirt_male},
    {"buttonshirt_female", "OuterTorso", "short-sleeve button shirt (female)", m_buttonshirt_female},
    {"longsleeve_buttonshirt_male", "OuterTorso", "long-sleeve button shirt (male)", m_longsleeve_buttonshirt_male},
    {"longsleeve_buttonshirt_female", "OuterTorso", "long-sleeve button shirt (female)", m_longsleeve_buttonshirt_female},
    {"hoodie_male", "OuterTorso", "pullover hoodie (male)", m_hoodie_male},
    {"hoodie_female", "OuterTorso", "pullover hoodie (female)", m_hoodie_female},
    {"zip_hoodie_male", "OuterTorso", "zip-up hoodie (male)", m_zip_hoodie_male},
    {"zip_hoodie_female", "OuterTorso", "zip-up hoodie (female)", m_zip_hoodie_female},
    {"sweater_male", "OuterTorso", "pullover sweater (male)", m_sweater_male},
    {"sweater_female", "OuterTorso", "pullover sweater (female)", m_sweater_female},
    {"jacket_male", "OuterTorso", "track jacket, closed (male)", m_jacket_male},
    {"jacket_female", "OuterTorso", "track jacket, closed (female)", m_jacket_female},
    {"windbreaker_male", "OuterTorso", "windbreaker, closed (male)", m_windbreaker_male},
    {"jeans_male", "Pants", "straight-leg jeans (male)", m_jeans_male},
    {"jeans_female", "Pants", "straight-leg jeans (female)", m_jeans_female},
    {"skinny_jeans_male", "Pants", "tight jeans (male)", m_skinny_jeans_male},
    {"skinny_jeans_female", "Pants", "tight jeans (female)", m_skinny_jeans_female},
    {"baggy_jeans_male", "Pants", "baggy low jeans (male)", m_baggy_jeans_male},
    {"cargo_pants_male", "Pants", "cargo pants (male)", m_cargo_pants_male},
    {"sweatpants_female", "Pants", "wide sweatpants (female)", m_sweatpants_female},
    {"shorts_male", "Pants", "long shorts (male)", m_shorts_male},
    {"shorts_female", "Pants", "frayed denim shorts (female)", m_shorts_female},
    {"cargo_shorts_male", "Pants", "cargo shorts (male)", m_cargo_shorts_male},
    {"cargo_shorts_female", "Pants", "cargo shorts (female)", m_cargo_shorts_female},
    {"cap_male", "Hat", "fitted cap, forwards (male)", m_cap_male},
    {"cap_female", "Hat", "fitted cap, forwards (female)", m_cap_female},
    {"cap_backwards_male", "Hat", "fitted cap, backwards (male)", m_cap_backwards_male},
    {"cap_backwards_female", "Hat", "fitted cap, backwards (female)", m_cap_backwards_female},
    {"snapback_male", "Hat", "New Era cap (male)", m_snapback_male},
    {"snapback_female", "Hat", "New Era cap (female)", m_snapback_female},
    {"trucker_hat_male", "Hat", "trucker cap (male)", m_trucker_hat_male},
    {"trucker_hat_female", "Hat", "trucker cap (female)", m_trucker_hat_female},
    {"beanie_male", "Hat", "beanie (male)", m_beanie_male},
    {"beanie_female", "Hat", "beanie (female)", m_beanie_female},
    {"bucket_hat_male", "Hat", "bucket hat (male)", m_bucket_hat_male},
    {"bucket_hat_female", "Hat", "bucket hat (female)", m_bucket_hat_female},
    {"helmet_male", "Hat", "skate helmet (male)", m_helmet_male},
    {"helmet_female", "Hat", "skate helmet (female)", m_helmet_female},
    {"shoes", "Feet", "skate shoes (both)", m_shoes},
    {"hightops", "Feet", "high-top shoes (both)", m_hightops},
    {"socks_male", "Sock", "regular socks (male)", m_socks_male},
    {"socks_female", "Sock", "regular socks (female)", m_socks_female},
    {"knee_socks_male", "Sock", "knee-high socks (male)", m_knee_socks_male},
    {"knee_socks_female", "Sock", "knee-high socks (female)", m_knee_socks_female},
    {"cigarette", "Equipment", "Dan Drehobl's cigarette, at the lips (marquee prop)", m_cigarette},
    {"backpack", "Equipment", "Mike's backpack (marquee prop)", m_backpack},
    {"wristband", "WristItem", "leather wristband (male)", m_wristband},
    {"watch_male", "WristItem", "Nixon watch (male)", m_watch_male},
    {"watch_female", "WristItem", "plexi watch (female)", m_watch_female},
    {"bracelet_female", "WristItem", "bead bracelets (female)", m_bracelet_female},
    {"ring_male", "Accessory", "plain ring (male)", m_ring_male},
    {"ring_female", "Accessory", "ring (female)", m_ring_female},
    {"necklace_male", "Jewellery", "leather necklace (male)", m_necklace_male},
    {"necklace_female", "Jewellery", "leather necklace (female)", m_necklace_female},
    {"chain_male", "Jewellery", "long silver chain (male)", m_chain_male},
    {"chain_female", "Jewellery", "long silver chain (female)", m_chain_female},
    {"pendant_male", "Jewellery", "dog tag pendant (male)", m_pendant_male},
    {"pendant_female", "Jewellery", "dog tag pendant (female)", m_pendant_female},
    {"glasses_male", "Glasses", "full-frame glasses (male)", m_glasses_male},
    {"glasses_female", "Glasses", "full-frame glasses (female)", m_glasses_female},
    {"sunglasses_male", "Glasses", "aviator sunglasses (male)", m_sunglasses_male},
    {"sunglasses_female", "Glasses", "aviator sunglasses (female)", m_sunglasses_female},
    {"undershirt_male", "InnerTorso", "the tee under an open top (male)", m_undershirt_male},
    {"undershirt_female", "InnerTorso", "the tee under an open top (female)", m_undershirt_female},
    {"head_female", "Rostral", "the female head: lends a prop worn on the head its skeleton and face shape (with a mesh and a slot)", m_head_female},
    {"head_male", "Rostral", "the male head: lends a prop worn on the head its skeleton and face shape (with a mesh and a slot)", m_head_male},
};

// ------------------------------------------------------------------ the registry
struct Registry {
    std::mutex mutex;
    std::filesystem::path dir;
    std::vector<CustomCosmetic> items;
    std::unordered_map<std::uint64_t, std::size_t> by_material, by_texture;
    std::vector<CustomCosmeticModel> models; // ==== mesh wear styles ====
    std::unordered_map<std::uint64_t, std::size_t> by_model;
};
Registry& registry() { static Registry r; return r; }
// ==== online ==== received items (apply_streamed_custom_cosmetics): deques, so what a lookup returned stays where it is
struct StreamedRegistry {
    std::mutex mutex;
    std::deque<CustomCosmetic> items;
    std::deque<CustomCosmeticModel> models;
    std::unordered_map<std::uint64_t, const CustomCosmetic*> by_material, by_texture;
    std::unordered_map<std::uint64_t, const CustomCosmeticModel*> by_model;
};
StreamedRegistry& streamed_registry() { static StreamedRegistry r; return r; }

std::string attribute(const CasDbModel& m, const CasDbMaterial& mat, std::string_view key) {
    auto v = mat.attribute(key); // the part's value: the model's cas ud overlaid by the material's non-empty one
    return v.empty() ? m.attribute(key) : v;
}
bool has_diffuse(const CasDbMaterial& m) {
    return std::any_of(m.textures.begin(), m.textures.end(), [](const auto& t) { return t.first == "diffuse"; });
}
const CasDbModel::Lod* lod0(const CasDbModel& m) {
    for (const auto& l : m.lods) if (l.index == 0) return &l;
    return nullptr;
}

#ifdef _WIN32
struct Com {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Com() { if (SUCCEEDED(result)) CoUninitialize(); }
    bool ok() const { return SUCCEEDED(result) || result == RPC_E_CHANGED_MODE; }
};
#endif
std::uint32_t pow2_floor(std::uint32_t v, std::uint32_t cap) {
    std::uint32_t p = 4;
    while (p * 2 <= v && p * 2 <= cap) p *= 2;
    return p;
}

} // namespace

std::uint64_t custom_cosmetic_material_id(std::string_view pack, std::string_view key, std::uint64_t model) {
    return custom_cosmetic_material_tag |
           (fnv1a64(std::string(pack) + '\n' + std::string(key) + '\n' + hex16(model)) & 0x0000FFFFFFFFFFFFull);
}

// ------------------------------------------------------------------ packs
CustomCosmeticMaps find_custom_cosmetic_maps(const std::filesystem::path& image) {
    CustomCosmeticMaps maps;
    std::string base = lower(image.stem().string());
    for (const std::string_view colour : {"_basecolor", "_base_color", "_albedo", "_diffuse", "_color", "_colour", "_col"})
        if (base.size() > colour.size() && base.ends_with(colour)) { base.resize(base.size() - colour.size()); break; }
    // the folder's image files by lower-case name
    std::unordered_map<std::string, std::filesystem::path> files;
    std::error_code ec;
    for (skate3::io::directory_iterator it(image.parent_path(), ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec) && image_name(it->path())) files.emplace(lower(it->path().stem().string()), it->path());
    const auto find = [&](std::initializer_list<std::string_view> suffixes, std::filesystem::path& out) {
        for (const auto s : suffixes)
            if (const auto f = files.find(base + std::string(s)); f != files.end() && f->second != image) { out = f->second; return std::string(s); }
        return std::string();
    };
    const auto normal = find({"_normal", "_normal_dx", "_normaldx", "_nrm", "_normal_directx", "_normal_gl", "_normalgl", "_normal_ogl",
                              "_normal_opengl"}, maps.normal);
    maps.normal_opengl = normal.find("gl") != std::string::npos;
    find({"_roughness", "_rough"}, maps.roughness);
    find({"_metallic", "_metalness", "_metal"}, maps.metallic);
    find({"_ao", "_occlusion", "_ambientocclusion", "_ambient_occlusion"}, maps.ao);
    find({"_emissive", "_emission"}, maps.emissive);
    return maps;
}

CustomCosmeticPack parse_custom_cosmetic_pack(std::string_view info_json, const std::filesystem::path& root) {
    const Json j = JsonReader(info_json).document();
    if (!j.obj()) throw std::runtime_error("info.json must hold a JSON object");
    CustomCosmeticPack pack;
    pack.root = root;
    pack.id = text_field(j, "id");
    pack.name = text_field(j, "name");
    pack.version = text_field(j, "version");
    pack.author = text_field(j, "author");
    if (pack.id.empty()) throw std::runtime_error("\"id\" is missing");
    if (pack.name.empty()) pack.name = pack.id;
    if (const auto type = lower(text_field(j, "type")); type != "cosmetics_texture")
        throw std::runtime_error("\"type\" is \"" + type + "\", not \"cosmetics_texture\"");
    const auto* data = j.at("cosmetic_data");
    if (!data || !data->arr() || data->arr()->empty()) throw std::runtime_error("\"cosmetic_data\" must be a list of at least one item");
    std::size_t n = 0;
    for (const auto& e : *data->arr()) {
        ++n;
        try {
            if (!e.obj()) throw std::runtime_error("must be an object");
            if (const auto* whole = e.at("character")) { // ==== full characters ==== (full_character.hpp) a whole skater in one .glb
                const auto* b = std::get_if<bool>(&whole->v);
                if (!b) throw std::runtime_error("\"character\" must be true or false");
                if (*b) {
                    FullCharacterEntry c;
                    const auto mesh = text_field(e, "mesh_file");
                    if (mesh.empty()) throw std::runtime_error("a \"character\" entry needs a \"mesh_file\" (the character's .glb)");
                    c.mesh = pack_file(root, mesh, "mesh_file", false);
                    if (lower(c.mesh.extension().string()) != ".glb") throw std::runtime_error("\"mesh_file\" must be a .glb (glTF binary)");
                    const auto gender = lower(text_field(e, "gender"));
                    if (gender != "female" && gender != "male")
                        throw std::runtime_error("a \"character\" entry needs \"gender\": \"female\" or \"male\" (the game skeleton it is made on)");
                    c.female = gender == "female";
                    if (const auto thumb = text_field(e, "thumbnail"); !thumb.empty()) c.thumbnail = pack_file(root, thumb, "thumbnail");
                    c.key = text_field(e, "id");
                    if (c.key.empty()) c.key = lower(mesh);
                    c.name = text_field(e, "name");
                    if (c.name.empty()) c.name = c.mesh.stem().string();
                    if (std::any_of(pack.characters.begin(), pack.characters.end(), [&](const auto& o) { return o.key == c.key; }))
                        throw std::runtime_error("another character of the pack has the id \"" + c.key + "\"");
                    pack.characters.push_back(std::move(c));
                    continue;
                }
            }
            CustomCosmeticItem item;
            item.name = text_field(e, "name");
            item.model = lower(text_field(e, "model"));
            item.material = lower(text_field(e, "material"));
            // ==== item codes ==== (HOST, user 2026-12-02) Edit Skater's Ctrl+C (developer mode) copies "0x<model>:0x<variant>": the
            // model and the variant in one ("material" given as well wins)
            if (const auto colon = item.model.find(':'); colon != std::string::npos) {
                if (item.material.empty()) item.material = item.model.substr(colon + 1);
                item.model.resize(colon);
            }
            item.category = lower(text_field(e, "cosmetic_category"));
            if (item.category.empty()) item.category = lower(text_field(e, "comsetic_category")); // the launcher example's spelling
            if (item.model.empty()) throw std::runtime_error("\"model\" is missing (an alias such as skateboard, a model name or 0x<id>)");
            if (const auto* ws = e.at("wear_style")) { // ==== mesh wear styles ==== another style of `model`, its variants' own textures
                const auto* b = std::get_if<bool>(&ws->v);
                if (!b) throw std::runtime_error("\"wear_style\" must be true or false");
                item.wear_style = *b;
            }
            if (const auto* cloth = e.at("cloth")) { // ==== cloth ==== true (4 cm at the hem) or the sway in metres
                if (const auto* b = std::get_if<bool>(&cloth->v)) item.cloth = *b ? 0.04f : 0.f;
                else if (const auto* m = std::get_if<double>(&cloth->v); m && *m >= 0 && *m <= 0.3) item.cloth = static_cast<float>(*m);
                else throw std::runtime_error("\"cloth\" must be true / false or the sway in metres (0 .. 0.3)");
            }
            if (item.wear_style) {
                const auto mesh = text_field(e, "mesh_file");
                if (mesh.empty()) throw std::runtime_error("a \"wear_style\" entry needs a \"mesh_file\" (the style's shape)");
                item.mesh = pack_file(root, mesh, "mesh_file", false);
                if (lower(item.mesh.extension().string()) != ".glb") throw std::runtime_error("\"mesh_file\" must be a .glb (glTF binary)");
                if (const auto skin = text_field(e, "skin_mesh_file"); !skin.empty()) {
                    item.skin_mesh = pack_file(root, skin, "skin_mesh_file", false);
                    if (lower(item.skin_mesh.extension().string()) != ".glb") throw std::runtime_error("\"skin_mesh_file\" must be a .glb (glTF binary)");
                }
                if (lower(text_field(e, "shading")) == "pbr") throw std::runtime_error("a \"wear_style\" is drawn with each variant's own maps (\"shading\": \"game\")");
                item.key = text_field(e, "id");
                if (item.key.empty()) item.key = lower(mesh);
                if (item.name.empty()) item.name = item.mesh.stem().string();
                pack.items.push_back(std::move(item));
                continue;
            }
            const auto image = text_field(e, "image_file");
            if (image.empty()) throw std::runtime_error("\"image_file\" is missing");
            item.image = pack_file(root, image, "image_file");
            if (const auto thumb = text_field(e, "thumbnail"); !thumb.empty()) {
                try { item.thumbnail = pack_file(root, thumb, "thumbnail"); }
                catch (const std::exception&) {} // the image stands in for a missing thumbnail
            }
            item.key = text_field(e, "id");
            if (item.key.empty()) item.key = lower(image);
            if (item.name.empty()) item.name = item.image.stem().string();
            if (!item.category.empty() && custom_cosmetic_category_slots(item.category).empty())
                throw std::runtime_error("unknown \"cosmetic_category\" \"" + item.category + "\"");
            // ==== PBR maps ==== named in info.json (a named map must be there), else found beside the image by name
            bool named = false;
            for (const auto& [field, target] : {std::pair{"normal_file", &item.maps.normal}, std::pair{"roughness_file", &item.maps.roughness},
                                                std::pair{"metallic_file", &item.maps.metallic}, std::pair{"ao_file", &item.maps.ao},
                                                std::pair{"emissive_file", &item.maps.emissive}})
                if (const auto file = text_field(e, field); !file.empty()) { *target = pack_file(root, file, field); named = true; }
            if (!named) item.maps = find_custom_cosmetic_maps(item.image);
            if (const auto format = lower(text_field(e, "normal_format")); !format.empty()) {
                if (format != "directx" && format != "dx" && format != "opengl" && format != "gl")
                    throw std::runtime_error("\"normal_format\" must be \"directx\" or \"opengl\"");
                item.maps.normal_opengl = format == "opengl" || format == "gl";
            }
            const auto shading = lower(text_field(e, "shading"));
            if (!shading.empty() && shading != "pbr" && shading != "game")
                throw std::runtime_error("\"shading\" must be \"pbr\" or \"game\"");
            item.pbr = shading.empty() ? item.maps.any() : shading == "pbr";
            // ==== meshes ==== its own shape: always the PBR shading (the retail maps fit only the retail model's layout)
            if (const auto skin = text_field(e, "skin_mesh_file"); !skin.empty()) { // ==== meshes ==== a top's own torso skin
                item.skin_mesh = pack_file(root, skin, "skin_mesh_file", false);
                if (lower(item.skin_mesh.extension().string()) != ".glb") throw std::runtime_error("\"skin_mesh_file\" must be a .glb (glTF binary)");
            }
            if (const auto mesh = text_field(e, "mesh_file"); !mesh.empty()) {
                item.mesh = pack_file(root, mesh, "mesh_file", false);
                if (lower(item.mesh.extension().string()) != ".glb") throw std::runtime_error("\"mesh_file\" must be a .glb (glTF binary)");
                if (shading == "game") throw std::runtime_error("an item with a \"mesh_file\" is drawn with \"shading\": \"pbr\"");
                item.pbr = true;
            }
            if (const auto* under = e.at("base_under")) { // ==== meshes ==== the base model's own shape under the mesh
                const auto* b = std::get_if<bool>(&under->v);
                if (!b) throw std::runtime_error("\"base_under\" must be true or false");
                item.base_under = *b;
            }
            item.base_under_material = lower(text_field(e, "base_under_material"));
            if (!item.base_under_material.empty()) item.base_under = true;
            if (item.base_under && item.mesh.empty())
                throw std::runtime_error("\"base_under\" draws the base model under an item's own mesh: it needs a \"mesh_file\"");
            if (const auto* rope = e.at("rope")) { // ==== props ==== the cloth of a chain or a wire
                const auto* b = std::get_if<bool>(&rope->v);
                if (!b) throw std::runtime_error("\"rope\" must be true or false");
                item.rope = *b;
                if (item.rope && item.cloth <= 0) item.cloth = 0.025f; // (a rope moves: 2.5 cm at its lowest unless "cloth" says)
            }
            if (item.cloth > 0 && item.mesh.empty())
                throw std::runtime_error("\"cloth\" moves an item's own mesh: it needs a \"mesh_file\" (the game's own clothes have theirs)");
            if (const auto slot = text_field(e, "slot"); !slot.empty()) { // ==== props ==== another list than the model's
                item.slot = custom_cosmetic_target_slot(slot);
                if (item.slot.empty())
                    throw std::runtime_error("\"slot\" \"" + slot + "\" is not a list an item can go in (props, belt, piercing, wrist, ring, necklace, glasses)");
                if (item.mesh.empty())
                    throw std::runtime_error("\"slot\" moves an item with its own mesh (\"mesh_file\"): the model's own shape stays in its list");
            }
            item.location = lower(text_field(e, "location"));
            if (!item.location.empty()) {
                if (!custom_cosmetic_piercing_location(item.location))
                    throw std::runtime_error("\"location\" \"" + item.location + "\" is not a piercing's place (ear_left, ear_right, brow_left, "
                                             "brow_right, nose_left, nose_middle, nose_right, lip)");
                if (item.slot != "Piercings") throw std::runtime_error("\"location\" is a piercing's place: it needs \"slot\": \"piercing\"");
            }
            item.style_of = text_field(e, "style_of");
            if (const auto* over = e.at("over_clothes")) { // ==== props ==== over the worn top and trousers
                const auto* b = std::get_if<bool>(&over->v);
                if (!b) throw std::runtime_error("\"over_clothes\" must be true or false");
                item.over_clothes = *b;
                if (item.over_clothes && item.mesh.empty())
                    throw std::runtime_error("\"over_clothes\" moves an item's own mesh: it needs a \"mesh_file\"");
            }
            pack.items.push_back(std::move(item));
        } catch (const std::exception& ex) {
            throw std::runtime_error("cosmetic_data item " + std::to_string(n) + ": " + ex.what());
        }
    }
    // ==== props ==== a "style_of" names another entry of the pack (by its "id") that is an item of its own
    for (const auto& item : pack.items) {
        if (item.style_of.empty()) continue;
        const auto parent = std::find_if(pack.items.begin(), pack.items.end(), [&](const auto& o) { return &o != &item && o.key == item.style_of; });
        if (parent == pack.items.end())
            throw std::runtime_error("\"" + item.name + "\": \"style_of\" \"" + item.style_of + "\" is not the \"id\" of another entry of the pack");
        if (!parent->style_of.empty() || parent->wear_style)
            throw std::runtime_error("\"" + item.name + "\": \"style_of\" \"" + item.style_of + "\" is itself a wear style (name the item they are styles of)");
    }
    // the pack's thumb.png (the launcher's picture of it) is the Edit Skater picture of a one-item pack that names none; a pack of
    // several items keeps each item's own image (all the same picture would not tell them apart) unless an item names thumb.png
    if (std::error_code ec; pack.items.size() == 1 && pack.items[0].thumbnail.empty() && skate3::io::is_regular_file(root / "thumb.png", ec))
        pack.items[0].thumbnail = root / "thumb.png";
    return pack;
}

std::vector<CustomCosmeticPack> read_custom_cosmetic_packs(const std::filesystem::path& dir, std::vector<std::string>* log) {
    std::vector<CustomCosmeticPack> packs;
    std::error_code ec;
    if (dir.empty() || !skate3::io::is_directory(dir, ec)) return packs;
    std::vector<std::filesystem::path> folders;
    for (skate3::io::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_directory(ec)) folders.push_back(it->path());
    std::sort(folders.begin(), folders.end());
    for (const auto& f : folders) {
        const auto info = f / "info.json";
        if (!skate3::io::is_regular_file(info, ec)) continue;
        try {
            skate3::io::ifstream in(info, std::ios::binary);
            std::ostringstream text;
            text << in.rdbuf();
            auto pack = parse_custom_cosmetic_pack(text.str(), f);
            if (std::any_of(packs.begin(), packs.end(), [&](const auto& p) { return p.id == pack.id; }))
                throw std::runtime_error("another pack has the id \"" + pack.id + "\"");
            packs.push_back(std::move(pack));
        } catch (const std::exception& e) {
            if (log) log->push_back("pack " + f.filename().string() + " not loaded: " + e.what());
        }
    }
    return packs;
}

std::span<const CustomCosmeticAlias> custom_cosmetic_aliases() { return kAliases; }

std::string custom_cosmetic_target_slot(std::string_view word) {
    const auto w = lower(word);
    if (w == "piercing" || w == "piercings") return "Piercings";
    for (const auto s : {"Equipment", "Belt", "Piercings", "WristItem", "Accessory", "Jewellery", "Glasses"})
        if (w == lower(s)) return s;
    const auto slots = custom_cosmetic_category_slots(w);
    if (slots.size() != 1) return {};
    const auto s = std::string(slots.front());
    return s == "Equipment" || s == "Belt" || s == "WristItem" || s == "Accessory" || s == "Jewellery" || s == "Glasses" ? s : std::string();
}
bool custom_cosmetic_piercing_location(std::string_view location) {
    for (const auto l : {"ear_left", "ear_right", "brow_left", "brow_right", "nose_left", "nose_middle", "nose_right", "lip"})
        if (location == l) return true;
    return false;
}

std::vector<std::string_view> custom_cosmetic_category_slots(std::string_view category) {
    const auto c = lower(category);
    if (c == "skateboard" || c == "deck" || c == "board") return {"SkateBoard"};
    if (c == "wheels" || c == "wheel") return {"SkateWheel"};
    if (c == "trucks" || c == "truck") return {"SkateTruck"};
    if (c == "shirt" || c == "tshirt" || c == "t-shirt" || c == "top" || c == "hoodie" || c == "jacket" || c == "sweater" ||
        c == "longsleeve" || c == "shortsleeve" || c == "buttonshirt" || c == "tanktop")
        return {"OuterTorso", "InnerTorso"};
    if (c == "pants" || c == "trousers" || c == "jeans" || c == "shorts") return {"Pants"};
    if (c == "hat" || c == "hats" || c == "cap" || c == "beanie") return {"Hat"};
    if (c == "shoes" || c == "feet" || c == "shoe") return {"Feet"};
    if (c == "socks" || c == "sock") return {"Sock"};
    if (c == "glasses" || c == "sunglasses" || c == "eyewear") return {"Glasses"};
    if (c == "gloves" || c == "wrist" || c == "watch" || c == "watches" || c == "wristband" || c == "bracelet" || c == "bracelets")
        return {"WristItem"};
    if (c == "accessory" || c == "accessories" || c == "ring" || c == "rings") return {"Accessory"}; // Edit Skater's Rings
    if (c == "necklace" || c == "necklaces" || c == "chain" || c == "pendant" || c == "jewellery" || c == "jewelry") return {"Jewellery"};
    if (c == "undershirt") return {"InnerTorso"};
    if (c == "belt" || c == "belts") return {"Belt"}; // ==== foreign cosmetics ==== Skate 1's belts (Skate 3 has none)
    if (c == "prop" || c == "props" || c == "equipment") return {"Equipment"}; // ==== marquee items ==== the Props list
    return {};
}

// ------------------------------------------------------------------ the registry
void set_custom_cosmetics_dir(std::filesystem::path dir) {
    auto& r = registry();
    std::lock_guard lock(r.mutex);
    r.dir = std::move(dir);
}
std::filesystem::path custom_cosmetics_dir() {
    auto& r = registry();
    std::lock_guard lock(r.mutex);
    return r.dir;
}

std::size_t apply_custom_cosmetics(CasDb& db) {
    const auto dir = custom_cosmetics_dir();
    if (dir.empty()) return 0;
    std::error_code ec;
    if (!skate3::io::is_directory(dir, ec)) {
        std::cout << "CUSTOM_COSMETICS no packs folder " << std::filesystem::absolute(dir, ec).string() << '\n';
        return apply_custom_cosmetics(db, {}, nullptr);
    }
    std::vector<std::string> log;
    const auto packs = read_custom_cosmetic_packs(dir, &log);
    for (const auto& line : log) std::cout << "CUSTOM_COSMETICS " << line << '\n';
    log.clear();
    const auto n = apply_custom_cosmetics(db, packs, &log);
    for (const auto& line : log) std::cout << "CUSTOM_COSMETICS " << line << '\n';
    std::cout << "CUSTOM_COSMETICS " << n << " items and " << custom_cosmetic_models().size() << " mesh wear styles from " << packs.size()
              << " packs in " << dir.string() << '\n';
    return n;
}

namespace {
std::size_t apply_packs(CasDb& db, std::span<const CustomCosmeticPack> packs, std::vector<std::string>* log, bool streamed);
}
std::size_t apply_custom_cosmetics(CasDb& db, std::span<const CustomCosmeticPack> packs, std::vector<std::string>* log) {
    // ==== full characters ==== (full_character.hpp) every pack's characters: no part data to resolve, their glb is the whole skater
    std::vector<FullCharacter> characters;
    for (const auto& pack : packs)
        for (const auto& e : pack.characters) {
            FullCharacter c{pack.id, pack.name, e.key, e.name, full_character_id(pack.id, e.key), e.female, e.mesh, e.thumbnail};
            if (std::any_of(characters.begin(), characters.end(), [&](const auto& o) { return o.id == c.id; })) continue;
            if (log) log->push_back("loaded " + pack.id + " \"" + c.name + "\": a full character (" + (c.female ? "female" : "male") + " skeleton, " +
                                    c.mesh.filename().string() + "), id 0x" + hex16(c.id));
            characters.push_back(std::move(c));
        }
    set_full_characters(std::move(characters));
    return apply_packs(db, packs, log, false);
}
std::size_t apply_streamed_custom_cosmetics(CasDb& db, std::span<const CustomCosmeticPack> packs, std::vector<std::string>* log) {
    return apply_packs(db, packs, log, true);
}
namespace {
std::size_t apply_packs(CasDb& db, std::span<const CustomCosmeticPack> packs, std::vector<std::string>* log, bool streamed) {
    const auto say = [&](std::string line) { if (log) log->push_back(std::move(line)); };
    // the model an entry names: an id, an alias, else a cas_db model name (nullptr: said why)
    // ==== item codes ==== (user 2026-12-02, kirky-wrist.sce: "model" and "material" both 0x2c7f38170002067e) a variant's id given
    // as the model: the model whose LOD 0 offers that variant, the variant itself the base (`variant_as_model`)
    std::uint64_t variant_as_model = 0;
    const auto resolve = [&](const CustomCosmeticItem& item, const std::string& where, std::uint64_t& model_id) -> const CasDbModel* {
        variant_as_model = 0;
        if (const auto id = parse_id(item.model)) {
            if (const auto m = db.models.find(*id); m != db.models.end()) { model_id = *id; return &m->second; }
            for (const auto k : db.model_order) {
                const auto& m = db.models.at(k);
                if (const auto* l = lod0(m))
                    for (const auto& inst : l->instances)
                        for (const auto& [v, n] : inst)
                            if (v == *id) { model_id = k; variant_as_model = v; return &m; }
            }
            say(where + "the game has no model " + item.model + " (nor a variant of that id)");
            return nullptr;
        }
        std::vector<std::string_view> names;
        const auto alias = std::find_if(std::begin(kAliases), std::end(kAliases), [&](const auto& a) { return a.alias == item.model; });
        if (alias != std::end(kAliases)) names.assign(alias->models.begin(), alias->models.end());
        else names.push_back(item.model);
        for (const auto name : names)
            for (const auto k : db.model_order) {
                const auto& m = db.models.at(k);
                if (lower(m.name) == name) { model_id = k; return &m; }
            }
        say(where + (alias != std::end(kAliases) ? "the alias \"" + item.model + "\" names no model this game has"
                                                 : "\"" + item.model + "\" is not an alias, a model name or a 0x model id"));
        return nullptr;
    };
    std::vector<CustomCosmetic> items;
    for (const auto& pack : packs)
        for (const auto& item : pack.items) {
            if (item.wear_style) continue; // ==== mesh wear styles ==== after the items (the pack items on their model join it)
            const auto where = pack.id + " \"" + item.name + "\": ";
            std::uint64_t model_id = 0;
            const CasDbModel* model = resolve(item, where, model_id);
            if (!model) continue;
            const std::string list_slot = item.slot.empty() ? model->slot : item.slot; // ==== props ==== the list it goes in
            if (model->slot == "Rostral" && item.slot.empty()) { // ==== props ==== a head lends its shape; it is never an item itself
                say(where + "a head (" + model->name + ") stands under an item with its own mesh in another list (\"slot\"), not as a head of its own");
                continue;
            }
            if (!item.category.empty()) {
                const auto slots = custom_cosmetic_category_slots(item.category);
                if (std::find(slots.begin(), slots.end(), list_slot) == slots.end())
                    say(where + "\"" + item.category + "\" does not match the slot " + list_slot + " (that slot is used)");
            }
            const auto* l0 = lod0(*model);
            if (!l0 || l0->instances.empty()) { say(where + "the model " + model->name + " has no LOD 0 materials"); continue; }
            // the base variant: the one asked for, else the first of the model's first <matinst> with a diffuse map, preferring a
            // shop variant (not IsUsedInGame: the one Edit Skater lists) that is not colourized
            std::uint64_t base = 0;
            if (variant_as_model && (item.material.empty() || parse_id(item.material) == variant_as_model)) {
                base = variant_as_model;
            } else if (!item.material.empty()) {
                const auto want = parse_id(item.material);
                bool listed = false;
                if (want) for (const auto& inst : l0->instances) for (const auto& [v, n] : inst) listed = listed || v == *want;
                if (!want || !listed) { say(where + "\"material\" " + item.material + " is not one of " + model->name + "'s variants"); continue; }
                base = *want;
            } else {
                int best = -1;
                for (const auto& [v, n] : l0->instances[0]) {
                    const auto m = db.materials.find(v);
                    if (is_custom_cosmetic_material(v)) continue; // an earlier item on this model
                    if (m == db.materials.end() || !has_diffuse(m->second) || m->second.shader == "pedestrian_low") continue;
                    const auto yes = [&](std::string_view k) { const auto a = attribute(*model, m->second, k); return a == "1" || a == "on" || a == "yes"; };
                    const int score = (yes("IsColourizable") ? 0 : 2) + (yes("IsUsedInGame") ? 0 : 1);
                    if (score > best) { best = score; base = v; }
                }
                if (!base) { say(where + "the model " + model->name + " has no variant with a diffuse map"); continue; }
            }
            const auto base_mat = db.materials.find(base);
            if (base_mat == db.materials.end() || !has_diffuse(base_mat->second)) { say(where + "variant " + hex16(base) + " has no diffuse map"); continue; }
            const std::uint64_t material = custom_cosmetic_material_id(pack.id, item.key, model_id),
                                texture = custom_cosmetic_texture_tag | (material & 0x0000FFFFFFFFFFFFull);
            if (db.materials.contains(material)) { say(where + "is the same item as one already loaded (same pack id, image and model)"); continue; }
            CasDbMaterial clone = base_mat->second;
            for (auto& [channel, id] : clone.textures) if (channel == "diffuse") id = texture;
            clone.attributes["IsUsedInGame"] = "1";        // rendered as itself in the game (no AlternateMaterialName partner)
            clone.attributes.erase("AlternateMaterialName");
            clone.attributes["IsColourizable"] = "0";      // the image's own colours, never tinted
            db.materials.emplace(material, std::move(clone));
            auto& model_rw = db.models.at(model_id);
            for (auto& l : model_rw.lods)                    // LOD 0's first <matinst> offers it (the save recipe's decal check)
                if (l.index == 0 && !l.instances.empty()) { l.instances[0].emplace_back(material, "ce_cosmetic_" + hex16(material)); break; }
            // ==== wear styles ==== (HOST, user 2026-11-28: "if say someone picks like shortsleeve tshirt it default gives it the
            // alternate modes cause all of the different "modes" use the same uvs so having the same texture is fine") The base
            // variant's wear-style group as Edit Skater forms it (PartDb::wear_style_group, CreateSkaterScreen::wear_alternates:
            // the StyleSubcategory, a hat without one its MaterialVariantName; same slot and gender, not IsUsedInGame) on each
            // other model of the slot: that model's member variant, its diffuse swapped for this item's image (the same texture
            // id), as another material of the item. Only the slots Edit Skater folds into one grid entry (PruneWearStyles: tops,
            // pants, hats); decks have no styles.
            std::vector<CustomCosmetic::Style> styles;
            // ==== meshes ==== an item with its own shape has none (the styles are other models' shapes)
            if (item.mesh.empty() && (model->slot == "OuterTorso" || model->slot == "Pants" || model->slot == "Hat")) {
                const auto present = [](const std::string& v) { return !v.empty() && v != "-"; };
                const bool hat = model->slot == "Hat";
                std::string base_name;
                for (const auto& inst : l0->instances) for (const auto& [v, n] : inst) if (v == base && base_name.empty()) base_name = n;
                const auto sub = attribute(*model, base_mat->second, "StyleSubcategory");
                const std::string key = present(sub) ? sub : hat ? base_name : std::string();
                const auto gender = attribute(*model, base_mat->second, "Gender");
                const auto yes = [](const std::string& v) { const auto l = lower(v); return l == "1" || l == "true" || l == "yes"; };
                if (!key.empty())
                    for (const auto other : db.model_order) {
                        const auto& om = db.models.at(other);
                        if (other == model_id || om.slot != model->slot) continue;
                        const auto* ol = lod0(om);
                        if (!ol) continue;
                        std::uint64_t pick = 0;
                        for (const auto& inst : ol->instances) {
                            for (const auto& [v, n] : inst) {
                                const auto m = db.materials.find(v);
                                if (is_custom_cosmetic_material(v) || m == db.materials.end() || !has_diffuse(m->second)) continue;
                                if (yes(attribute(om, m->second, "IsUsedInGame")) || attribute(om, m->second, "Gender") != gender) continue;
                                const auto s = attribute(om, m->second, "StyleSubcategory");
                                if (hat && !present(sub) ? (present(s) ? s == key : n == key) : s == key) { pick = v; break; }
                            }
                            if (pick) break;
                        }
                        if (!pick) continue;
                        const auto style_low = fnv1a64(pack.id + '\n' + item.key + '\n' + hex16(model_id) + "\nstyle\n" + hex16(other)) &
                                               0x0000FFFFFFFFFFFFull;
                        const std::uint64_t style = custom_cosmetic_material_tag | style_low;
                        if (db.materials.contains(style)) continue;
                        CasDbMaterial copy = db.materials.at(pick);
                        for (auto& [channel, id] : copy.textures) if (channel == "diffuse") id = texture;
                        copy.attributes["IsUsedInGame"] = "1";
                        copy.attributes.erase("AlternateMaterialName");
                        copy.attributes["IsColourizable"] = "0";
                        db.materials.emplace(style, std::move(copy));
                        for (auto& l : db.models.at(other).lods)
                            if (l.index == 0 && !l.instances.empty()) { l.instances[0].emplace_back(style, "ce_cosmetic_" + hex16(style)); break; }
                        styles.push_back({other, pick, style, om.name});
                    }
            }
            CustomCosmetic c;
            c.styles = std::move(styles);
            c.pack = pack.id;
            c.pack_name = pack.name;
            c.name = item.name;
            c.slot = list_slot;
            c.location = item.location; // ==== props ====
            c.key = item.key;
            c.rope = item.rope;
            c.over_clothes = item.over_clothes;
            c.image = item.image;
            c.thumbnail = item.thumbnail;
            c.model = model_id;
            c.base_material = base;
            c.material = material;
            c.texture = texture;
            c.model_name = model->name;
            c.maps = item.maps;
            c.pbr = item.pbr;
            c.mesh = item.mesh;
            c.skin_mesh = item.skin_mesh;
            c.cloth = item.cloth;
            if (item.base_under) { // the variant drawn under the mesh: the one named (a variant of the model), else the item's base
                c.under_material = base;
                if (!item.base_under_material.empty()) {
                    const auto want = parse_id(item.base_under_material);
                    bool listed = false;
                    if (want) for (const auto& inst : l0->instances) for (const auto& [v, n] : inst) listed = listed || v == *want;
                    if (want && listed) c.under_material = *want;
                    else say(where + "\"base_under_material\" " + item.base_under_material + " is not one of " + model->name +
                             "'s variants (its base variant is drawn under it)");
                }
            }
            std::string style_names;
            for (const auto& s : c.styles) style_names += (style_names.empty() ? "" : ", ") + s.model_name;
            say("loaded " + where + model->slot + " " + model->name + " (0x" + hex16(model_id) + "), from variant 0x" + hex16(base) +
                ", item 0x" + hex16(material) + (c.styles.empty() ? std::string() : "; wear styles: " + style_names) +
                (c.mesh.empty() ? std::string() : "; its own mesh " + c.mesh.filename().string()) +
                (c.under_material ? " over " + model->name + " variant 0x" + hex16(c.under_material) : std::string()) +
                (c.slot != model->slot ? "; in the " + c.slot + " list" + (c.location.empty() ? std::string() : " (" + c.location + ")") : std::string()) +
                (c.rope ? "; rope cloth" : "") + (c.over_clothes ? "; over the clothes" : ""));
            items.push_back(std::move(c));
        }
    // ==== props ==== a "style_of" entry joins the item it names (same pack): one grid entry, its wear styles in Edit Clothing
    for (const auto& pack : packs)
        for (const auto& item : pack.items) {
            if (item.style_of.empty() || item.wear_style) continue;
            auto self = std::find_if(items.begin(), items.end(), [&](const auto& c) { return c.pack == pack.id && c.key == item.key; });
            if (self == items.end()) continue;
            const auto parent = std::find_if(items.begin(), items.end(), [&](const auto& c) { return c.pack == pack.id && c.key == item.style_of; });
            if (parent == items.end()) { say(pack.id + " \"" + item.name + "\": its item \"" + item.style_of + "\" did not load: listed as an item of its own"); continue; }
            if (parent->slot != self->slot) { say(pack.id + " \"" + item.name + "\": not in the list of \"" + item.style_of + "\" (" + parent->slot + "): an item of its own"); continue; }
            self->style_parent = parent->material;
        }
    // ==== mesh wear styles ==== (HOST, user 2026-11-29: "crop top is done have it has a option on the normal shirt as, it uses the
    // same uv as") a new model: the base model's copy (slot, attributes and every LOD's variants, the pack items made on it
    // included), which add_custom_cosmetic_parts fills with the base model's parts and CasLiveSkater draws with the entry's mesh
    std::vector<CustomCosmeticModel> models;
    for (const auto& pack : packs)
        for (const auto& item : pack.items) {
            if (!item.wear_style) continue;
            const auto where = pack.id + " \"" + item.name + "\": ";
            std::uint64_t model_id = 0;
            const CasDbModel* model = resolve(item, where, model_id);
            if (!model) continue;
            if (model->slot != "OuterTorso" && model->slot != "Pants" && model->slot != "Hat") {
                say(where + "a wear style is for a top, pants or a hat (Edit Skater folds only their styles into one item), not " +
                    model->slot + " " + model->name);
                continue;
            }
            if (is_custom_cosmetic_model(model_id)) { say(where + "is a style of another pack's wear style"); continue; }
            const auto* l0 = lod0(*model);
            if (!l0 || l0->instances.empty()) { say(where + "the model " + model->name + " has no LOD 0 materials"); continue; }
            const std::uint64_t id = custom_cosmetic_model_tag | (fnv1a64(pack.id + '\n' + item.key + '\n' + hex16(model_id)) & 0x0000FFFFFFFFFFFFull);
            if (db.models.contains(id)) { say(where + "is the same wear style as one already loaded (same pack id, entry and model)"); continue; }
            CustomCosmeticModel m;
            m.pack = pack.id;
            m.name = item.name;
            m.slot = model->slot;
            m.model = id;
            m.base_model = model_id;
            m.model_name = model->name + "__" + lower(item.key);
            m.base_name = model->name;
            m.mesh = item.mesh;
            m.skin_mesh = item.skin_mesh;
            m.cloth = item.cloth;
            m.key = item.key;
            std::vector<std::uint64_t> seen;
            for (const auto& inst : l0->instances)
                for (const auto& [v, n] : inst)
                    if (std::find(seen.begin(), seen.end(), v) == seen.end()) seen.push_back(v);
            m.variants = seen.size();
            CasDbModel copy = *model;
            copy.name = m.model_name;
            db.models.emplace(id, std::move(copy));
            db.model_order.push_back(id);
            say("loaded " + where + "a wear style of " + m.slot + " " + m.base_name + " (0x" + hex16(model_id) + "), model 0x" + hex16(id) +
                ", " + std::to_string(m.variants) + " variants, its mesh " + m.mesh.filename().string() +
                (m.skin_mesh.empty() ? std::string() : ", its torso skin " + m.skin_mesh.filename().string()));
            models.push_back(std::move(m));
        }
    if (streamed) { // ==== online ==== added to the received items, never in place of this game's
        auto& s = streamed_registry();
        std::lock_guard lock(s.mutex);
        const auto n = items.size();
        for (auto& c : items) {
            const auto& kept = s.items.emplace_back(std::move(c));
            s.by_material[kept.material] = &kept;
            for (const auto& st : kept.styles) s.by_material[st.material] = &kept;
            s.by_texture[kept.texture] = &kept;
        }
        for (auto& m : models) {
            const auto& kept = s.models.emplace_back(std::move(m));
            s.by_model[kept.model] = &kept;
        }
        return n + models.size();
    }
    auto& r = registry();
    std::lock_guard lock(r.mutex);
    r.items = std::move(items);
    r.by_material.clear();
    r.by_texture.clear();
    for (std::size_t i = 0; i < r.items.size(); ++i) {
        r.by_material[r.items[i].material] = i;
        for (const auto& s : r.items[i].styles) r.by_material[s.material] = i; // its wear styles: the same item
        r.by_texture[r.items[i].texture] = i;
    }
    r.models = std::move(models);
    r.by_model.clear();
    for (std::size_t i = 0; i < r.models.size(); ++i) r.by_model[r.models[i].model] = i;
    return r.items.size();
}
} // namespace

std::size_t add_custom_cosmetic_parts(cac::PartDb& parts) {
    auto& r = registry();
    std::lock_guard lock(r.mutex);
    std::size_t added = 0;
    // the item's part (its wear-style group's default) and its wear styles' (the same group, listed under it in Edit Clothing)
    const auto add_part = [&](const cac::Part& base, const std::string& material, const std::string& group, bool primary,
                              const std::string& thumbnail, const CustomCosmetic* item = nullptr) {
        cac::Part p = base;
        p.index = -1;
        p.material = material;
        if (item) { // ==== props ==== another list than its model's: that slot, a piercing's place
            for (int s = 0; s < cac::slot_count; ++s)
                if (item->slot == cac::slot_name(s) && s != p.slot) {
                    p.slot = s;
                    p.flags[cac::is_skinned] = 0; // (a head or arms lending their skeleton and shape: the item is no skin of the body)
                }
            if (!item->location.empty()) p.fields[cac::location] = parts.add_string(item->location);
        }
        p.cost = 0;
        p.flags[cac::is_colourizable] = 1; // ==== hex colours ==== (HOST) the colour row tints the whole image (cas_live_skater)
        p.flags[cac::is_default] = 0;
        p.flags[cac::is_default_wear_style] = primary ? 1 : 0;
        p.flags[cac::is_used_in_game] = 0;
        const auto own = parts.add_string(group);
        p.fields[cac::style_subcategory] = own;       // the item's own wear-style group: one grid entry, its styles under it
        p.fields[cac::material_variant_name] = own;
        p.fields[cac::alternate_material_name] = own; // GetInGamePart finds itself (same ModelName and MaterialVariantName)
        p.fields[cac::unlock] = cac::missing16;       // never locked
        p.fields[cac::sponsor_unlock] = cac::missing16;
        p.fields[cac::description_id] = cac::missing16;
        p.thumbnail = thumbnail;
        parts.add_part(std::move(p));
    };
    for (const auto& c : r.items) {
        const auto model = hex16(c.model), material = hex16(c.material);
        if (parts.find(model, material)) continue;
        const cac::Part* base = parts.find(model, hex16(c.base_material));
        if (!base) // another listed variant of the model gives the fit and the menu
            for (const auto& p : parts.parts)
                if (p.model == model && (!base || (base->flag(cac::is_used_in_game) && !p.flag(cac::is_used_in_game)))) base = &p;
        if (!base) {
            std::cout << "CUSTOM_COSMETICS " << c.pack << " \"" << c.name << "\": " << c.model_name
                      << " is not in Edit Skater's part table (the game never lists it): not added\n";
            continue;
        }
        // ==== props ==== a "style_of" entry: in its item's group, not its default (the grid shows the item, Edit Clothing the style)
        const auto group = "ce_cosmetic_" + (c.style_parent ? hex16(c.style_parent) : material),
                   thumbnail = std::string(custom_cosmetic_thumbnail_prefix) + material;
        add_part(*base, material, group, c.style_parent == 0, thumbnail, &c);
        ++added;
        for (const auto& s : c.styles) // a style whose retail part is not in the table (a pack not installed) is left out
            if (const auto* style_base = parts.find(hex16(s.model), hex16(s.base_material));
                style_base && !parts.find(hex16(s.model), hex16(s.material)))
                add_part(*style_base, hex16(s.material), group, false, thumbnail);
    }
    if (added) std::cout << "CUSTOM_COSMETICS " << added << " items in Edit Skater\n";
    // ==== mesh wear styles ==== every listed part of the base model (its retail variants, the pack items on it and their styles there)
    // once more on the style's model: the same material, flags and fit, in the part's own wear-style group but not its default, so
    // the grid keeps one entry and Edit Clothing's wear style row offers the new shape. A part without a group (a top without a
    // StyleSubcategory) gets one with its style, itself the default. A pack item with a mesh of its own has no such style.
    for (const auto& m : r.models) {
        const auto base = hex16(m.base_model), model = hex16(m.model);
        const auto count = parts.parts.size();
        std::size_t n = 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (parts.parts[i].model != base || parts.parts[i].flag(cac::is_used_in_game)) continue;
            const auto material = std::strtoull(parts.parts[i].material.c_str(), nullptr, 16);
            if (const auto c = r.by_material.find(material); c != r.by_material.end() && !r.items[c->second].mesh.empty()) continue;
            if (parts.find(model, parts.parts[i].material)) continue;
            if (parts.wear_style_group(parts.parts[i]) == cac::missing16) {
                parts.parts[i].fields[cac::style_subcategory] = parts.add_string("ce_style_" + parts.parts[i].material);
                parts.parts[i].flags[cac::is_default_wear_style] = 1;
            }
            cac::Part q = parts.parts[i];
            q.index = -1;
            q.model = model;
            q.flags[cac::is_default] = 0;
            q.flags[cac::is_default_wear_style] = 0;
            parts.add_part(std::move(q));
            ++n;
        }
        std::cout << "CUSTOM_COSMETICS " << m.pack << " \"" << m.name << "\": a wear style of " << n << " " << m.base_name
                  << " parts in Edit Skater\n";
    }
    return added;
}

std::span<const CustomCosmetic> custom_cosmetics() { return registry().items; }
std::span<const CustomCosmeticModel> custom_cosmetic_models() { return registry().models; }

const CustomCosmeticModel* custom_cosmetic_model(std::uint64_t model) {
    if (!is_custom_cosmetic_model(model)) return nullptr;
    {
        auto& r = registry();
        std::lock_guard lock(r.mutex);
        if (const auto i = r.by_model.find(model); i != r.by_model.end()) return &r.models[i->second];
    }
    auto& s = streamed_registry(); // ==== online ==== a received item
    std::lock_guard lock(s.mutex);
    const auto i = s.by_model.find(model);
    return i == s.by_model.end() ? nullptr : i->second;
}
const CustomCosmeticModel* custom_cosmetic_model(std::string_view model_hex) {
    const auto id = parse_id(model_hex);
    return id ? custom_cosmetic_model(*id) : nullptr;
}
std::optional<CustomCosmeticShape> custom_cosmetic_shape(std::uint64_t model, std::uint64_t material) {
    constexpr std::uint64_t low48 = 0x0000FFFFFFFFFFFFull, cloth_tag = 0xCE5Full << 48; // ropa::host_cloth_key_tag
    if (const auto* m = custom_cosmetic_model(model))
        return CustomCosmeticShape{m->mesh, m->skin_mesh, m->name, m->cloth, cloth_tag | (m->model & low48)};
    if (const auto* c = custom_cosmetic_by_material(material); c && !c->mesh.empty())
        return CustomCosmeticShape{c->mesh, c->skin_mesh, c->name, c->cloth, cloth_tag | (c->material & low48), c->rope, c->over_clothes};
    return std::nullopt;
}

const CustomCosmetic* custom_cosmetic_by_material(std::uint64_t material) {
    if (!is_custom_cosmetic_material(material)) return nullptr;
    {
        auto& r = registry();
        std::lock_guard lock(r.mutex);
        if (const auto i = r.by_material.find(material); i != r.by_material.end()) return &r.items[i->second];
    }
    auto& s = streamed_registry(); // ==== online ==== a received item
    std::lock_guard lock(s.mutex);
    const auto i = s.by_material.find(material);
    return i == s.by_material.end() ? nullptr : i->second;
}
const CustomCosmetic* custom_cosmetic_by_material(std::string_view material_hex) {
    const auto id = parse_id(material_hex);
    return id ? custom_cosmetic_by_material(*id) : nullptr;
}

std::optional<SkateTexture> load_custom_cosmetic_texture(std::uint64_t texture) {
    if (!is_custom_cosmetic_texture(texture)) return std::nullopt;
    const auto* item = custom_cosmetic_by_texture(texture); // this game's, else a received one (both kept in place)
    if (!item) return std::nullopt;
    const std::filesystem::path image = item->image;
    auto full = decode_image_file(image, 0, 0);
    if (!full) return std::nullopt;
    const auto w = pow2_floor(full->width, 2048), h = pow2_floor(full->height, 2048);
    if (w == full->width && h == full->height) { full->name = "custom_cosmetic_" + hex16(texture); return full; }
    auto scaled = decode_image_file(image, w, h);
    if (scaled) scaled->name = "custom_cosmetic_" + hex16(texture);
    return scaled;
}

const CustomCosmetic* custom_cosmetic_by_texture(std::uint64_t texture) {
    if (!is_custom_cosmetic_texture(texture)) return nullptr;
    {
        auto& r = registry();
        std::lock_guard lock(r.mutex);
        if (const auto i = r.by_texture.find(texture); i != r.by_texture.end()) return &r.items[i->second];
    }
    auto& s = streamed_registry(); // ==== online ==== a received item
    std::lock_guard lock(s.mutex);
    const auto i = s.by_texture.find(texture);
    return i == s.by_texture.end() ? nullptr : i->second;
}

void copy_custom_cosmetic_gloss(SkateTexture& image, const SkateTexture& retail) {
    if (!image.width || !image.height || !retail.width || !retail.height) return;
    if (retail.rgba.size() < std::size_t(retail.width) * retail.height * 4 || image.rgba.size() < std::size_t(image.width) * image.height * 4) return;
    const auto at = [&](std::uint32_t x, std::uint32_t y) { return float(retail.rgba[(std::size_t(y) * retail.width + x) * 4 + 3]); };
    for (std::uint32_t y = 0; y < image.height; ++y) {
        // pixel centres: (y + 0.5) / h of the image is (v * rh - 0.5) in the retail map's texels (clamped at the edges)
        const float fy = std::clamp((y + .5f) * retail.height / image.height - .5f, 0.f, float(retail.height - 1));
        const auto y0 = static_cast<std::uint32_t>(fy), y1 = std::min(y0 + 1, retail.height - 1);
        const float ty = fy - y0;
        for (std::uint32_t x = 0; x < image.width; ++x) {
            const float fx = std::clamp((x + .5f) * retail.width / image.width - .5f, 0.f, float(retail.width - 1));
            const auto x0 = static_cast<std::uint32_t>(fx), x1 = std::min(x0 + 1, retail.width - 1);
            const float tx = fx - x0;
            const float a = (at(x0, y0) * (1 - tx) + at(x1, y0) * tx) * (1 - ty) + (at(x0, y1) * (1 - tx) + at(x1, y1) * tx) * ty;
            image.rgba[(std::size_t(y) * image.width + x) * 4 + 3] = static_cast<std::uint8_t>(std::clamp(a + .5f, 0.f, 255.f));
        }
    }
}

namespace {
// ==== cached builds ==== the version of the rules an item is built by: a change here rebuilds every cached skater with custom items
// (2: the game's shading takes the retail variant's gloss, copy_custom_cosmetic_gloss; 3: the meshes' files, mesh wear styles; 4:
// 2026-12-03, a mesh's second UV is its base's stamp chart, and the skin a shaped top leaves bare takes the upper tattoo)
constexpr int custom_cosmetics_build_version = 4;
// ==== foreign cosmetics ==== a Skate 2 / Skate 1 item is built by rules of the host too (their look and fit: foreign_cosmetics.hpp), so a
// skater wearing one is stamped with this version and built again when it changes (2: 2026-12-01, Skate 1's normal / gloss repack, the
// tops padded outside Skate 3's body at its fattest, Skate 1's body-shape morphs, the Skate 1 hair's scalp layer). A skater built before
// the stamp named its items too (custom_cosmetics_build_current: no stamp and a foreign item in its profile = built again). 3: 2026-12-01
// night, a top fitted per Body Shape end over the undershirt, arms and jeans (fit_garment) instead of padded for the fattest. 4: same
// night, the fit's check from the body's side (an arm between a sleeve's points) and a Skate 2 top brought from Skate 2's body onto
// Skate 3's first (retarget_garment: its women's shoulders). 5: same night, the fit no longer pushes points past the rim of an open
// body piece (on_open_edge: the women's pointy shoulders).
constexpr int foreign_cosmetics_build_version = 5;
bool is_foreign_item(std::uint64_t id) { return foreign_model_source(id) != CosmeticSource::skate3; }
// ==== full characters ==== the rules that build a character's skater (full_character.cpp): a change rebuilds the saved skaters
constexpr int full_character_build_version = 1;
bool is_stamped_item(std::uint64_t id) {
    return is_custom_cosmetic_material(id) || is_custom_cosmetic_model(id) || is_foreign_item(id) || is_full_character(id); // (full characters)
}
std::filesystem::path stamp_path(const std::filesystem::path& skater) {
    auto p = skater;
    p.replace_extension(".cosmetics.txt");
    return p;
}
std::string file_stamp(const std::filesystem::path& file) {
    if (file.empty()) return "-";
    std::error_code ec;
    const auto size = skate3::io::file_size(file, ec);
    if (ec) return "missing";
    const auto time = skate3::io::last_write_time(file, ec);
    std::ostringstream o;
    o << size << '@' << (ec ? 0 : static_cast<long long>(time.time_since_epoch().count()));
    return o.str();
}
} // namespace

std::string custom_cosmetics_build_stamp(std::span<const std::uint64_t> materials) {
    std::vector<std::uint64_t> ids;
    for (const auto m : materials) if (is_stamped_item(m)) ids.push_back(m);
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    if (ids.empty()) return {};
    std::ostringstream o;
    o << "custom-cosmetics " << custom_cosmetics_build_version << '\n';
    for (const auto id : ids) {
        o << hex16(id);
        if (is_foreign_item(id)) o << " foreign " << foreign_cosmetics_build_version; // ==== foreign cosmetics ====
        else if (const auto* c = custom_cosmetic_by_material(id)) {
            o << " base " << hex16(c->base_material) << (c->pbr ? " pbr" : " game") << (c->maps.normal_opengl ? " gl" : "");
            if (c->under_material) o << " under " << hex16(c->under_material);
            if (c->cloth > 0) o << " cloth " << c->cloth;
            for (const auto* f : {&c->image, &c->maps.normal, &c->maps.roughness, &c->maps.metallic, &c->maps.ao, &c->maps.emissive,
                                  &c->mesh, &c->skin_mesh})
                o << ' ' << file_stamp(*f);
        } else if (const auto* m = custom_cosmetic_model(id)) { // ==== mesh wear styles ====
            o << " style of " << hex16(m->base_model) << ' ' << file_stamp(m->mesh) << ' ' << file_stamp(m->skin_mesh);
            if (m->cloth > 0) o << " cloth " << m->cloth;
        } else if (const auto ch = full_character(id)) { // ==== full characters ==== its glb (and the rules that build it)
            o << " character " << full_character_build_version << (ch->female ? " female " : " male ") << file_stamp(ch->mesh);
        } else o << " gone";
        o << '\n';
    }
    return o.str();
}

void save_custom_cosmetics_build_stamp(const std::filesystem::path& skater, std::span<const std::uint64_t> materials) {
    const auto stamp = custom_cosmetics_build_stamp(materials);
    const auto path = stamp_path(skater);
    std::error_code ec;
    if (stamp.empty()) { skate3::io::remove(path, ec); return; }
    skate3::io::ofstream out(path, std::ios::binary);
    out << stamp;
}

bool custom_cosmetics_build_current(const std::filesystem::path& skater) {
    std::error_code ec;
    const auto path = stamp_path(skater);
    std::vector<std::uint64_t> ids;
    std::string had;
    if (skate3::io::is_regular_file(path, ec)) {
        skate3::io::ifstream in(path, std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        had = text.str();
        std::istringstream lines(had);
        for (std::string line; std::getline(lines, line);)
            if (const auto id = parse_id(line.substr(0, line.find(' '))); id && is_stamped_item(*id)) ids.push_back(*id);
        return !ids.empty() && custom_cosmetics_build_stamp(ids) == had;
    }
    // no stamp: built before the stamps, or without a custom item (the profile text it was built from says which, when it is kept)
    auto profile = skater;
    profile.replace_extension(".profile.txt");
    skate3::io::ifstream in(profile, std::ios::binary);
    if (!in) return true;
    for (std::string word; in >> word;)
        if (word.size() == 16)
            if (const auto id = parse_id(word); id && is_stamped_item(*id)) return false;
    return true;
}

CasPartMaterial build_custom_cosmetic_pbr_material(const CustomCosmetic& c, std::string_view slot) {
    auto base = load_custom_cosmetic_texture(c.texture);
    if (!base) throw std::runtime_error("the custom cosmetic image " + c.image.string() + " cannot be read");
    const std::string material = "Retail_" + std::string(slot);
    // a map at powers of two of at most 2048 a side (its own size), or at w x h
    const auto map = [&](const std::filesystem::path& file, std::uint32_t w = 0, std::uint32_t h = 0) -> std::optional<SkateTexture> {
        if (file.empty()) return std::nullopt;
        std::optional<SkateTexture> out;
        if (w && h) out = decode_image_file(file, w, h);
        else if (auto full = decode_image_file(file, 0, 0)) {
            const auto pw = pow2_floor(full->width, 2048), ph = pow2_floor(full->height, 2048);
            out = pw == full->width && ph == full->height ? std::move(full) : decode_image_file(file, pw, ph);
        }
        if (!out) std::cout << "CUSTOM_COSMETICS " << c.pack << " \"" << c.name << "\": " << file.string() << " cannot be read (left out)\n";
        return out;
    };
    std::uint32_t flags = 4; // an occlusion / roughness / metallic map (always: the defaults fill what is missing)
    const auto normal = map(c.maps.normal);
    if (normal) flags |= 1u | (c.maps.normal_opengl ? 2u : 0u);
    SkateTexture orm;
    orm.width = base->width;
    orm.height = base->height;
    orm.rgba.resize(std::size_t(orm.width) * orm.height * 4);
    for (std::size_t i = 0; i < orm.rgba.size(); i += 4) { orm.rgba[i] = 255; orm.rgba[i + 1] = 204; orm.rgba[i + 2] = 0; orm.rgba[i + 3] = 255; }
    const auto pack = [&](const std::filesystem::path& file, int channel) {
        const auto m = map(file, orm.width, orm.height);
        if (!m) return;
        for (std::size_t i = 0; i < orm.rgba.size(); i += 4) orm.rgba[i + std::size_t(channel)] = m->rgba[i]; // the map's red (a grey map: its value)
    };
    pack(c.maps.ao, 0);
    pack(c.maps.roughness, 1);
    pack(c.maps.metallic, 2);
    const auto emissive = map(c.maps.emissive);
    if (emissive) flags |= 8u;
    // the strip (attach_material_maps patches words 2 and 3)
    std::array<std::uint32_t, pbr_strip_words> words{};
    words[0] = pbr_strip_magic;
    words[1] = flags;
    words[4] = std::bit_cast<std::uint32_t>(1.0f);
    SkateTexture strip;
    strip.width = pbr_strip_words;
    strip.height = 1;
    strip.rgba.resize(std::size_t(pbr_strip_words) * 4);
    for (std::size_t i = 0; i < words.size(); ++i) for (int b = 0; b < 4; ++b) strip.rgba[i * 4 + std::size_t(b)] = std::uint8_t(words[i] >> (8 * b));
    CasPartMaterial out;
    const auto add = [&](std::uint32_t kind, SkateTexture t, const char* suffix) {
        t.name = material + suffix;
        out.maps.push_back({material, kind, std::move(t)});
    };
    add(11, std::move(strip), "_params");
    out.albedo = *base;
    out.albedo.name = material + "_base";
    add(12, std::move(*base), "_base");
    if (normal) add(13, std::move(*normal), "_normal");
    add(14, std::move(orm), "_orm");
    if (emissive) add(15, std::move(*emissive), "_emissive");
    std::cout << "CUSTOM_COSMETICS " << c.pack << " \"" << c.name << "\": PBR " << out.albedo.width << " x " << out.albedo.height
              << (normal ? ", normal" : "") << (c.maps.roughness.empty() ? "" : ", roughness") << (c.maps.metallic.empty() ? "" : ", metallic")
              << (c.maps.ao.empty() ? "" : ", ao") << (emissive ? ", emissive" : "") << '\n';
    return out;
}

bool is_custom_cosmetic_thumbnail(std::string_view name) {
    return name.starts_with(custom_cosmetic_thumbnail_prefix) && parse_id(name.substr(custom_cosmetic_thumbnail_prefix.size())).has_value();
}
std::optional<SkateTexture> load_custom_cosmetic_thumbnail(std::string_view name, std::uint32_t width, std::uint32_t height) {
    if (!is_custom_cosmetic_thumbnail(name) || !width || !height) return std::nullopt;
    std::filesystem::path file;
    if (const auto* c = custom_cosmetic_by_material(name.substr(custom_cosmetic_thumbnail_prefix.size())))
        file = c->thumbnail.empty() ? c->image : c->thumbnail;
    else if (const auto id = parse_id(name.substr(custom_cosmetic_thumbnail_prefix.size())); id && is_full_character(*id)) // ==== full characters ====
        if (const auto ch = full_character(*id)) file = ch->thumbnail;
    if (file.empty()) return std::nullopt;
    // fitted, centred on a transparent square: the grid's slots are square and a deck or shirt sheet is not
    auto full = decode_image_file(file, 0, 0);
    if (!full) return std::nullopt;
    const double fit = std::min(double(width) / full->width, double(height) / full->height);
    const auto fw = std::clamp(static_cast<std::uint32_t>(full->width * fit + .5), 1u, width);
    const auto fh = std::clamp(static_cast<std::uint32_t>(full->height * fit + .5), 1u, height);
    auto fitted = decode_image_file(file, fw, fh);
    if (!fitted) return std::nullopt;
    SkateTexture out;
    out.name = std::string(name);
    out.width = width;
    out.height = height;
    out.rgba.assign(std::size_t(width) * height * 4, 0);
    const auto left = (width - fw) / 2, top = (height - fh) / 2;
    for (std::uint32_t y = 0; y < fh; ++y)
        std::copy_n(fitted->rgba.data() + std::size_t(y) * fw * 4, std::size_t(fw) * 4, out.rgba.data() + (std::size_t(top + y) * width + left) * 4);
    return out;
}

#ifdef _WIN32
namespace {
// The decoder's first frame as RGBA8 (scaled to width x height; 0 x 0: its own size, at most 4096 a side): the end of decode_image_file / decode_image_memory.
std::optional<SkateTexture> decode_first_frame(Microsoft::WRL::ComPtr<IWICImagingFactory> factory, Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder,
                                               std::string name, std::uint32_t width, std::uint32_t height);
}
#endif

std::optional<SkateTexture> decode_image_memory(std::span<const unsigned char> bytes, std::uint32_t width, std::uint32_t height) {
#ifdef _WIN32
    if (bytes.empty() || bytes.size() > 256u * 1024u * 1024u) return std::nullopt;
    const Com com;
    if (!com.ok()) return std::nullopt;
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()), static_cast<DWORD>(bytes.size()))) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)))
        return std::nullopt;
    return decode_first_frame(factory, decoder, "memory", width, height);
#else
    (void)bytes; (void)width; (void)height;
    return std::nullopt;
#endif
}

std::optional<SkateTexture> decode_image_file(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height) {
#ifdef _WIN32
    std::error_code ec;
    if (!skate3::io::is_regular_file(path, ec) || skate3::io::file_size(path, ec) > 256u * 1024u * 1024u) return std::nullopt;
    const Com com;
    if (!com.ok()) return std::nullopt;
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(skate3::io::long_path(path).c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, &decoder)))
        return std::nullopt;
    return decode_first_frame(factory, decoder, path.filename().string(), width, height);
#else
    (void)path; (void)width; (void)height;
    return std::nullopt;
#endif
}

#ifdef _WIN32
namespace {
std::optional<SkateTexture> decode_first_frame(Microsoft::WRL::ComPtr<IWICImagingFactory> factory, Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder,
                                               std::string name, std::uint32_t width, std::uint32_t height) {
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;
    UINT w = 0, h = 0;
    if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > 16384 || h > 16384)
        return std::nullopt;
    if (!width || !height) {
        width = w; height = h;
        while (width > 4096 || height > 4096) { width = std::max(1u, width / 2); height = std::max(1u, height / 2); }
    }
    IWICBitmapSource* source = frame.Get();
    if (width != w || height != h) {
        if (FAILED(factory->CreateBitmapScaler(&scaler)) || FAILED(scaler->Initialize(frame.Get(), width, height, WICBitmapInterpolationModeFant)))
            return std::nullopt;
        source = scaler.Get();
    }
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        return std::nullopt;
    SkateTexture out;
    out.name = std::move(name);
    out.width = width;
    out.height = height;
    out.rgba.resize(std::size_t(width) * height * 4);
    if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(out.rgba.size()), out.rgba.data()))) return std::nullopt;
    return out;
}
} // namespace
#endif

bool has_image_resource(std::string_view name) {
#ifdef _WIN32
    return FindResourceA(GetModuleHandleW(nullptr), std::string(name).c_str(), MAKEINTRESOURCEA(10)) != nullptr; // RT_RCDATA
#else
    (void)name;
    return false;
#endif
}

std::optional<SkateTexture> decode_image_resource(std::string_view name, std::uint32_t width, std::uint32_t height) {
#ifdef _WIN32
    const std::string id(name);
    const HMODULE exe = GetModuleHandleW(nullptr);
    const HRSRC found = FindResourceA(exe, id.c_str(), MAKEINTRESOURCEA(10)); // RT_RCDATA
    if (!found) return std::nullopt;
    const HGLOBAL loaded = LoadResource(exe, found);
    const DWORD size = SizeofResource(exe, found);
    const void* bytes = loaded ? LockResource(loaded) : nullptr;
    if (!bytes || !size) return std::nullopt;
    const Com com;
    if (!com.ok()) return std::nullopt;
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;
    UINT w = 0, h = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(static_cast<BYTE*>(const_cast<void*>(bytes)), size)) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > 4096 || h > 4096)
        return std::nullopt;
    if (!width || !height) { width = w; height = h; }
    IWICBitmapSource* source = frame.Get();
    if (width != w || height != h) {
        if (FAILED(factory->CreateBitmapScaler(&scaler)) || FAILED(scaler->Initialize(frame.Get(), width, height, WICBitmapInterpolationModeFant)))
            return std::nullopt;
        source = scaler.Get();
    }
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        return std::nullopt;
    SkateTexture out;
    out.name = id;
    out.width = width;
    out.height = height;
    out.rgba.resize(std::size_t(width) * height * 4);
    if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(out.rgba.size()), out.rgba.data()))) return std::nullopt;
    return out;
#else
    (void)name; (void)width; (void)height;
    return std::nullopt;
#endif
}

bool write_png_file(const std::filesystem::path& path, const SkateTexture& image) {
#ifdef _WIN32
    if (!image.width || !image.height || image.rgba.size() < std::size_t(image.width) * image.height * 4) return false;
    std::error_code ec;
    if (path.has_parent_path()) skate3::io::create_directories(path.parent_path(), ec);
    const Com com;
    if (!com.ok()) return false;
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA; // the PNG encoder's native 32-bit layout
    std::vector<std::uint8_t> bgra(image.rgba.begin(), image.rgba.begin() + std::size_t(image.width) * image.height * 4);
    for (std::size_t i = 0; i < bgra.size(); i += 4) std::swap(bgra[i], bgra[i + 2]);
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromFilename(skate3::io::long_path(path).c_str(), GENERIC_WRITE)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->SetSize(image.width, image.height)) || FAILED(frame->SetPixelFormat(&format)) ||
        format != GUID_WICPixelFormat32bppBGRA ||
        FAILED(frame->WritePixels(image.height, image.width * 4, static_cast<UINT>(bgra.size()), bgra.data())) ||
        FAILED(frame->Commit()) || FAILED(encoder->Commit()))
        return false;
    return true;
#else
    (void)path; (void)image;
    return false;
#endif
}

} // namespace skate3::assets

// ==== meshes ==== (HOST, user 2026-11-29: "were gonna add new clothing today like skirts and a different style of shirt") an
// item's own shape: a glTF binary (Blender's export) read into the game's part geometry.
namespace skate3::assets {
namespace {
struct Glb {
    Json json;
    std::vector<std::uint8_t> bin;
};
Glb read_glb(const std::filesystem::path& path) {
    skate3::io::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot be read");
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const auto u32 = [&](std::size_t at) {
        if (at + 4 > bytes.size()) throw std::runtime_error("truncated");
        std::uint32_t v;
        std::memcpy(&v, bytes.data() + at, 4);
        return v;
    };
    if (bytes.size() < 20 || u32(0) != 0x46546C67u) throw std::runtime_error("not a glTF binary (.glb)");
    if (u32(4) != 2) throw std::runtime_error("glTF version " + std::to_string(u32(4)) + " (2 is read)");
    Glb out;
    bool json = false;
    for (std::size_t at = 12; at + 8 <= bytes.size();) {
        const std::size_t len = u32(at), type = u32(at + 4);
        if (at + 8 + len > bytes.size()) throw std::runtime_error("truncated chunk");
        const auto* data = bytes.data() + at + 8;
        if (type == 0x4E4F534Au) {
            try { out.json = JsonReader(std::string_view(reinterpret_cast<const char*>(data), len)).document(); }
            catch (const std::exception& e) { throw std::runtime_error(std::string("its JSON: ") + e.what()); }
            json = true;
        } else if (type == 0x004E4942u && out.bin.empty()) out.bin.assign(data, data + len);
        at += 8 + ((len + 3) & ~std::size_t{3});
    }
    if (!json) throw std::runtime_error("no JSON chunk");
    return out;
}
double number(const Json* j, double fallback = 0.0) { return j && std::holds_alternative<double>(j->v) ? std::get<double>(j->v) : fallback; }
// A count, offset or stride of a glb: a whole number that fits the file (a glb is under 4 GiB), so the size sums below cannot wrap.
std::size_t whole(const Json* j) {
    const double v = number(j);
    if (!(v >= 0.0 && v <= 4294967295.0)) throw std::runtime_error("a count or offset out of range");
    return static_cast<std::size_t>(v);
}
const Json& entry(const Json& j, const char* list, double index) {
    const auto* a = j.at(list);
    const auto i = static_cast<std::size_t>(index);
    if (!a || !a->arr() || index < 0 || i >= a->arr()->size()) throw std::runtime_error(std::string("no ") + list + " " + std::to_string(i));
    return (*a->arr())[i];
}
// An accessor's values as doubles, `width` per element (normalized integers as 0..1 / -1..1).
std::vector<double> accessor(const Glb& g, double index, std::size_t width) {
    const auto& a = entry(g.json, "accessors", index);
    const auto count = whole(a.at("count"));
    const auto type = a.at("type") && a.at("type")->str() ? *a.at("type")->str() : std::string();
    const std::size_t comps = type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : type == "VEC4" ? 4 : type == "MAT4" ? 16 : 0;
    if (comps != width) throw std::runtime_error("an accessor is " + type + " where " + std::to_string(width) + " components were expected");
    const int ct = static_cast<int>(number(a.at("componentType")));
    const std::size_t size = ct == 5126 || ct == 5125 ? 4 : ct == 5123 || ct == 5122 ? 2 : ct == 5121 || ct == 5120 ? 1 : 0;
    if (!size) throw std::runtime_error("an accessor's component type " + std::to_string(ct));
    const auto* norm = a.at("normalized");
    const bool normalized = norm && std::holds_alternative<bool>(norm->v) && std::get<bool>(norm->v);
    std::vector<double> out(count * width, 0.0);
    if (!a.at("bufferView")) return out; // all zero (sparse accessors are not read)
    const auto& view = entry(g.json, "bufferViews", number(a.at("bufferView")));
    if (number(view.at("buffer")) != 0) throw std::runtime_error("an external buffer (export a .glb: one file)");
    const auto base = whole(view.at("byteOffset")) + whole(a.at("byteOffset"));
    const auto stride = view.at("byteStride") ? whole(view.at("byteStride")) : size * width;
    if (count && base + (count - 1) * stride + size * width > g.bin.size()) throw std::runtime_error("an accessor runs past the buffer");
    for (std::size_t i = 0; i < count; ++i)
        for (std::size_t k = 0; k < width; ++k) {
            const auto* p = g.bin.data() + base + i * stride + k * size;
            double v = 0;
            switch (ct) {
            case 5126: { float f; std::memcpy(&f, p, 4); v = f; break; }
            case 5125: { std::uint32_t u; std::memcpy(&u, p, 4); v = u; break; }
            case 5123: { std::uint16_t u; std::memcpy(&u, p, 2); v = normalized ? u / 65535.0 : u; break; }
            case 5122: { std::int16_t s; std::memcpy(&s, p, 2); v = normalized ? std::max(s / 32767.0, -1.0) : s; break; }
            case 5121: v = normalized ? p[0] / 255.0 : p[0]; break;
            default: { const auto s = static_cast<std::int8_t>(p[0]); v = normalized ? std::max(s / 127.0, -1.0) : s; }
            }
            out[i * width + k] = v;
        }
    return out;
}
using V3 = std::array<float, 3>;
V3 sub3(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 cross3(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float dot3(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 unit3(V3 a) {
    const float l = std::sqrt(dot3(a, a));
    if (l > 1e-12f) for (auto& c : a) c /= l;
    return a;
}
V3 pos3(const SkateVertex& v) { return {v.position[0], v.position[1], v.position[2]}; }
// A native-frame vertex's normal: cross(T, B) (T in `normal`, B in decal_uv + the tangent_frame bytes).
V3 frame_normal(const SkateVertex& v) {
    float bz;
    std::memcpy(&bz, v.tangent_frame, sizeof bz);
    return unit3(cross3({v.normal[0], v.normal[1], v.normal[2]}, {v.decal_uv[0], v.decal_uv[1], bz}));
}
// +1 when triangles turn counter-clockwise about their corners' normals, -1 clockwise (the sign of the summed agreement).
float winding(const std::vector<V3>& p, const std::vector<std::uint32_t>& idx, const std::vector<V3>& n) {
    double sum = 0;
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        sum += dot3(cross3(sub3(p[idx[t + 1]], p[idx[t]]), sub3(p[idx[t + 2]], p[idx[t]])), n[idx[t]]);
    return sum >= 0 ? 1.f : -1.f;
}
std::string upper_name(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}
// glTF node transforms (column-major 4x4)
using M4 = std::array<double, 16>;
M4 identity4() { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }
M4 mul4(const M4& a, const M4& b) {
    M4 r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            double s = 0;
            for (int k = 0; k < 4; ++k) s += a[std::size_t(k * 4 + row)] * b[std::size_t(c * 4 + k)];
            r[std::size_t(c * 4 + row)] = s;
        }
    return r;
}
M4 local4(const Json& node) {
    if (const auto* m = node.at("matrix"); m && m->arr() && m->arr()->size() == 16) {
        M4 r{};
        for (std::size_t i = 0; i < 16; ++i) r[i] = number(&(*m->arr())[i]);
        return r;
    }
    const auto vec = [&](const char* key, std::array<double, 4> fallback) {
        if (const auto* v = node.at(key); v && v->arr())
            for (std::size_t i = 0; i < std::min<std::size_t>(4, v->arr()->size()); ++i) fallback[i] = number(&(*v->arr())[i]);
        return fallback;
    };
    const auto t = vec("translation", {0, 0, 0, 0}), q = vec("rotation", {0, 0, 0, 1}), s = vec("scale", {1, 1, 1, 0});
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    return {(1 - 2 * (y * y + z * z)) * s[0], (2 * (x * y + z * w)) * s[0], (2 * (x * z - y * w)) * s[0], 0,
            (2 * (x * y - z * w)) * s[1], (1 - 2 * (x * x + z * z)) * s[1], (2 * (y * z + x * w)) * s[1], 0,
            (2 * (x * z + y * w)) * s[2], (2 * (y * z - x * w)) * s[2], (1 - 2 * (x * x + y * y)) * s[2], 0,
            t[0], t[1], t[2], 1};
}
} // namespace

CasPartGeometry build_custom_cosmetic_geometry(const CustomCosmetic& item, const CasPartGeometry& base,
                                               std::span<const CasPartGeometry* const> bones) {
    return build_custom_cosmetic_geometry(item.mesh, item.name, base, bones);
}
// ==== online ==== (custom items between players) the mesh as build_custom_cosmetic_geometry reads it, before it meets the game's
// joints: online_items.hpp sends these arrays, a received item's mesh is written back from them
CustomCosmeticMesh read_custom_cosmetic_mesh(const std::filesystem::path& mesh_file) {
    const auto g = read_glb(mesh_file);
    const auto* nodes = g.json.at("nodes");
    if (!nodes || !nodes->arr()) throw std::runtime_error("no nodes");
    const auto& list = *nodes->arr();
    // the mesh: the first node with a mesh and a skin, else the first with a mesh
    std::size_t at = SIZE_MAX;
    for (std::size_t n = 0; n < list.size(); ++n)
        if (list[n].at("mesh") && (at == SIZE_MAX || (list[n].at("skin") && !list[at].at("skin")))) at = n;
    if (at == SIZE_MAX) throw std::runtime_error("no mesh");
    const auto& node = list[at];
    const bool skinned = node.at("skin") != nullptr;
    // an unskinned mesh is placed by its nodes (a skinned one is in the skeleton's space: glTF ignores its node's transform)
    M4 place = identity4();
    if (!skinned) {
        std::vector<std::size_t> parent(list.size(), SIZE_MAX);
        for (std::size_t n = 0; n < list.size(); ++n)
            if (const auto* kids = list[n].at("children"); kids && kids->arr())
                for (const auto& k : *kids->arr()) if (const auto c = static_cast<std::size_t>(number(&k)); c < list.size()) parent[c] = n;
        for (std::size_t n = at, guard = 0; n != SIZE_MAX && guard < list.size(); n = parent[n], ++guard) place = mul4(local4(list[n]), place);
    }
    // its skin's joints by name: the game's joints (the base model's first, else any of `bones`) with the game's inverse binds
    std::vector<std::string> glb_joint;
    if (skinned) {
        const auto& skin = entry(g.json, "skins", number(node.at("skin")));
        if (const auto* js = skin.at("joints"); js && js->arr())
            for (const auto& j : *js->arr()) {
                const auto& jn = entry(g.json, "nodes", number(&j));
                glb_joint.push_back(jn.at("name") && jn.at("name")->str() ? *jn.at("name")->str() : std::string());
            }
    }
    // the triangles of every primitive
    std::vector<V3> p, n;
    std::vector<std::array<float, 2>> uv;
    std::vector<std::array<int, 4>> vj;
    std::vector<std::array<float, 4>> vw;
    std::vector<std::uint32_t> idx;
    bool have_normals = true;
    const auto& mesh = entry(g.json, "meshes", number(node.at("mesh")));
    const auto* prims = mesh.at("primitives");
    if (!prims || !prims->arr() || prims->arr()->empty()) throw std::runtime_error("the mesh has no primitives");
    for (const auto& prim : *prims->arr()) {
        if (number(prim.at("mode"), 4) != 4) throw std::runtime_error("a primitive is not triangles");
        const auto* attr = prim.at("attributes");
        if (!attr || !attr->at("POSITION")) throw std::runtime_error("a primitive has no POSITION");
        if (!attr->at("TEXCOORD_0")) throw std::runtime_error("a primitive has no UVs (TEXCOORD_0): unwrap it in Blender");
        const auto P = accessor(g, number(attr->at("POSITION")), 3);
        const auto T = accessor(g, number(attr->at("TEXCOORD_0")), 2);
        const auto count = P.size() / 3;
        if (T.size() / 2 != count) throw std::runtime_error("UVs and positions differ in count");
        std::vector<double> N, J, W;
        if (attr->at("NORMAL")) N = accessor(g, number(attr->at("NORMAL")), 3); else have_normals = false;
        if (skinned && attr->at("JOINTS_0") && attr->at("WEIGHTS_0")) { J = accessor(g, number(attr->at("JOINTS_0")), 4); W = accessor(g, number(attr->at("WEIGHTS_0")), 4); }
        const auto first = static_cast<std::uint32_t>(p.size());
        for (std::size_t i = 0; i < count; ++i) {
            const double x = P[3 * i], y = P[3 * i + 1], z = P[3 * i + 2];
            p.push_back({static_cast<float>(place[0] * x + place[4] * y + place[8] * z + place[12]),
                         static_cast<float>(place[1] * x + place[5] * y + place[9] * z + place[13]),
                         static_cast<float>(place[2] * x + place[6] * y + place[10] * z + place[14])});
            if (N.size() == 3 * count) {
                const double a = N[3 * i], b = N[3 * i + 1], c = N[3 * i + 2];
                n.push_back(unit3({static_cast<float>(place[0] * a + place[4] * b + place[8] * c), static_cast<float>(place[1] * a + place[5] * b + place[9] * c),
                                   static_cast<float>(place[2] * a + place[6] * b + place[10] * c)}));
            } else n.push_back({0, 0, 0});
            uv.push_back({static_cast<float>(T[2 * i]), static_cast<float>(T[2 * i + 1])});
            std::array<int, 4> j{-1, -1, -1, -1};
            std::array<float, 4> w{};
            if (J.size() == 4 * count)
                for (std::size_t k = 0; k < 4; ++k) {
                    const auto ji = static_cast<std::size_t>(J[4 * i + k]);
                    w[k] = static_cast<float>(std::max(0.0, W[4 * i + k]));
                    j[k] = w[k] > 0 && ji < glb_joint.size() ? static_cast<int>(ji) : -1;
                }
            vj.push_back(j);
            vw.push_back(w);
        }
        if (prim.at("indices")) {
            const auto I = accessor(g, number(prim.at("indices")), 1);
            for (const double v : I) {
                if (v < 0 || v >= static_cast<double>(count)) throw std::runtime_error("an index outside its primitive");
                idx.push_back(first + static_cast<std::uint32_t>(v));
            }
        } else for (std::uint32_t i = 0; i < count; ++i) idx.push_back(first + i);
    }
    if (idx.size() < 3 || idx.size() % 3) throw std::runtime_error("no triangles");
    if (!have_normals) { // smooth normals from the faces
        for (auto& v : n) v = {0, 0, 0};
        for (std::size_t t = 0; t + 2 < idx.size(); t += 3) {
            const auto f = cross3(sub3(p[idx[t + 1]], p[idx[t]]), sub3(p[idx[t + 2]], p[idx[t]]));
            for (int c = 0; c < 3; ++c) for (int k = 0; k < 3; ++k) n[idx[t + std::size_t(c)]][std::size_t(k)] += f[std::size_t(k)];
        }
        for (auto& v : n) v = unit3(v);
    }
    CustomCosmeticMesh out;
    out.joints = std::move(glb_joint);
    out.has_normals = have_normals;
    out.positions = std::move(p);
    out.normals = std::move(n);
    out.uvs = std::move(uv);
    out.joint_index = std::move(vj);
    out.weights = std::move(vw);
    out.indices = std::move(idx);
    return out;
}

// ==== full characters ==== (full_character.hpp) a character's .glb: its one skin, every mesh on it (a mesh parented to a bone without a
// skin rides that bone), its materials with their embedded images
FullCharacterGlb read_full_character_glb(const std::filesystem::path& file) {
    try {
        const auto g = read_glb(file);
        const auto* nodes_json = g.json.at("nodes");
        if (!nodes_json || !nodes_json->arr()) throw std::runtime_error("no nodes");
        const auto& nodes = *nodes_json->arr();
        const auto* skins = g.json.at("skins");
        if (!skins || !skins->arr() || skins->arr()->empty()) throw std::runtime_error("no armature (the character's meshes must be skinned to one)");
        if (skins->arr()->size() > 1) throw std::runtime_error("more than one armature (one skeleton for the whole character)");
        const auto& skin = (*skins->arr())[0];
        // the node tree: parents and world transforms
        std::vector<std::size_t> parent(nodes.size(), SIZE_MAX);
        for (std::size_t n = 0; n < nodes.size(); ++n)
            if (const auto* kids = nodes[n].at("children"); kids && kids->arr())
                for (const auto& k : *kids->arr())
                    if (const auto c = static_cast<std::size_t>(number(&k)); c < nodes.size()) parent[c] = n;
        const auto world = [&](std::size_t n) {
            M4 m = identity4();
            for (std::size_t at = n, guard = 0; at != SIZE_MAX && guard <= nodes.size(); at = parent[at], ++guard) m = mul4(local4(nodes[at]), m);
            return m;
        };
        // the joints, put parent first
        const auto* js = skin.at("joints");
        if (!js || !js->arr() || js->arr()->empty()) throw std::runtime_error("the armature has no bones");
        const std::size_t count = js->arr()->size();
        if (count > full_character_max_joints) throw std::runtime_error("the armature has " + std::to_string(count) + " bones (255 at most)");
        std::vector<std::size_t> node_of(count);
        std::unordered_map<std::size_t, std::size_t> joint_of_node;
        for (std::size_t j = 0; j < count; ++j) {
            node_of[j] = static_cast<std::size_t>(number(&(*js->arr())[j]));
            if (node_of[j] >= nodes.size()) throw std::runtime_error("a bone names a node the file has not");
            if (!joint_of_node.emplace(node_of[j], j).second) throw std::runtime_error("a bone is listed twice");
        }
        std::vector<std::int32_t> glb_parent(count, -1);
        for (std::size_t j = 0; j < count; ++j)
            for (std::size_t at = parent[node_of[j]], guard = 0; at != SIZE_MAX && guard <= nodes.size(); at = parent[at], ++guard)
                if (const auto it = joint_of_node.find(at); it != joint_of_node.end()) { glb_parent[j] = static_cast<std::int32_t>(it->second); break; }
        std::vector<std::int32_t> order_of(count, -1); // glb joint -> its place in parent-first order
        std::vector<std::size_t> order;
        for (std::size_t pass = 0; order.size() < count && pass <= count; ++pass)
            for (std::size_t j = 0; j < count; ++j)
                if (order_of[j] < 0 && (glb_parent[j] < 0 || order_of[static_cast<std::size_t>(glb_parent[j])] >= 0)) {
                    order_of[j] = static_cast<std::int32_t>(order.size());
                    order.push_back(j);
                }
        if (order.size() != count) throw std::runtime_error("the bones loop");
        std::vector<double> ibm;
        if (skin.at("inverseBindMatrices")) {
            ibm = accessor(g, number(skin.at("inverseBindMatrices")), 16);
            if (ibm.size() != count * 16) throw std::runtime_error("the armature's bind matrices do not match its bones");
        }
        FullCharacterGlb out;
        std::set<std::string> names;
        for (const auto j : order) {
            const auto& node = nodes[node_of[j]];
            auto& joint = out.joints.emplace_back();
            joint.name = node.at("name") && node.at("name")->str() ? *node.at("name")->str() : std::string();
            if (joint.name.empty() || joint.name.size() > 48 ||
                !std::all_of(joint.name.begin(), joint.name.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }))
                throw std::runtime_error("the bone \"" + joint.name + "\" must be named with 1 .. 48 letters, digits or _");
            if (!names.insert(upper_name(joint.name)).second) throw std::runtime_error("two bones are named \"" + joint.name + "\"");
            joint.parent = glb_parent[j] < 0 ? -1 : order_of[static_cast<std::size_t>(glb_parent[j])];
            if (!ibm.empty()) { // its rest: the inverse bind matrix's inverse
                const double* m = &ibm[j * 16];
                const double a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], gg = m[2], h = m[6], i = m[10];
                const double det = a * (e * i - f * h) - b * (d * i - f * gg) + c * (d * h - e * gg);
                if (std::abs(det) < 1e-12) throw std::runtime_error("the bone \"" + joint.name + "\" has a flat bind matrix");
                const double inv[9] = {(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det, (f * gg - d * i) / det, (a * i - c * gg) / det,
                                       (c * d - a * f) / det, (d * h - e * gg) / det, (b * gg - a * h) / det, (a * e - b * d) / det};
                const double t[3] = {m[12], m[13], m[14]};
                for (int k = 0; k < 3; ++k) joint.rest[std::size_t(k)] = static_cast<float>(-(inv[3 * k] * t[0] + inv[3 * k + 1] * t[1] + inv[3 * k + 2] * t[2]));
            } else {
                const auto w = world(node_of[j]);
                joint.rest = {static_cast<float>(w[12]), static_cast<float>(w[13]), static_cast<float>(w[14])};
            }
            for (const float c : joint.rest) if (!std::isfinite(c) || std::abs(c) > 10.f) throw std::runtime_error("the bone \"" + joint.name + "\" is more than 10 m out");
        }
        // the materials (as the primitives name them) and their images, decoded once each at powers of two, 2048 a side at most
        std::map<std::size_t, std::optional<SkateTexture>> images;
        const auto image = [&](const Json* info) -> std::optional<SkateTexture> {
            if (!info || !info->at("index")) return std::nullopt;
            const auto& tex = entry(g.json, "textures", number(info->at("index")));
            if (!tex.at("source")) return std::nullopt;
            const auto source = static_cast<std::size_t>(number(tex.at("source")));
            if (const auto it = images.find(source); it != images.end()) return it->second;
            const auto& img = entry(g.json, "images", static_cast<double>(source));
            std::optional<SkateTexture> decoded;
            if (img.at("bufferView")) {
                const auto& view = entry(g.json, "bufferViews", number(img.at("bufferView")));
                const auto at = whole(view.at("byteOffset")), len = whole(view.at("byteLength"));
                if (at + len > g.bin.size()) throw std::runtime_error("an image runs past the buffer");
                const std::span<const unsigned char> bytes(g.bin.data() + at, len);
                if (auto full = decode_image_memory(bytes, 0, 0)) {
                    const auto w = pow2_floor(full->width, full_character_max_image_side), h = pow2_floor(full->height, full_character_max_image_side);
                    decoded = w == full->width && h == full->height ? std::move(full) : decode_image_memory(bytes, w, h);
                }
            }
            if (!decoded) std::cout << "FULL_CHARACTER " << file.filename().string() << ": image " << source << " cannot be read (left out)\n";
            return images.emplace(source, std::move(decoded)).first->second;
        };
        std::map<std::int64_t, std::uint32_t> material_of; // glb material (-1: none) -> out.materials
        const auto material = [&](std::int64_t index) -> std::uint32_t {
            if (const auto it = material_of.find(index); it != material_of.end()) return it->second;
            if (out.materials.size() >= full_character_max_materials) throw std::runtime_error("more than 16 materials");
            FullCharacterGlb::Material m;
            if (index >= 0) {
                const auto& mj = entry(g.json, "materials", static_cast<double>(index));
                m.name = mj.at("name") && mj.at("name")->str() ? *mj.at("name")->str() : "material " + std::to_string(index);
                if (const auto* pbr = mj.at("pbrMetallicRoughness")) {
                    if (const auto* f = pbr->at("baseColorFactor"); f && f->arr())
                        for (std::size_t k = 0; k < 4 && k < f->arr()->size(); ++k) m.colour[k] = static_cast<float>(number(&(*f->arr())[k], 1.0));
                    m.metallic = static_cast<float>(number(pbr->at("metallicFactor"), 1.0));
                    m.roughness = static_cast<float>(number(pbr->at("roughnessFactor"), 1.0));
                    m.base = image(pbr->at("baseColorTexture"));
                    m.metal_rough = image(pbr->at("metallicRoughnessTexture"));
                }
                m.normal = image(mj.at("normalTexture"));
                m.occlusion = image(mj.at("occlusionTexture"));
                m.emissive = image(mj.at("emissiveTexture"));
                if (const auto* f = mj.at("emissiveFactor"); f && f->arr())
                    for (std::size_t k = 0; k < 3 && k < f->arr()->size(); ++k) m.emissive_factor[k] = static_cast<float>(number(&(*f->arr())[k]));
                const auto mode = mj.at("alphaMode") && mj.at("alphaMode")->str() ? *mj.at("alphaMode")->str() : std::string("OPAQUE");
                m.alpha = mode == "MASK" ? 1 : mode == "BLEND" ? 2 : 0;
                m.cutoff = static_cast<float>(number(mj.at("alphaCutoff"), 0.5));
            } else m.name = "default";
            out.materials.push_back(std::move(m));
            return material_of.emplace(index, static_cast<std::uint32_t>(out.materials.size() - 1)).first->second;
        };
        // every mesh: skinned to the armature, or parented to one of its bones (rigid on that bone)
        std::size_t unweighted = 0;
        for (std::size_t n = 0; n < nodes.size(); ++n) {
            const auto& node = nodes[n];
            if (!node.at("mesh")) continue;
            const std::string mesh_name = node.at("name") && node.at("name")->str() ? *node.at("name")->str() : "mesh " + std::to_string(n);
            const bool skinned = node.at("skin") != nullptr;
            if (skinned && number(node.at("skin")) != 0) throw std::runtime_error("the mesh \"" + mesh_name + "\" is skinned to another armature");
            std::int32_t rigid = -1; // its bone, when not skinned
            M4 place = identity4();
            if (!skinned) {
                for (std::size_t at = parent[n], guard = 0; at != SIZE_MAX && guard <= nodes.size() && rigid < 0; at = parent[at], ++guard)
                    if (const auto it = joint_of_node.find(at); it != joint_of_node.end()) rigid = order_of[it->second];
                if (rigid < 0) throw std::runtime_error("the mesh \"" + mesh_name + "\" is neither skinned to the armature nor parented to one of its bones");
                place = world(n);
            }
            const auto& mesh = entry(g.json, "meshes", number(node.at("mesh")));
            const auto* prims = mesh.at("primitives");
            if (!prims || !prims->arr()) continue;
            for (const auto& prim : *prims->arr()) {
                if (number(prim.at("mode"), 4) != 4) throw std::runtime_error("the mesh \"" + mesh_name + "\" has a primitive that is not triangles");
                const auto* attr = prim.at("attributes");
                if (!attr || !attr->at("POSITION")) throw std::runtime_error("the mesh \"" + mesh_name + "\" has a primitive without positions");
                if (!attr->at("TEXCOORD_0")) throw std::runtime_error("the mesh \"" + mesh_name + "\" has no UVs: unwrap it in Blender");
                const auto P = accessor(g, number(attr->at("POSITION")), 3);
                const auto T = accessor(g, number(attr->at("TEXCOORD_0")), 2);
                const auto vc = P.size() / 3;
                if (T.size() / 2 != vc) throw std::runtime_error("the mesh \"" + mesh_name + "\": UVs and positions differ in count");
                if (out.vertex_count() + vc > full_character_max_vertices)
                    throw std::runtime_error("more than " + std::to_string(full_character_max_vertices) + " vertices");
                std::vector<double> N, J0, W0, J1, W1;
                if (attr->at("NORMAL")) N = accessor(g, number(attr->at("NORMAL")), 3);
                if (skinned) {
                    if (!attr->at("JOINTS_0") || !attr->at("WEIGHTS_0")) throw std::runtime_error("the mesh \"" + mesh_name + "\" has no bone weights");
                    J0 = accessor(g, number(attr->at("JOINTS_0")), 4);
                    W0 = accessor(g, number(attr->at("WEIGHTS_0")), 4);
                    if (attr->at("JOINTS_1") && attr->at("WEIGHTS_1")) { J1 = accessor(g, number(attr->at("JOINTS_1")), 4); W1 = accessor(g, number(attr->at("WEIGHTS_1")), 4); }
                }
                auto& p = out.primitives.emplace_back();
                p.material = material(prim.at("material") ? static_cast<std::int64_t>(number(prim.at("material"))) : -1);
                p.has_normals = N.size() == 3 * vc;
                for (std::size_t i = 0; i < vc; ++i) {
                    const double x = P[3 * i], y = P[3 * i + 1], z = P[3 * i + 2];
                    const V3 at{static_cast<float>(place[0] * x + place[4] * y + place[8] * z + place[12]), static_cast<float>(place[1] * x + place[5] * y + place[9] * z + place[13]),
                                static_cast<float>(place[2] * x + place[6] * y + place[10] * z + place[14])};
                    for (const float c : at) if (!std::isfinite(c) || std::abs(c) > 10.f) throw std::runtime_error("the mesh \"" + mesh_name + "\" has a point more than 10 m out");
                    p.positions.push_back(at);
                    if (p.has_normals) {
                        const double a = N[3 * i], b = N[3 * i + 1], c = N[3 * i + 2];
                        p.normals.push_back(unit3({static_cast<float>(place[0] * a + place[4] * b + place[8] * c), static_cast<float>(place[1] * a + place[5] * b + place[9] * c),
                                                   static_cast<float>(place[2] * a + place[6] * b + place[10] * c)}));
                    } else p.normals.push_back({0, 0, 0});
                    const float u = static_cast<float>(T[2 * i]), v = static_cast<float>(T[2 * i + 1]);
                    if (!std::isfinite(u) || !std::isfinite(v)) throw std::runtime_error("the mesh \"" + mesh_name + "\" has a UV that is not a number");
                    p.uvs.push_back({u, v});
                    // its four heaviest bones (both weight sets), summing to one
                    std::array<std::pair<std::int32_t, float>, 8> w{};
                    std::size_t used = 0;
                    const auto add = [&](double joint, double weight) {
                        const auto ji = static_cast<std::size_t>(joint);
                        if (!(weight > 0) || ji >= count) return;
                        const auto o = order_of[ji];
                        for (std::size_t k = 0; k < used; ++k) if (w[k].first == o) { w[k].second += static_cast<float>(weight); return; }
                        if (used < w.size()) w[used++] = {o, static_cast<float>(weight)};
                    };
                    if (skinned) {
                        for (std::size_t k = 0; k < 4; ++k) add(J0[4 * i + k], W0[4 * i + k]);
                        if (J1.size() == 4 * vc && W1.size() == 4 * vc) for (std::size_t k = 0; k < 4; ++k) add(J1[4 * i + k], W1[4 * i + k]);
                    } else w[used++] = {rigid, 1.f};
                    std::sort(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(used), [](const auto& a, const auto& b) { return a.second > b.second; });
                    used = std::min<std::size_t>(used, 4);
                    float total = 0;
                    for (std::size_t k = 0; k < used; ++k) total += w[k].second;
                    if (!(total > 0)) { ++unweighted; used = 0; }
                    std::array<std::uint8_t, 4> jj{};
                    std::array<float, 4> ww{};
                    for (std::size_t k = 0; k < used; ++k) { jj[k] = static_cast<std::uint8_t>(w[k].first); ww[k] = w[k].second / total; }
                    p.joints.push_back(jj);
                    p.weights.push_back(ww);
                }
                if (prim.at("indices")) {
                    for (const double v : accessor(g, number(prim.at("indices")), 1)) {
                        if (v < 0 || v >= static_cast<double>(vc)) throw std::runtime_error("the mesh \"" + mesh_name + "\" has an index outside its points");
                        p.indices.push_back(static_cast<std::uint32_t>(v));
                    }
                } else for (std::uint32_t i = 0; i < vc; ++i) p.indices.push_back(i);
                if (p.indices.size() % 3) throw std::runtime_error("the mesh \"" + mesh_name + "\" has a broken triangle list");
                if (p.indices.empty()) out.primitives.pop_back();
            }
        }
        if (unweighted) throw std::runtime_error(std::to_string(unweighted) + " points have no bone weights (weight every vertex to the armature in Blender)");
        if (out.primitives.empty()) throw std::runtime_error("no triangles");
        return out;
    } catch (const std::exception& e) {
        throw std::runtime_error("the character " + file.filename().string() + ": " + e.what());
    }
}

CasPartGeometry build_custom_cosmetic_geometry(const std::filesystem::path& mesh_file, const std::string& what, const CasPartGeometry& base,
                                               std::span<const CasPartGeometry* const> bones, bool base_frames) {
    try {
        const auto mesh = read_custom_cosmetic_mesh(mesh_file);
        std::vector<const CasPartGeometry*> sources{&base};
        for (const auto* b : bones) if (b && b != &base) sources.push_back(b);
        CasPartGeometry out;
        out.slot = base.slot;
        out.shader_variant = base.shader_variant; // the base's program (a *_ropa one too: the cloth needs the game's particle data, which a mesh has not)
        auto& skin = out.model.skin.emplace();
        std::unordered_map<std::string, int> joint_of; // upper-case name -> this part's joint
        const auto game_joint = [&](const std::string& name) -> int {
            const auto key = upper_name(name);
            if (const auto it = joint_of.find(key); it != joint_of.end()) return it->second;
            for (const auto* s : sources) {
                if (!s->model.skin) continue;
                const auto& sk = *s->model.skin;
                for (std::size_t j = 0; j < sk.joint_names.size() && j < sk.inverse_bind.size(); ++j)
                    if (upper_name(sk.joint_names[j]) == key) {
                        if (skin.joint_names.size() >= 256) throw std::runtime_error("more than 256 joints");
                        const int id = static_cast<int>(skin.joint_names.size());
                        skin.joint_names.push_back(sk.joint_names[j]);
                        skin.inverse_bind.push_back(sk.inverse_bind[j]);
                        skin.joint_parents.push_back(-1); // compose_cas_skater gives the composed table its parents
                        joint_of.emplace(key, id);
                        return id;
                    }
            }
            joint_of.emplace(key, -1);
            return -1;
        };
        // the triangles (read_custom_cosmetic_mesh), each vertex's joints the game's by name
        std::vector<V3> p = mesh.positions, n = mesh.normals;
        std::vector<std::array<float, 2>> uv = mesh.uvs;
        std::vector<std::array<int, 4>> vj(mesh.joint_index.size());
        std::vector<std::array<float, 4>> vw = mesh.weights;
        std::vector<std::uint32_t> idx = mesh.indices;
        for (std::size_t i = 0; i < vj.size(); ++i)
            for (std::size_t k = 0; k < 4; ++k) {
                const int ji = mesh.joint_index[i][k];
                vj[i][k] = ji >= 0 ? game_joint(mesh.joints[static_cast<std::size_t>(ji)]) : -1;
            }
        // the game's front faces: the base model's turning (glTF's are counter-clockwise; flipped when the game's differ)
        std::vector<V3> base_p, base_n;
        for (const auto& v : base.model.vertices) { base_p.push_back(pos3(v)); base_n.push_back(frame_normal(v)); }
        if (base_p.empty()) throw std::runtime_error("the base model has no vertices");
        if (winding(p, idx, n) != winding(base_p, base.model.indices, base_n))
            for (std::size_t t = 0; t + 2 < idx.size(); t += 3) std::swap(idx[t + 1], idx[t + 2]);
        // ==== mesh wear styles ==== a mesh on the base's UV layout: the frame of the base vertex at the same UV (the nearest in space
        // of those within 0.004 in UV, at most 3 cm away), so the base's own normal map reads the same on it
        std::vector<int> frame_of(p.size(), -1);
        const auto match_frames = [&] {
            for (std::size_t i = 0; i < p.size(); ++i) {
                float best = 0.03f * 0.03f;
                frame_of[i] = -1;
                for (std::size_t b = 0; b < base.model.vertices.size(); ++b) {
                    const auto& bv = base.model.vertices[b];
                    if (std::abs(bv.uv[0] - uv[i][0]) > 0.004f || std::abs(bv.uv[1] - uv[i][1]) > 0.004f) continue;
                    const auto d = sub3(p[i], base_p[b]);
                    if (const float dd = dot3(d, d); dd < best) { best = dd; frame_of[i] = static_cast<int>(b); }
                }
            }
        };
        if (base_frames) {
            match_frames();
            // placed by hand a little off the base (user's crop of the female tee: 1.6 % larger, 3 mm aside): the scale and shift
            // that put its same-UV vertices on the base's, applied when they fit the base almost exactly (most within a millimetre:
            // a copy of the base, cut or partly reshaped) and the correction is small; its own shape edits stay as they are
            std::vector<std::pair<V3, V3>> pairs;
            for (std::size_t i = 0; i < p.size(); ++i) if (frame_of[i] >= 0) pairs.push_back({p[i], base_p[static_cast<std::size_t>(frame_of[i])]});
            if (pairs.size() * 2 >= p.size()) {
                V3 ca{0, 0, 0}, cb{0, 0, 0};
                for (const auto& [a, b] : pairs) for (int k = 0; k < 3; ++k) { ca[std::size_t(k)] += a[std::size_t(k)]; cb[std::size_t(k)] += b[std::size_t(k)]; }
                for (int k = 0; k < 3; ++k) { ca[std::size_t(k)] /= float(pairs.size()); cb[std::size_t(k)] /= float(pairs.size()); }
                double num = 0, den = 0;
                for (const auto& [a, b] : pairs) { const auto da = sub3(a, ca), db = sub3(b, cb); num += dot3(da, db); den += dot3(da, da); }
                const float s = den > 1e-12 ? static_cast<float>(num / den) : 1.f;
                const auto fit = [&](const V3& q) { const auto d = sub3(q, ca); return V3{cb[0] + s * d[0], cb[1] + s * d[1], cb[2] + s * d[2]}; };
                std::vector<float> before, after;
                for (const auto& [a, b] : pairs) {
                    const auto d0 = sub3(a, b), d1 = sub3(fit(a), b);
                    before.push_back(std::sqrt(dot3(d0, d0)));
                    after.push_back(std::sqrt(dot3(d1, d1)));
                }
                std::nth_element(before.begin(), before.begin() + static_cast<std::ptrdiff_t>(before.size() / 2), before.end());
                std::nth_element(after.begin(), after.begin() + static_cast<std::ptrdiff_t>(after.size() / 2), after.end());
                const float med0 = before[before.size() / 2], med1 = after[after.size() / 2];
                const auto shift = sub3(fit(ca), ca);
                if (med1 < 0.001f && med1 < med0 * 0.5f && std::abs(s - 1.f) < 0.05f && dot3(shift, shift) < 0.03f * 0.03f) {
                    for (auto& q : p) q = fit(q);
                    match_frames();
                    std::cout << "CUSTOM_COSMETICS \"" << what << "\": fitted onto its base by its UVs (scale " << s << ", shift " << shift[0] * 1000 << ", "
                              << shift[1] * 1000 << ", " << shift[2] * 1000 << " mm; median distance " << med0 * 1000 << " -> " << med1 * 1000 << " mm)\n";
                }
            }
        }
        // each vertex's nearest base vertex: its body-shape morphs (and its skin where the mesh gives none)
        std::vector<std::uint32_t> nearest(p.size(), 0);
        for (std::size_t i = 0; i < p.size(); ++i) {
            float best = 1e30f;
            for (std::size_t b = 0; b < base_p.size(); ++b) {
                const auto d = sub3(p[i], base_p[b]);
                if (const float dd = dot3(d, d); dd < best) { best = dd; nearest[i] = static_cast<std::uint32_t>(b); }
            }
        }
        // each vertex's second UV (TEXCOORD_1: the chart a stamp's i_customGraphic places a tattoo or a logo in, map.frag native_uv2):
        // the base's, at the same UV (frame_of), else interpolated on the base triangle nearest it among the nearest base vertex's
        // (user 2026-12-03: "the skin exposed on the crop tops don't allow custom tattoos on the stomach/back area": the crop's own
        // torso skin carried its first UV there, so the upper tattoo the skin is now given landed off the chart). A base whose
        // second UV is its first keeps the mesh's first.
        std::vector<std::array<float, 2>> uv2(p.size());
        {
            bool own_chart = false;
            for (const auto& bv : base.model.vertices)
                if (std::abs(bv.lightmap_uv[0] - bv.uv[0]) > 1e-4f || std::abs(bv.lightmap_uv[1] - bv.uv[1]) > 1e-4f) { own_chart = true; break; }
            std::vector<std::vector<std::uint32_t>> tris_of(base_p.size());
            if (own_chart)
                for (std::size_t t = 0; t + 2 < base.model.indices.size(); t += 3)
                    for (int c = 0; c < 3; ++c) tris_of[base.model.indices[t + std::size_t(c)]].push_back(static_cast<std::uint32_t>(t));
            for (std::size_t i = 0; i < p.size(); ++i) {
                uv2[i] = uv[i];
                if (!own_chart) continue;
                if (frame_of[i] >= 0) {
                    const auto& bv = base.model.vertices[static_cast<std::size_t>(frame_of[i])];
                    uv2[i] = {bv.lightmap_uv[0], bv.lightmap_uv[1]};
                    continue;
                }
                float best = 1e30f;
                for (const auto t : tris_of[nearest[i]]) {
                    const auto ia = base.model.indices[t], ib = base.model.indices[t + 1], ic = base.model.indices[t + 2];
                    const V3 a = base_p[ia], b = base_p[ib], c = base_p[ic];
                    // the closest point's barycentric weights (projected onto the triangle's plane, clamped inside it)
                    const auto e0 = sub3(b, a), e1 = sub3(c, a), e2 = sub3(p[i], a);
                    const float d00 = dot3(e0, e0), d01 = dot3(e0, e1), d11 = dot3(e1, e1), d20 = dot3(e2, e0), d21 = dot3(e2, e1), den = d00 * d11 - d01 * d01;
                    if (std::abs(den) < 1e-20f) continue;
                    float wb = (d11 * d20 - d01 * d21) / den, wc = (d00 * d21 - d01 * d20) / den;
                    wb = std::clamp(wb, 0.f, 1.f);
                    wc = std::clamp(wc, 0.f, 1.f - wb);
                    const float wa = 1.f - wb - wc;
                    const V3 q{a[0] * wa + b[0] * wb + c[0] * wc, a[1] * wa + b[1] * wb + c[1] * wc, a[2] * wa + b[2] * wb + c[2] * wc};
                    const auto d = sub3(p[i], q);
                    if (const float dd = dot3(d, d); dd < best) {
                        best = dd;
                        const auto& va = base.model.vertices[ia].lightmap_uv;
                        const auto& vb = base.model.vertices[ib].lightmap_uv;
                        const auto& vc = base.model.vertices[ic].lightmap_uv;
                        uv2[i] = {va[0] * wa + vb[0] * wb + vc[0] * wc, va[1] * wa + vb[1] * wb + vc[1] * wc};
                    }
                }
            }
        }
        // the vertices: native frames (T from the UVs, B = N x T, so the game's N = T x B is the mesh's normal)
        std::vector<V3> tangent(p.size(), V3{0, 0, 0});
        for (std::size_t t = 0; t + 2 < idx.size(); t += 3) {
            const auto a = idx[t], b = idx[t + 1], c = idx[t + 2];
            const auto e1 = sub3(p[b], p[a]), e2 = sub3(p[c], p[a]);
            const float du1 = uv[b][0] - uv[a][0], dv1 = uv[b][1] - uv[a][1], du2 = uv[c][0] - uv[a][0], dv2 = uv[c][1] - uv[a][1];
            const float det = du1 * dv2 - du2 * dv1;
            if (std::abs(det) < 1e-12f) continue;
            const float r = 1.f / det;
            const V3 tt{(e1[0] * dv2 - e2[0] * dv1) * r, (e1[1] * dv2 - e2[1] * dv1) * r, (e1[2] * dv2 - e2[2] * dv1) * r};
            for (const auto v : {a, b, c}) for (int k = 0; k < 3; ++k) tangent[v][std::size_t(k)] += tt[std::size_t(k)];
        }
        std::size_t framed = 0;
        out.model.native_frames = true;
        out.model.materials.push_back({"Retail_" + out.slot, 0, 0, 0.5f, 0, 0, 0, 0, false, false, true});
        out.model.vertices.resize(p.size());
        skin.joints.resize(p.size());
        skin.weights.resize(p.size());
        const auto& base_skin = base.model.skin;
        for (std::size_t i = 0; i < p.size(); ++i) {
            auto& v = out.model.vertices[i];
            const auto& N = n[i];
            V3 along = tangent[i];
            if (frame_of[i] >= 0) { // the base vertex's T (its native frame's normal slot)
                const auto& bv = base.model.vertices[static_cast<std::size_t>(frame_of[i])];
                const V3 bt{bv.normal[0], bv.normal[1], bv.normal[2]};
                if (const V3 flat = sub3(bt, {N[0] * dot3(N, bt), N[1] * dot3(N, bt), N[2] * dot3(N, bt)}); dot3(flat, flat) > 1e-6f) { along = bt; ++framed; }
            }
            V3 T = sub3(along, {N[0] * dot3(N, along), N[1] * dot3(N, along), N[2] * dot3(N, along)});
            if (dot3(T, T) < 1e-12f) T = std::abs(N[1]) < 0.9f ? cross3({0, 1, 0}, N) : cross3({1, 0, 0}, N);
            T = unit3(T);
            const auto B = cross3(N, T);
            for (int k = 0; k < 3; ++k) { v.position[k] = p[i][std::size_t(k)]; v.normal[k] = T[std::size_t(k)]; }
            v.uv[0] = uv[i][0];
            v.uv[1] = uv[i][1];
            v.lightmap_uv[0] = uv2[i][0]; // (the stamp chart: above)
            v.lightmap_uv[1] = uv2[i][1];
            v.decal_uv[0] = B[0];
            v.decal_uv[1] = B[1];
            std::memcpy(v.tangent_frame, &B[2], sizeof(float));
            v.material = 1;
            // its weights on the game's joints (the mesh's; else its nearest base vertex's), four at most, summing to one
            std::array<std::pair<int, float>, 8> w{};
            std::size_t used = 0;
            const auto add = [&](int joint, float weight) {
                if (joint < 0 || weight <= 0) return;
                for (std::size_t k = 0; k < used; ++k) if (w[k].first == joint) { w[k].second += weight; return; }
                if (used < w.size()) w[used++] = {joint, weight};
            };
            for (std::size_t k = 0; k < 4; ++k) add(vj[i][k], vw[i][k]);
            if (!used && base_skin)
                for (std::size_t k = 0; k < 4; ++k) {
                    const auto bj = base_skin->joints[nearest[i]][k];
                    const float bw = base_skin->weights[nearest[i]][k];
                    if (bw > 0 && bj < base_skin->joint_names.size()) add(game_joint(base_skin->joint_names[bj]), bw);
                }
            if (!used) throw std::runtime_error("a vertex has no weight on a joint of the game's skeleton");
            std::sort(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(used), [](const auto& x, const auto& y) { return x.second > y.second; });
            used = std::min<std::size_t>(used, 4);
            float total = 0;
            for (std::size_t k = 0; k < used; ++k) total += w[k].second;
            for (std::size_t k = 0; k < 4; ++k) {
                skin.joints[i][k] = static_cast<std::uint8_t>(k < used ? w[k].first : 0);
                skin.weights[i][k] = k < used ? w[k].second / total : 0.f;
            }
        }
        if (base_frames) std::cout << "CUSTOM_COSMETICS \"" << what << "\": " << framed << " of " << p.size() << " vertices take the base's frame at their UV\n";
        out.model.indices = std::move(idx);
        // the base model's morph targets (body shape), each vertex taking its nearest base vertex's offset
        for (const auto& target : base.morphs) {
            auto& m = out.morphs.emplace_back();
            m.name = target.name;
            m.position.resize(p.size());
            for (std::size_t i = 0; i < p.size(); ++i) m.position[i] = nearest[i] < target.position.size() ? target.position[nearest[i]] : std::array<float, 3>{0, 0, 0};
        }
        return out;
    } catch (const std::exception& e) {
        throw std::runtime_error("the mesh " + mesh_file.filename().string() + " of \"" + what + "\": " + e.what());
    }
}
} // namespace skate3::assets

// ==== props ==== (HOST) the height a pack mesh spans (its points' lowest and highest y, the game's space): an Edit Skater picture
// of a prop, a belt or a piercing frames that band of the skater (cosmetic_preview's thumbnail; the lists' own bands are the slot's)
namespace skate3::assets {
std::optional<std::array<float, 2>> custom_cosmetic_mesh_heights(const std::filesystem::path& mesh_file) {
    try {
        const auto g = read_glb(mesh_file);
        float lo = 1e9f, hi = -1e9f;
        const auto* meshes = g.json.at("meshes");
        if (!meshes || !meshes->arr()) return std::nullopt;
        for (const auto& m : *meshes->arr())
            if (const auto* prims = m.at("primitives"); prims && prims->arr())
                for (const auto& prim : *prims->arr())
                    if (const auto* attr = prim.at("attributes"); attr && attr->at("POSITION")) {
                        const auto P = accessor(g, number(attr->at("POSITION")), 3);
                        for (std::size_t i = 1; i < P.size(); i += 3) lo = std::min(lo, float(P[i])), hi = std::max(hi, float(P[i]));
                    }
        if (hi < lo) return std::nullopt;
        return std::array<float, 2>{lo, hi};
    } catch (const std::exception&) { return std::nullopt; }
}
} // namespace skate3::assets

// ==== cloth ==== (HOST) a pack mesh as a ROPA effect (attach_custom_cosmetic_cloth).
namespace skate3::assets {
bool attach_custom_cosmetic_cloth(CasPartGeometry& g, std::uint64_t key, float sway, bool rope) {
    auto& vs = g.model.vertices;
    if (vs.empty() || g.model.indices.size() < 3 || sway <= 0) return false;
    // particles: the points within 2 mm of each other (union-find over a 2 mm grid); ==== props ==== a rope's: only the points at
    // the same place (its UV seams), 0.2 mm
    const float kWeld = rope ? 0.0002f : 0.002f;
    std::vector<std::uint32_t> parent(vs.size());
    for (std::uint32_t i = 0; i < parent.size(); ++i) parent[i] = i;
    const auto root = [&](std::uint32_t i) { while (parent[i] != i) i = parent[i] = parent[parent[i]]; return i; };
    const auto cell = [&](float v) { return static_cast<std::int64_t>(std::floor(v / kWeld)); };
    const auto key3 = [&](std::int64_t x, std::int64_t y, std::int64_t z) { return (x & 0x1FFFFF) | ((y & 0x1FFFFF) << 21) | ((z & 0x1FFFFF) << 42); };
    std::unordered_map<std::int64_t, std::vector<std::uint32_t>> grid;
    for (std::uint32_t i = 0; i < vs.size(); ++i) grid[key3(cell(vs[i].position[0]), cell(vs[i].position[1]), cell(vs[i].position[2]))].push_back(i);
    for (std::uint32_t i = 0; i < vs.size(); ++i) {
        const auto cx = cell(vs[i].position[0]), cy = cell(vs[i].position[1]), cz = cell(vs[i].position[2]);
        for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) for (int dz = -1; dz <= 1; ++dz) {
            const auto it = grid.find(key3(cx + dx, cy + dy, cz + dz));
            if (it == grid.end()) continue;
            for (const auto j : it->second) {
                if (j <= i) continue;
                float d2 = 0;
                for (int k = 0; k < 3; ++k) { const float d = vs[i].position[k] - vs[j].position[k]; d2 += d * d; }
                if (d2 <= kWeld * kWeld) parent[root(j)] = root(i);
            }
        }
    }
    std::vector<std::int32_t> particle_of(vs.size(), -1);
    std::vector<std::array<float, 4>> rest;
    std::vector<float> count;
    for (std::uint32_t i = 0; i < vs.size(); ++i) {
        const auto r = root(i);
        if (particle_of[r] < 0) { particle_of[r] = static_cast<std::int32_t>(rest.size()); rest.push_back({0, 0, 0, 1}); count.push_back(0); }
        particle_of[i] = particle_of[r];
        auto& p = rest[static_cast<std::size_t>(particle_of[i])];
        for (int k = 0; k < 3; ++k) p[static_cast<std::size_t>(k)] += vs[i].position[k];
        count[static_cast<std::size_t>(particle_of[i])] += 1;
    }
    if (rest.size() > 0x7FFF) return false;
    for (std::size_t p = 0; p < rest.size(); ++p) for (int k = 0; k < 3; ++k) rest[p][static_cast<std::size_t>(k)] /= count[p];
    // the sway: 0 in the top 3.5 cm (game y is up), growing to `sway` at the lowest point
    float top = -1e9f, bottom = 1e9f;
    for (const auto& p : rest) top = std::max(top, p[1]), bottom = std::min(bottom, p[1]);
    constexpr float kFixed = 0.035f;
    auto e = std::make_shared<ropa::EffectData>();
    e->key = key;
    e->rope = rope; // ==== props ==== no driver half-space, cross-sections moved together (ropa::EffectData::rope)
    e->rest = rest;
    e->rest_prev_w.assign(rest.size(), 1.f);
    std::vector<float> range(rest.size());
    for (std::size_t p = 0; p < rest.size(); ++p) {
        const float drop = top - rest[p][1];
        if (drop < kFixed || top - bottom <= kFixed) { range[p] = 0; e->rest_prev_w[p] = -1.f; continue; }
        const float t = std::clamp((drop - kFixed) / (top - bottom - kFixed), 0.f, 1.f);
        range[p] = std::max(0.004f, sway * t * t * (3 - 2 * t));
    }
    // the drivers: particle i to its own driver, within its range
    e->driver.resize((rest.size() + 7) / 8);
    for (std::size_t p = 0; p < rest.size(); ++p) {
        auto& o = e->driver[p >> 3];
        o.a[p & 7] = o.b[p & 7] = static_cast<std::int16_t>(p);
        o.lo[p & 7] = 0.f, o.hi[p & 7] = range[p];
    }
    // the distances: the mesh's edges between particles at their rest length, in octets whose lanes never share a particle
    std::set<std::pair<std::int32_t, std::int32_t>> pairs;
    const auto& idx = g.model.indices;
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        for (int k = 0; k < 3; ++k) {
            auto a = particle_of[idx[t + static_cast<std::size_t>(k)]], b = particle_of[idx[t + static_cast<std::size_t>((k + 1) % 3)]];
            if (a == b) continue;
            if (a > b) std::swap(a, b);
            pairs.insert({a, b});
        }
    std::size_t joins = 0;
    if (rope) { // ==== props ==== each piece (a link, a wire, a pod) held to every piece it touches: their nearest points within 4 mm
        std::vector<std::int32_t> piece(rest.size());
        for (std::size_t p = 0; p < rest.size(); ++p) piece[p] = static_cast<std::int32_t>(p);
        const auto piece_of = [&](std::int32_t p) { while (piece[static_cast<std::size_t>(p)] != p) p = piece[static_cast<std::size_t>(p)] = piece[static_cast<std::size_t>(piece[static_cast<std::size_t>(p)])]; return p; };
        for (const auto& [a, b] : pairs) piece[static_cast<std::size_t>(piece_of(a))] = piece_of(b);
        constexpr float kJoin = 0.004f;
        const auto jcell = [&](float v) { return static_cast<std::int64_t>(std::floor(v / kJoin)); };
        std::unordered_map<std::int64_t, std::vector<std::int32_t>> in_cell;
        for (std::size_t p = 0; p < rest.size(); ++p)
            in_cell[key3(jcell(rest[p][0]), jcell(rest[p][1]), jcell(rest[p][2]))].push_back(static_cast<std::int32_t>(p));
        std::map<std::pair<std::int32_t, std::int32_t>, std::tuple<float, std::int32_t, std::int32_t>> best; // pieces -> nearest pair
        for (std::size_t p = 0; p < rest.size(); ++p) {
            const auto cx = jcell(rest[p][0]), cy = jcell(rest[p][1]), cz = jcell(rest[p][2]);
            for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) for (int dz = -1; dz <= 1; ++dz) {
                const auto it = in_cell.find(key3(cx + dx, cy + dy, cz + dz));
                if (it == in_cell.end()) continue;
                for (const auto q : it->second) {
                    const auto a = piece_of(static_cast<std::int32_t>(p)), b = piece_of(q);
                    if (a >= b) continue; // (each pair of pieces once, from its lower piece)
                    float d2 = 0;
                    for (std::size_t k = 0; k < 3; ++k) { const float d = rest[p][k] - rest[static_cast<std::size_t>(q)][k]; d2 += d * d; }
                    if (d2 > kJoin * kJoin) continue;
                    auto& slot = best.try_emplace({a, b}, 1e9f, -1, -1).first->second;
                    if (d2 < std::get<0>(slot)) slot = {d2, static_cast<std::int32_t>(p), q};
                }
            }
        }
        for (const auto& [k, v] : best) {
            auto a = std::get<1>(v), b = std::get<2>(v);
            if (a > b) std::swap(a, b);
            if (pairs.insert({a, b}).second) ++joins;
        }
    }
    for (const auto& [a, b] : pairs) {
        float d2 = 0;
        for (std::size_t k = 0; k < 3; ++k) { const float d = rest[static_cast<std::size_t>(a)][k] - rest[static_cast<std::size_t>(b)][k]; d2 += d * d; }
        const float len = std::sqrt(d2);
        bool placed = false;
        for (auto& o : e->distance) {
            int free = -1;
            bool clash = false;
            for (int l = 0; l < 8; ++l) {
                if (o.a[static_cast<std::size_t>(l)] < 0) { if (free < 0) free = l; continue; }
                if (o.a[static_cast<std::size_t>(l)] == a || o.a[static_cast<std::size_t>(l)] == b || o.b[static_cast<std::size_t>(l)] == a ||
                    o.b[static_cast<std::size_t>(l)] == b) { clash = true; break; }
            }
            if (clash || free < 0) continue;
            const auto l = static_cast<std::size_t>(free);
            o.a[l] = static_cast<std::int16_t>(a), o.b[l] = static_cast<std::int16_t>(b), o.lo[l] = len, o.hi[l] = len;
            placed = true;
            break;
        }
        if (!placed) {
            auto& o = e->distance.emplace_back();
            o.a[0] = static_cast<std::int16_t>(a), o.b[0] = static_cast<std::int16_t>(b), o.lo[0] = len, o.hi[0] = len;
        }
    }
    e->header[0] = static_cast<std::uint32_t>(rest.size());
    e->header[4] = static_cast<std::uint32_t>(pairs.size());
    e->header[9] = static_cast<std::uint32_t>(rest.size());
    // the geometry names its particles and their authored normals (N = T x B of the native frame)
    g.model_key = key;
    g.coord_index.resize(vs.size());
    g.authored_normal.resize(vs.size());
    for (std::size_t i = 0; i < vs.size(); ++i) {
        g.coord_index[i] = static_cast<std::int16_t>(particle_of[i]);
        float bz;
        std::memcpy(&bz, vs[i].tangent_frame, sizeof bz);
        const float t[3] = {vs[i].normal[0], vs[i].normal[1], vs[i].normal[2]}, b[3] = {vs[i].decal_uv[0], vs[i].decal_uv[1], bz};
        std::array<float, 3> n{t[1] * b[2] - t[2] * b[1], t[2] * b[0] - t[0] * b[2], t[0] * b[1] - t[1] * b[0]};
        const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l > 1e-8f) for (auto& c : n) c /= l;
        g.authored_normal[i] = n;
    }
    std::cout << "CUSTOM_COSMETICS cloth 0x" << hex16(key) << ": " << rest.size() << " particles from " << vs.size() << " points, "
              << pairs.size() << " links in " << e->distance.size() << " octets, sway " << sway * 100 << " cm at the hem"
              << (rope ? ", a rope (" + std::to_string(joins) + " pieces held together)" : std::string()) << '\n';
    ropa::Store::process().put(std::move(e));
    return true;
}
} // namespace skate3::assets

// ==== meshes ==== (HOST) the body's skin a top with its own shape leaves bare.
namespace skate3::assets {
namespace {
using V3s = std::array<float, 3>;
V3s s_sub(const V3s& a, const V3s& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3s s_add(const V3s& a, const V3s& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3s s_mul(const V3s& a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float s_dot(const V3s& a, const V3s& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3s s_cross(const V3s& a, const V3s& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
struct Tri { V3s a, b, c; V3s n{}; }; // n: the face's outward normal when known (0: not)
// Triangles bucketed in cubes of `cell` metres (each in every cube its bounds touch).
class TriGrid {
public:
    explicit TriGrid(float cell) : cell_(cell) {}
    void add(const Tri& t) {
        const auto id = static_cast<std::uint32_t>(tris_.size());
        tris_.push_back(t);
        std::array<int, 3> lo{}, hi{};
        for (int k = 0; k < 3; ++k) {
            const float mn = std::min({t.a[std::size_t(k)], t.b[std::size_t(k)], t.c[std::size_t(k)]});
            const float mx = std::max({t.a[std::size_t(k)], t.b[std::size_t(k)], t.c[std::size_t(k)]});
            lo[std::size_t(k)] = cell_of(mn);
            hi[std::size_t(k)] = cell_of(mx);
        }
        for (int x = lo[0]; x <= hi[0]; ++x) for (int y = lo[1]; y <= hi[1]; ++y) for (int z = lo[2]; z <= hi[2]; ++z) cells_[key(x, y, z)].push_back(id);
    }
    // the triangles in the cubes within `reach` of p
    template <class F> void around(const V3s& p, float reach, F&& f) const {
        const int r = static_cast<int>(std::ceil(reach / cell_));
        const int cx = cell_of(p[0]), cy = cell_of(p[1]), cz = cell_of(p[2]);
        seen_.assign(tris_.size(), false);
        for (int x = cx - r; x <= cx + r; ++x) for (int y = cy - r; y <= cy + r; ++y) for (int z = cz - r; z <= cz + r; ++z)
            if (const auto it = cells_.find(key(x, y, z)); it != cells_.end())
                for (const auto id : it->second) if (!seen_[id]) { seen_[id] = true; f(tris_[id]); }
    }
private:
    int cell_of(float v) const { return static_cast<int>(std::floor(v / cell_)); }
    static std::int64_t key(int x, int y, int z) { return (std::int64_t(x) & 0x1FFFFF) | ((std::int64_t(y) & 0x1FFFFF) << 21) | ((std::int64_t(z) & 0x1FFFFF) << 42); }
    float cell_;
    std::vector<Tri> tris_;
    std::unordered_map<std::int64_t, std::vector<std::uint32_t>> cells_;
    mutable std::vector<bool> seen_;
};
// The squared distance from p to a triangle (Ericson, Real-Time Collision Detection 5.1.5).
float point_triangle_d2(const V3s& p, const Tri& t) {
    const auto ab = s_sub(t.b, t.a), ac = s_sub(t.c, t.a), ap = s_sub(p, t.a);
    const float d1 = s_dot(ab, ap), d2 = s_dot(ac, ap);
    V3s q;
    if (d1 <= 0 && d2 <= 0) q = t.a;
    else {
        const auto bp = s_sub(p, t.b);
        const float d3 = s_dot(ab, bp), d4 = s_dot(ac, bp);
        const auto cp = s_sub(p, t.c);
        const float d5 = s_dot(ab, cp), d6 = s_dot(ac, cp);
        const float vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
        if (d3 >= 0 && d4 <= d3) q = t.b;
        else if (vc <= 0 && d1 >= 0 && d3 <= 0) q = s_add(t.a, s_mul(ab, d1 / (d1 - d3)));
        else if (d6 >= 0 && d5 <= d6) q = t.c;
        else if (vb <= 0 && d2 >= 0 && d6 <= 0) q = s_add(t.a, s_mul(ac, d2 / (d2 - d6)));
        else if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) q = s_add(t.b, s_mul(s_sub(t.c, t.b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
        else {
            const float denom = 1.f / (va + vb + vc);
            q = s_add(t.a, s_add(s_mul(ab, vb * denom), s_mul(ac, vc * denom)));
        }
    }
    const auto d = s_sub(p, q);
    return s_dot(d, d);
}
// Möller–Trumbore: the ray's distance to the triangle along `dir`, or a negative number for none.
float ray_triangle(const V3s& o, const V3s& dir, const Tri& t) {
    const auto e1 = s_sub(t.b, t.a), e2 = s_sub(t.c, t.a);
    const auto pv = s_cross(dir, e2);
    const float det = s_dot(e1, pv);
    if (std::abs(det) < 1e-12f) return -1.f;
    const float inv = 1.f / det;
    const auto tv = s_sub(o, t.a);
    const float u = s_dot(tv, pv) * inv;
    if (u < 0 || u > 1) return -1.f;
    const auto qv = s_cross(tv, e1);
    const float v = s_dot(dir, qv) * inv;
    if (v < 0 || u + v > 1) return -1.f;
    return s_dot(e2, qv) * inv;
}
V3s s_pos(const SkateVertex& v) { return {v.position[0], v.position[1], v.position[2]}; }
} // namespace

CasPartGeometry build_custom_cosmetic_skin(const CasPartGeometry& bare, const CasPartGeometry& garment,
                                           std::span<const CasPartGeometry* const> others, std::string_view slot) {
    // Only skin a garment hugs goes (within 1.5 cm out along the skin's normal: it could show through it); skin under a looser
    // part (a gathered band, a flounce) stays, hidden by it, so a wavy or lifted edge never opens a hole.
    constexpr float kOver = 0.015f;
    constexpr float kThrough = 0.010f; // skin this far out through a part running along it
    TriGrid cover(0.03f), lying(0.02f);
    const auto add = [](TriGrid& grid, const CasPartGeometry& g, bool outward) {
        const auto& m = g.model;
        const auto frame_normal = [](const SkateVertex& v) { // N = T x B of the native frame
            float bz;
            std::memcpy(&bz, v.tangent_frame, sizeof bz);
            return s_cross({v.normal[0], v.normal[1], v.normal[2]}, {v.decal_uv[0], v.decal_uv[1], bz});
        };
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            const auto& va = m.vertices[m.indices[t]];
            const auto& vb = m.vertices[m.indices[t + 1]];
            const auto& vc = m.vertices[m.indices[t + 2]];
            Tri tri{s_pos(va), s_pos(vb), s_pos(vc)};
            if (outward && m.native_frames) tri.n = s_add(frame_normal(va), s_add(frame_normal(vb), frame_normal(vc)));
            grid.add(tri);
        }
    };
    add(cover, garment, true);
    // ==== (2026-11-29, the user's off-shoulder: two specks of skin through the shirt on the upper chest, in Edit Skater's pose) skin
    // well under a garment (up to 6 cm) away from all of its open edges (4 cm: the neckline, the hem, the sleeve ends) can never be
    // seen, but in a pose the garment (on its base's weights) and the skin (on the body's) move apart and it came out through the
    // cloth where the tee hangs loose in front of the armpit: it goes too. Near an edge the 1.5 cm rule stays (a lifted hem shows
    // what is under it). The open edges: the garment's edges with one face once its points are welded (its UV seams are not edges).
    constexpr float kDeep = 0.06f, kEdgeClear = 0.04f;
    struct Segment { V3s a, b; };
    std::vector<Segment> open_edges;
    {
        const auto& gm = garment.model;
        std::map<std::array<std::int64_t, 3>, std::uint32_t> weld;
        std::vector<std::uint32_t> id(gm.vertices.size());
        for (std::size_t i = 0; i < gm.vertices.size(); ++i) {
            const std::array<std::int64_t, 3> k{std::llround(gm.vertices[i].position[0] * 1e5), std::llround(gm.vertices[i].position[1] * 1e5),
                                                 std::llround(gm.vertices[i].position[2] * 1e5)};
            id[i] = weld.emplace(k, static_cast<std::uint32_t>(weld.size())).first->second;
        }
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::pair<int, std::uint32_t>> edges; // welded edge -> faces, a source index
        for (std::size_t f = 0; f + 2 < gm.indices.size(); f += 3)
            for (int k = 0; k < 3; ++k) {
                const auto i = gm.indices[f + static_cast<std::size_t>(k)], j = gm.indices[f + static_cast<std::size_t>((k + 1) % 3)];
                const auto key = std::minmax(id[i], id[j]);
                auto& e = edges[{key.first, key.second}];
                if (e.first++ == 0) e.second = static_cast<std::uint32_t>(f + static_cast<std::size_t>(k));
            }
        for (const auto& [key, e] : edges)
            if (e.first == 1) {
                const auto i = gm.indices[e.second], j = gm.indices[e.second - e.second % 3 + (e.second % 3 + 1) % 3];
                open_edges.push_back({s_pos(gm.vertices[i]), s_pos(gm.vertices[j])});
            }
    }
    const auto near_open_edge = [&](const V3s& p) {
        for (const auto& s : open_edges) {
            const auto ab = s_sub(s.b, s.a);
            const float l2 = s_dot(ab, ab);
            const float u = l2 > 0 ? std::clamp(s_dot(s_sub(p, s.a), ab) / l2, 0.f, 1.f) : 0.f;
            const auto d = s_sub(p, s_add(s.a, s_mul(ab, u)));
            if (s_dot(d, d) < kEdgeClear * kEdgeClear) return true;
        }
        return false;
    };
    for (const auto* o : others) // not hair, glasses or eyes: they are partly see-through (or inside the head), never in place of skin
        if (o && o != &bare && o != &garment && o->slot != "Hair" && o->slot != "Glasses" && o->slot != "Organ") add(lying, *o, false);
    const auto& m = bare.model;
    std::vector<std::uint32_t> keep_tri;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const auto& va = m.vertices[m.indices[t]];
        const auto a = s_pos(va), b = s_pos(m.vertices[m.indices[t + 1]]), c = s_pos(m.vertices[m.indices[t + 2]]);
        const auto centre = s_mul(s_add(a, s_add(b, c)), 1.f / 3.f);
        auto n = s_cross(s_sub(b, a), s_sub(c, a));
        const float len = std::sqrt(s_dot(n, n));
        if (len < 1e-12f) continue;
        n = s_mul(n, 1.f / len);
        { // outward: the side the skin's own normals face (N = T x B of its native frame)
            float bz;
            std::memcpy(&bz, va.tangent_frame, sizeof bz);
            const auto vn = s_cross({va.normal[0], va.normal[1], va.normal[2]}, {va.decal_uv[0], va.decal_uv[1], bz});
            if (s_dot(vn, n) < 0) n = s_mul(n, -1.f);
        }
        // covered: every corner (and the centre) under the garment or under another part, so a triangle across an edge (the
        // top's hem, the trousers' waistband) stays and no hole opens beside the edge
        // ==== mesh wear styles ==== (HOST, 2026-11-29, a crop of the retail tee) also skin just OUTSIDE a part that runs along it
        // (within 1 cm in, that part's face within 60 degrees of the skin's): the retail tee was made over the arms alone, so the
        // whole torso's shoulders come out through it, and the torso's own upper arms out through the arm model below the sleeves
        const auto along = [&](const Tri& g) {
            const auto fn = s_cross(s_sub(g.b, g.a), s_sub(g.c, g.a));
            const float l = std::sqrt(s_dot(fn, fn));
            return l > 1e-12f && std::abs(s_dot(fn, n)) > 0.5f * l;
        };
        const auto under = [&](const V3s& p) {
            bool hit = false;
            const auto ray = [&](const TriGrid& grid, const V3s& dir, float reach, bool parallel) {
                if (hit) return;
                grid.around(s_add(p, s_mul(dir, reach * 0.5f)), reach, [&](const Tri& g) {
                    if (hit || (parallel && !along(g))) return;
                    // ==== (2026-11-29, the user's off-shoulder: a slit and a bow-shaped hole on the bare chest) only cloth whose
                    // outside faces the skin's way covers it: a garment's inside layer left over a bare part (a neck band's inner
                    // faces, culled from outside) hides nothing
                    if (s_dot(g.n, g.n) > 0 && s_dot(g.n, n) <= 0) return;
                    const float d = ray_triangle(p, dir, g);
                    hit = d >= -0.002f && d <= reach;
                });
            };
            ray(cover, n, kOver, false);                  // under the garment
            if (!hit && !near_open_edge(p)) ray(cover, n, kDeep, false); // well under it, away from its edges
            ray(lying, n, kOver, false);                  // under another part (the arms', the head's, the trousers')
            ray(cover, s_mul(n, -1.f), kThrough, true);   // just out through the garment
            ray(lying, s_mul(n, -1.f), kThrough, true);   // just out through another part
            // (no "within 6 mm of another part" any more: that took a strip up to 6 mm past the head's lower edge, a slit on a bare
            // shoulder between the neck and the skin; the rays take only what lies straight over or under the skin)
            return hit;
        };
        const bool covered = under(centre) && under(a) && under(b) && under(c);
        if (!covered) keep_tri.push_back(static_cast<std::uint32_t>(t));
    }
    CasPartGeometry out;
    out.slot = std::string(slot) + "Skin";
    out.shader_variant = bare.shader_variant;
    out.model.native_frames = true;
    out.model.materials.push_back({"Retail_" + out.slot, 0, 0, 0.5f, 0, 0, 0, 0, false, false, true});
    auto& skin = out.model.skin.emplace();
    if (bare.model.skin) {
        skin.joint_names = bare.model.skin->joint_names;
        skin.joint_parents = bare.model.skin->joint_parents;
        skin.inverse_bind = bare.model.skin->inverse_bind;
    }
    std::vector<std::uint32_t> remap(m.vertices.size(), UINT32_MAX), used;
    for (const auto t : keep_tri)
        for (std::uint32_t k = 0; k < 3; ++k) {
            const auto v = m.indices[t + k];
            if (remap[v] == UINT32_MAX) { remap[v] = static_cast<std::uint32_t>(used.size()); used.push_back(v); }
            out.model.indices.push_back(remap[v]);
        }
    // ==== (2026-11-29, the user's off-shoulder: a speck of skin through the shirt on the upper chest) a kept triangle across the
    // garment's edge has its part under the garment close beneath the cloth, and in a pose (the skin and the garment bend apart a
    // little) that part comes out through it: each kept point the garment covers (its outward ray meets the garment's outside within
    // 1.5 cm) goes 5 mm in along its own normal, tucked under the cloth; the skin left bare stays where it is
    constexpr float kTuck = 0.005f;
    std::size_t tucked = 0;
    for (const auto v : used) {
        auto vert = m.vertices[v];
        vert.material = 1;
        float bz;
        std::memcpy(&bz, vert.tangent_frame, sizeof bz);
        auto vn = s_cross({vert.normal[0], vert.normal[1], vert.normal[2]}, {vert.decal_uv[0], vert.decal_uv[1], bz});
        const float vl = std::sqrt(s_dot(vn, vn));
        if (vl > 1e-8f) {
            vn = s_mul(vn, 1.f / vl);
            const auto p = s_pos(vert);
            bool covered = false;
            cover.around(s_add(p, s_mul(vn, kOver * 0.5f)), kOver, [&](const Tri& g) {
                if (covered || (s_dot(g.n, g.n) > 0 && s_dot(g.n, vn) <= 0)) return;
                const float d = ray_triangle(p, vn, g);
                covered = d >= -0.002f && d <= kOver;
            });
            // ... or just OUT through the garment (within 1 cm in, the garment's outside running along the skin): in under it, the
            // same 5 mm past it (two specks on the off-shoulder's upper chest stood 2-3 mm in front of the shirt in the pose)
            float through = -1.f;
            if (!covered)
                cover.around(s_add(p, s_mul(vn, -kThrough * 0.5f)), kThrough, [&](const Tri& g) {
                    if (s_dot(g.n, g.n) > 0 && s_dot(g.n, vn) <= 0) return;
                    const auto fn = s_cross(s_sub(g.b, g.a), s_sub(g.c, g.a));
                    const float fl = std::sqrt(s_dot(fn, fn));
                    if (fl < 1e-12f || std::abs(s_dot(fn, vn)) <= 0.5f * fl) return;
                    const float d = ray_triangle(p, s_mul(vn, -1.f), g);
                    if (d >= 0.f && d <= kThrough && (through < 0 || d < through)) through = d;
                });
            if (covered || through >= 0) {
                const float depth = kTuck + std::max(0.f, through);
                for (int k = 0; k < 3; ++k) vert.position[k] -= vn[static_cast<std::size_t>(k)] * depth;
                ++tucked;
            }
        }
        out.model.vertices.push_back(vert);
        if (bare.model.skin) { skin.joints.push_back(bare.model.skin->joints[v]); skin.weights.push_back(bare.model.skin->weights[v]); }
    }
    if (tucked) std::cout << "CUSTOM_COSMETICS " << out.slot << ": " << tucked << " of its points under the garment's edge tucked 5 mm in\n";
    for (const auto& target : bare.morphs) {
        auto& tm = out.morphs.emplace_back();
        tm.name = target.name;
        for (const auto v : used) tm.position.push_back(v < target.position.size() ? target.position[v] : std::array<float, 3>{0, 0, 0});
    }
    // its edge against the head's, tied (tie_custom_cosmetic_skin): no gap along the neck in a pose
    for (const auto* o : others)
        if (o && o->slot == "Rostral") {
            if (const auto tied = tie_custom_cosmetic_skin(out, *o))
                std::cout << "CUSTOM_COSMETICS " << out.slot << ": " << tied << " of its points tied to the head's edge\n";
            break;
        }
    return out;
}

std::size_t tie_custom_cosmetic_skin(CasPartGeometry& skin, const CasPartGeometry& head) {
    constexpr float kTie = 0.002f;
    auto& sm = skin.model;
    const auto& hm = head.model;
    if (!sm.skin || !hm.skin || sm.vertices.empty() || hm.vertices.empty()) return 0;
    auto& ss = *sm.skin;
    const auto& hs = *hm.skin;
    if (ss.joints.size() != sm.vertices.size() || ss.weights.size() != sm.vertices.size() || hs.joints.size() != hm.vertices.size() ||
        hs.weights.size() != hm.vertices.size())
        return 0;
    // a model's open edges (source vertex pairs) and each vertex's welded point
    struct Open { std::vector<std::pair<std::uint32_t, std::uint32_t>> edges; std::vector<std::uint32_t> point; };
    const auto open_edges = [](const SkaterModel& m) {
        Open o;
        std::map<std::array<std::int64_t, 3>, std::uint32_t> weld;
        o.point.resize(m.vertices.size());
        for (std::size_t i = 0; i < m.vertices.size(); ++i) {
            const auto& p = m.vertices[i].position;
            o.point[i] = weld.emplace(std::array<std::int64_t, 3>{std::llround(p[0] * 1e5), std::llround(p[1] * 1e5), std::llround(p[2] * 1e5)},
                                      static_cast<std::uint32_t>(weld.size())).first->second;
        }
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::pair<int, std::pair<std::uint32_t, std::uint32_t>>> edges;
        for (std::size_t f = 0; f + 2 < m.indices.size(); f += 3)
            for (std::size_t k = 0; k < 3; ++k) {
                const auto i = m.indices[f + k], j = m.indices[f + (k + 1) % 3];
                if (i >= m.vertices.size() || j >= m.vertices.size()) continue;
                const auto key = std::minmax(o.point[i], o.point[j]);
                auto& e = edges[{key.first, key.second}];
                if (e.first++ == 0) e.second = {i, j};
            }
        for (const auto& [key, e] : edges)
            if (e.first == 1) o.edges.push_back(e.second);
        return o;
    };
    const auto head_open = open_edges(hm), skin_open = open_edges(sm);
    std::set<std::uint32_t> skin_edge_points;
    for (const auto& [i, j] : skin_open.edges) skin_edge_points.insert(skin_open.point[i]), skin_edge_points.insert(skin_open.point[j]);
    if (head_open.edges.empty() || skin_edge_points.empty()) return 0;
    const auto frame_normal = [](const SkateVertex& v) { // N = T x B of the native frame
        float bz;
        std::memcpy(&bz, v.tangent_frame, sizeof bz);
        return s_cross({v.normal[0], v.normal[1], v.normal[2]}, {v.decal_uv[0], v.decal_uv[1], bz});
    };
    const auto unit = [](const V3s& v) {
        const float l = std::sqrt(s_dot(v, v));
        return l > 1e-12f ? s_mul(v, 1.f / l) : v;
    };
    // the head's joints in the skin's table, added (with the head's bind) where the skin has none of that name
    const auto upper = [](std::string s) {
        for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    };
    std::vector<int> joint_in_skin(hs.joint_names.size(), -2);
    const auto skin_joint = [&](std::size_t hj) -> int {
        if (hj >= joint_in_skin.size()) return -1;
        if (joint_in_skin[hj] != -2) return joint_in_skin[hj];
        const auto name = upper(hs.joint_names[hj]);
        for (std::size_t k = 0; k < ss.joint_names.size(); ++k)
            if (upper(ss.joint_names[k]) == name) return joint_in_skin[hj] = static_cast<int>(k);
        if (ss.joint_names.size() >= 256) return joint_in_skin[hj] = -1;
        ss.joint_names.push_back(hs.joint_names[hj]);
        if (ss.inverse_bind.size() + 1 == ss.joint_names.size())
            ss.inverse_bind.push_back(hj < hs.inverse_bind.size() ? hs.inverse_bind[hj] : std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
        if (ss.joint_parents.size() + 1 == ss.joint_names.size()) ss.joint_parents.push_back(-1);
        return joint_in_skin[hj] = static_cast<int>(ss.joint_names.size() - 1);
    };
    // the head's shape targets in the skin's (added, still for every other point, where the skin has none of that name)
    std::vector<std::size_t> target_in_skin(head.morphs.size());
    for (std::size_t t = 0; t < head.morphs.size(); ++t) {
        const auto it = std::find_if(skin.morphs.begin(), skin.morphs.end(), [&](const CasMorphTarget& m) { return m.name == head.morphs[t].name; });
        if (it != skin.morphs.end()) { target_in_skin[t] = static_cast<std::size_t>(it - skin.morphs.begin()); continue; }
        auto& added = skin.morphs.emplace_back();
        added.name = head.morphs[t].name;
        target_in_skin[t] = skin.morphs.size() - 1;
    }
    for (auto& m : skin.morphs) m.position.resize(sm.vertices.size(), std::array<float, 3>{0, 0, 0});
    std::size_t tied = 0;
    for (std::size_t v = 0; v < sm.vertices.size(); ++v) {
        if (!skin_edge_points.count(skin_open.point[v])) continue;
        auto& sv = sm.vertices[v];
        const auto p = s_pos(sv);
        float best = kTie * kTie, best_u = 0;
        const std::pair<std::uint32_t, std::uint32_t>* edge = nullptr;
        for (const auto& e : head_open.edges) {
            const auto a = s_pos(hm.vertices[e.first]), ab = s_sub(s_pos(hm.vertices[e.second]), a);
            const float l2 = s_dot(ab, ab);
            const float u = l2 > 0 ? std::clamp(s_dot(s_sub(p, a), ab) / l2, 0.f, 1.f) : 0.f;
            const auto d = s_sub(p, s_add(a, s_mul(ab, u)));
            if (const float dd = s_dot(d, d); dd <= best) best = dd, best_u = u, edge = &e;
        }
        if (!edge) continue;
        const auto ia = edge->first, ib = edge->second;
        const float u = best_u;
        const auto& ha = hm.vertices[ia];
        const auto& hb = hm.vertices[ib];
        for (int k = 0; k < 3; ++k) sv.position[k] = ha.position[k] + (hb.position[k] - ha.position[k]) * u;
        // the head's shading normal; the skin's own tangent (along its UVs) made square to it
        const auto n = unit(s_add(s_mul(unit(frame_normal(ha)), 1.f - u), s_mul(unit(frame_normal(hb)), u)));
        const V3s t0{sv.normal[0], sv.normal[1], sv.normal[2]};
        const auto t = unit(s_sub(t0, s_mul(n, s_dot(n, t0))));
        if (s_dot(n, n) > 0.5f && s_dot(t, t) > 0.5f) {
            const auto b = s_cross(n, t);
            for (int k = 0; k < 3; ++k) sv.normal[k] = t[static_cast<std::size_t>(k)];
            sv.decal_uv[0] = b[0];
            sv.decal_uv[1] = b[1];
            std::memcpy(sv.tangent_frame, &b[2], sizeof(float));
        }
        // the head's weights, blended along its edge, four at most
        std::vector<std::pair<int, float>> w;
        const auto add = [&](std::uint32_t hv, float share) {
            for (std::size_t k = 0; k < 4; ++k) {
                const float x = hs.weights[hv][k] * share;
                if (x <= 0) continue;
                const int j = skin_joint(hs.joints[hv][k]);
                if (j < 0) continue;
                const auto it = std::find_if(w.begin(), w.end(), [&](const auto& q) { return q.first == j; });
                if (it != w.end()) it->second += x; else w.emplace_back(j, x);
            }
        };
        add(ia, 1.f - u);
        add(ib, u);
        std::sort(w.begin(), w.end(), [](const auto& x, const auto& y) { return x.second > y.second; });
        if (w.size() > 4) w.resize(4);
        float total = 0;
        for (const auto& q : w) total += q.second;
        if (total > 0) {
            for (std::size_t k = 0; k < 4; ++k) {
                ss.joints[v][k] = static_cast<std::uint8_t>(k < w.size() ? w[k].first : 0);
                ss.weights[v][k] = k < w.size() ? w[k].second / total : 0.f;
            }
        }
        // its shapes: the head's (blended along the edge), none of the skin's own
        for (auto& m : skin.morphs) m.position[v] = {0, 0, 0};
        for (std::size_t tg = 0; tg < head.morphs.size(); ++tg) {
            const auto& hp = head.morphs[tg].position;
            const auto at = [&](std::uint32_t i) { return i < hp.size() ? hp[i] : std::array<float, 3>{0, 0, 0}; };
            const auto da = at(ia), db = at(ib);
            auto& out = skin.morphs[target_in_skin[tg]].position[v];
            for (std::size_t k = 0; k < 3; ++k) out[k] = da[k] + (db[k] - da[k]) * u;
        }
        ++tied;
    }
    return tied;
}
} // namespace skate3::assets

// ==== meshes ==== (HOST) the bare torso's own texture with what is painted on it taken off (the female one has a bra and the top of
// the briefs drawn on the skin): read in memory, nothing written.
namespace skate3::assets {
namespace {
float luminance(const std::uint8_t* p) { return (0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2]) / 255.f; }
} // namespace

CasPartGeometry trim_custom_cosmetic_covered(const CasPartGeometry& part, const CasPartGeometry& garment, float over) {
    const float kOver = over;
    constexpr float kThrough = 0.010f;
    TriGrid grid(0.03f);
    const auto& gm = garment.model;
    const auto frame_normal = [](const SkateVertex& v) {
        float bz;
        std::memcpy(&bz, v.tangent_frame, sizeof bz);
        return s_cross({v.normal[0], v.normal[1], v.normal[2]}, {v.decal_uv[0], v.decal_uv[1], bz});
    };
    for (std::size_t t = 0; t + 2 < gm.indices.size(); t += 3) {
        const auto& va = gm.vertices[gm.indices[t]];
        const auto& vb = gm.vertices[gm.indices[t + 1]];
        const auto& vc = gm.vertices[gm.indices[t + 2]];
        Tri tri{s_pos(va), s_pos(vb), s_pos(vc)};
        if (gm.native_frames) tri.n = s_add(frame_normal(va), s_add(frame_normal(vb), frame_normal(vc)));
        grid.add(tri);
    }
    CasPartGeometry out = part;
    const auto& m = part.model;
    std::vector<std::uint32_t> kept;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const auto& va = m.vertices[m.indices[t]];
        const auto a = s_pos(va), b = s_pos(m.vertices[m.indices[t + 1]]), c = s_pos(m.vertices[m.indices[t + 2]]);
        auto n = s_cross(s_sub(b, a), s_sub(c, a));
        const float len = std::sqrt(s_dot(n, n));
        if (len < 1e-12f) { kept.insert(kept.end(), {m.indices[t], m.indices[t + 1], m.indices[t + 2]}); continue; }
        n = s_mul(n, 1.f / len);
        if (m.native_frames && s_dot(frame_normal(va), n) < 0) n = s_mul(n, -1.f);
        const auto covered = [&](const V3s& p) {
            bool hit = false;
            const auto ray = [&](const V3s& dir, float reach, bool parallel) {
                if (hit) return;
                grid.around(s_add(p, s_mul(dir, reach * 0.5f)), reach, [&](const Tri& g) {
                    if (hit || (s_dot(g.n, g.n) > 0 && s_dot(g.n, n) <= 0)) return;
                    if (parallel) {
                        const auto fn = s_cross(s_sub(g.b, g.a), s_sub(g.c, g.a));
                        const float fl = std::sqrt(s_dot(fn, fn));
                        if (fl < 1e-12f || std::abs(s_dot(fn, n)) <= 0.5f * fl) return;
                    }
                    const float d = ray_triangle(p, dir, g);
                    hit = d >= -0.002f && d <= reach;
                });
            };
            ray(n, kOver, false);
            ray(s_mul(n, -1.f), kThrough, true);
            return hit;
        };
        const auto centre = s_mul(s_add(a, s_add(b, c)), 1.f / 3.f);
        if (!(covered(a) && covered(b) && covered(c) && covered(centre))) kept.insert(kept.end(), {m.indices[t], m.indices[t + 1], m.indices[t + 2]});
    }
    out.model.indices = std::move(kept); // (its vertices stay: their morphs, skin and any cloth particles keep their places)
    return out;
}

CasPartGeometry trim_custom_cosmetic_under(const CasPartGeometry& under, const CasPartGeometry& garment, float reach) {
    TriGrid mesh_grid(0.03f); // (not "near": a Windows macro)
    const auto& gm = garment.model;
    for (std::size_t t = 0; t + 2 < gm.indices.size(); t += 3)
        mesh_grid.add({s_pos(gm.vertices[gm.indices[t]]), s_pos(gm.vertices[gm.indices[t + 1]]), s_pos(gm.vertices[gm.indices[t + 2]])});
    CasPartGeometry out = under;
    const auto& m = under.model;
    std::vector<std::uint32_t> kept;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const auto a = s_pos(m.vertices[m.indices[t]]), b = s_pos(m.vertices[m.indices[t + 1]]), c = s_pos(m.vertices[m.indices[t + 2]]);
        const auto centre = s_mul(s_add(a, s_add(b, c)), 1.f / 3.f);
        bool close = false;
        for (const auto& p : {a, b, c, centre}) {
            if (close) break;
            mesh_grid.around(p, reach, [&](const Tri& g) { if (!close) close = point_triangle_d2(p, g) <= reach * reach; });
        }
        if (!close) kept.insert(kept.end(), {m.indices[t], m.indices[t + 1], m.indices[t + 2]});
    }
    out.model.indices = std::move(kept); // (its vertices stay: their morphs and cloth particles keep their places)
    return out;
}

// ==== props ==== (HOST, 2026-12-04: the user's wired earbuds were modelled on a bare chest; with a T-shirt on, the wire's lower half
// and its hanging pod were inside the shirt) a pack item worn over the clothes: every point the worn top or trousers cover is moved
// out through them. "Covered": a ray from the body's axis out through the point (horizontal, from x 0, z -0.02: the spine) meets one
// of `clothes`' faces within 10 cm beyond it; the point goes to the farthest such face along the ray (a garment's inside and outside
// layers both passed) plus `clearance`. The moves are spread along the item (its points welded where they meet, 30 passes of
// neighbour averages, never below a point's own need), so a wire bends over the collar instead of stepping, within 6 cm above the
// highest covered point; a loose piece under 3 cm (a hanging pod) moves whole. Returns how many points moved.
std::size_t drape_custom_cosmetic_over(CasPartGeometry& item, std::span<const CasPartGeometry* const> clothes, float clearance) {
    auto& vs = item.model.vertices;
    if (vs.empty() || clothes.empty()) return 0;
    TriGrid grid(0.03f);
    std::size_t faces = 0;
    for (const auto* c : clothes) {
        if (!c) continue;
        const auto& m = c->model;
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3, ++faces)
            grid.add({s_pos(m.vertices[m.indices[t]]), s_pos(m.vertices[m.indices[t + 1]]), s_pos(m.vertices[m.indices[t + 2]])});
    }
    if (!faces) return 0;
    constexpr float kReach = 0.10f, kAxisZ = -0.02f;
    // the welded points (a wire's UV seams) and their neighbours along the item's edges
    std::vector<std::uint32_t> weld(vs.size());
    {
        std::map<std::array<std::int64_t, 3>, std::uint32_t> at;
        for (std::uint32_t i = 0; i < vs.size(); ++i) {
            const std::array<std::int64_t, 3> k{std::llround(vs[i].position[0] / 0.0002f), std::llround(vs[i].position[1] / 0.0002f),
                                                std::llround(vs[i].position[2] / 0.0002f)};
            weld[i] = at.try_emplace(k, i).first->second;
        }
    }
    std::vector<std::vector<std::uint32_t>> next(vs.size());
    const auto& idx = item.model.indices;
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        for (int k = 0; k < 3; ++k) {
            const auto a = weld[idx[t + std::size_t(k)]], b = weld[idx[t + std::size_t((k + 1) % 3)]];
            if (a != b) { next[a].push_back(b); next[b].push_back(a); }
        }
    // each welded point's need: out along its ray to past the farthest covering face
    std::vector<V3s> need(vs.size(), V3s{}), move(vs.size(), V3s{});
    std::vector<V3s> ray(vs.size(), V3s{});
    std::size_t covered = 0;
    for (std::uint32_t i = 0; i < vs.size(); ++i) {
        if (weld[i] != i) continue;
        const auto p = s_pos(vs[i]);
        V3s dir{p[0], 0.f, p[2] - kAxisZ};
        const float len = std::sqrt(s_dot(dir, dir));
        if (len < 1e-4f) continue;
        dir = s_mul(dir, 1.f / len);
        ray[i] = dir;
        float farthest = -1.f;
        grid.around(s_add(p, s_mul(dir, kReach * 0.5f)), kReach, [&](const Tri& g) {
            const float d = ray_triangle(p, dir, g);
            if (d >= 0.f && d <= kReach) farthest = std::max(farthest, d);
        });
        if (farthest >= 0.f) { need[i] = s_mul(dir, farthest + clearance); move[i] = need[i]; ++covered; }
    }
    if (!covered) return 0;
    for (int pass = 0; pass < 30; ++pass) {
        std::vector<V3s> blended = move;
        for (std::uint32_t i = 0; i < vs.size(); ++i) {
            if (weld[i] != i || next[i].empty()) continue;
            V3s sum = move[i];
            for (const auto j : next[i]) sum = s_add(sum, move[j]);
            blended[i] = s_mul(sum, 1.f / float(next[i].size() + 1));
            const float own = std::sqrt(s_dot(need[i], need[i]));
            if (own > 0) { // never less than its own need along its ray
                const float along = s_dot(blended[i], ray[i]);
                if (along < own) blended[i] = s_add(blended[i], s_mul(ray[i], own - along));
            }
        }
        move = std::move(blended);
    }
    // the bend stays within 6 cm above the highest covered point: what hangs from higher up (the pods in the ears, a chain's belt
    // loops) keeps its place
    float top_covered = -1e9f;
    for (std::uint32_t i = 0; i < vs.size(); ++i)
        if (weld[i] == i && s_dot(need[i], need[i]) > 0) top_covered = std::max(top_covered, vs[i].position[1]);
    for (std::uint32_t i = 0; i < vs.size(); ++i) {
        if (weld[i] != i) continue;
        const float above = vs[i].position[1] - top_covered;
        if (above > 0) move[i] = s_mul(move[i], std::clamp(1.f - above / 0.06f, 0.f, 1.f));
    }
    // loose small pieces whole (their points' mean move)
    {
        std::vector<std::uint32_t> piece(vs.size());
        for (std::uint32_t i = 0; i < vs.size(); ++i) piece[i] = weld[i];
        const auto root = [&](std::uint32_t i) { while (piece[i] != i) i = piece[i] = piece[piece[i]]; return i; };
        for (std::uint32_t i = 0; i < vs.size(); ++i) for (const auto j : next[i]) piece[root(i)] = root(j);
        std::map<std::uint32_t, std::pair<V3s, V3s>> box; // lo, hi
        std::map<std::uint32_t, std::pair<V3s, float>> mean;
        for (std::uint32_t i = 0; i < vs.size(); ++i) {
            const auto r = root(weld[i]);
            const auto p = s_pos(vs[i]);
            auto [it, fresh] = box.try_emplace(r, p, p);
            for (std::size_t k = 0; k < 3; ++k) it->second.first[k] = std::min(it->second.first[k], p[k]), it->second.second[k] = std::max(it->second.second[k], p[k]);
            auto& m = mean[r];
            m.first = s_add(m.first, move[weld[i]]);
            m.second += 1.f;
        }
        for (std::uint32_t i = 0; i < vs.size(); ++i) {
            const auto r = root(weld[i]);
            const auto span = s_sub(box[r].second, box[r].first);
            if (std::sqrt(s_dot(span, span)) < 0.03f) move[weld[i]] = s_mul(mean[r].first, 1.f / mean[r].second);
        }
    }
    std::size_t moved = 0;
    for (std::uint32_t i = 0; i < vs.size(); ++i) {
        const auto& m = move[weld[i]];
        if (s_dot(m, m) < 1e-10f) continue;
        for (std::size_t k = 0; k < 3; ++k) vs[i].position[k] += m[k];
        ++moved;
    }
    return moved;
}

void clean_custom_cosmetic_skin(std::vector<std::pair<std::string, SkateTexture>>& textures) {
    SkateTexture* diffuse = nullptr;
    for (auto& [channel, t] : textures) if (channel == "diffuse" && t.width && t.height) diffuse = &t;
    if (!diffuse) return;
    const std::size_t w = diffuse->width, h = diffuse->height;
    // the skin's own brightness: the median of the texture (skin covers most of it)
    std::vector<float> lum(w * h);
    for (std::size_t i = 0; i < w * h; ++i) lum[i] = luminance(diffuse->rgba.data() + i * 4);
    auto sorted = lum;
    std::nth_element(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 2), sorted.end());
    const float skin = sorted[sorted.size() / 2];
    // painted on: well darker than the skin (a navel or a shadow is not), grown by a few texels for its soft edge. ==== (2026-11-29,
    // the off-shoulder tops showed a strap and the bow) or well less warm than it: the bra's white outline, bow and straps are grey
    // (red - blue 0 of 255) where skin is warm (the average variant: 41 at its 1st percentile, 50 its median, outside the bra rows),
    // measured as (red - blue) / red so a darker tone compares alike; only when the skin is warm at all
    std::vector<float> warmth(w * h);
    for (std::size_t i = 0; i < w * h; ++i) {
        const auto* p = diffuse->rgba.data() + i * 4;
        warmth[i] = p[0] > 8 ? (static_cast<float>(p[0]) - static_cast<float>(p[2])) / static_cast<float>(p[0]) : 0.f;
    }
    auto warm_sorted = warmth;
    std::nth_element(warm_sorted.begin(), warm_sorted.begin() + static_cast<std::ptrdiff_t>(warm_sorted.size() / 2), warm_sorted.end());
    const float skin_warmth = warm_sorted[warm_sorted.size() / 2];
    std::vector<std::uint8_t> mask(w * h, 0);
    for (std::size_t i = 0; i < w * h; ++i) mask[i] = lum[i] < 0.7f * skin || (skin_warmth > 0.08f && warmth[i] < 0.5f * skin_warmth);
    for (int pass = 0; pass < 4; ++pass) {
        auto grown = mask;
        for (std::size_t y = 0; y < h; ++y)
            for (std::size_t x = 0; x < w; ++x)
                if (mask[y * w + x])
                    for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                        const auto nx = static_cast<std::ptrdiff_t>(x) + dx, ny = static_cast<std::ptrdiff_t>(y) + dy;
                        if (nx >= 0 && ny >= 0 && nx < static_cast<std::ptrdiff_t>(w) && ny < static_cast<std::ptrdiff_t>(h)) grown[std::size_t(ny) * w + std::size_t(nx)] = 1;
                    }
        mask = std::move(grown);
    }
    // a column's masked runs take the skin above and below them, blended across (the bra and the waistband run across the torso)
    for (auto& [channel, t] : textures) {
        if (!t.width || !t.height || t.rgba.size() < std::size_t(t.width) * t.height * 4) continue;
        if (channel != "diffuse" && channel != "normal" && channel != "specular") continue;
        const std::size_t tw = t.width, th = t.height;
        std::vector<std::uint8_t> m(tw * th);
        for (std::size_t y = 0; y < th; ++y)
            for (std::size_t x = 0; x < tw; ++x) m[y * tw + x] = mask[std::min(h - 1, y * h / th) * w + std::min(w - 1, x * w / tw)];
        for (std::size_t x = 0; x < tw; ++x)
            for (std::size_t y = 0; y < th;) {
                if (!m[y * tw + x]) { ++y; continue; }
                std::size_t end = y;
                while (end < th && m[end * tw + x]) ++end;
                const bool above = y > 0, below = end < th;
                for (std::size_t k = y; k < end; ++k) {
                    const float f = above && below ? static_cast<float>(k - y + 1) / static_cast<float>(end - y + 1) : above ? 0.f : 1.f;
                    auto* dst = t.rgba.data() + (k * tw + x) * 4;
                    const auto* a = t.rgba.data() + ((above ? y - 1 : end) * tw + x) * 4;
                    const auto* b = t.rgba.data() + ((below ? end : y - 1) * tw + x) * 4;
                    for (int c = 0; c < 4; ++c) dst[c] = static_cast<std::uint8_t>(std::lround(a[c] * (1 - f) + b[c] * f));
                }
                y = end;
            }
    }
}
} // namespace skate3::assets
