// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition): Unity asset bundles (unity_bundle.hpp, research/SKATERXL_MAPS.md).
//
// Formats (INFERRED from the files themselves and checked on four Skater XL maps, Unity 2019.3.5f1 / 2019.3.15f1):
//  - UnityFS: "UnityFS\0", u32 BE format (6), the strings "5.x.x" and the revision, i64 BE size, u32 BE packed / unpacked size
//    of the block table, u32 BE flags (bits 0..5 its codec: 0 none, 1 LZMA, 2 LZ4, 3 LZ4HC; 0x80 the table at the end of the
//    file; 0x200 padding to 16 after it). The table: a 16-byte hash, i32 BE block count, per block u32 unpacked, u32 packed,
//    u16 flags (codec in bits 0..5); i32 BE node count, per node i64 offset, i64 size, u32 flags, the path.
//  - SerializedFile (format 17..22): a big-endian header, then the metadata in the file's own byte order: the Unity version,
//    the platform, whether type trees are kept, the types (class id, script index, hashes, the tree: nodes of 32 bytes and a
//    string buffer whose offsets with bit 31 set point into Unity's built-in string table below), the objects (path id, offset,
//    size, type index), the script table and the external files.
//  - LZ4 block format and LZMA (the reference decoder's algorithm, written out below): public specifications.
#include "skate3/assets/unity_bundle.hpp"
#include "skate3/io/long_path.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <future>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <unordered_map>

namespace skate3::assets::unity {

namespace {

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error("unity: " + what); }

// ---------------------------------------------------------------------------------------------------------------- LZMA
struct RangeDecoder {
    const std::uint8_t* p{};
    const std::uint8_t* end{};
    std::uint32_t range = 0xFFFFFFFFu, code = 0;
    unsigned overrun = 0;
    std::uint8_t next() { // the stream's last normalisations may ask a few bytes past its end; more than that: it was cut short
        if (p < end) return *p++;
        if (++overrun > 8) fail("LZMA stream ends early");
        return 0;
    }
    void init() {
        if (next() != 0) fail("LZMA stream does not start with 0");
        for (int i = 0; i < 4; ++i) code = (code << 8) | next();
        if (code == range) fail("LZMA stream is damaged");
    }
    void normalize() {
        if (range < (1u << 24)) { range <<= 8; code = (code << 8) | next(); }
    }
    unsigned bit(std::uint16_t& prob) {
        const std::uint32_t bound = (range >> 11) * prob;
        unsigned b;
        if (code < bound) {
            prob = static_cast<std::uint16_t>(prob + ((2048u - prob) >> 5));
            range = bound;
            b = 0;
        } else {
            prob = static_cast<std::uint16_t>(prob - (prob >> 5));
            code -= bound;
            range -= bound;
            b = 1;
        }
        normalize();
        return b;
    }
    std::uint32_t direct(unsigned bits) {
        std::uint32_t res = 0;
        do {
            range >>= 1;
            code -= range;
            const std::uint32_t t = 0u - (code >> 31);
            code += range & t;
            if (code == range) fail("LZMA stream is damaged");
            normalize();
            res = (res << 1) + (t + 1);
        } while (--bits);
        return res;
    }
};
unsigned tree_decode(std::uint16_t* probs, unsigned bits, RangeDecoder& rc) {
    unsigned m = 1;
    for (unsigned i = 0; i < bits; ++i) m = (m << 1) + rc.bit(probs[m]);
    return m - (1u << bits);
}
unsigned tree_reverse(std::uint16_t* probs, unsigned bits, RangeDecoder& rc) {
    unsigned m = 1, symbol = 0;
    for (unsigned i = 0; i < bits; ++i) {
        const unsigned b = rc.bit(probs[m]);
        m = (m << 1) + b;
        symbol |= b << i;
    }
    return symbol;
}
struct LenDecoder {
    std::uint16_t choice = 1024, choice2 = 1024;
    std::array<std::array<std::uint16_t, 8>, 16> low{}, mid{};
    std::array<std::uint16_t, 256> high{};
    LenDecoder() {
        for (auto& t : low) t.fill(1024);
        for (auto& t : mid) t.fill(1024);
        high.fill(1024);
    }
    unsigned decode(RangeDecoder& rc, unsigned pos_state) {
        if (!rc.bit(choice)) return tree_decode(low[pos_state].data(), 3, rc);
        if (!rc.bit(choice2)) return 8 + tree_decode(mid[pos_state].data(), 3, rc);
        return 16 + tree_decode(high.data(), 8, rc);
    }
};

} // namespace

std::vector<std::uint8_t> lzma_block(std::span<const std::uint8_t> src, std::size_t size) {
    if (src.size() < 5) fail("LZMA block too short");
    unsigned d = src[0];
    if (d >= 9 * 5 * 5) fail("LZMA properties are damaged");
    const unsigned lc = d % 9;
    d /= 9;
    const unsigned lp = d % 5, pb = d / 5;
    std::vector<std::uint8_t> out(size);
    RangeDecoder rc;
    rc.p = src.data() + 5;
    rc.end = src.data() + src.size();
    rc.init();
    std::vector<std::uint16_t> literal(std::size_t{0x300} << (lc + lp), 1024);
    std::array<std::uint16_t, 192> is_match{}, is_rep0_long{};
    std::array<std::uint16_t, 12> is_rep{}, is_rep_g0{}, is_rep_g1{}, is_rep_g2{};
    std::array<std::array<std::uint16_t, 64>, 4> pos_slot{};
    std::array<std::uint16_t, 115> pos_decoders{};
    std::array<std::uint16_t, 16> align{};
    for (auto* a : {&is_match, &is_rep0_long}) a->fill(1024);
    for (auto* a : {&is_rep, &is_rep_g0, &is_rep_g1, &is_rep_g2}) a->fill(1024);
    for (auto& t : pos_slot) t.fill(1024);
    pos_decoders.fill(1024);
    align.fill(1024);
    LenDecoder len_decoder, rep_len_decoder;
    std::uint32_t rep0 = 0, rep1 = 0, rep2 = 0, rep3 = 0;
    unsigned state = 0;
    std::size_t pos = 0;
    const std::size_t pb_mask = (std::size_t{1} << pb) - 1, lp_mask = (std::size_t{1} << lp) - 1;
    while (pos < size) {
        const unsigned pos_state = static_cast<unsigned>(pos & pb_mask);
        if (rc.bit(is_match[(state << 4) + pos_state]) == 0) {
            const unsigned prev = pos ? out[pos - 1] : 0u;
            const std::size_t lit_state = ((pos & lp_mask) << lc) + (prev >> (8 - lc));
            std::uint16_t* probs = literal.data() + 0x300 * lit_state;
            unsigned symbol = 1;
            if (state >= 7) {
                if (rep0 >= pos) fail("LZMA distance outside the data");
                unsigned match_byte = out[pos - rep0 - 1];
                do {
                    const unsigned match_bit = (match_byte >> 7) & 1u;
                    match_byte <<= 1;
                    const unsigned b = rc.bit(probs[((1 + match_bit) << 8) + symbol]);
                    symbol = (symbol << 1) | b;
                    if (match_bit != b) break;
                } while (symbol < 0x100);
            }
            while (symbol < 0x100) symbol = (symbol << 1) | rc.bit(probs[symbol]);
            out[pos++] = static_cast<std::uint8_t>(symbol - 0x100);
            state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
            continue;
        }
        unsigned len;
        if (rc.bit(is_rep[state])) {
            if (pos == 0) fail("LZMA repeat at the start");
            if (rc.bit(is_rep_g0[state]) == 0) {
                if (rc.bit(is_rep0_long[(state << 4) + pos_state]) == 0) {
                    state = state < 7 ? 9 : 11;
                    out[pos] = out[pos - rep0 - 1];
                    ++pos;
                    continue;
                }
            } else {
                std::uint32_t dist;
                if (rc.bit(is_rep_g1[state]) == 0) dist = rep1;
                else {
                    if (rc.bit(is_rep_g2[state]) == 0) dist = rep2;
                    else { dist = rep3; rep3 = rep2; }
                    rep2 = rep1;
                }
                rep1 = rep0;
                rep0 = dist;
            }
            len = rep_len_decoder.decode(rc, pos_state);
            state = state < 7 ? 8 : 11;
        } else {
            rep3 = rep2;
            rep2 = rep1;
            rep1 = rep0;
            len = len_decoder.decode(rc, pos_state);
            state = state < 7 ? 7 : 10;
            const unsigned len_state = std::min(len, 3u);
            const unsigned slot = tree_decode(pos_slot[len_state].data(), 6, rc);
            if (slot < 4) rep0 = slot;
            else {
                const unsigned direct_bits = (slot >> 1) - 1;
                std::uint32_t dist = (2u | (slot & 1u)) << direct_bits;
                if (slot < 14) dist += tree_reverse(pos_decoders.data() + dist - slot, direct_bits, rc);
                else {
                    dist += rc.direct(direct_bits - 4) << 4;
                    dist += tree_reverse(align.data(), 4, rc);
                }
                rep0 = dist;
            }
            if (rep0 == 0xFFFFFFFFu) break; // the end marker
            if (rep0 >= pos) fail("LZMA distance outside the data");
        }
        len += 2;
        const std::size_t from = pos - rep0 - 1;
        for (std::size_t k = 0; k < len && pos < size; ++k) out[pos++] = out[from + k];
    }
    if (pos != size) fail("LZMA block ends early");
    return out;
}

std::vector<std::uint8_t> lz4_block(std::span<const std::uint8_t> src, std::size_t size) {
    std::vector<std::uint8_t> out(size);
    std::size_t i = 0, o = 0;
    const auto more = [&](std::size_t n) {
        std::uint8_t b;
        do {
            if (i >= src.size()) fail("LZ4 block ends early");
            b = src[i++];
            n += b;
        } while (b == 255);
        return n;
    };
    while (i < src.size()) {
        const unsigned token = src[i++];
        std::size_t literals = token >> 4;
        if (literals == 15) literals = more(literals);
        if (literals > src.size() - i || literals > size - o) fail("LZ4 literals outside the block");
        std::memcpy(out.data() + o, src.data() + i, literals);
        i += literals;
        o += literals;
        if (i >= src.size()) break;
        if (i + 2 > src.size()) fail("LZ4 block ends early");
        const std::size_t offset = src[i] | (std::size_t(src[i + 1]) << 8);
        i += 2;
        if (offset == 0 || offset > o) fail("LZ4 offset outside the data");
        std::size_t match = token & 15u;
        if (match == 15) match = more(match);
        match += 4;
        if (match > size - o) fail("LZ4 match outside the block");
        for (std::size_t k = 0; k < match; ++k) out[o + k] = out[o - offset + k];
        o += match;
    }
    if (o != size) fail("LZ4 block ends early");
    return out;
}

// ---------------------------------------------------------------------------------------------------------------- bundles
namespace {

std::vector<std::uint8_t> unpack(std::span<const std::uint8_t> data, std::size_t size, unsigned codec) {
    switch (codec) {
    case 0:
        if (data.size() < size) fail("stored block too short");
        return {data.begin(), data.begin() + static_cast<std::ptrdiff_t>(size)};
    case 1: return lzma_block(data, size);
    case 2:
    case 3: return lz4_block(data, size);
    default: fail("unknown block codec " + std::to_string(codec));
    }
}

struct Cursor {
    std::span<const std::uint8_t> d;
    std::size_t p = 0;
    bool big = false;
    void need(std::size_t n) const {
        if (n > d.size() || p > d.size() - n) fail("data ends early");
    }
    template <class T>
    T get() {
        need(sizeof(T));
        std::array<std::uint8_t, sizeof(T)> b{};
        std::memcpy(b.data(), d.data() + p, sizeof(T));
        if (big) std::reverse(b.begin(), b.end());
        T v;
        std::memcpy(&v, b.data(), sizeof(T));
        p += sizeof(T);
        return v;
    }
    std::string cstr() {
        std::string s;
        while (true) {
            need(1);
            const char c = static_cast<char>(d[p++]);
            if (c == 0) return s;
            s += c;
        }
    }
    void skip(std::size_t n) { need(n); p += n; }
    void align4() { p = (p + 3) & ~std::size_t{3}; }
};

} // namespace

struct Bundle::Impl {
    mutable io::ifstream file;
    mutable std::mutex lock;
    using Data = std::shared_ptr<const std::vector<std::uint8_t>>;
    // decoded blocks, most recently used first (an LZMA bundle is one block: it stays). HOST speed (2026-11-26): a block is decoded
    // outside the lock, so readers on several threads decode their blocks at once (a Skater XL map's textures are read on
    // several threads); it is in the cache as its future from the start, so a second reader of it waits instead of decoding it again.
    mutable std::list<std::pair<std::size_t, std::shared_future<Data>>> cache;
    mutable std::unordered_map<std::size_t, decltype(cache)::iterator> index;
    mutable std::uint64_t decoded = 0;
    std::size_t cached_bytes = 0;
};

bool is_unityfs(const std::filesystem::path& path) {
    io::ifstream f(path, std::ios::binary);
    char sig[8]{};
    if (!f.read(sig, 8)) return false;
    return std::memcmp(sig, "UnityFS\0", 8) == 0;
}

Bundle::Bundle(const std::filesystem::path& path) : impl_(std::make_unique<Impl>()) {
    auto& f = impl_->file;
    f.open(path, std::ios::binary);
    if (!f) fail("cannot open " + path.string());
    std::vector<std::uint8_t> head(1024);
    f.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(head.size()));
    head.resize(static_cast<std::size_t>(f.gcount()));
    f.clear();
    Cursor c{head, 0, true};
    if (c.cstr() != "UnityFS") fail(path.filename().string() + " is not a UnityFS bundle");
    const auto format = c.get<std::uint32_t>();
    if (format < 6 || format > 8) fail("bundle format " + std::to_string(format) + " is not supported");
    c.cstr();
    revision_ = c.cstr();
    const auto total = c.get<std::int64_t>();
    const auto packed = c.get<std::uint32_t>();
    const auto unpacked = c.get<std::uint32_t>();
    const auto flags = c.get<std::uint32_t>();
    if (format >= 7) c.p = (c.p + 15) & ~std::size_t{15};
    std::vector<std::uint8_t> table(packed);
    std::uint64_t data_start;
    if (flags & 0x80) {
        f.seekg(total - static_cast<std::int64_t>(packed));
        f.read(reinterpret_cast<char*>(table.data()), packed);
        data_start = c.p;
    } else {
        f.seekg(static_cast<std::streamoff>(c.p));
        f.read(reinterpret_cast<char*>(table.data()), packed);
        data_start = c.p + packed;
    }
    if (!f) fail("bundle block table is cut short");
    if (flags & 0x200) data_start = (data_start + 15) & ~std::uint64_t{15};
    const auto info = unpack(table, unpacked, flags & 0x3Fu);
    Cursor t{info, 0, true};
    t.skip(16);
    const auto block_count = t.get<std::int32_t>();
    std::uint64_t u = 0, at = data_start;
    for (std::int32_t i = 0; i < block_count; ++i) {
        Block b;
        b.unpacked = t.get<std::uint32_t>();
        b.packed = t.get<std::uint32_t>();
        b.flags = t.get<std::uint16_t>();
        b.unpacked_offset = u;
        b.file_offset = at;
        u += b.unpacked;
        at += b.packed;
        blocks_.push_back(b);
    }
    unpacked_ = u;
    const auto node_count = t.get<std::int32_t>();
    for (std::int32_t i = 0; i < node_count; ++i) {
        Node n;
        n.offset = t.get<std::uint64_t>();
        n.size = t.get<std::uint64_t>();
        n.flags = t.get<std::uint32_t>();
        n.path = t.cstr();
        if (n.offset + n.size > unpacked_) fail("bundle node " + n.path + " lies outside the data");
        nodes_.push_back(std::move(n));
    }
}

Bundle::~Bundle() = default;

void Bundle::read(std::uint64_t offset, std::span<std::uint8_t> out) const {
    if (out.empty()) return;
    if (offset + out.size() > unpacked_) fail("read outside the bundle");
    auto it = std::upper_bound(blocks_.begin(), blocks_.end(), offset, [](std::uint64_t v, const Block& b) { return v < b.unpacked_offset; });
    std::size_t k = static_cast<std::size_t>(it - blocks_.begin()) - 1;
    std::size_t done = 0;
    while (done < out.size()) {
        const Block& b = blocks_[k];
        std::shared_future<Impl::Data> pending;
        std::optional<std::promise<Impl::Data>> mine; // this reader decodes the block
        std::vector<std::uint8_t> packed;
        {
            std::lock_guard guard(impl_->lock);
            if (const auto hit = impl_->index.find(k); hit != impl_->index.end()) {
                impl_->cache.splice(impl_->cache.begin(), impl_->cache, hit->second);
                pending = hit->second->second;
            } else {
                packed.resize(b.packed);
                impl_->file.clear();
                impl_->file.seekg(static_cast<std::streamoff>(b.file_offset));
                impl_->file.read(reinterpret_cast<char*>(packed.data()), b.packed);
                if (!impl_->file) fail("bundle data is cut short");
                mine.emplace();
                pending = mine->get_future().share();
                impl_->cache.emplace_front(k, pending);
                impl_->index[k] = impl_->cache.begin();
                impl_->decoded += b.unpacked;
                impl_->cached_bytes += b.unpacked;
                while (impl_->cached_bytes > (64u << 20) && impl_->cache.size() > 1) { // keep ~64 MB of decoded blocks
                    impl_->cached_bytes -= blocks_[impl_->cache.back().first].unpacked;
                    impl_->index.erase(impl_->cache.back().first);
                    impl_->cache.pop_back();
                }
            }
        }
        if (mine) {
            try { mine->set_value(std::make_shared<const std::vector<std::uint8_t>>(unpack(packed, b.unpacked, b.flags & 0x3Fu))); }
            catch (...) { mine->set_exception(std::current_exception()); }
        }
        const Impl::Data held = pending.get(); // (a block that could not be decoded throws its error here, as for the reader that decoded it)
        const std::vector<std::uint8_t>* data = held.get();
        const std::uint64_t in_block = offset + done - b.unpacked_offset;
        const std::size_t take = static_cast<std::size_t>(std::min<std::uint64_t>(out.size() - done, b.unpacked - in_block));
        std::memcpy(out.data() + done, data->data() + in_block, take);
        done += take;
        ++k;
    }
}

std::vector<std::uint8_t> Bundle::read(std::uint64_t offset, std::size_t size) const {
    std::vector<std::uint8_t> out(size);
    read(offset, out);
    return out;
}

std::uint64_t Bundle::decoded_bytes() const {
    std::lock_guard guard(impl_->lock);
    return impl_->decoded;
}

// ---------------------------------------------------------------------------------------------------------------- type trees
namespace {

// Unity's built-in type-tree strings (offset = the sum of the lengths + 1 of the ones before), as Unity 2019.3's player holds them.
constexpr const char* kCommonStrings[] = {
    "AABB", "AnimationClip", "AnimationCurve", "AnimationState", "Array", "Base", "BitField", "bitset", "bool", "char",
    "ColorRGBA", "Component", "data", "deque", "double", "dynamic_array", "FastPropertyName", "first", "float", "Font",
    "GameObject", "Generic Mono", "GradientNEW", "GUID", "GUIStyle", "int", "list", "long long", "map", "Matrix4x4f", "MdFour",
    "MonoBehaviour", "MonoScript", "m_ByteSize", "m_Curve", "m_EditorClassIdentifier", "m_EditorHideFlags", "m_Enabled",
    "m_ExtensionPtr", "m_GameObject", "m_Index", "m_IsArray", "m_IsStatic", "m_MetaFlag", "m_Name", "m_ObjectHideFlags",
    "m_PrefabInternal", "m_PrefabParentObject", "m_Script", "m_StaticEditorFlags", "m_Type", "m_Version", "Object", "pair",
    "PPtr<Component>", "PPtr<GameObject>", "PPtr<Material>", "PPtr<MonoBehaviour>", "PPtr<MonoScript>", "PPtr<Object>",
    "PPtr<Prefab>", "PPtr<Sprite>", "PPtr<TextAsset>", "PPtr<Texture>", "PPtr<Texture2D>", "PPtr<Transform>", "Prefab",
    "Quaternionf", "Rectf", "RectInt", "RectOffset", "second", "set", "short", "size", "SInt16", "SInt32", "SInt64", "SInt8",
    "staticvector", "string", "TextAsset", "TextMesh", "Texture", "Texture2D", "Transform", "TypelessData", "UInt16", "UInt32",
    "UInt64", "UInt8", "unsigned int", "unsigned long long", "unsigned short", "vector", "Vector2f", "Vector3f", "Vector4f",
    "m_ScriptingClassIdentifier", "Gradient", "Type*", "int2_storage", "int3_storage", "BoundsInt",
    "m_CorrespondingSourceObject", "m_PrefabInstance", "m_PrefabAsset",
};
std::string common_string(std::uint32_t offset) {
    std::uint32_t at = 0;
    for (const char* s : kCommonStrings) {
        if (at == offset) return s;
        at += static_cast<std::uint32_t>(std::strlen(s)) + 1;
    }
    return "?" + std::to_string(offset);
}

// size of a primitive type, 0 when not a primitive
std::uint32_t primitive_size(const std::string& t) {
    static const std::unordered_map<std::string, std::uint32_t> sizes = {
        {"SInt8", 1}, {"UInt8", 1}, {"char", 1}, {"bool", 1}, {"SInt16", 2}, {"UInt16", 2}, {"short", 2}, {"unsigned short", 2},
        {"SInt32", 4}, {"UInt32", 4}, {"int", 4}, {"unsigned int", 4}, {"float", 4}, {"Type*", 4}, {"SInt64", 8},
        {"UInt64", 8}, {"long long", 8}, {"unsigned long long", 8}, {"double", 8}, {"FileSize", 8}};
    const auto it = sizes.find(t);
    return it == sizes.end() ? 0u : it->second;
}
bool is_signed(const std::string& t) { return t == "SInt8" || t == "SInt16" || t == "short" || t == "SInt32" || t == "int" || t == "SInt64" || t == "long long"; }

Value read_primitive(const std::string& t, std::uint32_t size, Cursor& c) {
    Value v;
    if (t == "float") { v.kind = Value::Kind::real; v.real = c.get<float>(); return v; }
    if (t == "double") { v.kind = Value::Kind::real; v.real = c.get<double>(); return v; }
    v.kind = Value::Kind::integer;
    const bool s = is_signed(t);
    switch (size) {
    case 1: v.integer = s ? c.get<std::int8_t>() : static_cast<std::int64_t>(c.get<std::uint8_t>()); break;
    case 2: v.integer = s ? c.get<std::int16_t>() : static_cast<std::int64_t>(c.get<std::uint16_t>()); break;
    case 4: v.integer = s ? c.get<std::int32_t>() : static_cast<std::int64_t>(c.get<std::uint32_t>()); break;
    default: v.integer = static_cast<std::int64_t>(c.get<std::uint64_t>()); break;
    }
    return v;
}

Value read_node(const TypeNode& n, Cursor& c);

Value read_array(const TypeNode& arr, Cursor& c) {
    if (arr.children.size() < 2) fail("array node without element");
    const auto count = c.get<std::int32_t>();
    if (count < 0) fail("negative array size");
    const TypeNode& el = arr.children[1];
    Value v;
    if (el.children.empty()) {
        if (const auto size = primitive_size(el.type)) {
            const std::size_t bytes = static_cast<std::size_t>(count) * size;
            c.need(bytes);
            v.kind = Value::Kind::bytes;
            v.element = el.type;
            v.element_size = size;
            v.bytes.assign(c.d.begin() + static_cast<std::ptrdiff_t>(c.p), c.d.begin() + static_cast<std::ptrdiff_t>(c.p + bytes));
            c.p += bytes;
            return v;
        }
    }
    v.kind = Value::Kind::list;
    v.items.reserve(static_cast<std::size_t>(std::min(count, 1 << 20)));
    for (std::int32_t i = 0; i < count; ++i) v.items.push_back(read_node(el, c));
    return v;
}

Value read_node(const TypeNode& n, Cursor& c) {
    Value v;
    if (n.children.empty()) {
        if (const auto size = primitive_size(n.type)) v = read_primitive(n.type, size, c);
        else if (n.type == "TypelessData") { // (a tree node with no children of its own in some trees)
            const auto len = c.get<std::int32_t>();
            c.need(static_cast<std::size_t>(len));
            v.kind = Value::Kind::bytes;
            v.element = "UInt8";
            v.element_size = 1;
            v.bytes.assign(c.d.begin() + static_cast<std::ptrdiff_t>(c.p), c.d.begin() + static_cast<std::ptrdiff_t>(c.p) + len);
            c.p += static_cast<std::size_t>(len);
        } else if (n.byte_size > 0) c.skip(static_cast<std::size_t>(n.byte_size)); // an unknown fixed-size leaf: skipped
    } else if (n.type == "string") {
        const auto len = c.get<std::int32_t>();
        c.need(static_cast<std::size_t>(len));
        v.kind = Value::Kind::string;
        v.text.assign(reinterpret_cast<const char*>(c.d.data()) + c.p, static_cast<std::size_t>(len));
        c.p += static_cast<std::size_t>(len);
        if (n.children.front().meta_flags & 0x4000) c.align4();
    } else if (n.type == "TypelessData") {
        const auto len = c.get<std::int32_t>();
        c.need(static_cast<std::size_t>(len));
        v.kind = Value::Kind::bytes;
        v.element = "UInt8";
        v.element_size = 1;
        v.bytes.assign(c.d.begin() + static_cast<std::ptrdiff_t>(c.p), c.d.begin() + static_cast<std::ptrdiff_t>(c.p) + len);
        c.p += static_cast<std::size_t>(len);
    } else if (n.type_flags & 1u) {
        v = read_array(n, c);
    } else if (n.children.front().type_flags & 1u) { // vector / map: the Array child holds the elements
        v = read_array(n.children.front(), c);
        if (n.children.front().meta_flags & 0x4000) c.align4();
    } else {
        v.kind = Value::Kind::record;
        v.fields.reserve(n.children.size());
        for (const auto& child : n.children) v.fields.emplace_back(child.name, read_node(child, c));
    }
    if (n.meta_flags & 0x4000) c.align4();
    return v;
}

} // namespace

const Value& Value::operator[](std::string_view field) const {
    static const Value empty;
    if (kind != Kind::record) return empty;
    for (const auto& [name, value] : fields)
        if (name == field) return value;
    return empty;
}
const Value& Value::at(std::size_t index) const {
    static const Value empty;
    return kind == Kind::list && index < items.size() ? items[index] : empty;
}
std::size_t Value::size() const {
    if (kind == Kind::list) return items.size();
    if (kind == Kind::bytes && element_size) return bytes.size() / element_size;
    return 0;
}
std::int64_t Value::as_int(std::int64_t fallback) const {
    if (kind == Kind::integer) return integer;
    if (kind == Kind::real) return static_cast<std::int64_t>(real);
    return fallback;
}
double Value::as_float(double fallback) const {
    if (kind == Kind::real) return real;
    if (kind == Kind::integer) return static_cast<double>(integer);
    return fallback;
}
const std::string& Value::as_string() const {
    static const std::string empty;
    return kind == Kind::string ? text : empty;
}

// ---------------------------------------------------------------------------------------------------------------- serialized files
SerializedFile::SerializedFile(const Bundle& bundle, const Bundle::Node& node) : bundle_(bundle), base_(node.offset), name_(node.path) {
    const auto head = bundle.read(node.offset, static_cast<std::size_t>(std::min<std::uint64_t>(node.size, 48)));
    Cursor h{head, 0, true};
    std::uint64_t metadata_size = h.get<std::uint32_t>();
    h.get<std::uint32_t>();
    version_ = h.get<std::uint32_t>();
    data_offset_ = h.get<std::uint32_t>();
    if (version_ < 17 || version_ > 22) fail(name_ + ": SerializedFile format " + std::to_string(version_) + " is not supported");
    const bool big = h.get<std::uint8_t>() != 0;
    h.skip(3);
    if (version_ >= 22) {
        metadata_size = h.get<std::uint32_t>();
        h.get<std::int64_t>();
        data_offset_ = h.get<std::uint64_t>();
        h.get<std::int64_t>();
    }
    const auto meta = bundle.read(node.offset + h.p, static_cast<std::size_t>(std::min<std::uint64_t>(metadata_size, node.size - h.p)));
    Cursor c{meta, 0, big};
    unity_version_ = c.cstr();
    c.get<std::uint32_t>(); // platform
    const bool trees = c.get<std::uint8_t>() != 0;
    if (!trees) fail(name_ + " keeps no type trees");
    const auto type_count = c.get<std::int32_t>();
    for (std::int32_t i = 0; i < type_count; ++i) {
        Type t;
        t.class_id = c.get<std::int32_t>();
        c.get<std::uint8_t>(); // stripped
        t.script_index = c.get<std::int16_t>();
        if (t.class_id == 114) c.skip(16);
        c.skip(16);
        const auto node_count = c.get<std::int32_t>();
        const auto string_size = c.get<std::int32_t>();
        struct Raw { std::uint16_t version; std::uint8_t level, flags; std::uint32_t type, name; std::int32_t size, index; std::uint32_t meta; };
        std::vector<Raw> raws(static_cast<std::size_t>(node_count));
        for (auto& r : raws) {
            r.version = c.get<std::uint16_t>();
            r.level = c.get<std::uint8_t>();
            r.flags = c.get<std::uint8_t>();
            r.type = c.get<std::uint32_t>();
            r.name = c.get<std::uint32_t>();
            r.size = c.get<std::int32_t>();
            r.index = c.get<std::int32_t>();
            r.meta = c.get<std::uint32_t>();
            if (version_ >= 19) c.skip(8);
        }
        c.need(static_cast<std::size_t>(string_size));
        const std::string strings(reinterpret_cast<const char*>(meta.data()) + c.p, static_cast<std::size_t>(string_size));
        c.p += static_cast<std::size_t>(string_size);
        const auto text = [&](std::uint32_t off) -> std::string {
            if (off & 0x80000000u) return common_string(off & 0x7FFFFFFFu);
            if (off >= strings.size()) return {};
            return std::string(strings.c_str() + off);
        };
        if (!raws.empty()) {
            std::vector<TypeNode*> stack;
            t.root.type = text(raws[0].type);
            t.root.name = text(raws[0].name);
            t.root.byte_size = raws[0].size;
            t.root.type_flags = raws[0].flags;
            t.root.meta_flags = raws[0].meta;
            stack.push_back(&t.root);
            std::vector<std::uint8_t> levels{raws[0].level};
            for (std::size_t k = 1; k < raws.size(); ++k) {
                while (!levels.empty() && levels.back() >= raws[k].level) { levels.pop_back(); stack.pop_back(); }
                if (stack.empty()) fail(name_ + ": damaged type tree");
                TypeNode n;
                n.type = text(raws[k].type);
                n.name = text(raws[k].name);
                n.byte_size = raws[k].size;
                n.type_flags = raws[k].flags;
                n.meta_flags = raws[k].meta;
                stack.back()->children.push_back(std::move(n));
                stack.push_back(&stack.back()->children.back());
                levels.push_back(raws[k].level);
            }
            t.has_tree = true;
        }
        if (version_ >= 21) {
            const auto deps = c.get<std::int32_t>();
            c.skip(static_cast<std::size_t>(std::max(deps, 0)) * 4);
        }
        types_.push_back(std::move(t));
    }
    const auto object_count = c.get<std::int32_t>();
    objects_.reserve(static_cast<std::size_t>(std::max(object_count, 0)));
    for (std::int32_t i = 0; i < object_count; ++i) {
        c.align4();
        ObjectInfo o;
        o.path_id = c.get<std::int64_t>();
        o.offset = version_ >= 22 ? c.get<std::uint64_t>() : c.get<std::uint32_t>();
        o.size = c.get<std::uint32_t>();
        o.type_index = c.get<std::int32_t>();
        if (o.type_index < 0 || static_cast<std::size_t>(o.type_index) >= types_.size()) fail(name_ + ": object with an unknown type");
        o.class_id = types_[static_cast<std::size_t>(o.type_index)].class_id;
        objects_.push_back(o);
    }
    const auto scripts = c.get<std::int32_t>();
    for (std::int32_t i = 0; i < scripts; ++i) {
        c.get<std::int32_t>();
        c.align4();
        c.get<std::int64_t>();
    }
    const auto external_count = c.get<std::int32_t>();
    for (std::int32_t i = 0; i < external_count; ++i) {
        c.cstr();
        c.skip(16);
        c.get<std::int32_t>();
        externals_.push_back(c.cstr());
    }
    sorted_.resize(objects_.size());
    for (std::size_t i = 0; i < sorted_.size(); ++i) sorted_[i] = i;
    std::sort(sorted_.begin(), sorted_.end(), [&](std::size_t a, std::size_t b) { return objects_[a].path_id < objects_[b].path_id; });
}

const ObjectInfo* SerializedFile::find(std::int64_t path_id) const {
    const auto it = std::lower_bound(sorted_.begin(), sorted_.end(), path_id, [&](std::size_t i, std::int64_t v) { return objects_[i].path_id < v; });
    return it != sorted_.end() && objects_[*it].path_id == path_id ? &objects_[*it] : nullptr;
}

std::vector<std::uint8_t> SerializedFile::raw(const ObjectInfo& o) const { return bundle_.read(base_ + data_offset_ + o.offset, o.size); }

std::string SerializedFile::object_name(const ObjectInfo& o) const {
    const auto* tree = type_tree(o);
    if (!tree || tree->children.empty() || tree->children.front().name != "m_Name" || o.size < 4) return {};
    const auto head = bundle_.read(base_ + data_offset_ + o.offset, 4);
    std::int32_t len = 0;
    std::memcpy(&len, head.data(), 4);
    if (len <= 0 || static_cast<std::uint32_t>(len) > o.size - 4 || len > 1024) return {};
    const auto text = bundle_.read(base_ + data_offset_ + o.offset + 4, static_cast<std::size_t>(len));
    return std::string(text.begin(), text.end());
}

const TypeNode* SerializedFile::type_tree(const ObjectInfo& o) const {
    const auto& t = types_[static_cast<std::size_t>(o.type_index)];
    return t.has_tree ? &t.root : nullptr;
}

Value SerializedFile::read(const ObjectInfo& o) const {
    const auto* tree = type_tree(o);
    if (!tree) fail(name_ + ": object " + std::to_string(o.path_id) + " has no type tree");
    const auto bytes = raw(o);
    Cursor c{bytes, 0, false};
    return read_node(*tree, c);
}

} // namespace skate3::assets::unity
