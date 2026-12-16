// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== Skate 2 template challenges for Skate 3 online games: see skate2_challenge.hpp. Ported from the Skate 2 Rust
// port (GPL-3.0): skate2-formats big.rs / attrib.rs (BIG4, Vers/DepN/ExpN/PtrN), skate2-core challenge/attrib_db.rs (the
// Attrib::Database view and graft), skate3/skate3.rs (ONLINE_GRAFTS, graft_online_challenge, graft_node, identity_nodes),
// challenge/runtime.rs (StateGraph::gather), challenge/script_fixes.rs (wrapper sources and the prepare_follower correction).
#include "skate3/missions/skate2_challenge.hpp"
#include "skate3/io/long_path.hpp" // every file open goes through it (long paths)

#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/skate2_world.hpp" // ==== skate 2 dlc ==== skate2_dlc_packs

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace skate3::missions {
namespace sa = skate3::assets;

// ------------------------------------------------------------------------------------------------ the Skate 2 database
namespace {

std::uint16_t be16(std::span<const std::uint8_t> b, std::size_t at) {
    if (at + 2 > b.size()) throw std::runtime_error("Skate 2 vault: read past the end");
    return static_cast<std::uint16_t>((b[at] << 8) | b[at + 1]);
}
std::uint32_t be32(std::span<const std::uint8_t> b, std::size_t at) {
    if (at + 4 > b.size()) throw std::runtime_error("Skate 2 vault: read past the end");
    return (std::uint32_t{b[at]} << 24) | (std::uint32_t{b[at + 1]} << 16) | (std::uint32_t{b[at + 2]} << 8) | b[at + 3];
}
std::uint64_t be64(std::span<const std::uint8_t> b, std::size_t at) { return (std::uint64_t{be32(b, at)} << 32) | be32(b, at + 4); }

std::string hex16(std::uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%016llX", static_cast<unsigned long long>(v));
    return b;
}

constexpr std::uint64_t kDatabaseLoad = 0x0B38846845E9C175ull;
constexpr std::uint64_t kClassLoad = 0x2A7895AC4A876152ull;
constexpr std::uint64_t kCollectionLoad = 0xAD303B8F42B3307Eull;

// Class and field keys (attrib_db / keys.rs / skate3.rs).
constexpr std::uint64_t kChallenges = 0x8876E0B556740E36ull;
constexpr std::uint64_t kGlobalClass = 0xA4F35B159D7432B5ull;
constexpr std::uint64_t kLocalClass = 0x46A56ADDF284C381ull;
constexpr std::uint64_t kStatesClass = 0x2DEE2B54D25C86C4ull;
constexpr std::uint64_t kHandlersClass = 0x038FA43A118377A5ull;
constexpr std::uint64_t kStates = 0x3CB7BA2AFC9BDE42ull;
constexpr std::uint64_t kStateHandlers = 0x810394ECEFE7E48Bull;
constexpr std::uint64_t kHandlerBlob = 0xC3CD4B4183274819ull;
constexpr std::uint64_t kName = 0x942AB8AEE4B414EDull;
constexpr std::uint64_t kGlobalData = 0x24491BF00316AA45ull;
constexpr std::uint64_t kLocalData = 0xD7BB2B160CAF8ED6ull;
constexpr std::uint64_t kTitle = 0xE2A50788B6C20C92ull;
constexpr std::uint64_t kTemplateTitle = 0xBCA0ADE94B04B8A7ull;
constexpr std::uint64_t kRequiredHull = 0x876BF0819AA58858ull;
constexpr std::uint64_t kLocation = 0xF1C6D5FA4A23951Eull;
constexpr std::uint64_t kFELargeImage = 0x797427ED230C9980ull;
constexpr std::uint64_t kSpotVolumes = 0x00EC6AFD7F8A76D8ull;
constexpr std::uint64_t kChallengeBoundary = 0xB89481050D484ED9ull;
constexpr std::uint64_t kScoringBoundary = 0xFC7C6353408B885Cull;
constexpr std::uint64_t kTurnBasedStartVolume = 0xED8C312EA6B4662Full;
constexpr std::uint64_t kAttemptSpawn = 0x538298DF635D3F72ull;
constexpr std::uint64_t kWaitingLocation = 0x8357B4A91366B98Eull;
constexpr std::uint64_t kVisualIndicators = 0x7AE8FEF77A54BB91ull;
constexpr std::uint64_t kStartLocation = 0xE9B699E31F7C45CAull;
constexpr std::uint64_t kMapStartLocation = 0xA6E8924715A15CECull;
constexpr std::uint64_t kSkateChallengePaths = 0x94E9E3474802A0F5ull;
constexpr std::uint64_t kIntroPresentationEvents = 0xBC456E5956E1EF68ull;
constexpr std::uint64_t kDebugName = 0xFAA81EC4261FC04Cull;
constexpr std::uint64_t kDescription = 0x6B0BD2BAE508B742ull;
constexpr std::uint64_t kTimeLimit = 0xF89BFDFC88990F17ull;
constexpr std::uint64_t kCumulativeScoring = 0xDD21D0F4E716D82Full;
constexpr std::uint64_t kContestCumulativeScoring = 0xBF51D1AE70A1A24Eull;
constexpr std::uint64_t kLocalSpotVolumes = 0x0A67561520C85C04ull;
constexpr std::uint64_t kNumSequencesToEndTurn = 0xBEBA1D8B453F8137ull;
constexpr std::uint64_t kNISFlythrough = 0x81325B077445A249ull;
// Death Race (skate3.rs RACE_TYPE / RACE_LOCATION / RACE_HEAT, RECORD_TYPES, RENAMED_RECORD_FIELDS, RECORD_DEPTH).
constexpr std::uint64_t kRaceType = 0x4E46EB05F1DAF0C8ull;
constexpr std::uint64_t kRaceLocation = 0xC0F325603D50D547ull; // Skate 3's OnlineEndCameraLocation
constexpr std::uint64_t kRaceHeat = 0xEEA0F28B2D5F863Cull;
constexpr std::uint64_t kRaceLegsClass = 0x7CBD399D98BB0D37ull;
constexpr std::uint64_t kLegGates = 0x819849159B9E26ADull;       // Skate 3's leg `Gates`
constexpr std::uint64_t kLegRandomGates = 0x6342F924D4CF4726ull; // the `RandomGates` Skate 2's Death Race reads
constexpr int kRecordDepth = 4;

struct Loc {
    std::uint16_t vault = 0, dep = 0;
    std::uint32_t off = 0;
    Loc at(std::uint32_t by) const { return Loc{vault, dep, off + by}; }
};
struct Node {
    std::uint8_t flags = 0;
    std::uint32_t value = 0;
    std::optional<Loc> slot;
};
struct Def {
    std::uint64_t key{}, type{};
    std::uint16_t offset{}, size{}, max_count{};
    std::uint8_t flags{}, align{};
};
struct Class {
    std::unordered_map<std::uint64_t, Def> defs;
    std::vector<std::uint64_t> order; // schema order (listing)
    std::optional<Loc> static_data;
};
struct Collection {
    std::uint64_t parent = 0;
    std::optional<Loc> layout;
    std::unordered_map<std::uint64_t, Node> nodes;
};
struct PairHash {
    std::size_t operator()(const std::pair<std::uint64_t, std::uint64_t>& p) const noexcept {
        return static_cast<std::size_t>(p.first * 0x9E3779B97F4A7C15ull ^ p.second);
    }
};
std::uint64_t dep_key(std::uint16_t dep, std::uint32_t off) { return (std::uint64_t{dep} << 32) | off; }

} // namespace

struct Skate2Database::Impl {
    struct Vault {
        std::vector<std::uint8_t> buffers[2]; // .vlt, .bin
        std::unordered_map<std::uint64_t, std::uint64_t> pointers; // (dep, offset) -> (dep, offset) of a Direct fixup
    };
    std::vector<Vault> vaults;
    std::unordered_map<std::uint64_t, std::string> type_names;
    std::unordered_map<std::uint64_t, Class> classes;
    std::unordered_map<std::pair<std::uint64_t, std::uint64_t>, Collection, PairHash> collections;

    std::span<const std::uint8_t> buffer(const Loc& l) const { return vaults.at(l.vault).buffers[l.dep]; }
    std::optional<std::span<const std::uint8_t>> bytes(const Loc& l, std::size_t n) const {
        const auto b = buffer(l);
        if (std::size_t{l.off} + n > b.size()) return std::nullopt;
        return b.subspan(l.off, n);
    }
    std::optional<Loc> pointer_at(const Loc& slot) const {
        const auto& v = vaults.at(slot.vault);
        const auto it = v.pointers.find(dep_key(slot.dep, slot.off));
        if (it == v.pointers.end()) return std::nullopt;
        return Loc{slot.vault, static_cast<std::uint16_t>(it->second >> 32), static_cast<std::uint32_t>(it->second)};
    }
    std::optional<std::string> text_at(const Loc& slot) const {
        const auto t = pointer_at(slot);
        if (!t) return std::nullopt;
        const auto b = buffer(*t);
        if (t->off >= b.size()) return std::nullopt;
        const auto* s = reinterpret_cast<const char*>(b.data() + t->off);
        return std::string(s, strnlen(s, b.size() - t->off));
    }
    const Def* def(std::uint64_t cls, std::uint64_t key) const {
        const auto c = classes.find(cls);
        if (c == classes.end()) return nullptr;
        const auto d = c->second.defs.find(key);
        return d == c->second.defs.end() ? nullptr : &d->second;
    }
    const Collection* collection(std::uint64_t cls, std::uint64_t key) const {
        const auto it = collections.find({cls, key});
        return it == collections.end() ? nullptr : &it->second;
    }
    std::string type_name(std::uint64_t t) const {
        const auto it = type_names.find(t);
        return it == type_names.end() ? "Hash_" + hex16(t) : it->second;
    }

    void add_vault(std::vector<std::uint8_t> vlt, std::vector<std::uint8_t> bin, const std::string& label);
};

void Skate2Database::Impl::add_vault(std::vector<std::uint8_t> vlt, std::vector<std::uint8_t> bin, const std::string& label) {
    const auto index = static_cast<std::uint16_t>(vaults.size());
    Vault v;
    v.buffers[0] = std::move(vlt);
    v.buffers[1] = std::move(bin);
    const std::span<const std::uint8_t> b = v.buffers[0];
    struct Export { std::uint64_t id, type; std::uint32_t size, offset; };
    std::vector<Export> exports;
    std::size_t at = 0;
    while (at + 8 <= b.size()) {
        const auto tag = be32(b, at), size = be32(b, at + 4);
        if (size < 8 || at + size > b.size()) throw std::runtime_error(label + ": bad chunk");
        if (tag == 0x4578704Eu) { // ExpN
            const auto count = be64(b, at + 8);
            if (count > (size - 16) / 24) throw std::runtime_error(label + ": bad ExpN");
            for (std::uint64_t i = 0; i < count; ++i) {
                const std::size_t e = at + 16 + static_cast<std::size_t>(i) * 24;
                exports.push_back({be64(b, e), be64(b, e + 8), be32(b, e + 16), be32(b, e + 20)});
            }
        } else if (tag == 0x5074724Eu) { // PtrN: {u32 target delta, u32 kind << 16 | dependency, u64 argument}
            std::optional<std::uint16_t> target;
            for (std::size_t p = at + 8; p + 16 <= at + size; p += 16) {
                const auto delta = be32(b, p), encoded = be32(b, p + 4);
                const auto kind = encoded >> 16;
                const auto dep = static_cast<std::uint16_t>(encoded & 0xFFFF);
                const auto arg = be64(b, p + 8);
                if (kind < 1 || kind > 4) break;
                if (dep > 1) throw std::runtime_error(label + ": a pointer into a third dependency");
                if (kind == 2) { target = dep; continue; }
                if (!target) throw std::runtime_error(label + ": a pointer without a target buffer");
                if (kind == 3) v.pointers[dep_key(*target, delta)] = dep_key(dep, static_cast<std::uint32_t>(arg));
            }
        }
        at += size;
        if (tag == 0x456E6443u) break; // EndC
    }
    const auto direct = [&](std::uint32_t offset) -> std::optional<Loc> {
        const auto it = v.pointers.find(dep_key(0, offset));
        if (it == v.pointers.end()) return std::nullopt;
        return Loc{index, static_cast<std::uint16_t>(it->second >> 32), static_cast<std::uint32_t>(it->second)};
    };
    for (const auto& e : exports) {
        if (e.type == kDatabaseLoad) {
            const auto count = be32(b, e.offset + 8);
            if (const auto names = direct(e.offset + 12)) {
                const std::span<const std::uint8_t> nb = v.buffers[names->dep];
                std::size_t p = names->off;
                for (std::uint32_t i = 0; i < count && p < nb.size(); ++i) {
                    const auto* s = reinterpret_cast<const char*>(nb.data() + p);
                    const std::string name(s, strnlen(s, nb.size() - p));
                    type_names[sa::attrib_hash64(name)] = name;
                    p += name.size() + 1;
                }
            }
        } else if (e.type == kClassLoad) {
            if (e.size != 40) throw std::runtime_error(label + ": class export size");
            const auto id = be64(b, e.offset);
            const auto count = be32(b, e.offset + 12);
            const auto defs = direct(e.offset + 16);
            Class c;
            c.static_data = direct(e.offset + 24);
            if (count && !defs) throw std::runtime_error(label + ": class without definitions");
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::span<const std::uint8_t> db = v.buffers[defs->dep];
                const std::size_t f = defs->off + std::size_t{i} * 24;
                Def d{be64(db, f), be64(db, f + 8), be16(db, f + 16), be16(db, f + 18), be16(db, f + 20), db[f + 22], db[f + 23]};
                if (!c.defs.contains(d.key)) c.order.push_back(d.key);
                c.defs[d.key] = d;
            }
            classes[id] = std::move(c);
        } else if (e.type == kCollectionLoad) {
            const std::size_t o = e.offset;
            const auto key = be64(b, o), cls = be64(b, o + 8), parent = be64(b, o + 16);
            const auto count = be32(b, o + 32);
            const auto types = be16(b, o + 38);
            Collection c;
            c.parent = parent;
            c.layout = direct(static_cast<std::uint32_t>(o + 40));
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::size_t entry = o + 48 + std::size_t{types} * 8 + std::size_t{i} * 16;
                Node n;
                n.flags = static_cast<std::uint8_t>(b[entry + 14] | 0x80);
                n.value = be32(b, entry + 8);
                n.slot = Loc{index, 0, static_cast<std::uint32_t>(entry + 8)};
                c.nodes[be64(b, entry)] = n;
            }
            collections[{cls, key}] = std::move(c);
        }
    }
    vaults.push_back(std::move(v));
}

Skate2Database::Skate2Database(const std::filesystem::path& db_big) : impl_(std::make_unique<Impl>()) {
    skate3::io::ifstream in(db_big, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + db_big.string());
    const std::vector<std::uint8_t> d((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (d.size() < 16 || std::memcmp(d.data(), "BIG", 3) != 0) throw std::runtime_error(db_big.string() + " is not a BIG4 archive");
    // big.rs parse_named: magic, u32 archive size, BE u32 entry count, BE u32 header size; entries {BE offset, BE size, name\0}.
    const auto count = be32(d, 8);
    std::map<std::string, std::pair<std::uint32_t, std::uint32_t>> entries;
    std::size_t p = 16;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto off = be32(d, p), size = be32(d, p + 4);
        p += 8;
        const auto* s = reinterpret_cast<const char*>(d.data() + p);
        std::string name(s, strnlen(s, d.size() - p));
        p += name.size() + 1;
        for (auto& c : name) c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (std::size_t{off} + size > d.size()) throw std::runtime_error(db_big.string() + ": entry outside the archive");
        entries[name] = {off, size};
    }
    const auto read = [&](const std::string& name) {
        const auto it = entries.find(name);
        if (it == entries.end()) throw std::runtime_error(db_big.string() + " has no " + name);
        return std::vector<std::uint8_t>(d.begin() + it->second.first, d.begin() + it->second.first + it->second.second);
    };
    // attrib_db.rs CAREER_VAULTS (the templates are the base game's).
    for (const char* v : {"skater", "challengecore", "progressioncore"}) {
        const std::string base = std::string("data\\db\\") + v;
        impl_->add_vault(read(base + ".vlt"), read(base + ".bin"), base);
    }
    // ==== skate 2 dlc ==== then every vault of the user's Skate 2 DLC packs (the Rust port's attrib_db.rs loads each pack's
    // data\db\*.vlt after CAREER_VAULTS; dlc.rs vaults()): their challenges, with the base game's templates, join the bank. The packs
    // are beside this data folder (assets::skate2_dlc_packs: <data>/../dlc).
    const auto data_dir = db_big.parent_path().parent_path();
    for (const auto& pack : skate3::assets::skate2_dlc_packs(data_dir)) {
        try {
            const skate3::assets::BigArchive big(pack);
            for (const auto& entry : big.entries()) {
                std::string path = entry.path;
                for (auto& c : path) c = c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!path.starts_with("data/db/") || !path.ends_with(".vlt")) continue;
                const auto* bin = big.find(entry.path.substr(0, entry.path.size() - 4) + ".bin");
                if (!bin) continue;
                impl_->add_vault(big.read(entry), big.read(*bin), "dlc:" + pack.filename().string() + ":" + path);
                ++dlc_vaults_;
            }
        } catch (const std::exception&) {} // (an unreadable pack adds nothing)
    }
}
Skate2Database::~Skate2Database() = default;

// ------------------------------------------------------------------------------------------------ values
namespace {
using Db = Skate2Database::Impl;

std::string short_type(const std::string& t) {
    const auto at = t.rfind("::");
    return at == std::string::npos ? t : t.substr(at + 2);
}

// attrib_lua.rs INT_ENUMS: enum types the binding gives the script as an int.
const std::set<std::string>& int_enum_types() {
    static const std::set<std::string> types = {
        "ChallengePrereq::eChallengeLevel", "Sk8::Challenge::eFilmChallengeType", "Sk8::Challenge::eSk8ChallengeIndicators", "Sk8::Challenge::eContestType",
        "Sk8::Challenge::eFreeskateType", "Sk8::Challenge::eFreeskateAccumulationType", "Sk8::Challenge::eFreeskateSurvivalType", "Sk8::Score::ETrickType",
        "Sk8::Challenge::eSkateChallengeType", "Sk8::Scene::eSceneType", "Sk8::Challenge::eChallengeTypes", "Sk8::Challenge::ePhotoChallengePhotoType",
        "Sk8::Scene::eNISChallengeNotification", "Sk8::BE::ObjectiveType", "WorldPainter::eLayerID", "Sk8::Challenge::eRaceType",
        "Sk8::Challenge::eRaceGateAudio", "Sk8::Challenge::eRaceMusicProgress", "Sk8::Service::eServiceType", "Sk8::Challenge::eRunType"};
    return types;
}

// One element of a Skate 2 value as the port's challenge_data.cpp scalar() gives a TU3 value (the same struct shapes, so the
// natives read both alike), except EA::Reflection::Text with a null pointer: nil, as the Rust port's binding gives it.
ChallengeValue s2_scalar(const Db& db, const std::string& type, const std::optional<Loc>& at, std::size_t size) {
    // attrib_lua.rs push_value: a value without data reads Attrib::DefaultDataArea (zeros).
    static const std::vector<std::uint8_t> zeros(4096, 0);
    const auto b = (at ? db.bytes(*at, size) : std::nullopt).value_or(std::span<const std::uint8_t>(zeros.data(), std::min<std::size_t>(std::max<std::size_t>(size, 8), zeros.size())));
    const auto text = [&](std::uint32_t off) { return at ? db.text_at(at->at(off)) : std::nullopt; };
    const auto u32 = [&](std::size_t o) -> std::uint32_t { return b.size() >= o + 4 ? be32(b, o) : 0u; };
    const std::string t = short_type(type);
    if (t == "Text") { const auto s = text(0); return s ? ChallengeValue::string(*s) : ChallengeValue::nil(); }
    if (t == "Bool") return ChallengeValue::boolean(!b.empty() && b[0] != 0);
    if (t == "Float") { const auto u = u32(0); float f; std::memcpy(&f, &u, 4); return ChallengeValue::number(f); }
    if (t == "Double" && b.size() >= 8) { const auto u = be64(b, 0); double x; std::memcpy(&x, &u, 8); return ChallengeValue::number(static_cast<float>(x)); }
    const std::set<std::string>& int_enums = int_enum_types();
    if (int_enums.contains(type)) return ChallengeValue::number(static_cast<std::int32_t>(u32(0)));
    if (t == "Int32") return ChallengeValue::number(static_cast<std::int32_t>(u32(0)));
    if (t == "UInt32") return ChallengeValue::number(u32(0));
    if (t == "Int16" && b.size() >= 2) return ChallengeValue::number(static_cast<std::int16_t>(be16(b, 0)));
    if (t == "UInt16" && b.size() >= 2) return ChallengeValue::number(be16(b, 0));
    if (t == "Int8" && !b.empty()) return ChallengeValue::number(static_cast<std::int8_t>(b[0]));
    if (t == "UInt8" && !b.empty()) return ChallengeValue::number(b[0]);
    if (t == "Int64" && b.size() >= 8) return ChallengeValue::number(static_cast<double>(static_cast<std::int64_t>(be64(b, 0))));
    if (t == "UInt64" && b.size() >= 8) return ChallengeValue::number(static_cast<double>(be64(b, 0)));
    if (t == "Char" && !b.empty()) return ChallengeValue::string(std::string(1, static_cast<char>(b[0])));
    if (t == "tTriggerVolumeInstanceID" && b.size() >= 16) return ChallengeValue::string(challenge_volume_id(be64(b, 8)));
    ChallengeValue o;
    o.kind = ChallengeValue::Kind::Opaque;
    o.s = type;
    o.raw.assign(b.begin(), b.end());
    if (t == "tLocationID") {
        o.set("Locator", ChallengeValue::string(text(0).value_or("")));
    } else if ((t == "RefSpec" || t == "tVaultedRefSpec") && b.size() >= 16) {
        o.key = be64(b, 8);
        o.set("Class", ChallengeValue::string("Hash_" + hex16(be64(b, 0))));
        o.set("Name", ChallengeValue::string("Hash_" + hex16(o.key)));
    } else if (t == "tVisualEditorData" && b.size() >= 28) {
        o.set("Locator", ChallengeValue::string(text(24).value_or("")));
    } else if (t == "tNISPlaybackDefinition" && b.size() >= 6) {
        o.set("SceneName", ChallengeValue::string(text(0).value_or("")));
        o.set("IgnoreTeleportToLastBreadcrumb", ChallengeValue::boolean(b[4] != 0));
        o.set("UseLocationOverride", ChallengeValue::boolean(b[5] != 0));
    } else if (t == "tChallengePresentationEvent" && b.size() >= 12) {
        // presentation.rs: {u32 kind, char* arg1, char* arg2}
        o.set("Type", ChallengeValue::number(be32(b, 0)));
        o.set("Param1", ChallengeValue::string(text(4).value_or("")));
        o.set("Param2", ChallengeValue::string(text(8).value_or("")));
    } else if (t == "tRequiredChallengeHull") {
        o.set("Name", ChallengeValue::string(text(0).value_or("")));
    }
    return o;
}

// attrib_db.rs Attribute::base / data / len.
std::optional<Loc> node_base(const Db& db, std::uint64_t cls, const Node& n, const std::optional<Loc>& layout) {
    if (n.flags & 0x10) { if (!layout) return std::nullopt; return layout->at(n.value); }
    if (n.flags & 0x20) {
        const auto c = db.classes.find(cls);
        if (c == db.classes.end() || !c->second.static_data) return std::nullopt;
        return c->second.static_data->at(n.value);
    }
    if (!n.slot) return std::nullopt;
    return db.pointer_at(*n.slot);
}

ChallengeValue s2_value(const Db& db, std::uint64_t cls, const Def& d, const Node& n, const std::optional<Loc>& container_layout,
                        const std::optional<Loc>& original_layout) {
    const std::string type = db.type_name(d.type);
    if (n.flags & 2) {
        ChallengeValue t = ChallengeValue::table();
        std::size_t count = 0; // Attribute::GetLength: against the ORIGINAL collection's layout
        if (const auto base = node_base(db, cls, n, original_layout))
            if (const auto h = db.bytes(*base, 8)) count = be16(*h, 2);
        const auto base = node_base(db, cls, n, container_layout);
        const auto h = base ? db.bytes(*base, 8) : std::nullopt;
        for (std::size_t i = 0; i < count; ++i) {
            if (!h || i >= be16(*h, 2)) { t.items.push_back(ChallengeValue::nil()); continue; }
            const std::uint32_t size = be16(*h, 4), pad = (be16(*h, 6) >> 12) & 8;
            t.items.push_back(s2_scalar(db, type, base->at(8 + pad + size * static_cast<std::uint32_t>(i)), d.size));
        }
        t.set("Count", ChallengeValue::number(static_cast<double>(count)));
        return t;
    }
    const std::optional<Loc> at = (n.flags & 0x40) ? n.slot : node_base(db, cls, n, container_layout);
    return s2_scalar(db, type, at, d.size);
}

// A Skate 3 value grafted into a record (the node of Skate 3's own vault, read with the port's TU3 conversions).
struct Entry {
    std::optional<Node> node;           // Skate 2 node (a template's own)
    std::optional<ChallengeValue> s3;   // Skate 3 value
    std::string s3_type, source;
};
// A record `self` reads: a graft (template parent + layout, own entries) or a plain Skate 2 collection.
struct Record {
    std::uint64_t cls = 0, key = 0, parent = 0;
    std::optional<Loc> layout;
    std::unordered_map<std::uint64_t, Entry> own;
};
Record plain_record(const Db& db, std::uint64_t cls, std::uint64_t key) {
    Record r;
    r.cls = cls;
    r.key = key;
    if (const auto* c = db.collection(cls, key)) {
        r.parent = c->parent;
        r.layout = c->layout;
        for (const auto& [k, n] : c->nodes) r.own[k].node = n;
    }
    return r;
}

std::string record_name(const Db& db, std::uint64_t cls, std::uint64_t key) {
    if (const auto* c = db.collection(cls, key))
        if (const auto it = c->nodes.find(kName); it != c->nodes.end() && (it->second.flags & 0x40) && it->second.slot)
            if (const auto s = db.text_at(*it->second.slot)) return *s;
    return "Hash_" + hex16(key);
}

// attrib_db.rs AttribDb::attribute on a record: own, the parent chain, the class layout of the record; nullopt = absent.
struct Resolved { ChallengeValue value; std::string source; };
std::optional<Resolved> resolve(const Db& db, const Record& r, std::uint64_t key) {
    const Def* d = db.def(r.cls, key);
    if (!d) return std::nullopt;
    if (const auto it = r.own.find(key); it != r.own.end()) {
        if (it->second.s3) return Resolved{*it->second.s3, it->second.source};
        return Resolved{s2_value(db, r.cls, *d, *it->second.node, r.layout, r.layout), it->second.source.empty() ? "template" : it->second.source};
    }
    std::uint64_t current = r.parent;
    std::unordered_set<std::uint64_t> seen;
    while (current && seen.insert(current).second) {
        const auto* c = db.collection(r.cls, current);
        if (!c) break;
        if (const auto it = c->nodes.find(key); it != c->nodes.end())
            return Resolved{s2_value(db, r.cls, *d, it->second, c->layout, r.layout), "parent " + record_name(db, r.cls, current)};
        current = c->parent;
    }
    // ClassPrivate layout node: flag-2, non-static (flag 8) definitions, read from the ORIGINAL record's layout.
    if ((d->flags & 2) && !(d->flags & 8) && r.layout) {
        Node n;
        n.flags = static_cast<std::uint8_t>(0x90 | ((d->flags & 1) ? 2 : 0) | ((d->flags & 0x20) ? 8 : 0));
        n.value = d->offset;
        return Resolved{s2_value(db, r.cls, *d, n, r.layout, r.layout), "layout"};
    }
    return std::nullopt;
}
std::optional<std::pair<std::uint64_t, std::uint64_t>> resolve_ref(const Db& db, const Record& r, std::uint64_t key) {
    const auto v = resolve(db, r, key);
    if (!v || v->value.kind != ChallengeValue::Kind::Opaque || v->value.raw.size() < 16) return std::nullopt;
    return std::pair{be64(v->value.raw, 0), be64(v->value.raw, 8)};
}

// Field names for listings (Attrib::StringHash64 of the names the three graphs and the graft use).
const std::unordered_map<std::uint64_t, std::string>& known_names() {
    static const auto names = [] {
        std::unordered_map<std::uint64_t, std::string> m;
        for (const char* n : {"Name", "GlobalData", "Title", "RequiredChallengeHull", "Location", "FELargeImage", "SpotVolumes", "ChallengeBoundary",
                              "ScoringBoundary", "TurnBasedStartVolume", "TurnBasedAttemptSpawnPoint", "TurnBasedWaitingLocation", "VisualIndicators",
                              "StartLocation", "MapStartLocation", "SkateChallengePaths", "IntroPresentationEvents", "DebugName", "Description", "TimeLimit",
                              "CumulativeScoring", "ContestCumulativeScoring", "NumSequencesToEndTurn", "NISFlythroughDefinition", "ABDListItemLimit",
                              "HighlightDefinition", "HighlightBestScore", "HighlightBestVoted", "Objectives", "NumRounds", "ChallengeType", "Online", "Icon",
                              "DebugOnly", "LocalData", "States", "StateGraph", "World", "TemplateTitle", "LivingWorldManagement",
                              "LivingWorldManagementOperation", "SetManualAndWalkAsConnector", "AudioAICommentsChallengeOver",
                              "AudioAICommentsOnPlayerFailsToCopy", "AudioAICommentsOnPlayerLandsTrick", "AudioAICommentsOnPlayerRepeatingTrick",
                              "AudioAICommentsOnPlayerSlam", "AudioAICommentsOnPlayerToSetTrick", "AudioAIFailsToCopy", "AudioAILandsTrick",
                              "AudioAINeedsToSetTrick", "AudioAISlams", "AudioPlayerFailedChallenge", "AudioPlayerSucceedChallenge",
                              "CentralMessageHALIDChallengeComplete", "CentralMessageHALIDChallengeFailed", "CentralMessageHALIDNameBailed",
                              "CentralMessageHALIDNameCopiedTrick", "CentralMessageHALIDNameCopyTrickName", "CentralMessageHALIDNameDidNotTrickValidArea",
                              "CentralMessageHALIDNameGetsALetter", "CentralMessageHALIDNameHasSetTrickName", "CentralMessageHALIDNameNotCopyTrick",
                              "CentralMessageHALIDNameRepeatedTrick", "CentralMessageHALIDNameSetTrick", "CentralMessageHALIDOutOfTime",
                              "CentralMessageHALIDRoundOver", "CentralMessageHALIDSpotOwned", "CentralMessageHALIDYourTurn",
                              "CentralMessageHALIDBonusObjectiveComplete", "ModifiedCentralMessageHALIDSkateFailureExplanation",
                              "ModifiedCentralMessageHALIDBailed", "IntroNIS", "DisableTimeLimitForSinglePlayer", "ObjectivesOwned", "ObjectivesKilledIt",
                              "HUDComponents", "Global"})
            m[sa::attrib_hash64(n)] = n;
        m[0xF9A9A1DDED84A643ull] = "Online";
        m[0x02B828CCDB4785E4ull] = "ChallengeType";
        m[kStates] = "States";
        m[kLocalData] = "LocalData";
        m[kTemplateTitle] = "TemplateTitle";
        m[kLocalSpotVolumes] = "LocalSpotVolumes(0x0A67561520C85C04)";
        return m;
    }();
    return names;
}
std::string field_name(std::uint64_t key) {
    const auto& m = known_names();
    const auto it = m.find(key);
    return it == m.end() ? "Hash_" + hex16(key) : it->second;
}

// `self` (attrib_lua.rs MultiDataProviderMetaTable): the first provider whose class defines the key answers.
class Skate2Provider final : public ChallengeDataProvider {
public:
    struct Provider {
        std::unordered_set<std::uint64_t> defines;
        std::unordered_map<std::uint64_t, ChallengeValue> values;
    };
    std::vector<Provider> providers;
    std::optional<ChallengeValue> field(std::string_view name) const override {
        const auto key = sa::attrib_hash64(name);
        for (const auto& p : providers) {
            if (!p.defines.contains(key)) continue;
            const auto it = p.values.find(key);
            if (it == p.values.end()) return std::nullopt;
            return it->second;
        }
        return std::nullopt;
    }
};

// ------------------------------------------------------------------------------------------------ the Skate 3 side
// skate3.rs graft_node / foreign_node: the record's OWN node (a vault entry, not a layout value) through its parents; for local
// data stopping at the shared framework records. A node stored in the record's layout (flag 0x10) is no value (filter).
const sa::AttribValue* s3_node(const sa::AttribDatabase& db, std::uint64_t cls, std::uint64_t key, std::uint64_t field,
                               const std::set<std::uint64_t>* framework) {
    std::unordered_set<std::uint64_t> seen;
    for (std::uint64_t current = key; current && seen.insert(current).second;) {
        if (framework && framework->contains(current)) return nullptr;
        const auto* c = db.find_collection(cls, current);
        if (!c) return nullptr;
        const sa::AttribValue* own = nullptr;
        for (const auto& v : c->values)
            if (v.field == field && v.source != sa::AttribValueSource::Layout) own = &v;
        if (own) return (own->node_flags & 0x10) ? nullptr : own;
        current = c->parent;
    }
    return nullptr;
}
// AttribDb::attribute on Skate 3's database: own nodes through the parents (a node kept in its record's layout, flag 0x10,
// reads that record's layout), then the ORIGINAL record's class layout.
const sa::AttribValue* s3_attribute(const sa::AttribDatabase& db, std::uint64_t cls, std::uint64_t key, std::uint64_t field) {
    const auto layout_value = [&](const sa::AttribCollection& c) -> const sa::AttribValue* {
        for (const auto& v : c.values) if (v.field == field && v.source == sa::AttribValueSource::Layout) return &v;
        return nullptr;
    };
    const auto* original = db.find_collection(cls, key);
    if (!original) return nullptr;
    std::unordered_set<std::uint64_t> seen;
    for (const auto* c = original; c && seen.insert(c->key).second; c = c->parent ? db.find_collection(cls, c->parent) : nullptr) {
        const sa::AttribValue* own = nullptr;
        for (const auto& v : c->values)
            if (v.field == field && v.source != sa::AttribValueSource::Layout) own = &v;
        if (own) return (own->node_flags & 0x10) ? layout_value(*c) : own;
    }
    return layout_value(*original);
}

std::optional<std::pair<std::uint64_t, std::uint64_t>> s3_ref(const sa::AttribDatabase& db, std::uint64_t cls, std::uint64_t key, std::uint64_t field) {
    const auto* v = s3_attribute(db, cls, key, field);
    if (!v || v->array || v->raw.size() < 16) return std::nullopt;
    return std::pair{be64(v->raw, 0), be64(v->raw, 8)};
}

std::set<std::uint64_t> framework_locals(const std::filesystem::path& skate3_db_big, std::vector<std::string>& warnings) {
    std::set<std::uint64_t> out;
    try {
        const sa::BigArchive big(skate3_db_big);
        const auto* vlt = big.find("data/db/challenge_local_data_framework.vlt");
        const auto* bin = big.find("data/db/challenge_local_data_framework.bin");
        if (!vlt || !bin) { warnings.push_back("no challenge_local_data_framework.vlt in " + skate3_db_big.string()); return out; }
        const auto vault = sa::load_vault(big.read(*vlt), big.read(*bin));
        for (const auto& e : vault.exports)
            if (e.type == sa::vlt::kExportCollection && e.size >= 48 && be64(vault.vlt, e.offset + 8) == kLocalClass) out.insert(be64(vault.vlt, e.offset));
    } catch (const std::exception& x) {
        warnings.push_back(std::string("framework locals: ") + x.what());
    }
    return out;
}

// ------------------------------------------------------------------------------------------------ the grafts (ONLINE_GRAFTS)
enum class Held { Global, Local };
struct GraftField { std::uint64_t target; std::optional<std::pair<std::uint64_t, Held>> source; };
struct Graft {
    Skate2OnlineTemplate info;
    std::vector<GraftField> fields;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> local_fields;
};
const std::vector<Graft>& grafts() {
    static const std::vector<Graft> g = {
        {{4, 5, "ol_skate_01_ot_plazastairs"},
         {{kSpotVolumes, {{kSpotVolumes, Held::Local}}}, {kChallengeBoundary, {{kChallengeBoundary, Held::Local}}},
          {kTurnBasedStartVolume, {{kTurnBasedStartVolume, Held::Local}}}, {kAttemptSpawn, {{kAttemptSpawn, Held::Local}}},
          {kWaitingLocation, {{kWaitingLocation, Held::Local}}}, {kVisualIndicators, {{kVisualIndicators, Held::Local}}},
          {kSkateChallengePaths, std::nullopt}, {kIntroPresentationEvents, {{kIntroPresentationEvents, Held::Local}}},
          {kDebugName, std::nullopt}, {kDescription, std::nullopt}},
         {}},
        {{53, 0, "f_1a_24_ots_svm13_rockgap_ol"},
         {{kSpotVolumes, {{kSpotVolumes, Held::Local}}}, {kScoringBoundary, {{kScoringBoundary, Held::Local}}},
          {kVisualIndicators, {{kVisualIndicators, Held::Local}}}, {kStartLocation, {{kStartLocation, Held::Local}}},
          {kAttemptSpawn, {{kAttemptSpawn, Held::Local}}}, {kWaitingLocation, {{kWaitingLocation, Held::Local}}},
          {kMapStartLocation, {{kMapStartLocation, Held::Global}}}, {kTimeLimit, {{kTimeLimit, Held::Local}}},
          {kContestCumulativeScoring, {{kCumulativeScoring, Held::Local}}}, {kIntroPresentationEvents, {{kIntroPresentationEvents, Held::Local}}},
          {kDebugName, std::nullopt}, {kDescription, std::nullopt}},
         {{kLocalSpotVolumes, kSpotVolumes}, {kNumSequencesToEndTurn, kNumSequencesToEndTurn}, {kNISFlythrough, kNISFlythrough}}},
        {{31, 7, "ol_hom_20_svm05_megacompound"},
         {{kVisualIndicators, {{kVisualIndicators, Held::Local}}}, {kStartLocation, {{kStartLocation, Held::Local}}},
          {kAttemptSpawn, {{kStartLocation, Held::Local}}}, {kWaitingLocation, {{kStartLocation, Held::Local}}},
          {kMapStartLocation, {{kMapStartLocation, Held::Global}}}, {kIntroPresentationEvents, {{kIntroPresentationEvents, Held::Local}}},
          {kDebugName, std::nullopt}, {kDescription, std::nullopt}},
         {{kNISFlythrough, kNISFlythrough}}},
        // Death Race: the same fields; its heat and the heat's legs and gates join as records (build: expand_records).
        {{19, 6, "r_2_2_dr_ur_02_ol"},
         {{kRaceType, {{kRaceType, Held::Local}}}, {kVisualIndicators, {{kVisualIndicators, Held::Local}}},
          {kRaceLocation, {{kRaceLocation, Held::Local}}}, {kStartLocation, {{kStartLocation, Held::Local}}},
          {kRaceHeat, {{kRaceHeat, Held::Local}}}, {kDebugName, std::nullopt}, {kDescription, std::nullopt}},
         {}},
    };
    return g;
}

// ------------------------------------------------------------------------------------------------ script fixes (script_fixes.rs)
constexpr std::uint64_t kSpotBattleTimerExpired = 0x6C94E9C37482DE81ull;
constexpr std::uint64_t kSpotBattleSequenceComplete = 0x01A10F679F02A963ull;
constexpr std::uint64_t kSpotBattleCountdownEnter = 0x51700D2879657162ull;
constexpr std::uint64_t kDeathRaceTriggerEnter = 0x23FFAF72EBB4C8F0ull;
constexpr std::uint64_t kSkateCheckPlayers = 0x330B498637FF1BE1ull;
constexpr std::uint64_t kSkatePlayerDisconnected = 0xB8C374BC32029AF5ull;
constexpr std::uint64_t kOneUpCheckPlayers = 0x5D7772E746ED13ECull;
constexpr std::uint64_t kOneUpPlayerDisconnected = 0x784EE5105BA6A161ull;
constexpr std::uint64_t kSkatePrepareFollower = 0x416FB2B7F3E108CDull;

// SKATE3_SOURCE, verbatim.
const char* const kSkate3Source = R"lua(
local function IsLastRun(self, vars)
    if vars.CurrentRound ~= self.NumRounds then
        return false
    end
    for i = vars.CurrentPlayerIndex + 1, vars.NumPlayers do
        if not vars.PlayerData[vars.PlayerOrderMap[i]].IsDisconnected then
            return false
        end
    end
    return true
end

local function EndRun(handler, self, message, vars)
    local changeState = ChangeState
    ChangeState = function(state)
        if state == "end_turn" then
            vars.EndRunTimerID = ChallengeTimer.AddCountdownTimer(2.0)
        else
            changeState(state)
        end
    end
    handler(self, message, vars)
    ChangeState = changeState
end

function h_skate3_6C94E9C37482DE81(self, message, vars)
    if vars.EndRunTimerID ~= nil and message.TimerID == vars.EndRunTimerID then
        vars.EndRunTimerID = nil
        if not IsLastRun(self, vars) then
            vars.EndRunFadeOut = true
            Effects.StartEffect(Effects.eChallengeEffect.FadeOut, 0.5)
        end
        ChangeState("end_turn")
    else
        EndRun(h_6C94E9C37482DE81, self, message, vars)
    end
end

function h_skate3_01A10F679F02A963(self, message, vars)
    EndRun(h_01A10F679F02A963, self, message, vars)
end

function h_skate3_51700D2879657162(self, message, vars)
    if not vars.EndRunFadeOut then
        h_51700D2879657162(self, message, vars)
        return
    end
    vars.EndRunFadeOut = nil
    local finished = vars.LockOut
    local changeState = ChangeState
    ChangeState = function(state)
        if state == "challenge_finished" then
            finished = true
        end
        changeState(state)
    end
    h_51700D2879657162(self, message, vars)
    ChangeState = changeState
    if finished then
        Effects.ResetEffect(Effects.eChallengeEffect.FadeOut)
    end
end

function h_skate3_23FFAF72EBB4C8F0(self, message, vars)
    local index = vars.GetCompetitorIndex ~= nil and vars.GetCompetitorIndex(vars, message.PlayerID) or 0
    local competitor = index > 0 and vars.Competitor[index] or nil
    if competitor ~= nil and competitor.CompetitorActive and vars.CurrentHeat ~= nil then
        local heat = self.RaceHeats[vars.CurrentHeat]
        local leg = heat ~= nil and heat.Legs[competitor.CurrentLeg] or nil
        if leg ~= nil then
            local triggers = leg.SplitTimeTriggers
            for i = 1, triggers.Count do
                if message.VolumeID == triggers[i] then
                    if competitor.LastLapGateIndex + 1 < i then
                        competitor.LastLapGateIndex = i - 1
                    end
                    break
                end
            end
        end
    end
    h_23FFAF72EBB4C8F0(self, message, vars)
end
)lua";

// FIXES_SOURCE, verbatim.
const char* const kFixesSource = R"lua(
local function CheckPlayers(handler, playerDisconnected, self, message, vars)
    local skaters = vars.SkatersList
    if skaters == nil then
        handler(self, message, vars)
        return
    end
    for i = 1, table.getn(skaters) do
        if playerDisconnected ~= nil and not skaters[i].disconnected and Online.IsPlayerDisconnected(skaters[i].id) then
            playerDisconnected(self, { PlayerIndex = skaters[i].id }, vars)
        end
    end
    local doesSkaterExist = Entity.DoesSkaterExist
    Entity.DoesSkaterExist = function(player)
        return Online.IsPlayerDisconnected(player) or doesSkaterExist(player)
    end
    local ok, problem = pcall(handler, self, message, vars)
    Entity.DoesSkaterExist = doesSkaterExist
    if not ok then
        error(problem)
    end
end

function h_fix_330B498637FF1BE1(self, message, vars)
    CheckPlayers(h_330B498637FF1BE1, h_B8C374BC32029AF5, self, message, vars)
end

function h_fix_5D7772E746ED13EC(self, message, vars)
    CheckPlayers(h_5D7772E746ED13EC, h_784EE5105BA6A161, self, message, vars)
end
)lua";

// ==== online 0.3.6 ==== The Skate 2 Rust port's Spot Battle end and join (script_fixes.rs END_SOURCE and JOIN_SOURCE,
// verbatim) and this game's wrappers that run them where that port's runtime.rs does (spot_battle_join,
// capture_spot_battle, end_spot_battle): the host's End Challenge of an Infinite Rounds battle, and a battle that holds its
// next turn for a player waiting to join it, then starts again from the carried state with that player in it.
constexpr std::uint64_t kSpotBattleSetupEnter = 0x8ABF7CB1DBB6F3C4ull; // setup's stateenter (goes on to the flythrough)
constexpr std::uint64_t kSpotBattleResetEnter = 0x77065C3F6237701Aull; // reset's stateenter (the first round)
constexpr std::uint64_t kSkate3OneUpSetupRound = 0x3A771A0DE883277Cull; // Skate 3's own 1-Up graph's setup_round stateenter
const char* const kSpotBattleJoinSource = R"lua(
function pc_end_spot_battle(self, state, vars)
    if vars.ActivePlayerID == nil then
        return false
    end
    if state == "challenge_running" then
        if vars.EndRunTimerID ~= nil then
            ChallengeTimer.RemoveCountdownTimer(vars.EndRunTimerID)
            vars.EndRunTimerID = nil
        end
        if vars.MainTimerID ~= nil and vars.MainTimerID ~= 0 then
            ChallengeTimer.RemoveCountdownTimer(vars.MainTimerID)
            vars.MainTimerID = 0
            HUD2.Show(self.Name, HUD2.eHUDComponent.TimerHUD, false)
        end
        ChangeState("end_turn")
    elseif state == "countdown" then
        if vars.CountdownTimerID ~= nil and vars.CountdownTimerID ~= 0 then
            ChallengeTimer.RemoveCountdownTimer(vars.CountdownTimerID)
            vars.CountdownTimerID = 0
            HUD2.Show(self.Name, HUD2.eHUDComponent.CountdownHUD, false)
        end
        ChangeState("end_turn")
    end
    return true
end

function pc_spot_battle_setup(handler, self, message, vars)
    local changeState = ChangeState
    ChangeState = function(state)
        if state == "nis_flythrough" then
            changeState("reset")
        else
            changeState(state)
        end
    end
    local ok, problem = pcall(handler, self, message, vars)
    ChangeState = changeState
    if not ok then
        error(problem)
    end
end

function pc_spot_battle_restore(self, vars, carry)
    local players = vars.NumPlayers
    if table.getn(carry.Order) ~= players or table.getn(carry.Ranking) ~= players then
        return false
    end
    vars.CurrentRound = carry.Round
    vars.RoundNumberChanged = false
    vars.CurrentPlayerIndex = carry.Played
    for position = 1, players do
        local player = carry.Order[position]
        vars.PlayerOrderMap[position] = player
        vars.PlayerData[player].PlayerOrder = position
    end
    for rank = 1, players do
        local player = carry.Ranking[rank]
        local data = vars.PlayerData[player]
        vars.PlayerRankMap[rank] = player
        data.Rank = rank
        data.Score = carry.Score[player] or 0
        data.IsBonusObjectiveComplete = carry.Bonus[player] == true
        HUD2.LeaderboardHUDSetInt(self.Name, player - 1, data.Score)
    end
    for player = 1, players do
        HUD2.LeaderboardHUDSetRank(self.Name, player - 1, vars.PlayerData[player].Rank)
    end
    if carry.VotePlayer ~= nil then
        vars.HighestVote.Score = carry.VoteScore
        vars.HighestVote.PlayerID = carry.VotePlayer
    end
    return true
end

-- Community Edition: what that port's runtime.rs does around the sources above.
-- end_infinite_rounds / end_spot_battle: the end, then NumRounds reads 0 (AttribHost::field_override); a failed end is
-- taken too (the caller asks no more), as there.
function pc_end_spot_battle_now(self, state, vars)
    local ok, taken = pcall(pc_end_spot_battle, self, state, vars)
    if ok and taken == false then
        return false
    end
    rawset(self, "NumRounds", 0)
    if not ok then
        error(taken)
    end
    return true
end

-- capture_spot_battle: the battle's state at a turn's end, the players still in it in turn order and by rank, as 0-based
-- player indices; nil where the vars are not a battle's between two turns.
function pc_spot_battle_capture(vars)
    if vars.LockOut == true then
        return nil
    end
    local count, round, index = vars.NumPlayers, vars.CurrentRound, vars.CurrentPlayerIndex
    local data, order, ranks = vars.PlayerData, vars.PlayerOrderMap, vars.PlayerRankMap
    if type(count) ~= "number" or type(round) ~= "number" or type(index) ~= "number" or type(data) ~= "table" or type(order) ~= "table" or type(ranks) ~= "table" then
        return nil
    end
    local function row(id)
        local r = type(id) == "number" and data[id] or nil
        if type(r) ~= "table" or type(r.Score) ~= "number" then
            return nil
        end
        return r
    end
    local carry = { Round = round, Played = 0, Order = {}, Ranking = {} }
    for position = 1, count do
        local id = order[position]
        local r = row(id)
        if r == nil then
            return nil
        end
        if r.IsDisconnected ~= true then
            if position <= index then
                carry.Played = carry.Played + 1
            end
            carry.Order[table.getn(carry.Order) + 1] = id - 1
        end
    end
    for rank = 1, count do
        local id = ranks[rank]
        local r = row(id)
        if r == nil then
            return nil
        end
        if r.IsDisconnected ~= true then
            carry.Ranking[table.getn(carry.Ranking) + 1] = { id - 1, r.Score, r.IsBonusObjectiveComplete == true }
        end
    end
    local vote = vars.HighestVote
    if type(vote) == "table" and type(vote.Score) == "number" and type(vote.PlayerID) == "number" and vote.PlayerID >= 1 then
        carry.VoteScore = vote.Score
        carry.VotePlayer = vote.PlayerID - 1
    end
    return carry
end

-- spot_battle_join: countdown's stateenter holds the next turn while a player waits to join (Online.SpotBattleHold 2: the
-- state goes to the server, 1: held until the server loads the battle again); a battle that starts from a carried state
-- runs setup without its flythrough and ends reset with that state in place. The Skate 3 rules' countdown wrapper, where
-- there is one, runs inside.
function h_join_51700D2879657162(self, message, vars, ...)
    local hold = Online.SpotBattleHold()
    if hold == 1 then
        return
    end
    if hold == 2 then
        local carry = pc_spot_battle_capture(vars)
        if carry ~= nil then
            Online.SpotBattleCarry(carry)
            return
        end
    end
    local inner = rawget(_G, "h_skate3_51700D2879657162") or h_51700D2879657162
    inner(self, message, vars, ...)
end

function h_join_8ABF7CB1DBB6F3C4(self, message, vars, ...)
    if Online.HasCarry() == true then
        pc_spot_battle_setup(h_8ABF7CB1DBB6F3C4, self, message, vars)
    else
        h_8ABF7CB1DBB6F3C4(self, message, vars, ...)
    end
end

function h_join_77065C3F6237701A(self, message, vars, ...)
    h_77065C3F6237701A(self, message, vars, ...)
    local carry = Online.TakeCarry()
    if type(carry) == "table" then
        pc_spot_battle_restore(self, vars, carry)
    end
end
)lua";

// ==== online 0.3.6 ==== The host's Round Lock over Skate 3's own 1-Up graph: the Skate 2 Rust port's h_fix_C00A2C1293F4FB42
// (script_fixes.rs FIXES_SOURCE; its key for the same handler of a linked Skate 3 data folder, skate3/1up/3a771a0de883277c)
// under this runtime's key for it. setup_round adds one to CurrentStartIndex / CurrentWaitIndex each round; with the lock at
// a round every round starts at that round's start (and wait, where the 1-Up has one of that number).
const char* const kRoundLockSource = R"lua(
function h_lock_3A771A0DE883277C(self, message, vars, ...)
    h_3A771A0DE883277C(self, message, vars, ...)
    local round = Online.RoundLock() or 0
    if round >= 1 and round <= self.StartLocationRotation.Count then
        vars.CurrentStartIndex = round
        if round <= self.WaitLocationRotation.Count then
            vars.CurrentWaitIndex = round
        end
    end
end
)lua";

// ==== online 1-Up turn ==== The Skate 2 Rust port's h_fix_82798540E62D81B7 (script_fixes.rs FIXES_SOURCE since 0.3.5; its key
// for the same handler of a linked Skate 3 data folder, skate3/1up/d6052b5c5ff8304a) under this runtime's key: Skate 3's own
// 1-Up graph's end_run timerexpired. The 1-Up shows a failed run's letter for three seconds (ShowLettersTimerID), then, while
// the round still has two players or more, holds another three under a central message ("Failed to 1-Up. You're out for
// this round!" / "... is out for the Round."). That port leaves the message out and makes the wait the one second the
// handler waits when it has nothing to show; an elimination's message and wait stay. Every game of a round must run it:
// the wait is in the round's ticks. Verbatim but for the key.
constexpr std::uint64_t kSkate3OneUpEndRunTimer = 0xD6052B5C5FF8304Aull; // Skate 3's own 1-Up graph's end_run timerexpired
const char* const kOneUpEndRunSource = R"lua(
function h_run_D6052B5C5FF8304A(self, message, vars)
    if message.TimerID ~= vars.ShowLettersTimerID then
        h_D6052B5C5FF8304A(self, message, vars)
        return
    end
    local showCentralMessage = HUD2.ShowCentralMessage
    local addTimer = ChallengeTimer.AddHUDCountdownTimer
    local failed = self.CentralMessageHALIDDidNotBeatHighScore
    local skipped = false
    HUD2.ShowCentralMessage = function(halID, colour, name)
        if halID == failed or halID == "ID_CHALLENGE_CENTRAL_MESSAGE_1UP_OTHER_OUTFORROUND" then
            skipped = true
        else
            showCentralMessage(halID, colour, name)
        end
    end
    ChallengeTimer.AddHUDCountdownTimer = function(seconds)
        if skipped then
            seconds = 1
        end
        return addTimer(seconds)
    end
    local ok, problem = pcall(h_D6052B5C5FF8304A, self, message, vars)
    HUD2.ShowCentralMessage = showCentralMessage
    ChallengeTimer.AddHUDCountdownTimer = addTimer
    if not ok then
        error(problem)
    end
end
)lua";

// ==== online 0.3.7 1-Up join ==== A 1-Up joined in play (research/ONLINE.md "Joining a 1-Up in play"; the Skate 2 Rust port's
// 0.3.7: docs/evidence/one-up-joining-2026-12-06.md, script_fixes.rs ONE_UP_JOIN_SOURCE, verbatim, and this game's wrappers
// that run it where that port's runtime.rs does: one_up_join, capture_one_up, one_up_table). While a player waits to join,
// the setup_run stateenter that would set the next run up sets none: the 1-Up's state goes to the server and the 1-Up holds
// there until the server loads it again. A 1-Up that starts from a carried state goes from nis_overview to setup_challenge
// without its intro, and its first setup_round ends with that state in place.
constexpr std::uint64_t kSkate3OneUpSetupRun = 0xCDDBC4FEB37B7AB5ull;    // Skate 3's own 1-Up graph's setup_run stateenter
constexpr std::uint64_t kSkate3OneUpNisOverview = 0x05E32F9BB8DEF2DDull; // its nis_overview stateenter
const char* const kOneUpJoinSource = R"lua(
function pc_one_up_setup_round(setupRound, self, message, vars, carry)
    local changeState = ChangeState
    ChangeState = function(state)
    end
    local ok, problem = pcall(setupRound, self, message, vars)
    ChangeState = changeState
    if not ok then
        error(problem)
    end
    pc_one_up_restore(self, vars, carry)
    if vars.ChallengeOver then
        ChangeState("end_round")
    else
        ChangeState("setup_run")
    end
end

function pc_one_up_restore(self, vars, carry)
    local function present(player)
        local competitor = vars.Competitor[player]
        return competitor ~= nil and not competitor.Disconnected
    end
    local joined = {}
    for _, player in ipairs(carry.Joined) do
        joined[player] = true
    end
    local worst = 0
    for player = 1, vars.NumCompetitors do
        local row = carry.Players[player]
        if row ~= nil and not joined[player] and present(player) and not row.Eliminated and row.Letters > worst then
            worst = row.Letters
        end
    end
    for player = 1, vars.NumCompetitors do
        local competitor = vars.Competitor[player]
        local row = carry.Players[player]
        if present(player) then
            if joined[player] or row == nil then
                competitor.NumLetters = worst
                competitor.Eliminated = false
                competitor.BestScore = 0
                competitor.AttemptedChallenge = false
            else
                competitor.NumLetters = row.Letters
                competitor.Eliminated = row.Eliminated
                competitor.BestScore = row.Best
                competitor.AttemptedChallenge = row.Attempted
            end
        end
    end
    local function playing(player)
        return present(player) and not vars.Competitor[player].Eliminated
    end
    local alive = {}
    for _, player in ipairs(carry.Alive) do
        if playing(player) then
            table.insert(alive, player)
        end
    end
    local inRound = {}
    local leader = nil
    for _, player in ipairs(carry.InRound) do
        if playing(player) then
            table.insert(inRound, player)
            if player == carry.Leader then
                leader = player
            end
        end
    end
    if carry.LeaderLeft or (carry.Leader ~= nil and leader == nil) or table.getn(inRound) < 2 then
        local first = inRound[1]
        inRound = {}
        leader = nil
        local start = 1
        for position, player in ipairs(alive) do
            if player == first then
                start = position
            end
        end
        for position = start, table.getn(alive) do
            table.insert(inRound, alive[position])
        end
        for position = 1, start - 1 do
            table.insert(inRound, alive[position])
        end
    end
    if carry.Start >= 1 and carry.Start <= self.StartLocationRotation.Count then
        vars.CurrentStartIndex = carry.Start
    end
    if carry.Wait >= 1 and carry.Wait <= self.WaitLocationRotation.Count then
        vars.CurrentWaitIndex = carry.Wait
    end
    vars.RoundRestarted = carry.Restarted == true
    vars.NonEliminatedPlayers = alive
    vars.PlayersInRound = inRound
    vars.RoundOrderIndex = 1
    vars.RoundStartPlayerIndex = inRound[1] or -1
    if leader ~= nil then
        vars.RoundHasLeader = true
        vars.RoundLeaderPlayerIndex = leader
        vars.RoundBestScore = carry.LeaderScore
    else
        vars.RoundHasLeader = false
        vars.RoundLeaderPlayerIndex = -1
        vars.RoundBestScore = 0
    end
    vars.RoundOver = false
    vars.ChallengeOver = table.getn(alive) < 2 or table.getn(inRound) < 2
    vars.CalculateScores(self, vars)
    vars.UpdateLeaderboardHUD(self, vars)
end

-- Community Edition: what that port's runtime.rs does around the source above.
-- capture_one_up: the 1-Up's state as its vars hold it as setup_run begins (every player's letters and best score, the
-- players still in the 1-Up and in the round from the next run's player on, the round's leader), as 0-based player
-- indices; nil where the vars are not a 1-Up's between two runs, or are a team 1-Up's.
function pc_one_up_capture(vars)
    if vars.TeamsEnabled == true or vars.ChallengeOver == true or vars.RoundOver == true then
        return nil
    end
    local count, rows = vars.NumCompetitors, vars.Competitor
    local start, wait, nextRun = vars.CurrentStartIndex, vars.CurrentWaitIndex, vars.RoundOrderIndex
    if type(count) ~= "number" or type(rows) ~= "table" or type(start) ~= "number" or type(wait) ~= "number" or type(nextRun) ~= "number" then
        return nil
    end
    local function list(source)
        if type(source) ~= "table" then
            return nil
        end
        local out = {}
        for position = 1, table.getn(source) do
            local player = source[position]
            if type(player) ~= "number" then
                return nil
            end
            out[position] = player - 1
        end
        return out
    end
    local alive, inRound = list(vars.NonEliminatedPlayers), list(vars.PlayersInRound)
    if alive == nil or inRound == nil then
        return nil
    end
    local carry = { Start = start, Wait = wait, Restarted = vars.RoundRestarted == true, Players = {}, Alive = alive, InRound = {} }
    for index = 1, count do
        local row = rows[index]
        if type(row) ~= "table" or type(row.NumLetters) ~= "number" then
            return nil
        end
        local best = 0
        if type(row.BestScore) == "number" then
            best = row.BestScore
        end
        carry.Players[index] = { row.NumLetters, row.Eliminated == true or row.Disconnected == true, best, row.AttemptedChallenge == true }
    end
    local players = table.getn(inRound)
    if nextRun < 1 or nextRun > players then
        return nil
    end
    for position = nextRun, players do
        carry.InRound[table.getn(carry.InRound) + 1] = inRound[position]
    end
    for position = 1, nextRun - 1 do
        carry.InRound[table.getn(carry.InRound) + 1] = inRound[position]
    end
    if vars.RoundHasLeader == true then
        local leader, score = vars.RoundLeaderPlayerIndex, vars.RoundBestScore
        if type(leader) ~= "number" or type(score) ~= "number" then
            return nil
        end
        carry.Leader = leader - 1
        carry.LeaderScore = score
    end
    return carry
end

-- one_up_table: the carried state as pc_one_up_restore reads it. Online.TakeCarry gives the rows as a list
-- ({ player, letters, eliminated, best, attempted }); here they are keyed by player (one who joined has none).
function pc_one_up_table(carry)
    local players = {}
    for _, row in ipairs(carry.Rows) do
        players[row[1]] = { Letters = row[2], Eliminated = row[3], Best = row[4], Attempted = row[5] }
    end
    carry.Players = players
    return carry
end

-- one_up_join: setup_run's stateenter sets no run up while a player waits to join (Online.OneUpHold 2: the state goes to
-- the server, where it is one; 1: held until the server loads the 1-Up again); a 1-Up that starts from a carried state
-- skips its intro (nis_overview goes on to setup_challenge) and ends its first setup_round with that state in place. The
-- Round Lock's setup_round wrapper, where there is one, runs inside.
function h_join_CDDBC4FEB37B7AB5(self, message, vars, ...)
    local hold = Online.OneUpHold()
    if hold == 1 then
        return
    end
    if hold == 2 then
        local carry = pc_one_up_capture(vars)
        if carry ~= nil and Online.OneUpCarry(carry) == true then
            return
        end
    end
    h_CDDBC4FEB37B7AB5(self, message, vars, ...)
end

-- CE time limit (HOST, user 2026-12-09): a 1-Up held for a joiner that the server did not load again; the game calls this at
-- the same round tick on every console that held, and setup_run sets its run up as its stateenter would have.
function pc_one_up_unhold(self, state, vars)
    if state ~= "setup_run" then
        return false
    end
    h_CDDBC4FEB37B7AB5(self, {}, vars)
    return true
end

function h_join_05E32F9BB8DEF2DD(self, message, vars, ...)
    if Online.HasCarry() == true then
        ChangeState("setup_challenge")
    else
        h_05E32F9BB8DEF2DD(self, message, vars, ...)
    end
end

function h_join_3A771A0DE883277C(self, message, vars, ...)
    local setupRound = rawget(_G, "h_lock_3A771A0DE883277C") or h_3A771A0DE883277C
    local carry = Online.TakeCarry()
    if type(carry) == "table" then
        pc_one_up_setup_round(setupRound, self, message, vars, pc_one_up_table(carry))
    else
        setupRound(self, message, vars, ...)
    end
end
)lua";

// script_fixes.rs corrected(): prepare_follower's online follower search stops at the last follower.
void correct_chunk(std::uint64_t handler, std::vector<std::uint8_t>& chunk) {
    if (handler != kSkatePrepareFollower) return;
    constexpr std::uint32_t search[5] = {0x0100825Cu, 0x04820018u, 0x80000016u, 0x90C2C089u, 0x7FF4411Fu};
    constexpr std::size_t restart = 3;
    constexpr std::uint32_t end = 0x90824089u;
    std::vector<std::uint8_t> pattern;
    for (const auto w : search) for (int i = 0; i < 4; ++i) pattern.push_back(static_cast<std::uint8_t>(w >> (8 * i)));
    std::vector<std::size_t> found;
    for (auto it = chunk.begin(); (it = std::search(it, chunk.end(), pattern.begin(), pattern.end())) != chunk.end(); ++it)
        found.push_back(static_cast<std::size_t>(it - chunk.begin()));
    if (found.size() != 1) return;
    const std::size_t at = found[0] + 4 * restart;
    for (int i = 0; i < 4; ++i) chunk[at + i] = static_cast<std::uint8_t>(end >> (8 * i));
}

} // namespace

const Skate2OnlineTemplate* skate2_online_template(int skate3_game_type) {
    for (const auto& g : grafts()) if (g.info.game_type == skate3_game_type) return &g.info;
    return nullptr;
}

// ------------------------------------------------------------------------------------------------ build
// Steps 3-5 of a Skate 2 challenge (shared by the Skate 3 graft and ==== skate 2 world ==== Skate 2's own challenges): the state graph
// of `graph_key`'s States as `challenge` resolves them, the joined records (from Skate 3's database `s3p` when a Skate 3 game is
// grafted, else Skate 2's own), `self` and the script wrappers (the SKATE3 group only for a Skate 3 spot, runtime.rs skate3_handler;
// the check_players fixes for every graph, fixed_handler). An error text, or nullopt.
using S3Entry = std::function<Entry(const sa::AttribValue&, std::uint64_t, std::uint64_t, std::string)>;
std::optional<std::string> finish_skate2_challenge(const Db& db, const sa::AttribDatabase* s3p, const S3Entry& s3_entry, const Record& challenge,
                                                   const Record& global, const Record& local, std::uint64_t graph_key, bool skate3_spot,
                                                   Skate2OnlineChallenge& out) {
    // 3. the state graph (runtime.rs StateGraph::gather).
    out.graph.name = record_name(db, kChallenges, graph_key);
    std::vector<std::uint64_t> state_keys;
    const Def* states_def = db.def(kChallenges, kStates);
    if (const auto states = resolve(db, challenge, kStates); states && states_def) {
        for (const auto& item : states->value.items)
            if (item.raw.size() >= 16) state_keys.push_back(be64(item.raw, 8));
    }
    if (state_keys.empty()) return std::string("the template has no States");
    std::vector<std::uint64_t> gathered;
    for (const auto skey : state_keys) {
        const Record st = plain_record(db, kStatesClass, skey);
        if (!db.collection(kStatesClass, skey)) return "state " + hex16(skey) + " missing";
        ChallengeStateCode state;
        if (const auto n = resolve(db, st, kName); n && n->value.kind == ChallengeValue::Kind::String) state.name = n->value.s;
        if (const auto hs = resolve(db, st, kStateHandlers)) {
            for (const auto& item : hs->value.items) {
                if (item.raw.size() < 16) continue;
                const auto hkey = be64(item.raw, 8);
                const auto* hc = db.collection(kHandlersClass, hkey);
                if (!hc) return "handler " + hex16(hkey) + " missing";
                const Record hr = plain_record(db, kHandlersClass, hkey);
                ChallengeHandlerCode h;
                h.key = hkey;
                if (const auto n = resolve(db, hr, kName); n && n->value.kind == ChallengeValue::Kind::String) h.message = n->value.s;
                // Attrib::Blob {u32 size, char* data}: the node through the record's parents, else the class layout node.
                if (const Def* bd = db.def(kHandlersClass, kHandlerBlob)) {
                    std::optional<Node> node;
                    std::optional<Loc> layout = hc->layout;
                    for (const auto* c = hc; c && !node; c = c->parent ? db.collection(kHandlersClass, c->parent) : nullptr)
                        if (const auto it = c->nodes.find(kHandlerBlob); it != c->nodes.end()) { node = it->second; layout = c->layout; }
                    if (!node && (bd->flags & 2) && !(bd->flags & 8) && hc->layout) { node = Node{0x90, bd->offset, std::nullopt}; layout = hc->layout; }
                    const auto at = !node ? std::nullopt : (node->flags & 0x40) ? node->slot : node_base(db, kHandlersClass, *node, layout);
                    if (at)
                        if (const auto size = db.bytes(*at, 4))
                            if (const auto data = db.pointer_at(at->at(4)))
                                if (const auto bytes = db.bytes(*data, be32(*size, 0))) h.bytecode.assign(bytes->begin(), bytes->end());
                }
                if (h.bytecode.empty()) out.warnings.push_back("handler " + hex16(hkey) + " (" + h.message + ") has no chunk");
                correct_chunk(hkey, h.bytecode);
                state.handlers.push_back(std::move(h));
            }
        }
        const auto seen = std::find(gathered.begin(), gathered.end(), skey);
        if (seen != gathered.end()) out.graph.states[static_cast<std::size_t>(seen - gathered.begin())].handlers = std::move(state.handlers);
        else { gathered.push_back(skey); out.graph.states.push_back(std::move(state)); }
    }

    // ---- joined records (skate3.rs graft_records) ----
    // A value of a record type (a race's heat, leg, branch, gate) names a record by class and collection key. The Rust port
    // joins the records a Skate 3 value names onto Skate 2's database, each on the first leaf record of its class there with
    // that record's own fields dropped (so the class's defaults stay under Skate 3's own fields; a gate takes every field its
    // Skate 3 parents give it; a leg's Skate 3 `Gates` is Skate 2's `RandomGates`), and its Lua binding hands the script the
    // record with the attribute accessors. HOST: here the record is resolved when the challenge is built, into the value
    // itself: its class's fields by name, the reference kept (__raw: class, key) for the natives. The names are the
    // identifiers in the graph's own chunks (a script can only ask for a field it names) plus record_names below.
    std::unordered_map<std::uint64_t, std::string> record_names;
    for (const char* n : {"Legs", "SplitTimeTriggers", "RandomGates", "Gates", "Branches", "GateVolume", "TimeLimit", "Include321", "CountdownTime",
                          "WipeOutLimit", "NoPushing", "KnockoutPerLeg", "MusicPace", "Name"})
        record_names[sa::attrib_hash64(n)] = n;
    for (const auto& s : out.graph.states)
        for (const auto& h : s.handlers) {
            const auto& b = h.bytecode;
            for (std::size_t i = 0; i < b.size();) {
                const auto word = [](std::uint8_t ch) { return std::isalnum(ch) || ch == '_'; };
                if (!word(b[i])) { ++i; continue; }
                std::size_t j = i;
                while (j < b.size() && word(b[j])) ++j;
                if (j - i >= 2 && j - i <= 64) {
                    std::string word_text(reinterpret_cast<const char*>(b.data() + i), j - i);
                    record_names.emplace(sa::attrib_hash64(word_text), std::move(word_text));
                }
                i = j;
            }
        }
    const auto record_type = [](const std::string& type) {
        const std::string s = short_type(type);
        return s == "tRaceHeatDefinition" || s == "tRaceLegDefinition" || s == "tRaceBranchDefinition" || s == "tRaceGateDefinition";
    };
    std::unordered_map<std::uint64_t, std::optional<std::uint64_t>> first_leaf; // AttribDb::leaf_collections(class).first(): the lowest key
    const auto leaf_of = [&](std::uint64_t cls) -> std::optional<std::uint64_t> {
        if (const auto it = first_leaf.find(cls); it != first_leaf.end()) return it->second;
        std::set<std::uint64_t> keys, parents;
        for (const auto& [id, c] : db.collections)
            if (id.first == cls) { keys.insert(id.second); if (c.parent) parents.insert(c.parent); }
        std::optional<std::uint64_t> found;
        for (const auto k : keys) if (!parents.contains(k)) { found = k; break; }
        first_leaf[cls] = found;
        return found;
    };
    std::set<std::pair<std::uint64_t, std::uint64_t>> joined;
    const auto join_record = [&](std::uint64_t cls, std::uint64_t key, bool inherited) -> std::optional<Record> {
        if (db.collection(cls, key)) return plain_record(db, cls, key); // Skate 2's own record
        if (!s3p) { out.warnings.push_back("record " + hex16(cls) + ":" + hex16(key) + " is not in Skate 2's database"); return std::nullopt; }
        const auto& s3 = *s3p;
        const auto* source = s3.find_collection(cls, key);
        const auto templ = leaf_of(cls);
        if (!source || !templ) {
            out.warnings.push_back("record " + hex16(cls) + ":" + hex16(key) + (source ? " has no Skate 2 record of its class to join on" : " is in neither game"));
            return std::nullopt;
        }
        Record r = plain_record(db, cls, *templ);
        r.key = key;
        r.own.clear(); // graft(.., drop = the template's own keys)
        std::set<std::uint64_t> fields;
        std::unordered_set<std::uint64_t> seen;
        for (const auto* c = source; c && seen.insert(c->key).second; c = inherited && c->parent ? s3.find_collection(cls, c->parent) : nullptr)
            for (const auto& v : c->values)
                if (v.source != sa::AttribValueSource::Layout) fields.insert(v.field);
        for (const auto inner : fields) {
            const auto* node = s3_node(s3, cls, key, inner, nullptr);
            if (!node) { out.warnings.push_back("record " + hex16(key) + " field " + hex16(inner) + " is kept in its layout: not joined"); continue; }
            const std::uint64_t named = cls == kRaceLegsClass && inner == kLegGates ? kLegRandomGates : inner;
            r.own[named] = s3_entry(*node, cls, named, "S3 record " + hex16(key));
        }
        if (joined.insert({cls, key}).second) out.records.push_back(hex16(cls) + ":" + hex16(key) + " on " + hex16(*templ) + " (" + std::to_string(fields.size()) + " fields)");
        return r;
    };
    std::function<void(ChallengeValue&, int)> expand_records = [&](ChallengeValue& v, int depth) {
        if (v.kind == ChallengeValue::Kind::Table) { for (auto& item : v.items) expand_records(item, depth); return; }
        if (v.kind != ChallengeValue::Kind::Opaque || !record_type(v.s) || v.raw.size() < 16) return;
        const std::uint64_t cls = be64(v.raw, 0), key = be64(v.raw, 8);
        if (depth <= 0) { out.warnings.push_back("record " + hex16(key) + " is deeper than the join goes"); return; }
        const auto r = join_record(cls, key, short_type(v.s) == "tRaceGateDefinition");
        const auto c = db.classes.find(cls);
        if (!r || c == db.classes.end()) return;
        v.key = key;
        for (const auto field : c->second.order) {
            const auto field_text = record_names.find(field);
            if (field_text == record_names.end()) continue;
            auto value = resolve(db, *r, field);
            if (!value) {
                if (c->second.defs.at(field).flags & 1) { // an array field without a value: its array object, Count 0
                    ChallengeValue empty = ChallengeValue::table();
                    empty.set("Count", ChallengeValue::number(0));
                    v.set(field_text->second, std::move(empty));
                }
                continue;
            }
            expand_records(value->value, depth - 1);
            v.set(field_text->second, std::move(value->value));
        }
    };

    // 4. `self` and the listing (after the graph: a joined record's fields are named by the graph's own strings).
    auto provider = std::make_shared<Skate2Provider>();
    const std::pair<const char*, const Record*> records[] = {{"challenges", &challenge}, {"global", &global}, {"local", local.cls ? &local : nullptr}};
    for (const auto& [label, r] : records) {
        if (!r) continue;
        Skate2Provider::Provider p;
        const auto c = db.classes.find(r->cls);
        if (c == db.classes.end()) continue;
        for (const auto key : c->second.order) {
            p.defines.insert(key);
            auto v = resolve(db, *r, key);
            if (!v) {
                // attrib_lua.rs push_field: an array field always gives the script its array object, Count 0 without a value
                // (the race graph reads self.IntroPresentationEvents.Count, which a race does not hold).
                if (const auto& d = c->second.defs.at(key); d.flags & 1) {
                    ChallengeValue empty = ChallengeValue::table();
                    empty.set("Count", ChallengeValue::number(0));
                    p.values[key] = std::move(empty);
                }
                continue;
            }
            expand_records(v->value, kRecordDepth);
            p.values[key] = v->value;
            const auto& d = c->second.defs.at(key);
            out.fields.push_back({label, key, field_name(key), db.type_name(d.type) + ((d.flags & 1) ? "[]" : ""), v->source, v->value});
        }
        provider->providers.push_back(std::move(p));
    }
    out.data = provider;

    // 5. wrappers (runtime.rs skate3_handler / fixed_handler): Spot Battle (net type 0) runs SKATE3_SOURCE; FIXES_SOURCE wraps
    // every graph's check_players.
    const auto has_handler = [&](std::uint64_t key) {
        for (const auto& s : out.graph.states) for (const auto& h : s.handlers) if (h.key == key) return true;
        return false;
    };
    if (skate3_spot && (out.net_type == 0 || out.net_type == 6)) { // Death Race: its run_heat trigger-enter handler (a split trigger past the next counts)
        Skate2OnlineChallenge::Wrapper w{kSkate3Source, "skate3_handlers", "h_skate3_", {}};
        for (const auto k : {kSpotBattleTimerExpired, kSpotBattleSequenceComplete, kSpotBattleCountdownEnter, kDeathRaceTriggerEnter})
            if (has_handler(k)) w.handlers.push_back(k);
        if (!w.handlers.empty()) out.wrappers.push_back(std::move(w));
    }
    if (out.net_type == 0) { // ==== online 0.3.6 ==== every Spot Battle: the host's end and the join (after the Skate 3 rules: its
        // countdown wrapper runs inside this one's)
        Skate2OnlineChallenge::Wrapper w{kSpotBattleJoinSource, "spot_battle_join", "h_join_", {}};
        for (const auto k : {kSpotBattleCountdownEnter, kSpotBattleSetupEnter, kSpotBattleResetEnter})
            if (has_handler(k)) w.handlers.push_back(k);
        if (!w.handlers.empty()) out.wrappers.push_back(std::move(w));
    }
    {
        Skate2OnlineChallenge::Wrapper w{kFixesSource, "script_fixes", "h_fix_", {}};
        for (const auto k : {kSkateCheckPlayers, kOneUpCheckPlayers}) if (has_handler(k)) w.handlers.push_back(k);
        if (!w.handlers.empty()) out.wrappers.push_back(std::move(w));
    }
    return std::nullopt;
}

std::optional<Skate2OnlineChallenge> build_skate2_online_challenge(std::shared_ptr<const Skate2Database> skate2, const ChallengeDatabase& skate3,
                                                                   const std::filesystem::path& skate3_db_big, std::string_view name,
                                                                   std::string* error, const std::function<bool(std::string_view)>& has_english_title) {
    const auto fail = [&](std::string why) -> std::optional<Skate2OnlineChallenge> {
        if (error) *error = std::string(name) + ": " + std::move(why);
        return std::nullopt;
    };
    if (!skate2) return fail("no Skate 2 database");
    const Db& db = skate2->impl();
    const auto& s3 = skate3.attrib();
    const auto game = skate3.challenge(name);
    if (!game) return fail("no such Skate 3 challenge");
    const Graft* graft = nullptr;
    for (const auto& g : grafts()) if (g.info.game_type == game->type) graft = &g;
    if (!graft) return fail("type " + std::to_string(game->type) + " does not run a Skate 2 template graph");

    Skate2OnlineChallenge out;
    out.skate3 = *game;
    out.net_type = graft->info.net_type;
    out.template_name = graft->info.template_name;
    const auto framework = framework_locals(skate3_db_big, out.warnings);

    const std::uint64_t tkey = sa::attrib_hash64(graft->info.template_name);
    if (!db.collection(kChallenges, tkey)) return fail(std::string("the template ") + graft->info.template_name + " is absent");
    const Record template_challenge = plain_record(db, kChallenges, tkey);
    const auto template_global = resolve_ref(db, template_challenge, kGlobalData);
    if (!template_global) return fail("the template has no global data");

    const auto global_ref = s3_ref(s3, kChallenges, game->key, kGlobalData);
    const auto local_ref = s3_ref(s3, kChallenges, game->key, kLocalData);
    if (!global_ref || !local_ref) return fail("no global or local data in Skate 3");
    const auto [source_global_class, s3_global] = *global_ref;
    const auto [local_class, s3_local] = *local_ref;

    // A Skate 3 value as an entry, with the Skate 2 definition's type checked against Skate 3's.
    const auto s3_entry = [&](const sa::AttribValue& v, std::uint64_t target_cls, std::uint64_t target, std::string source) {
        Entry e;
        e.s3 = challenge_value_from_attrib(s3, v);
        e.s3_type = s3.name(v.type) + (v.array ? "[]" : "");
        // An enum the Skate 2 binding gives the script as an int (INT_ENUMS: a race's RaceType): the port's TU3 conversion
        // leaves an enum it does not know as its bytes.
        if (!v.array && e.s3->kind == ChallengeValue::Kind::Opaque && e.s3->raw.size() >= 4 && int_enum_types().contains(s3.name(v.type)))
            e.s3 = ChallengeValue::number(static_cast<std::int32_t>(be32(e.s3->raw, 0)));
        e.source = std::move(source);
        if (const Def* d = db.def(target_cls, target)) {
            const std::string s2_type = db.type_name(d->type) + ((d->flags & 1) ? "[]" : "");
            const auto same = [](std::string t) { t = short_type(t); return t == "tVaultedRefSpec" ? std::string("RefSpec") : t; }; // both {class, key}
            if (same(s2_type) != same(e.s3_type))
                out.warnings.push_back(field_name(target) + ": Skate 3 " + e.s3_type + " grafted where Skate 2 defines " + s2_type);
        }
        return e;
    };
    const auto graft_record = [&](std::uint64_t cls, std::uint64_t key, std::uint64_t templ, const std::vector<std::uint64_t>& drop) {
        Record r = plain_record(db, cls, templ);
        r.key = key;
        for (const auto k : drop) r.own.erase(k);
        return r;
    };

    // 1. global data: the template global's own values minus Location / FELargeImage, plus Skate 3's.
    Record global;
    const auto* location = s3_node(s3, source_global_class, s3_global, kLocation, nullptr);
    if (!location) return fail("no Location in its global data");
    if (db.collection(template_global->first, s3_global)) {
        global = plain_record(db, template_global->first, s3_global);
        out.warnings.push_back("Skate 2 already has a global record of this key: used as it is");
    } else {
        global = graft_record(template_global->first, s3_global, template_global->second, {kLocation, kFELargeImage});
        global.own[kLocation] = s3_entry(*location, global.cls, kLocation, "S3 global Location");
        if (const auto* image = s3_node(s3, source_global_class, s3_global, kFELargeImage, nullptr))
            global.own[kFELargeImage] = s3_entry(*image, global.cls, kFELargeImage, "S3 global FELargeImage");
    }

    // 2. the challenge record.
    std::vector<std::uint64_t> drop;
    for (const auto& f : graft->fields) drop.push_back(f.target);
    for (const auto k : {kName, kGlobalData, kTitle, kRequiredHull}) drop.push_back(k);
    std::vector<std::pair<std::uint64_t, Entry>> nodes;
    // identity_nodes
    bool own_title = true;
    if (has_english_title) {
        own_title = false;
        if (const auto* t = s3_attribute(s3, source_global_class, s3_global, kTitle); t && !t->array && t->is_text()) own_title = has_english_title(t->text());
    }
    const struct { std::uint64_t field; std::uint64_t cls, key; } identity[] = {
        {kName, kChallenges, game->key}, {kGlobalData, kChallenges, game->key}, {kTitle, source_global_class, s3_global}, {kRequiredHull, source_global_class, s3_global}};
    for (const auto& i : identity) {
        const auto key = i.field == kTitle && !own_title ? kTemplateTitle : i.field;
        if (const auto* v = s3_node(s3, i.cls, i.key, key, nullptr))
            nodes.emplace_back(i.field, s3_entry(*v, kChallenges, i.field, std::string(i.cls == kChallenges ? "S3 challenge " : "S3 global ") + field_name(key)));
    }
    for (const auto& f : graft->fields) {
        if (!f.source) continue;
        const auto [key, held] = *f.source;
        const auto* v = held == Held::Global ? s3_node(s3, source_global_class, s3_global, key, nullptr) : s3_node(s3, local_class, s3_local, key, &framework);
        if (v) nodes.emplace_back(f.target, s3_entry(*v, kChallenges, f.target, std::string(held == Held::Global ? "S3 global " : "S3 local ") + field_name(key)));
    }
    Record local;
    if (!graft->local_fields.empty()) {
        const auto template_local = resolve_ref(db, template_challenge, kLocalData);
        const auto* local_node = s3_node(s3, kChallenges, game->key, kLocalData, nullptr);
        if (!template_local || !local_node) return fail("no local data to join");
        if (db.collection(local_class, s3_local)) {
            local = plain_record(db, local_class, s3_local);
            out.warnings.push_back("Skate 2 already has a local record of this key: used as it is");
        } else {
            std::vector<std::uint64_t> local_drop;
            for (const auto& [target, key] : graft->local_fields) local_drop.push_back(target);
            local = graft_record(local_class, s3_local, template_local->second, local_drop);
            for (const auto& [target, key] : graft->local_fields)
                if (const auto* v = s3_node(s3, local_class, s3_local, key, &framework))
                    local.own[target] = s3_entry(*v, local_class, target, "S3 local " + field_name(key));
        }
        nodes.emplace_back(kLocalData, s3_entry(*local_node, kChallenges, kLocalData, "S3 challenge LocalData"));
        drop.push_back(kLocalData);
    }
    Record challenge = graft_record(kChallenges, game->key, tkey, drop);
    for (auto& [k, e] : nodes) challenge.own[k] = std::move(e);
    if (graft->local_fields.empty()) {
        const auto ref = resolve_ref(db, challenge, kLocalData); // the template's own LocalData (S.K.A.T.E.)
        if (ref && db.collection(ref->first, ref->second)) local = plain_record(db, ref->first, ref->second);
    }
    if (const auto* hull = s3_attribute(s3, source_global_class, s3_global, kRequiredHull); hull && hull->array)
        out.hulls = hull->text_array();
    out.global_key = global.key;
    out.local_key = local.key;

    if (auto why = finish_skate2_challenge(db, &s3, s3_entry, challenge, global, local, tkey, true, out)) return fail(std::move(*why));
    return out;
}

// ==== skate 2 world ==== One of Skate 2's own online challenges (skate2_own_online_games), run as the Rust port runs it in San
// Vanelona: the challenge's own challenges / global / local records and its own States, no graft; the check_players script fixes.
std::optional<Skate2OnlineChallenge> build_skate2_own_challenge(std::shared_ptr<const Skate2Database> skate2, std::string_view name, std::string* error) {
    const auto fail = [&](std::string why) -> std::optional<Skate2OnlineChallenge> {
        if (error) *error = std::string(name) + ": " + std::move(why);
        return std::nullopt;
    };
    if (!skate2) return fail("no Skate 2 database");
    const Db& db = skate2->impl();
    const std::uint64_t key = sa::attrib_hash64(name);
    if (!db.collection(kChallenges, key)) return fail("no such Skate 2 challenge");
    Skate2OnlineChallenge out;
    out.skate3.name = std::string(name);
    out.skate3.key = key;
    const Record challenge = plain_record(db, kChallenges, key);
    const auto global_ref = resolve_ref(db, challenge, kGlobalData);
    if (!global_ref || !db.collection(global_ref->first, global_ref->second)) return fail("no global data");
    const Record global = plain_record(db, global_ref->first, global_ref->second);
    Record local;
    if (const auto local_ref = resolve_ref(db, challenge, kLocalData); local_ref && db.collection(local_ref->first, local_ref->second))
        local = plain_record(db, local_ref->first, local_ref->second);
    // ==== online ==== its Title (a Skate 2 string id; the CHALLENGES record's, else the global's, as skate2_own_online_games lists
    // it): the round's HUD box title. HOST (user 2026-11-29: a San Vanelona Spot Battle's box had no title, "fun track").
    if (const auto title = resolve(db, challenge, kTitle); title && title->value.kind == ChallengeValue::Kind::String) out.skate3.title_id = title->value.s;
    if (out.skate3.title_id.empty())
        if (const auto title = resolve(db, global, kTitle); title && title->value.kind == ChallengeValue::Kind::String) out.skate3.title_id = title->value.s;
    if (const auto type = resolve(db, global, 0x02B828CCDB4785E4ull); type && type->value.kind == ChallengeValue::Kind::Number) {
        out.skate3.type = static_cast<int>(type->value.n);
        switch (out.skate3.type) { case 9: out.net_type = 0; break; case 4: out.net_type = 5; break; case 19: out.net_type = 6; break; case 31: out.net_type = 7; break;
        case 32: out.net_type = 4; break; case 8: out.net_type = 2; break; case 15: out.net_type = 3; break; default: break; }
    }
    // R assets.rs challenge_hull_names: the CHALLENGES record's RequiredChallengeHull (an online challenge inherits its career
    // parent's: m_4a_01_skate_carroll_koston_ol -> the m_4a_01_skate_carroll_koston group), then the global data's (as before)
    for (const Record* source : {&challenge, &global}) {
        if (!out.hulls.empty()) break;
        if (const auto hulls = resolve(db, *source, kRequiredHull); hulls && hulls->value.kind == ChallengeValue::Kind::Table)
            for (const auto& h : hulls->value.items)
                if (const auto* n = h.get("Name"); n && n->kind == ChallengeValue::Kind::String && !n->s.empty()) out.hulls.push_back(n->s);
    }
    if (out.hulls.empty()) out.hulls.push_back(std::string(name)); // R assets.rs: no hull named = the challenge's own
    out.template_name = record_name(db, kChallenges, challenge.parent);
    out.global_key = global.key;
    out.local_key = local.key;
    if (auto why = finish_skate2_challenge(db, nullptr, {}, challenge, global, local, key, false, out)) return fail(std::move(*why));
    out.skate3.graph = out.graph.name;
    return out;
}

std::vector<std::string> skate2_party_spot_battles(const Skate2Database& skate2) {
    constexpr std::uint64_t global_class = 0xA4F35B159D7432B5ull;
    constexpr std::uint64_t spot_battle = 0xE107B17103FF61C1ull;
    const Db& db = skate2.impl();
    std::unordered_set<std::uint64_t> parents;
    for (const auto& [key, entry] : db.collections)
        if (key.first == global_class && entry.parent) parents.insert(entry.parent);

    std::vector<std::string> names;
    for (const auto& [key, entry] : db.collections) {
        if (key.first != global_class || parents.contains(key.second) || !db.collection(kChallenges, key.second)) continue;
        for (auto parent = entry.parent; parent;) {
            if (parent == spot_battle) {
                const auto name = resolve(db, plain_record(db, kChallenges, key.second), kName);
                if (name && name->value.kind == ChallengeValue::Kind::String && !name->value.s.empty())
                    names.push_back(name->value.s);
                break;
            }
            const auto* ancestor = db.collection(global_class, parent);
            if (!ancestor || ancestor->parent == parent) break;
            parent = ancestor->parent;
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<Skate2TeleportGroup> skate2_teleport_groups(const Skate2Database& skate2) {
    const Db& db = skate2.impl();
    constexpr std::uint64_t kGroupClass = 0xD897E7DB651E58DCull, kFeLocations = 0xDDCD6BC23255E508ull;
    static constexpr std::pair<std::uint64_t, const char*> groups[] = {
        {0x0229D7022A15E01Eull, "ID_STUFFMENU_CATEGORY_LANDMARKS"}, {0x10B16DC9C4FE004Full, "ID_STUFFMENU_CATEGORY_LANDMARK_PLAZAS"},
        {0x17577AB7DEC354E2ull, "ID_STUFFMENU_CATEGORY_LANDMARK_PARKS"}, {0xB632AFAE7D120E40ull, "ID_STUFFMENU_CATEGORY_SPAWNPOINTS"}};
    // attrib_db.rs layout_text: the collection's layout block, a char* every 4 bytes
    const auto layout_text = [&](std::uint64_t cls, std::uint64_t key, std::uint32_t index) -> std::string {
        const auto* c = db.collection(cls, key);
        if (!c || !c->layout) return {};
        return db.text_at(c->layout->at(index * 4)).value_or("");
    };
    std::vector<Skate2TeleportGroup> out;
    for (const auto& [gkey, title] : groups) {
        if (!db.collection(kGroupClass, gkey)) continue;
        Skate2TeleportGroup g;
        g.title_id = title;
        if (const auto refs = resolve(db, plain_record(db, kGroupClass, gkey), kLocation); refs && refs->value.kind == ChallengeValue::Kind::Table)
            for (const auto& item : refs->value.items) {
                if (item.kind != ChallengeValue::Kind::Opaque || item.raw.size() < 16) continue;
                const std::uint64_t key = be64(item.raw, 8);
                // the collections carry no Name: layout word 0 (the unlock name: soho, corex, gvr ...) names them, as in the Rust catalog
                std::string name = layout_text(kFeLocations, key, 0);
                if (name.empty()) name = record_name(db, kFeLocations, key);
                Skate2TeleportGroup::Place p{std::move(name), layout_text(kFeLocations, key, 1), layout_text(kFeLocations, key, 2), layout_text(kFeLocations, key, 3)};
                if (!p.locator.empty()) g.places.push_back(std::move(p));
            }
        if (!g.places.empty()) out.push_back(std::move(g));
    }
    return out;
}

std::unordered_map<std::string, std::string> skate2_location_images(const Skate2Database& skate2) {
    const Db& db = skate2.impl();
    constexpr std::uint64_t kFeLocations = 0xDDCD6BC23255E508ull;
    std::unordered_map<std::string, std::string> out;
    for (const auto& [ck, c] : db.collections) {
        if (ck.first != kFeLocations || !c.layout) continue;
        const auto word = [&](std::uint32_t index) { return db.text_at(c.layout->at(index * 4)).value_or(""); };
        std::string locator = word(1);
        const std::string image = word(3);
        for (auto& ch : locator) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (!locator.empty() && !image.empty()) out.try_emplace(std::move(locator), image);
    }
    // the challenges' global data Location -> FELargeImage: an online DLC game names "default", its offline twin at the same spot the photo
    for (const auto& [ck, c] : db.collections) {
        if (ck.first != kChallenges) continue;
        const auto global = resolve_ref(db, plain_record(db, kChallenges, ck.second), kGlobalData);
        if (!global || !db.collection(global->first, global->second)) continue;
        const Record g = plain_record(db, global->first, global->second);
        const auto image = resolve(db, g, kFELargeImage);
        const auto loc = resolve(db, g, kLocation);
        if (!image || image->value.kind != ChallengeValue::Kind::String || image->value.s.empty() || image->value.s == "default" || !loc) continue;
        std::string locator = loc->value.kind == ChallengeValue::Kind::String ? loc->value.s : std::string();
        if (const auto* l = loc->value.get("Locator"); locator.empty() && l && l->kind == ChallengeValue::Kind::String) locator = l->s;
        for (auto& ch : locator) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (!locator.empty()) out.try_emplace(std::move(locator), image->value.s);
    }
    return out;
}

// ------------------------------------------------------------------------------------------------ the offered games
std::vector<Skate2OnlineGame> skate2_online_games(const ChallengeDatabase& skate3, const std::filesystem::path& skate3_db_big,
                                                  const std::filesystem::path& skate3_data_dir, std::vector<std::string>* warnings) {
    const auto warn = [&](std::string w) { if (warnings) warnings->push_back(std::move(w)); };
    // Each global locator's district stream (skate3.rs locator_stream: global_locators\<group>\<stream>\<file>; first file wins).
    std::unordered_map<std::string, std::string> stream_of;
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (auto it = skate3::io::recursive_directory_iterator(skate3_data_dir / "content" / "global_locators", ec);
         !ec && it != skate3::io::recursive_directory_iterator(); it.increment(ec)) {
        std::string ext = it->path().extension().string();
        for (auto& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (it->is_regular_file() && ext == ".rx2") files.push_back(it->path());
    }
    if (files.empty()) warn("no global locators under " + (skate3_data_dir / "content" / "global_locators").string());
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        skate3::io::ifstream in(f, std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        try {
            for (const auto& l : sa::parse_arena_locations(bytes)) stream_of.emplace(l.name, f.parent_path().filename().string());
        } catch (const std::exception& x) {
            warn(f.string() + ": " + x.what());
        }
    }
    std::set<std::string> local_vaults;
    try {
        const sa::BigArchive big(skate3_db_big);
        for (const auto& e : big.entries()) {
            std::string p = e.path;
            for (auto& ch : p) ch = ch == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (p.starts_with("data/db/challenge_local_data/") && p.ends_with(".vlt")) local_vaults.insert(p.substr(29, p.size() - 33));
        }
    } catch (const std::exception& x) {
        warn(std::string("local data vaults: ") + x.what());
    }
    const auto& db = skate3.attrib();
    std::unordered_set<std::uint64_t> parents;
    for (const auto& c : db.collections()) if (c.class_key == kChallenges && c.parent) parents.insert(c.parent);
    const auto text_of = [&](const sa::AttribValue* v) -> std::optional<std::string> {
        if (!v || v->array || v->raw.size() < 4) return std::nullopt; // Text or tLocationID: a char*
        return v->heap_string(be32(v->raw, 0));
    };
    std::vector<Skate2OnlineGame> out;
    std::unordered_set<std::uint64_t> seen;
    for (const auto& c : db.collections()) {
        if (c.class_key != kChallenges || parents.contains(c.key) || !seen.insert(c.key).second) continue;
        const auto ref = s3_ref(db, kChallenges, c.key, kGlobalData);
        if (!ref || !db.find_collection(ref->first, ref->second)) continue;
        const auto [gcls, gkey] = *ref;
        const auto* online = s3_attribute(db, gcls, gkey, 0xF9A9A1DDED84A643ull);
        if (!online || online->raw.empty() || online->raw[0] == 0) continue;
        const auto* type = s3_attribute(db, gcls, gkey, 0x02B828CCDB4785E4ull);
        if (!type || type->raw.size() < 4) continue;
        Skate2OnlineGame g;
        g.game_type = static_cast<std::int32_t>(be32(type->raw, 0));
        switch (g.game_type) { // GetNetChallengeType (53 as 9)
        case 4: g.net_type = 5; break;
        case 53: g.net_type = 0; break;
        case 31: g.net_type = 7; break;
        case 19: g.net_type = 6; break;
        default: continue;
        }
        const auto location = text_of(s3_attribute(db, gcls, gkey, kLocation));
        if (!location) continue;
        const auto stream = stream_of.find(*location);
        if (stream == stream_of.end()) continue;
        std::string lower_stream = stream->second;
        for (auto& ch : lower_stream) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (lower_stream != "dist_university" && lower_stream != "dist_downtown" && lower_stream != "dist_industrial") continue;
        g.title_id = text_of(s3_attribute(db, gcls, gkey, kTitle)).value_or("");
        if (g.title_id.starts_with("###")) continue;
        const auto name = text_of(s3_attribute(db, kChallenges, c.key, kName));
        if (!name) continue;
        std::string lower_name = *name;
        for (auto& ch : lower_name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (!local_vaults.contains(lower_name)) continue;
        g.name = *name;
        g.key = c.key;
        g.location = *location;
        g.district = stream->second;
        g.buildable = true; // Death Race (19) builds too since the record join (build: expand_records)
        out.push_back(std::move(g));
    }
    std::sort(out.begin(), out.end(), [](const Skate2OnlineGame& a, const Skate2OnlineGame& b) { return a.name < b.name; });
    return out;
}

// ------------------------------------------------------------------------------------------------ host chunk -> TU3 chunk
namespace {
class HostChunk {
public:
    explicit HostChunk(std::span<const std::uint8_t> d) : d_(d) {
        if (d_.size() < 12 || std::memcmp(d_.data(), "\x1bLua\x51\x00\x01", 7) != 0) throw std::runtime_error("not a little-endian Lua 5.1 chunk");
        int_ = d_[7]; size_ = d_[8]; number_ = d_[10];
        if ((int_ != 4 && int_ != 8) || (size_ != 4 && size_ != 8) || d_[9] != 4 || (number_ != 4 && number_ != 8) || d_[11] != 0)
            throw std::runtime_error("unsupported Lua chunk word sizes");
        pos_ = 12;
    }
    std::uint64_t word(std::size_t n) {
        if (pos_ + n > d_.size()) throw std::runtime_error("truncated Lua chunk");
        std::uint64_t v = 0;
        for (std::size_t i = 0; i < n; ++i) v |= std::uint64_t{d_[pos_ + i]} << (8 * i);
        pos_ += n;
        return v;
    }
    std::uint8_t byte() { return static_cast<std::uint8_t>(word(1)); }
    std::int64_t integer() { const auto v = word(int_); return int_ == 4 ? static_cast<std::int32_t>(v) : static_cast<std::int64_t>(v); }
    std::uint64_t size() { return word(size_); }
    double number() {
        const auto v = word(number_);
        if (number_ == 4) { const auto u = static_cast<std::uint32_t>(v); float f; std::memcpy(&f, &u, 4); return f; }
        double x; std::memcpy(&x, &v, 8); return x;
    }
    std::span<const std::uint8_t> bytes(std::size_t n) {
        if (pos_ + n > d_.size()) throw std::runtime_error("truncated Lua chunk");
        const auto s = d_.subspan(pos_, n);
        pos_ += n;
        return s;
    }
    bool done() const { return pos_ == d_.size(); }
private:
    std::span<const std::uint8_t> d_;
    std::size_t pos_ = 0, int_ = 4, size_ = 8, number_ = 8;
};
void put32(std::vector<std::uint8_t>& o, std::uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back(static_cast<std::uint8_t>(v >> (8 * i))); }
void tu3_string(HostChunk& in, std::vector<std::uint8_t>& o) {
    const auto n = in.size();
    put32(o, static_cast<std::uint32_t>(n));
    if (n) { const auto s = in.bytes(static_cast<std::size_t>(n)); o.insert(o.end(), s.begin(), s.end()); }
}
void tu3_function(HostChunk& in, std::vector<std::uint8_t>& o, int depth) {
    if (depth > 64) throw std::runtime_error("Lua chunk nests too deep");
    tu3_string(in, o);
    put32(o, static_cast<std::uint32_t>(in.integer()));
    put32(o, static_cast<std::uint32_t>(in.integer()));
    for (int i = 0; i < 4; ++i) o.push_back(in.byte());
    const auto ncode = in.integer();
    put32(o, static_cast<std::uint32_t>(ncode));
    for (std::int64_t i = 0; i < ncode; ++i) put32(o, static_cast<std::uint32_t>(in.word(4)));
    const auto nk = in.integer();
    put32(o, static_cast<std::uint32_t>(nk));
    for (std::int64_t i = 0; i < nk; ++i) {
        const auto t = in.byte();
        o.push_back(t);
        switch (t) {
        case LUA_TNIL: break;
        case LUA_TBOOLEAN: o.push_back(in.byte()); break;
        case LUA_TNUMBER: { const float f = static_cast<float>(in.number()); std::uint32_t u; std::memcpy(&u, &f, 4); put32(o, u); break; }
        case LUA_TSTRING: tu3_string(in, o); break;
        default: throw std::runtime_error("bad Lua constant type");
        }
    }
    const auto np = in.integer();
    put32(o, static_cast<std::uint32_t>(np));
    for (std::int64_t i = 0; i < np; ++i) tu3_function(in, o, depth + 1);
    const auto nline = in.integer();
    put32(o, static_cast<std::uint32_t>(nline));
    for (std::int64_t i = 0; i < nline; ++i) put32(o, static_cast<std::uint32_t>(in.integer()));
    const auto nloc = in.integer();
    put32(o, static_cast<std::uint32_t>(nloc));
    for (std::int64_t i = 0; i < nloc; ++i) {
        tu3_string(in, o);
        put32(o, static_cast<std::uint32_t>(in.integer()));
        put32(o, static_cast<std::uint32_t>(in.integer()));
    }
    const auto nup = in.integer();
    put32(o, static_cast<std::uint32_t>(nup));
    for (std::int64_t i = 0; i < nup; ++i) tu3_string(in, o);
}
int dump_writer(lua_State*, const void* p, size_t n, void* ud) {
    auto* out = static_cast<std::vector<std::uint8_t>*>(ud);
    const auto* b = static_cast<const std::uint8_t*>(p);
    out->insert(out->end(), b, b + n);
    return 0;
}
} // namespace

std::vector<std::uint8_t> tu3_lua_chunk_from_host(std::span<const std::uint8_t> chunk) {
    HostChunk in(chunk);
    std::vector<std::uint8_t> out = {0x1B, 'L', 'u', 'a', 0x51, 0, 1, 4, 4, 4, 4, 0};
    tu3_function(in, out, 0);
    if (!in.done()) throw std::runtime_error("trailing bytes after Lua chunk");
    return out;
}

std::vector<std::uint64_t> skate2_unbound_wrappers(const ChallengeRuntime& rt, const Skate2OnlineChallenge& c) {
    std::vector<std::uint64_t> out;
    lua_State* L = rt.lua();
    std::map<std::uint64_t, const Skate2OnlineChallenge::Wrapper*> last; // a handler two wrappers name runs through the later one
    for (const auto& w : c.wrappers)
        for (const auto k : w.handlers) last[k] = &w;
    for (const auto& w : c.wrappers)
        for (const auto k : w.handlers) {
            if (last[k] != &w) continue;
            lua_getglobal(L, ("h_" + hex16(k)).c_str());
            lua_getglobal(L, (w.prefix + hex16(k)).c_str());
            if (!lua_isfunction(L, -1) || !lua_rawequal(L, -1, -2)) out.push_back(k);
            lua_pop(L, 2);
        }
    return out;
}

ChallengeGraphCode skate2_port_graph(const Skate2OnlineChallenge& c, bool skate2_handler_order) {
    ChallengeGraphCode g = c.graph;
    if (skate2_handler_order) {
        const auto global = std::find_if(g.states.begin(), g.states.end(), [](const ChallengeStateCode& s) { return s.name == "global"; });
        if (global != g.states.end()) {
            const auto moved = std::exchange(global->handlers, {});
            for (auto& s : g.states)
                if (s.name != "global") s.handlers.insert(s.handlers.end(), moved.begin(), moved.end());
        }
    }
    if (c.wrappers.empty()) return g;
    // The glue: each wrapper source runs verbatim with the shipped handlers it names bound to the originals (so h_<KEY> inside
    // it stays the shipped handler), then every wrapped h_<KEY> is rebound to its wrapper, which the runtime calls by name.
    std::string src = "local originals = {}\n";
    std::vector<std::uint64_t> shipped{kSpotBattleTimerExpired, kSpotBattleSequenceComplete, kSpotBattleCountdownEnter, kDeathRaceTriggerEnter, kSkateCheckPlayers,
                                       kSkatePlayerDisconnected, kOneUpCheckPlayers, kOneUpPlayerDisconnected};
    for (const auto& w : c.wrappers) // ==== online 0.3.6 ==== every handler a wrapper names stays the shipped one inside the wrappers
        for (const auto k : w.handlers)
            if (std::find(shipped.begin(), shipped.end(), k) == shipped.end()) shipped.push_back(k);
    for (const auto k : shipped)
        src += "originals[\"h_" + hex16(k) + "\"] = rawget(_G, \"h_" + hex16(k) + "\")\n";
    src += "local env = setmetatable({}, { __index = function(_, k) local o = originals[k] if o ~= nil then return o end return _G[k] end, __newindex = _G })\n";
    int n = 0;
    for (const auto& w : c.wrappers) {
        const std::string fn = "wrappers" + std::to_string(++n);
        src += "local function " + fn + "()\n" + w.source + "\nend\nsetfenv(" + fn + ", env)\n" + fn + "()\n";
        for (const auto k : w.handlers)
            src += "if rawget(_G, \"" + w.prefix + hex16(k) + "\") ~= nil then rawset(_G, \"h_" + hex16(k) + "\", rawget(_G, \"" + w.prefix + hex16(k) + "\")) end\n";
    }
    const std::uint64_t glue_key = sa::attrib_hash64("PC port: online script fixes");
    src += "function h_" + hex16(glue_key) + "() end\n";
    lua_State* L = luaL_newstate();
    if (!L) throw std::runtime_error("Lua state");
    std::vector<std::uint8_t> host;
    const bool ok = luaL_loadbuffer(L, src.data(), src.size(), "online_script_fixes") == 0 && lua_dump(L, dump_writer, &host) == 0;
    const std::string why = ok ? "" : (lua_tostring(L, -1) ? lua_tostring(L, -1) : "lua_dump");
    lua_close(L);
    if (!ok) throw std::runtime_error("script fixes do not compile: " + why);
    ChallengeStateCode fixes;
    fixes.name = "online_script_fixes";
    fixes.handlers.push_back({"online_script_fixes", glue_key, tu3_lua_chunk_from_host(host)});
    g.states.push_back(std::move(fixes));
    return g;
}

std::optional<ChallengeGraphCode> one_up_online_graph(const ChallengeGraphCode& graph, bool* end_run, bool* round_lock, bool* join) {
    bool lock = false, run = false, setup_run = false, overview = false;
    for (const auto& s : graph.states)
        for (const auto& h : s.handlers) {
            if (h.key == kSkate3OneUpSetupRound) lock = true;
            if (h.key == kSkate3OneUpEndRunTimer) run = true;
            if (h.key == kSkate3OneUpSetupRun) setup_run = true;
            if (h.key == kSkate3OneUpNisOverview) overview = true;
        }
    const bool joins = lock && setup_run && overview; // ==== online 0.3.7 1-Up join ==== the three handlers the join wraps
    if (end_run) *end_run = run;
    if (round_lock) *round_lock = lock;
    if (join) *join = joins;
    if (!lock && !run) return std::nullopt;
    Skate2OnlineChallenge shell;
    shell.graph = graph;
    if (run) shell.wrappers.push_back({kOneUpEndRunSource, "one_up_end_run", "h_run_", {kSkate3OneUpEndRunTimer}});
    if (lock) shell.wrappers.push_back({kRoundLockSource, "round_lock", "h_lock_", {kSkate3OneUpSetupRound}});
    // after the Round Lock: setup_round's handler becomes the join's wrapper, which runs the lock's inside
    if (joins) shell.wrappers.push_back({kOneUpJoinSource, "one_up_join", "h_join_", {kSkate3OneUpSetupRun, kSkate3OneUpNisOverview, kSkate3OneUpSetupRound}});
    return skate2_port_graph(shell, false);
}

// ==== online 0.3.6 ==== Infinite Rounds, the host's End Challenge and the join in play for a Spot Battle on TU3's OWN graph
// (user 2026-12-04: "custom maps need the infinite rounds thing too", "add infinite rounds to skate 3 maps too and in party
// play"): the Skate 2 Rust port's END_SOURCE / JOIN_SOURCE (kSpotBattleJoinSource) over the same three handlers. TU3's
// spot_battle graph has Skate 2's handler keys for them (countdown / setup / reset stateenter: the key is the state and
// message) and the same vars the sources read and write (LockOut, NumPlayers, CurrentRound, CurrentPlayerIndex,
// RoundNumberChanged, PlayerOrderMap, PlayerRankMap, PlayerData[..].Score / Rank / IsBonusObjectiveComplete / IsDisconnected,
// HighestVote, ActivePlayerID, MainTimerID, CountdownTimerID: its handlers' constants), and its countdown ends the battle
// when CurrentRound passes its round count. One difference: TU3's countdown reads the count from vars, a copy of self.NumRounds
// made when the battle starts (countdown stateenter, logic bytecode 5595a9d0: LastRound = vars.CurrentRound == vars.NumRounds;
// "All rounds completed" when vars.NumRounds < vars.CurrentRound), where Skate 2's reads self. Endless, the copy is infinity too;
// the end (kTu3SpotBattleEndSource) sets the copy to 0 as well as self's (CHECKED: with self's alone a Party Play battle went on).
// nullopt when one of the three handlers is missing.
const char* const kTu3SpotBattleEndSource = R"lua(
local pc_end_spot_battle_skate2 = pc_end_spot_battle_now
function pc_end_spot_battle_now(self, state, vars)
    local taken = pc_end_spot_battle_skate2(self, state, vars)
    if taken ~= false then
        vars.NumRounds = 0
    end
    return taken
end
)lua";
// ==== QOL: the last run's two seconds ==== (skate2_challenge.hpp set_last_run_window; research/PARTY_PLAY.md section 29) TU3's
// challenge_running timerexpired (h_6C94E9C37482DE81, RECOVERED from the headless trace): when the run timer runs out it removes the
// timer, hides its HUD and the spot's indicator, then either starts ChallengeTimer.AddCountdownTimer(2.0) as vars.EndRunTimerID
// (whose expiry fades out and ends the turn) or, on the challenge's last run, calls ChangeState("end_turn") at once. Here that
// direct end waits 2.0 s on a timer of ours (vars.PcLastRunTimerID); its expiry ends the turn as the last run's own end does (no
// fade: the result follows). The same for sequencecomplete (h_01A10F679F02A963: a Session Spot's last sequence). The game's own
// window (EndRunTimerID's expiry) is passed through untouched; vars.EndRunTimerID is never cleared by TU3's graph (61 after a
// three-run battle), so the wrapper does not test it for nil.
const char* const kTu3LastRunWindowSource = R"lua(
local function pc_last_run_window(handler, self, message, vars)
    local changeState = ChangeState
    ChangeState = function(state)
        if state == "end_turn" then
            if vars.PcLastRunTimerID == nil then
                vars.PcLastRunTimerID = ChallengeTimer.AddCountdownTimer(2.0)
            end
        else
            changeState(state)
        end
    end
    handler(self, message, vars)
    ChangeState = changeState
end

function h_lastrun_6C94E9C37482DE81(self, message, vars)
    if vars.PcLastRunTimerID ~= nil and message.TimerID == vars.PcLastRunTimerID then
        vars.PcLastRunTimerID = nil
        ChangeState("end_turn")
        return
    end
    if vars.EndRunTimerID ~= nil and message.TimerID == vars.EndRunTimerID then
        h_6C94E9C37482DE81(self, message, vars)
        return
    end
    pc_last_run_window(h_6C94E9C37482DE81, self, message, vars)
end

function h_lastrun_01A10F679F02A963(self, message, vars)
    pc_last_run_window(h_01A10F679F02A963, self, message, vars)
end
)lua";
// ==== challenge packs end at the timer ==== (skate2_challenge.hpp spot_battle_last_run_graph cut_at_timer) every run ends as TU3
// ends the last one: when timerexpired (the run timer) or sequencecomplete (a plain battle's line) starts the 2.0 s window (a new
// vars.EndRunTimerID: the challenge lab's trace), that timer goes and the turn ends now
const char* const kTu3CutAtTimerSource = R"lua(
local function pc_cut(handler, self, message, vars)
    local window = vars.EndRunTimerID
    handler(self, message, vars)
    if vars.EndRunTimerID ~= nil and vars.EndRunTimerID ~= window then
        ChallengeTimer.RemoveCountdownTimer(vars.EndRunTimerID)
        ChangeState("end_turn")
    end
end
function h_cut_6C94E9C37482DE81(self, message, vars) pc_cut(h_6C94E9C37482DE81, self, message, vars) end
function h_cut_01A10F679F02A963(self, message, vars) pc_cut(h_01A10F679F02A963, self, message, vars) end
)lua";
namespace {
std::atomic<bool>& last_run_window_on() { static std::atomic<bool> on{true}; return on; }
bool graph_has(const ChallengeGraphCode& graph, std::uint64_t key) {
    for (const auto& s : graph.states)
        for (const auto& h : s.handlers)
            if (h.key == key) return true;
    return false;
}
// the wrapper over the handlers this graph has (nothing without the timerexpired one)
std::optional<Skate2OnlineChallenge::Wrapper> last_run_wrapper(const ChallengeGraphCode& graph, bool cut_at_timer) {
    if (!graph_has(graph, kSpotBattleTimerExpired)) return std::nullopt;
    if (!cut_at_timer && !last_run_window_on()) return std::nullopt;
    Skate2OnlineChallenge::Wrapper w = cut_at_timer ? Skate2OnlineChallenge::Wrapper{kTu3CutAtTimerSource, "spot_battle_cut_at_timer", "h_cut_", {kSpotBattleTimerExpired}}
                                                    : Skate2OnlineChallenge::Wrapper{kTu3LastRunWindowSource, "spot_battle_last_run", "h_lastrun_", {kSpotBattleTimerExpired}};
    if (graph_has(graph, kSpotBattleSequenceComplete)) w.handlers.push_back(kSpotBattleSequenceComplete);
    return w;
}
} // namespace
void set_last_run_window(bool on) { last_run_window_on() = on; }
bool last_run_window() { return last_run_window_on(); }
std::optional<ChallengeGraphCode> spot_battle_last_run_graph(const ChallengeGraphCode& graph, bool cut_at_timer) {
    auto w = last_run_wrapper(graph, cut_at_timer);
    if (!w) return std::nullopt;
    Skate2OnlineChallenge shell;
    shell.graph = graph;
    shell.wrappers.push_back(std::move(*w));
    return skate2_port_graph(shell, false);
}

std::optional<ChallengeGraphCode> spot_battle_online_graph(const ChallengeGraphCode& graph, bool cut_at_timer) {
    for (const auto key : {kSpotBattleCountdownEnter, kSpotBattleSetupEnter, kSpotBattleResetEnter})
        if (!graph_has(graph, key)) return std::nullopt;
    Skate2OnlineChallenge shell;
    shell.graph = graph;
    shell.wrappers.push_back({kSpotBattleJoinSource, "spot_battle_join", "h_join_", {kSpotBattleCountdownEnter, kSpotBattleSetupEnter, kSpotBattleResetEnter}});
    shell.wrappers.push_back({kTu3SpotBattleEndSource, "spot_battle_end_tu3", "h_end_", {}});
    if (auto w = last_run_wrapper(graph, cut_at_timer)) shell.wrappers.push_back(std::move(*w)); // ==== QOL: the last run's two seconds ====
    return skate2_port_graph(shell, false);
}

// ==== skate 2 world ==== Skate 2's own online challenges (research/SKATE2_WORLD.md): the Rust port's
// online::catalog::online_challenges (catalog.rs:96-130, Skate 2 GetOnlineChallengesByType 0x825bf228): every LEAF `challenges`
// collection whose GlobalData resolves to a global record with Online true, a ChallengeType of an online net type and a Location;
// sorted by name here (the Rust port sorts by English title). The caller checks the Location against the world's locations.
std::vector<Skate2OwnGame> skate2_own_online_games(const Skate2Database& skate2, std::vector<std::string>* warnings) {
    const Db& db = skate2.impl();
    std::unordered_set<std::uint64_t> parents;
    for (const auto& [ck, c] : db.collections) if (ck.first == kChallenges && c.parent) parents.insert(c.parent);
    std::vector<Skate2OwnGame> out;
    for (const auto& [ck, c] : db.collections) {
        if (ck.first != kChallenges || parents.contains(ck.second)) continue;
        const Record challenge = plain_record(db, kChallenges, ck.second);
        const auto global = resolve_ref(db, challenge, kGlobalData);
        if (!global || !db.collection(global->first, global->second)) continue;
        const Record g = plain_record(db, global->first, global->second);
        const auto online = resolve(db, g, 0xF9A9A1DDED84A643ull);
        if (!online || !online->value.truthy()) continue;
        const auto type = resolve(db, g, 0x02B828CCDB4785E4ull);
        if (!type || type->value.kind != ChallengeValue::Kind::Number) continue;
        Skate2OwnGame game;
        game.game_type = static_cast<int>(type->value.n);
        switch (game.game_type) { // catalog.rs:23-45
        case 9: game.net_type = 0; break;   // Own the Spot
        case 12: game.net_type = 1; break;  // SLAP
        case 8: game.net_type = 2; break;   // Best Trick
        case 15: game.net_type = 3; break;  // Jam
        case 32: game.net_type = 4; break;  // 1-Up
        case 4: game.net_type = 5; break;   // S.K.A.T.E.
        case 19: game.net_type = 6; break;  // Death Race
        case 31: game.net_type = 7; break;  // Hall of Meat
        case 22: game.net_type = 8; break;  // online free skate
        default: continue;
        }
        if (const auto loc = resolve(db, g, kLocation)) {
            if (loc->value.kind == ChallengeValue::Kind::String) game.location = loc->value.s;
            else if (const auto* l = loc->value.get("Locator"); l && l->kind == ChallengeValue::Kind::String) game.location = l->s;
        }
        if (game.location.empty()) continue;
        const auto name = resolve(db, challenge, kName);
        if (!name || name->value.kind != ChallengeValue::Kind::String || name->value.s.empty()) {
            if (warnings) warnings->push_back("challenges " + hex16(ck.second) + ": no Name");
            continue;
        }
        game.name = name->value.s;
        game.key = ck.second;
        // Title is the CHALLENGE record's (Rust catalog.rs online_challenges: db.attribute(CHALLENGES, key, TITLE)), else the global's
        if (const auto title = resolve(db, challenge, kTitle); title && title->value.kind == ChallengeValue::Kind::String) game.title_id = title->value.s;
        if (game.title_id.empty())
            if (const auto title = resolve(db, g, kTitle); title && title->value.kind == ChallengeValue::Kind::String) game.title_id = title->value.s;
        if (const auto image = resolve(db, g, kFELargeImage); image && image->value.kind == ChallengeValue::Kind::String) game.image = image->value.s;
        for (const Record* source : {&challenge, &g}) { // the CHALLENGES record's (inherited), then the global data's
            if (!game.hulls.empty()) break;
            if (const auto hulls = resolve(db, *source, kRequiredHull); hulls && hulls->value.kind == ChallengeValue::Kind::Table)
                for (const auto& h : hulls->value.items)
                    if (const auto* n = h.get("Name"); n && n->kind == ChallengeValue::Kind::String && !n->s.empty()) game.hulls.push_back(n->s);
        }
        if (game.hulls.empty()) game.hulls.push_back(game.name); // R assets.rs: no hull named = the challenge's own (as build_skate2_own_challenge)
        out.push_back(std::move(game));
    }
    std::sort(out.begin(), out.end(), [](const Skate2OwnGame& a, const Skate2OwnGame& b) { return a.name < b.name; });
    return out;
}

} // namespace skate3::missions

