#include "skate3/assets/skate2_data.hpp"

#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <mutex>
#include <optional>
#include <stdexcept>

namespace skate3::assets {
namespace {

std::uint32_t be32(const std::uint8_t* p) {
    return (std::uint32_t{p[0]} << 24) | (std::uint32_t{p[1]} << 16) | (std::uint32_t{p[2]} << 8) | p[3];
}

} // namespace

std::string Skate2Big::key(std::string_view path) {
    std::string out(path);
    for (auto& c : out) c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

Skate2Big::Skate2Big(const std::filesystem::path& path) : path_(path) {
    skate3::io::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Skate 2 BIG: cannot open " + path.string());
    in.seekg(0, std::ios::end);
    file_size_ = static_cast<std::uint64_t>(in.tellg());
    in.seekg(0);
    std::uint8_t head[16];
    if (!in.read(reinterpret_cast<char*>(head), 16)) throw std::runtime_error("Skate 2 BIG: no header in " + path.string());
    if (std::memcmp(head, "BIGF", 4) != 0 && std::memcmp(head, "BIG4", 4) != 0) throw std::runtime_error("Skate 2 BIG: not a BIGF / BIG4 archive: " + path.string());
    const std::uint32_t count = be32(head + 8), header_size = be32(head + 12);
    if (header_size < 16 || header_size > file_size_ || header_size > (256u << 20)) throw std::runtime_error("Skate 2 BIG: header size " + std::to_string(header_size));
    std::vector<std::uint8_t> table(header_size - 16);
    if (!table.empty() && !in.read(reinterpret_cast<char*>(table.data()), static_cast<std::streamsize>(table.size())))
        throw std::runtime_error("Skate 2 BIG: name table cut short in " + path.string());
    entries_.reserve(count);
    std::size_t at = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (at + 9 > table.size()) throw std::runtime_error("Skate 2 BIG: entry " + std::to_string(i) + " outside the name table");
        const std::uint32_t offset = be32(table.data() + at), size = be32(table.data() + at + 4);
        at += 8;
        std::size_t end = at;
        while (end < table.size() && table[end]) ++end;
        if (end >= table.size()) throw std::runtime_error("Skate 2 BIG: an entry name without its end");
        const std::string_view name(reinterpret_cast<const char*>(table.data() + at), end - at);
        at = end + 1;
        if (std::uint64_t{offset} + size > file_size_) throw std::runtime_error("Skate 2 BIG: entry " + std::string(name) + " outside the file");
        entries_.emplace(key(name), Entry{offset, size}); // the first of two equal names wins, as the game's lookup
    }
}

bool Skate2Big::contains(std::string_view path) const { return entries_.contains(key(path)); }

std::vector<std::string> Skate2Big::entries() const {
    std::vector<std::string> out;
    out.reserve(entries_.size());
    for (const auto& [k, _] : entries_) out.push_back(k);
    return out;
}

std::vector<std::string> Skate2Big::entries_with_prefix(std::string_view prefix) const {
    const std::string p = key(prefix);
    std::vector<std::string> out;
    for (const auto& [k, _] : entries_)
        if (k.compare(0, p.size(), p) == 0) out.push_back(k);
    return out;
}

std::optional<std::vector<std::uint8_t>> Skate2Big::read(std::string_view path) const {
    const auto found = entries_.find(key(path));
    if (found == entries_.end()) return std::nullopt;
    skate3::io::ifstream in(path_, std::ios::binary);
    std::vector<std::uint8_t> data(found->second.size);
    in.seekg(static_cast<std::streamoff>(found->second.offset));
    if (!data.empty() && !in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size())))
        throw std::runtime_error("Skate 2 BIG: cannot read " + std::string(path) + " from " + path_.string());
    // RefPack: the first two bytes as a big-endian word v with (v & 0x3EFF) == 0x10FB
    if (data.size() >= 2 && (((std::uint32_t{data[0]} << 8) | data[1]) & 0x3EFFu) == 0x10FBu) return refpack_decompress(data);
    return data;
}

std::shared_ptr<const Skate2Characters> Skate2Characters::open(const std::filesystem::path& data) {
    auto out = std::make_shared<Skate2Characters>();
    std::error_code ec;
    const auto take = [&](const char* name) -> std::unique_ptr<Skate2Big> {
        const auto path = data / "content" / name;
        if (!skate3::io::is_regular_file(path, ec)) return nullptr;
        return std::make_unique<Skate2Big>(path);
    };
    out->cas_ = take("createacharacter.big");
    out->marquee_ = take("marquee.big");
    if (!out->cas_ && !out->marquee_) return nullptr;
    try { // the body zones' keywords (a created skater's shape): optional, a look without them keeps the neutral body
        const Skate2Big db(data / "db" / "db.big");
        const auto vlt = db.read("data/db/skater.vlt"), bin = db.read("data/db/skater.bin");
        if (!vlt || !bin) throw std::runtime_error("no data/db/skater.vlt + .bin in db.big");
        const auto vault = AttribDatabase::load(*vlt, *bin, *vlt, *bin);
        std::size_t found = 0;
        for (const auto& c : vault.collections()) {
            if (c.class_key != 0x7F47CA62F4100F41ull) continue;
            std::optional<std::int32_t> zone;
            std::string keyword;
            for (const auto& v : c.values) {
                if (!v.def || v.source != AttribValueSource::Layout) continue;
                if (v.def->offset == 4 && v.raw.size() >= 4) zone = v.as_int32();
                if (v.def->offset == 0 && v.is_text()) keyword = v.text();
            }
            if (zone && *zone >= 0 && *zone < 21 && !keyword.empty()) { out->zones_[static_cast<std::size_t>(*zone)] = keyword; ++found; }
        }
        out->zones_note_ = std::to_string(found) + " body zones";
    } catch (const std::exception& e) { out->zones_note_ = std::string("no body zones (") + e.what() + ")"; }
    return out;
}

std::shared_ptr<const AttribDatabase> skate2_vault(const std::filesystem::path& data) {
    static std::mutex mutex;
    static std::filesystem::path kept_path;
    static std::shared_ptr<const AttribDatabase> kept;
    std::lock_guard lock(mutex);
    if (kept && kept_path == data) return kept;
    const Skate2Big db(data / "db" / "db.big");
    const auto vlt = db.read("data/db/skater.vlt"), bin = db.read("data/db/skater.bin");
    if (!vlt || !bin) throw std::runtime_error("no data/db/skater.vlt + .bin in " + (data / "db" / "db.big").string());
    // AttribDatabase keeps spans into the bytes it was given: keep them alive with it
    struct Owned { std::vector<std::uint8_t> vlt, bin; std::optional<AttribDatabase> db; };
    auto owned = std::make_shared<Owned>();
    owned->vlt = std::move(*vlt);
    owned->bin = std::move(*bin);
    owned->db.emplace(AttribDatabase::load(owned->vlt, owned->bin, owned->vlt, owned->bin));
    kept = std::shared_ptr<const AttribDatabase>(owned, &*owned->db);
    kept_path = data;
    return kept;
}

bool Skate2Characters::has(std::string_view category) const {
    return category == "createacharacter" ? static_cast<bool>(cas_) : category == "marquee" ? static_cast<bool>(marquee_) : false;
}

const Skate2Big* Skate2Characters::big(std::string_view category) const {
    return category == "createacharacter" ? cas_.get() : category == "marquee" ? marquee_.get() : nullptr;
}

std::optional<std::vector<std::uint8_t>> Skate2Characters::read(std::string_view category, std::string_view path) const {
    const Skate2Big* big = category == "createacharacter" ? cas_.get() : category == "marquee" ? marquee_.get() : nullptr;
    return big ? big->read(path) : std::nullopt;
}

std::string Skate2Characters::describe() const {
    std::string out;
    for (const auto* big : {cas_.get(), marquee_.get()})
        if (big) out += (out.empty() ? "" : ", ") + big->path().filename().string() + " (" + std::to_string(big->size()) + " entries)";
    out += ", " + zones_note_;
    return out;
}

} // namespace skate3::assets
