// ==== demo files v2 ==== demo_file.hpp: the ticks' binary form and its packing (research/DEMO_FILES.md "Version 2").
#include "skate3/replay/demo_file.hpp"

#include <cstring>
#include <iterator>
#include <stdexcept>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <compressapi.h>

namespace skate3::replay::demo {
namespace {

SealKey& seal_key_slot() {
    static SealKey key{};
    return key;
}

// ==== seals ==== HMAC-SHA256 (Windows' BCrypt, as map_pack.cpp) of `data` with the seal key, as 64 lowercase hex digits.
std::string seal_of(std::string_view data) {
    BCRYPT_ALG_HANDLE alg{};
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
        throw std::runtime_error("demo file: Windows' cryptography is not available");
    std::array<std::uint8_t, 32> mac{};
    auto& key = seal_key_slot();
    const NTSTATUS status = BCryptHash(alg, key.data(), static_cast<ULONG>(key.size()), reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())),
                                       static_cast<ULONG>(data.size()), mac.data(), static_cast<ULONG>(mac.size()));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!BCRYPT_SUCCESS(status)) throw std::runtime_error("demo file: the seal could not be computed");
    static constexpr char digits[] = "0123456789abcdef";
    std::string hex;
    for (const auto b : mac) { hex += digits[b >> 4]; hex += digits[b & 15]; }
    return hex;
}

void put(std::vector<std::uint8_t>& out, const void* data, std::size_t size) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    out.insert(out.end(), p, p + size);
}
template <class T> void put(std::vector<std::uint8_t>& out, T value) { put(out, &value, sizeof value); }

struct Reader {
    std::span<const std::uint8_t> in;
    std::size_t at = 0;
    template <class T> T get() {
        if (at + sizeof(T) > in.size()) throw std::runtime_error("demo file: the ticks are cut short");
        T v;
        std::memcpy(&v, in.data() + at, sizeof v);
        at += sizeof v;
        return v;
    }
};

// One tick: a flags byte, then only what it says (little-endian, as the PC writes it).
enum : std::uint8_t {
    kButtons = 0x01,  // u16
    kTriggers = 0x02, // u8 left, u8 right
    kLeft = 0x04,     // i16 x, i16 y
    kRight = 0x08,    // i16 x, i16 y
    kControls = 0x10, // push, steer, brake (float bits)
    kCamera = 0x20,   // nine float bits: the basis the tick read (absent: the tick did not read one)
    kHash = 0x40,     // u64: the checksum after the tick (absent: not checked here)
    kSubtype = 0x80,  // the subtype-7 bit's value
};

} // namespace

std::vector<std::uint8_t> encode_rows(std::span<const Row> rows, const std::optional<std::pair<std::uint64_t, std::uint64_t>>& clip, std::uint64_t checks_every) {
    std::vector<std::uint8_t> out;
    out.reserve(rows.size() * 6);
    Row prev;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Row& r = rows[i];
        const bool first = i == 0;
        const bool in_clip = !clip || (i >= clip->first && i < clip->second);
        const bool hash = r.checked && (in_clip || (checks_every && (i + 1) % checks_every == 0) || i + 1 == rows.size());
        std::uint8_t f = 0;
        if (first || r.buttons != prev.buttons) f |= kButtons;
        if (first || r.left_trigger != prev.left_trigger || r.right_trigger != prev.right_trigger) f |= kTriggers;
        if (first || r.left_x != prev.left_x || r.left_y != prev.left_y) f |= kLeft;
        if (first || r.right_x != prev.right_x || r.right_y != prev.right_y) f |= kRight;
        if (first || bits(r.push) != bits(prev.push) || bits(r.steer) != bits(prev.steer) || bits(r.brake) != bits(prev.brake)) f |= kControls;
        if (r.camera) f |= kCamera;
        if (hash) f |= kHash;
        if (r.subtype_7) f |= kSubtype;
        put(out, f);
        if (f & kButtons) put(out, r.buttons);
        if (f & kTriggers) { put(out, r.left_trigger); put(out, r.right_trigger); }
        if (f & kLeft) { put(out, r.left_x); put(out, r.left_y); }
        if (f & kRight) { put(out, r.right_x); put(out, r.right_y); }
        if (f & kControls) { put(out, bits(r.push)); put(out, bits(r.steer)); put(out, bits(r.brake)); }
        if (f & kCamera) for (const auto& axis : *r.camera) for (const float v : axis) put(out, bits(v));
        if (f & kHash) put(out, r.hash);
        prev = r;
    }
    return out;
}

std::vector<Row> decode_rows(std::span<const std::uint8_t> raw) {
    std::vector<Row> rows;
    Reader in{raw};
    Row prev;
    while (in.at < raw.size()) {
        Row r = prev;
        r.camera.reset();
        r.hash = 0;
        const auto f = in.get<std::uint8_t>();
        if (f & kButtons) r.buttons = in.get<std::uint16_t>();
        if (f & kTriggers) { r.left_trigger = in.get<std::uint8_t>(); r.right_trigger = in.get<std::uint8_t>(); }
        if (f & kLeft) { r.left_x = in.get<std::int16_t>(); r.left_y = in.get<std::int16_t>(); }
        if (f & kRight) { r.right_x = in.get<std::int16_t>(); r.right_y = in.get<std::int16_t>(); }
        if (f & kControls) { r.push = from_bits(in.get<std::uint32_t>()); r.steer = from_bits(in.get<std::uint32_t>()); r.brake = from_bits(in.get<std::uint32_t>()); }
        if (f & kCamera) {
            Basis b{};
            for (auto& axis : b) for (float& v : axis) v = from_bits(in.get<std::uint32_t>());
            r.camera = b;
        }
        r.checked = (f & kHash) != 0;
        if (r.checked) r.hash = in.get<std::uint64_t>();
        r.subtype_7 = (f & kSubtype) != 0;
        rows.push_back(r);
        prev = r;
    }
    return rows;
}

std::vector<std::uint8_t> pack(std::span<const std::uint8_t> raw) {
    COMPRESSOR_HANDLE h{};
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) throw std::runtime_error("demo file: no LZMS compressor (error " + std::to_string(GetLastError()) + ")");
    SIZE_T need = 0;
    Compress(h, raw.data(), raw.size(), nullptr, 0, &need);
    std::vector<std::uint8_t> out(need ? need : raw.size() + 1024);
    SIZE_T got = 0;
    const BOOL ok = Compress(h, raw.data(), raw.size(), out.data(), out.size(), &got);
    const DWORD error = GetLastError();
    CloseCompressor(h);
    if (!ok) throw std::runtime_error("demo file: the ticks could not be packed (error " + std::to_string(error) + ")");
    out.resize(got);
    return out;
}

std::vector<std::uint8_t> unpack(std::span<const std::uint8_t> packed, std::size_t raw_size) {
    std::vector<std::uint8_t> out(raw_size);
    if (!raw_size) return out;
    DECOMPRESSOR_HANDLE h{};
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) throw std::runtime_error("demo file: no LZMS decompressor");
    SIZE_T got = 0;
    const BOOL ok = Decompress(h, packed.data(), packed.size(), out.data(), out.size(), &got);
    CloseDecompressor(h);
    if (!ok || got != raw_size) throw std::runtime_error("demo file: the ticks are damaged (they do not unpack)");
    return out;
}

bool save(const std::filesystem::path& path, const Header& header, std::span<const Row> rows, std::span<const Teleport> teleports,
          std::span<const Note> notes, std::span<const std::uint8_t> track, std::string* error, bool seal) {
    try {
        const auto raw = encode_rows(rows, header.clip, header.checks_every);
        const auto packed = pack(raw);
        std::vector<std::uint8_t> track_packed;
        if (!track.empty()) track_packed = pack(track);
        std::error_code ec;
        if (const auto dir = path.parent_path(); !dir.empty()) skate3::io::create_directories(dir, ec);
        auto part = path;
        part += L".part";
        {
            std::ostringstream out(std::ios::binary); // the whole file first: the seal covers every byte before its line
            out << "S3DEMO " << format_version << '\n';
            write_header_lines(out, header);
            for (const auto& t : teleports) if (t.tick < rows.size()) write_teleport(out, t);
            for (const auto& n : notes) if (n.tick < rows.size()) write_note(out, n);
            out << "data lzms " << raw.size() << ' ' << packed.size() << '\n';
            out.write(reinterpret_cast<const char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
            out << '\n';
            if (!track.empty()) {
                out << "track lzms " << track.size() << ' ' << track_packed.size() << '\n';
                out.write(reinterpret_cast<const char*>(track_packed.data()), static_cast<std::streamsize>(track_packed.size()));
                out << '\n';
            }
            out << "end " << rows.size() << '\n';
            auto bytes = std::move(out).str();
            if (seal && can_seal()) bytes += "seal " + seal_of(bytes) + '\n';
            skate3::io::ofstream file(part, std::ios::binary | std::ios::trunc);
            if (!file || !file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()))) throw std::runtime_error("cannot write " + path.string());
        }
        skate3::io::remove(path, ec);
        skate3::io::rename(part, path, ec); // the finished file appears whole or not at all
        if (ec) throw std::runtime_error("cannot write " + path.string() + ": " + ec.message());
        return true;
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        return false;
    }
}

void set_seal_key(const SealKey& key) { seal_key_slot() = key; }
bool can_seal() { return seal_key_slot() != SealKey{}; }

Seal check_seal(const std::filesystem::path& path) {
    if (!can_seal()) return Seal::no_key;
    skate3::io::ifstream in(path, std::ios::binary);
    if (!in) return Seal::none;
    const std::string bytes{std::istreambuf_iterator<char>(in), {}};
    static constexpr std::string_view tag = "seal ";
    static constexpr std::size_t line = tag.size() + 64 + 1; // "seal <64 hex>\n", the file's last line
    if (bytes.size() < line || bytes.back() != '\n' || bytes.compare(bytes.size() - line, tag.size(), tag) != 0 ||
        (bytes.size() > line && bytes[bytes.size() - line - 1] != '\n'))
        return Seal::none;
    const std::string_view body(bytes.data(), bytes.size() - line);
    return std::string_view(bytes).substr(body.size() + tag.size(), 64) == seal_of(body) ? Seal::valid : Seal::broken;
}

std::string seal_problem(Seal seal) {
    switch (seal) {
    case Seal::valid: return {};
    case Seal::none: return "no seal (saved before seals were added in December 2026, or not by an official build's live run: a custom build, a TAS "
                            "or a scripted run), so it could be suspicious";
    case Seal::broken: return "the seal does not match: the file was changed after it was saved, or another build sealed it";
    case Seal::no_key: return "this build cannot check seals (it was built without the release key), so it could be suspicious";
    }
    return {};
}

} // namespace skate3::replay::demo
