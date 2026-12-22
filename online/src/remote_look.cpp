#include "skate3/online/remote_look.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace skate3::online {
namespace {

struct LookError : std::runtime_error {
    explicit LookError(const std::string& what) : std::runtime_error(what) {}
};

// The Rust port's replay-archive `Store` codec and the game's recipe stream are both big-endian.
class BigEndian {
public:
    explicit BigEndian(ByteSpan data) : data_(data) {}
    std::size_t position() const { return at_; }
    std::size_t remaining() const { return data_.size() - at_; }
    ByteSpan raw(std::size_t count) {
        if (count > remaining()) throw LookError("truncated");
        const auto slice = data_.subspan(at_, count);
        at_ += count;
        return slice;
    }
    std::uint8_t u8() { return raw(1)[0]; }
    std::uint32_t u32() {
        const auto b = raw(4);
        return (std::uint32_t(b[0]) << 24) | (std::uint32_t(b[1]) << 16) | (std::uint32_t(b[2]) << 8) | std::uint32_t(b[3]);
    }
    std::uint64_t u64() {
        const std::uint64_t high = u32();
        return (high << 32) | u32();
    }
    float f32() {
        const std::uint32_t bits = u32();
        float value;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }
    // A count of items of at least `least` bytes each: never more than the bytes left can hold.
    std::size_t count(std::uint64_t value, std::size_t least, const char* what) {
        if (value > remaining() / (least ? least : 1)) throw LookError(std::string(what) + " count outside the bytes sent");
        return static_cast<std::size_t>(value);
    }
    std::string text(std::size_t length, std::size_t most, const char* what) {
        if (length > most) throw LookError(std::string(what) + " too long");
        const auto b = raw(length);
        return std::string(reinterpret_cast<const char*>(b.data()), b.size());
    }

private:
    ByteSpan data_;
    std::size_t at_ = 0;
};

bool name_text(std::string_view s, std::size_t most, std::string_view extra) {
    if (s.empty() || s.size() > most) return false;
    return std::all_of(s.begin(), s.end(), [&](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || extra.find(c) != std::string_view::npos; });
}
bool hex_id(std::string_view s) {
    if (s.empty() || s.size() > 16) return false;
    return std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); });
}
// A plain decimal number as the profile text writes them (operator<< of a float): finite, within +-1e6.
bool number(std::string_view s) {
    if (s.empty() || s.size() > 24) return false;
    if (!std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E'; })) return false;
    try {
        std::size_t used = 0;
        const float v = std::stof(std::string(s), &used);
        return used == s.size() && std::isfinite(v) && std::fabs(v) <= 1.0e6f;
    } catch (const std::exception&) { return false; }
}
// ==== custom pictures online ==== a stamp_png line's picture as its sender's game names it: "local-png:<file>" (letters, digits,
// '.', '_', '-', ' ', 5..120 of them, not starting with '.' or ' ', a PNG / JPEG / GIF / MP4 name), and its revision (letters,
// digits, ':', '.', '-'). Only a name: a receiver never opens a file by it (it draws the picture the sender's game sends).
bool picture_reference(std::string_view s) {
    constexpr std::string_view prefix = "local-png:";
    if (!s.starts_with(prefix)) return false;
    const auto name = s.substr(prefix.size());
    if (name.size() < 5 || name.size() > 120 || name.front() == '.' || name.front() == ' ') return false;
    if (!std::all_of(name.begin(), name.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' || c == ' '; }))
        return false;
    const auto dot = name.rfind('.');
    std::string ext(name.substr(dot == std::string_view::npos ? name.size() : dot));
    for (auto& c : ext) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" || ext == ".mp4";
}
bool revision_text(std::string_view s) { return name_text(s, 64, ":.-"); }
bool number_triple(std::string_view s) {
    std::size_t parts = 0;
    while (true) {
        const auto comma = s.find(',');
        if (!number(s.substr(0, comma))) return false;
        ++parts;
        if (comma == std::string_view::npos) break;
        s.remove_prefix(comma + 1);
    }
    return parts == 3;
}

// The recipe inside a Skate 2 look (CharacterEntity::Pack v7; Rust crates/skate2-formats/src/recipe.rs parse_prefix,
// recipe/customizations.rs). Strings: u32 length + bytes. The limits are the Rust receiver's (`admissible`).
void read_recipe(ByteSpan bytes, Skate2Look& look) {
    BigEndian r(bytes);
    const auto string = [&](const char* what) { return r.text(r.u32(), 96, what); };
    if (r.u32() != 7) throw LookError("recipe version");
    look.schema = string("schema name");
    r.u32(); // category
    r.u32(); // memory category
    r.u32(); // clone type
    const auto components = r.count(r.u32(), 8, "components");
    if (components > 32) throw LookError("more than 32 components");
    std::size_t lods_total = 0, parameters_total = 0;
    look.components.resize(components);
    for (auto& component : look.components) {
        component.name = string("component name");
        const auto models = r.count(r.u32(), 12, "models");
        if (models > 4) throw LookError("more than 4 models in a component");
        component.models.resize(models);
        for (auto& model : component.models) {
            model.asset = r.u64();
            const auto lods = r.count(r.u32(), 21, "LODs");
            if (lods > 4) throw LookError("more than 4 LODs in a model");
            lods_total += lods;
            if (lods_total > 64) throw LookError("more than 64 LODs");
            model.lods.resize(lods);
            for (auto& lod : model.lods) {
                lod.level = r.u8();
                lod.asset = r.u64();
                lod.arena = r.u64();
                lod.instances.resize(r.count(r.u32(), 4, "material instances"));
                for (auto& instance : lod.instances) {
                    instance.resize(r.count(r.u32(), 12, "materials"));
                    for (auto& material : instance) {
                        material.asset = r.u64();
                        const auto parameters = r.count(r.u32(), 12, "shader parameters");
                        parameters_total += parameters;
                        if (parameters_total > 512) throw LookError("more than 512 texture parameters");
                        material.parameters.resize(parameters);
                        for (auto& parameter : material.parameters) {
                            parameter.channel = string("channel name");
                            parameter.texture = r.u64();
                        }
                    }
                }
            }
        }
    }
    if (r.u8() != 0) { // Character::Customizations v2
        look.customized = true;
        if (r.u32() != 2) throw LookError("customizations version");
        look.male = r.u8() != 0;
        r.u32(); // colour capacity
        look.colours.resize(r.count(r.u32(), 44, "colours"));
        // The values as the Rust sender leaves them (characters.rs `shared`): 0..8, not finite = 1.
        const auto channel = [&] { const float v = r.f32(); return std::isfinite(v) ? std::clamp(v, 0.f, 8.f) : 1.f; };
        for (auto& colour : look.colours) {
            colour.key = static_cast<std::int32_t>(r.u32());
            for (auto& v : colour.base) v = channel();
            for (auto& v : colour.highlight) v = channel();
            colour.model = r.u64();
            colour.material = r.u64();
        }
        r.u32(); // stamp capacity
        const auto stamps = r.count(r.u32(), 30, "stamps");
        for (std::size_t k = 0; k < stamps; ++k) { // the sender already put each stamp's decal into its part's parameters
            const auto path = r.raw(r.count(r.u32(), 1, "stamp path"));
            const auto rest = r.raw(8 + 8 + 8 + 1 + 1); // model, material, stamp material, user generated, key
            // this port's own look (encode_skate2_look): a user-generated stamp's path, which no Skate 2 game reads
            const std::string_view text(reinterpret_cast<const char*>(path.data()), path.size());
            if (rest[24] != 0 && text.starts_with(EMBEDDED_LOOK_TAG) && text.size() <= EMBEDDED_LOOK_TAG.size() + 4 * (SKATE3_LOOK_TEXT + 64) / 3 + 4)
                look.embedded_look.assign(text);
        }
        r.u32(); // embedded capacity
        r.raw(2 * r.count(r.u32(), 2, "embedded stamps"));
        look.morphs.resize(r.count(r.u32(), 4, "morphs"));
        for (auto& v : look.morphs) { v = r.f32(); v = std::isfinite(v) ? std::clamp(v, -4.f, 4.f) : .5f; }
    }
    while (r.position() % 4)
        if (r.u8() != 0) throw LookError("recipe padding");
    const auto body = r.position();
    if (r.u32() != body) throw LookError("recipe size footer");
    if (r.remaining()) throw LookError("bytes after the recipe");
}

// Version 1 (Rust remote_skater.rs encode_character / Character::decode): the replay archive's character catalog.
// usize = u64, Vec = u64 count + items, String = u64 length + bytes, bool = one byte.
Skate2Look read_skate2(ByteSpan bytes) {
    BigEndian r(bytes);
    Skate2Look look;
    if (r.u8() != 1) throw LookError("character version");
    if (r.u64() != 1) throw LookError("not one character scene");
    look.category = r.text(r.count(r.u64(), 1, "category"), 32, "category");
    // A player is a pro or a created skater. The Rust game also knows livingworld / vehicle / test catalogs: not a player's.
    if (look.category != "marquee" && look.category != "createacharacter") throw LookError("category " + look.category.substr(0, 20));
    read_recipe(r.raw(r.count(r.u64(), 1, "recipe")), look);
    if (!name_text(look.schema, 64, "_-")) throw LookError("schema name");
    for (const auto& component : look.components)
        if (!name_text(component.name, 32, "_")) throw LookError("component name");
    if (r.u64() != 1) throw LookError("not one skinning palette");
    if (r.u64() != 0) throw LookError("palette scene index");
    look.lod_level = r.u8();
    look.bones = r.count(r.u64(), 64, "hierarchy bones");
    if (look.bones == 0 || look.bones > 512) throw LookError("hierarchy size");
    r.raw(look.bones * 64); // hierarchy_inverse_bind_pose: the port binds by bone name from the part files instead
    const auto parts = r.count(r.u64(), 48, "skinning parts");
    for (std::size_t p = 0; p < parts; ++p) {
        const auto component = r.u64(), model = r.u64(), lod = r.u64();
        if (component >= look.components.size() || model >= look.components[static_cast<std::size_t>(component)].models.size() ||
            lod >= look.components[static_cast<std::size_t>(component)].models[static_cast<std::size_t>(model)].lods.size())
            throw LookError("skinning part outside the recipe");
        const auto remap = r.count(r.u64(), 8, "bone remap");
        for (std::size_t k = 0; k < remap; ++k)
            if (r.u64() >= look.bones) throw LookError("bone remap outside the hierarchy");
        r.u64(); // fallback bone count
        r.u64(); // packed matrix count
    }
    if (r.u64() != 1) throw LookError("not one rig");
    const auto rig_bones = r.count(r.u64(), 4, "rig parents");
    if (rig_bones != look.bones) throw LookError("rig and hierarchy sizes differ");
    r.raw(rig_bones * 4);
    const auto trajectory = r.u8();
    if (trajectory > 1) throw LookError("trajectory flag");
    if (trajectory) r.u64();
    const auto skeleton_parts = r.count(r.u64(), 24, "skeleton parts");
    for (std::size_t p = 0; p < skeleton_parts; ++p) {
        r.raw(r.count(r.u64(), 1, "skeleton part name"));
        r.u64();
        r.u64();
    }
    if (r.count(r.u64(), 48, "bind") != rig_bones) throw LookError("bind size");
    r.raw(rig_bones * 48);
    if (r.count(r.u64(), 64, "inverse bind") != rig_bones) throw LookError("inverse bind size");
    r.raw(rig_bones * 64);
    r.raw(8 + 8 + 14 * 8 + 6 * 4); // hips, board, twist bones, local bounds
    if (r.remaining()) throw LookError("trailing bytes");
    return look;
}

Skate3Look read_skate3(ByteSpan bytes) {
    // 'S' '3', format 1, kind; Marquee: u8 length + name; Created: u16 (big-endian) length + text. Bytes after the
    // look are a later format's and are ignored.
    if (bytes.size() < 4 || bytes[2] != 1) throw LookError("look format");
    Skate3Look look;
    if (bytes[3] > 2) throw LookError("look kind");
    look.kind = static_cast<Skate3Look::Kind>(bytes[3]);
    if (look.kind == Skate3Look::Kind::Marquee) {
        if (bytes.size() < 5 || bytes.size() < 5u + bytes[4]) throw LookError("truncated");
        look.text.assign(reinterpret_cast<const char*>(bytes.data()) + 5, bytes[4]);
        if (!valid_look_name(look.text)) throw LookError("recipe name");
    } else if (look.kind == Skate3Look::Kind::Created) {
        if (bytes.size() < 6) throw LookError("truncated");
        const std::size_t length = (std::size_t(bytes[4]) << 8) | bytes[5];
        if (length > SKATE3_LOOK_TEXT || bytes.size() < 6 + length) throw LookError("truncated");
        look.text = checked_profile_text(std::string_view(reinterpret_cast<const char*>(bytes.data()) + 6, length));
        if (look.text.empty()) throw LookError("profile text");
    }
    return look;
}

// ---- writing a Skate 2 character ----
class BigWriter {
public:
    Bytes b;
    void u8(std::uint8_t v) { b.push_back(v); }
    void u32(std::uint32_t v) { for (int s = 24; s >= 0; s -= 8) b.push_back(static_cast<std::uint8_t>(v >> s)); }
    void u64(std::uint64_t v) { u32(static_cast<std::uint32_t>(v >> 32)); u32(static_cast<std::uint32_t>(v)); }
    void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
    void f32(float v) { std::uint32_t bits; std::memcpy(&bits, &v, sizeof bits); u32(bits); }
    void str32(std::string_view s) { u32(static_cast<std::uint32_t>(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    void str64(std::string_view s) { u64(s.size()); b.insert(b.end(), s.begin(), s.end()); }
    void raw(ByteSpan s) { b.insert(b.end(), s.begin(), s.end()); }
};

constexpr std::string_view kBase64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
std::string base64(ByteSpan bytes) {
    std::string out;
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const std::uint32_t n = (std::uint32_t(bytes[i]) << 16) | (i + 1 < bytes.size() ? std::uint32_t(bytes[i + 1]) << 8 : 0u) |
                                (i + 2 < bytes.size() ? std::uint32_t(bytes[i + 2]) : 0u);
        out.push_back(kBase64[(n >> 18) & 63]);
        out.push_back(kBase64[(n >> 12) & 63]);
        out.push_back(i + 1 < bytes.size() ? kBase64[(n >> 6) & 63] : '=');
        out.push_back(i + 2 < bytes.size() ? kBase64[n & 63] : '=');
    }
    return out;
}
Bytes unbase64(std::string_view text) {
    if (text.size() % 4) throw LookError("embedded look encoding");
    Bytes out;
    for (std::size_t i = 0; i < text.size(); i += 4) {
        std::uint32_t n = 0;
        int pad = 0;
        for (std::size_t k = 0; k < 4; ++k) {
            const char c = text[i + k];
            std::uint32_t v = 0;
            if (c == '=' && i + 4 == text.size() && k >= 2) ++pad;
            else {
                const auto at = kBase64.find(c);
                if (at == std::string_view::npos || pad) throw LookError("embedded look encoding");
                v = static_cast<std::uint32_t>(at);
            }
            n = (n << 6) | v;
        }
        out.push_back(static_cast<std::uint8_t>(n >> 16));
        if (pad < 2) out.push_back(static_cast<std::uint8_t>(n >> 8));
        if (pad < 1) out.push_back(static_cast<std::uint8_t>(n));
    }
    return out;
}

// Where a v7 recipe's has-customizations byte is: its header and parts walked as read_recipe walks them (`out`: the parts).
std::size_t recipe_parts_end(ByteSpan recipe, std::vector<Skate2Look::Component>* out = nullptr, std::string* schema = nullptr) {
    BigEndian r(recipe);
    // Version 7: Skate 2's CharacterEntity::Pack (the online protocol). Version 4: Skate 1's marquee .recipe files
    // (assets/skate1_data.hpp), the same field layout with an older version number (research/CREATE_A_SKATER.md).
    const std::uint32_t version = r.u32();
    if (version != 7 && version != 4) throw LookError("recipe version");
    const auto schema_name = r.text(r.u32(), 96, "schema name");
    if (schema) *schema = schema_name;
    r.u32(); r.u32(); r.u32();
    const auto components = r.count(r.u32(), 8, "components");
    if (components > 64) throw LookError("more than 64 components");
    if (out) out->resize(components);
    for (std::size_t c = 0; c < components; ++c) {
        const auto name = r.text(r.u32(), 96, "component name");
        const auto models = r.count(r.u32(), 12, "models");
        if (out) { (*out)[c].name = name; (*out)[c].models.resize(models); }
        for (std::size_t m = 0; m < models; ++m) {
            const auto asset = r.u64();
            const auto lods = r.count(r.u32(), 21, "LODs");
            if (out) { (*out)[c].models[m].asset = asset; (*out)[c].models[m].lods.resize(lods); }
            for (std::size_t l = 0; l < lods; ++l) {
                Skate2Look::Lod lod;
                lod.level = r.u8(); lod.asset = r.u64(); lod.arena = r.u64();
                lod.instances.resize(r.count(r.u32(), 4, "material instances"));
                for (auto& instance : lod.instances) {
                    instance.resize(r.count(r.u32(), 12, "materials"));
                    for (auto& material : instance) {
                        material.asset = r.u64();
                        material.parameters.resize(r.count(r.u32(), 12, "shader parameters"));
                        for (auto& p : material.parameters) { p.channel = r.text(r.u32(), 96, "channel name"); p.texture = r.u64(); }
                    }
                }
                if (out) (*out)[c].models[m].lods[l] = std::move(lod);
            }
        }
    }
    if (r.remaining() < 1) throw LookError("recipe without its customizations flag");
    return r.position();
}

} // namespace

std::vector<Skate2Look::Component> recipe_components(ByteSpan recipe, std::string* schema) {
    std::vector<Skate2Look::Component> out;
    recipe_parts_end(recipe, &out, schema);
    return out;
}

Bytes encode_skate2_look(const Skate2LookWrite& look, std::string* error) {
    try {
        const std::size_t n = look.parents.size();
        if (n == 0 || n > 512 || look.bind.size() != n || look.hierarchy_inverse_bind.size() != n) throw LookError("the hierarchy, its bind pose and inverse binds differ in size");
        if (look.hips >= n || look.board >= n || std::any_of(look.twist.begin(), look.twist.end(), [&](std::uint64_t b) { return b >= n; }))
            throw LookError("a named bone outside the hierarchy");
        for (std::size_t b = 0; b < n; ++b)
            if (look.parents[b] < -1 || (look.parents[b] >= static_cast<std::int32_t>(b) && b != 0)) throw LookError("a bone before its parent");
        if (!look.morphs.empty() && look.morphs.size() != 21) throw LookError("body weights are 0 or 21");
        for (const auto& part : look.parts)
            if (std::any_of(part.remap.begin(), part.remap.end(), [&](std::uint64_t h) { return h >= n; })) throw LookError("a bone remap outside the hierarchy");
        // the recipe: the Skate 3 recipe's header and parts, then Skate 2's Customizations v2 (Rust recipe/customizations.rs)
        const std::size_t parts_end = recipe_parts_end(look.skate3_recipe);
        BigWriter recipe;
        recipe.raw(ByteSpan(look.skate3_recipe).first(parts_end));
        recipe.u8(1);
        recipe.u32(2);
        recipe.u8(look.male ? 1 : 0);
        recipe.u32(static_cast<std::uint32_t>(std::max<std::size_t>(12, look.colours.size())));
        recipe.u32(static_cast<std::uint32_t>(look.colours.size()));
        for (const auto& c : look.colours) {
            recipe.i32(c.key);
            for (const float v : c.base) recipe.f32(std::isfinite(v) ? std::clamp(v, 0.f, 8.f) : 1.f);
            for (const float v : c.highlight) recipe.f32(std::isfinite(v) ? std::clamp(v, 0.f, 8.f) : 1.f);
            recipe.u64(c.model);
            recipe.u64(c.material);
        }
        recipe.u32(3); // stamp capacity; this port's stamps are already the parts' decal textures (save_cac_recipe)
        recipe.u32(look.embedded_look.empty() ? 0 : 1);
        if (!look.embedded_look.empty()) {
            recipe.str32(std::string(EMBEDDED_LOOK_TAG) + base64(look.embedded_look));
            recipe.u64(0); recipe.u64(0); recipe.u64(0);
            recipe.u8(1); // user generated: a Skate 2 game drops it unread
            recipe.u8(0);
        }
        recipe.u32(6); // embedded tattoos: none (8) for each of the six part keys, as a fresh Skate 2 skater
        recipe.u32(6);
        for (std::uint8_t k = 0; k < 6; ++k) { recipe.u8(k); recipe.u8(8); }
        recipe.u32(static_cast<std::uint32_t>(look.morphs.size()));
        for (const float v : look.morphs) recipe.f32(std::isfinite(v) ? std::clamp(v, -4.f, 4.f) : .5f);
        while (recipe.b.size() % 4) recipe.u8(0);
        recipe.u32(static_cast<std::uint32_t>(recipe.b.size()));
        // the catalog (Rust replay_editor_archive/characters.rs Catalog::put, codec.rs Store)
        BigWriter w;
        w.u8(1);
        w.u64(1);
        w.str64("createacharacter");
        w.u64(recipe.b.size());
        w.raw(recipe.b);
        w.u64(1);
        w.u64(0);
        w.u8(look.lod_level);
        w.u64(n);
        for (const auto& m : look.hierarchy_inverse_bind) for (const float v : m) w.f32(v);
        w.u64(look.parts.size());
        for (const auto& part : look.parts) {
            w.u64(part.component); w.u64(part.model); w.u64(part.lod);
            w.u64(part.remap.size());
            for (const auto h : part.remap) w.u64(h);
            w.u64(part.fallback);
            w.u64(part.packed);
        }
        w.u64(1);
        w.u64(n);
        for (const auto p : look.parents) w.i32(p);
        w.u8(1); w.u64(0); // the trajectory bone: 0
        w.u64(0);           // no skeleton parts (a remote skater's pose reads none)
        w.u64(n);
        for (const auto& s : look.bind) for (const float v : s) w.f32(v);
        w.u64(n);
        for (const auto& m : look.hierarchy_inverse_bind) for (const float v : m) w.f32(v);
        w.u64(look.hips);
        w.u64(look.board);
        for (const auto t : look.twist) w.u64(t);
        for (const float v : look.bounds) w.f32(v);
        if (w.b.size() > 128 * 1024) throw LookError("larger than a recipe (" + std::to_string(w.b.size()) + " bytes)");
        return w.b;
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        return {};
    }
}

bool valid_look_name(std::string_view name) {
    if (name.empty() || name.size() > SKATE3_LOOK_NAME) return false;
    return std::all_of(name.begin(), name.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

std::string checked_profile_text(std::string_view text, std::string* problem) {
    if (problem) problem->clear();
    std::size_t lines = 0;
    const auto refuse = [&](const std::string& why) {
        if (problem) *problem = why;
        return std::string();
    };
    if (text.empty()) return refuse("empty");
    if (text.size() > SKATE3_LOOK_TEXT) return refuse("longer than " + std::to_string(SKATE3_LOOK_TEXT) + " bytes");
    std::string out;
    bool selected = false;
    while (!text.empty()) {
        const auto end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty()) continue;
        if (++lines > SKATE3_LOOK_LINES) return refuse("more than " + std::to_string(SKATE3_LOOK_LINES) + " lines");
        std::vector<std::string_view> f;
        for (std::string_view rest = line;;) {
            const auto tab = rest.find('\t');
            f.push_back(rest.substr(0, tab));
            if (tab == std::string_view::npos) break;
            rest.remove_prefix(tab + 1);
        }
        const auto bad = [&] { return refuse("line " + std::to_string(lines) + " (" + std::string(f[0].substr(0, 24)) + ")"); };
        bool keep = false;
        if (f[0] == "select") {
            if (f.size() != 4 || !name_text(f[1], 32, "_") || !hex_id(f[2]) || !hex_id(f[3])) return bad();
            keep = selected = true;
        } else if (f[0] == "scalar") {
            if (f.size() != 3 || !name_text(f[1], 64, "._") || !number(f[2])) return bad();
            keep = f[1].starts_with("morphs."); // truck / wheel belong to the sender's physics
        } else if (f[0] == "tint") {
            // ==== hex colours ==== an item tinted whole ends in "whole" (CasLiveSkater multiplies its whole image)
            if ((f.size() != 4 && !(f.size() == 5 && f[4] == "whole")) || !name_text(f[1], 32, "_") || !number_triple(f[2]) || !number_triple(f[3])) return bad();
            keep = true;
        } else if (f[0] == "skin") {
            // ==== Custom Cosmetics meshes ==== the bare torso a top with its own shape shows where it does not cover (a model and a material)
            if (f.size() != 4 || !name_text(f[1], 32, "_") || !hex_id(f[2]) || !hex_id(f[3])) return bad();
            keep = true;
        } else if (f[0] == "stamp") {
            if (f.size() != 8 || !name_text(f[1], 32, "_") || !hex_id(f[2]) || !number(f[3]) || !number(f[4]) || !number(f[5]) || !number(f[6]) ||
                f[7].size() != 1 || f[7][0] < '0' || f[7][0] > '9')
                return bad();
            keep = true;
        } else if (f[0] == "stamp_png") {
            // a picture from the sender's own folder (its name and revision): no other game has the file. ==== custom pictures online ====
            // (2026-12-10) kept when every field reads, for a receiver that draws it from the item the sender's game sends (tools/deck_viewer
            // online_pictures_text, which drops it until that item is here); one that does not read is dropped, not a refusal (as before)
            keep = f.size() == 10 && name_text(f[1], 32, "_") && hex_id(f[2]) && number(f[3]) && number(f[4]) && number(f[5]) && number(f[6]) &&
                   f[7].size() == 1 && f[7][0] >= '0' && f[7][0] <= '9' && picture_reference(f[8]) && revision_text(f[9]);
        } else if (f[0] == "male") {
            if (f.size() != 2 || (f[1] != "0" && f[1] != "1")) return bad();
            keep = true;
        } else if (f[0] == "without") { // ==== foreign cosmetics ==== the skater drawn without Skate 2 / Skate 1 (profile_text_for)
            if (f.size() != 5 || f[1].size() != 1 || f[1][0] < '1' || f[1][0] > '7' || !name_text(f[2], 32, "_") || !hex_id(f[3]) || !hex_id(f[4]))
                return bad();
            keep = true;
        } else if (f[0] != "posture" && f[0] != "colour" && f[0] != "corrected") return bad(); // the three a builder does not read
        if (keep) { out.append(line); out.push_back('\n'); }
    }
    return selected ? out : refuse("no part selected");
}

unsigned foreign_bit(std::uint64_t model) {
    const auto marker = model >> 48;
    return marker == 0x5332u ? 1u : marker == 0x5331u ? 2u : marker == 0x534Du ? 4u : 0u; // ==== marquee items ==== 0x534D
}

std::string profile_text_for(std::string_view text, unsigned missing) {
    const auto lines_of = [](std::string_view t) {
        std::vector<std::string_view> out;
        while (!t.empty()) {
            const auto end = t.find('\n');
            auto line = t.substr(0, end);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            if (!line.empty()) out.push_back(line);
            t.remove_prefix(end == std::string_view::npos ? t.size() : end + 1);
        }
        return out;
    };
    const auto lines = lines_of(text);
    // the sender's select lines for a mask: "without\t<mask>\t" + the select line's fields
    const auto selects_for = [&](unsigned mask) {
        std::vector<std::string> out;
        const std::string tag = "without\t" + std::to_string(mask) + '\t';
        for (const auto line : lines)
            if (line.starts_with(tag)) out.push_back("select\t" + std::string(line.substr(tag.size())));
        return out;
    };
    // the games the skater's parts come from that the receiver lacks: the sender sent lines for each such set (every non-empty subset
    // of the games it wears)
    unsigned used = 0;
    for (const auto line : lines)
        if (line.starts_with("select\t")) {
            const auto model_at = line.find('\t', 7);
            if (model_at == std::string_view::npos) continue;
            const auto model = line.substr(model_at + 1, line.find('\t', model_at + 1) - model_at - 1);
            std::uint64_t id = 0;
            if (model.size() <= 16 && std::from_chars(model.data(), model.data() + model.size(), id, 16).ec == std::errc{}) used |= foreign_bit(id);
        }
    std::vector<std::string> replacement;
    if (const unsigned want = missing & used) replacement = selects_for(want);
    std::string out;
    if (!replacement.empty())
        for (const auto& line : replacement) { out += line; out += '\n'; }
    for (const auto line : lines) {
        if (line.starts_with("without\t") || (!replacement.empty() && line.starts_with("select\t"))) continue;
        out.append(line);
        out.push_back('\n');
    }
    return out;
}

Bytes encode_skate3_look(const Skate3Look& look) {
    Bytes out{'S', '3', 1, 0};
    if (look.kind == Skate3Look::Kind::Marquee && valid_look_name(look.text)) {
        out[3] = 1;
        out.push_back(static_cast<std::uint8_t>(look.text.size()));
        out.insert(out.end(), look.text.begin(), look.text.end());
    } else if (look.kind == Skate3Look::Kind::Created) {
        const std::string text = checked_profile_text(look.text);
        if (!text.empty() && text.size() <= 0xffff) {
            out[3] = 2;
            out.push_back(static_cast<std::uint8_t>(text.size() >> 8));
            out.push_back(static_cast<std::uint8_t>(text.size()));
            out.insert(out.end(), text.begin(), text.end());
        }
    }
    return out;
}

DecodedLook decode_look(ByteSpan bytes) {
    DecodedLook out;
    if (bytes.empty()) return out;
    out.format = DecodedLook::Format::Unknown;
    try {
        if (bytes.size() > 128 * 1024) throw LookError("larger than a recipe");
        if (bytes[0] == 1) {
            out.skate2 = read_skate2(bytes);
            out.format = DecodedLook::Format::Skate2;
            // this port's own look riding along (encode_skate2_look): this port builds that one; a broken one leaves the character
            if (!out.skate2.embedded_look.empty()) try {
                const auto own = unbase64(std::string_view(out.skate2.embedded_look).substr(EMBEDDED_LOOK_TAG.size()));
                if (own.size() < 2 || own[0] != 'S' || own[1] != '3') throw LookError("embedded look format");
                out.skate3 = read_skate3(own);
                out.format = DecodedLook::Format::Skate3;
                out.embedded = true;
            } catch (const std::exception&) {}
        } else if (bytes.size() >= 2 && bytes[0] == 'S' && bytes[1] == '3') {
            out.skate3 = read_skate3(bytes);
            out.format = DecodedLook::Format::Skate3;
        } else out.error = "character format " + std::to_string(int(bytes[0]));
    } catch (const std::exception& e) { out.error = e.what(); }
    return out;
}

} // namespace skate3::online
