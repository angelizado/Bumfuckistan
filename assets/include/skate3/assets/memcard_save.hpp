// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== saves ==== The EA memcard save file every Skate 3 save lives in (SKATER.P, the same on Xbox 360 and PS3), read and written
// losslessly: research/SAVE_FORMAT.md has the byte layout and the map of every component; typed decoders for the components are
// in skate3/assets/save_components.hpp.
//
// File  = 0x1C-byte "MC02" wrapper + 0x280004-byte payload.
//   wrapper: 'MC02', file size 0x280020, 0, payload size 0x280004, 0, ea_crc(payload), ea_crc(wrapper[0 .. 0x18)).
//   payload: +0 ea_crc(payload[4 ..]), +4 16 bytes (zero), +20 the MEMCARD_ROOT chunk (tag 0x59F2D89B), the rest unused.
// Chunk = 16-byte header {tag, version, length, flags[4]} (big-endian words); flags[0] != 0: a group whose children fill
//   `length` bytes after the header; else a leaf whose `length` counts its header plus a tuple stream. A reader steps
//   16 + align4(length) bytes over either, so a leaf is followed by 16 + alignment bytes of slack.
// Tuple stream = { big-endian width word, width bytes }... ending with a width-0 tuple and one zero byte.
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

inline constexpr std::uint32_t kMemcardRootTag = 0x59F2D89Bu;
inline constexpr std::size_t kMemcardPayloadSize = 0x280004, kMemcardWrapperSize = 0x1C;

// The CRC every level uses (Crc32 82EA9678): CRC-32 polynomial 0x04C11DB7, MSB first, seeded with the complement of the span's
// first word, run over the rest, complemented. The MC02 wrapper words store it as is (research/SAVE_PROFILE_AND_CONTAINER.md 2.1).
std::uint32_t ea_memcard_crc(std::span<const std::uint8_t>);
// payload word 0 (Sk8::GetCRC 8296E898): ea_memcard_crc(payload + 4), with 0 stored as 0xFFFFFFFF.
std::uint32_t ea_memcard_payload_crc(std::span<const std::uint8_t> payload);

struct MemcardChunk {
    std::uint32_t tag{}, version{};
    std::array<std::uint8_t, 4> flags{};             // header bytes 12..15; flags[0] != 0 = group
    std::vector<MemcardChunk> children;              // a group's chunks, in file order
    std::vector<std::vector<std::uint8_t>> tuples;   // a leaf's tuple payloads in order (the terminator is not one of them)
    std::vector<std::uint8_t> tail;                  // a leaf's bytes after the last tuple inside `length` (the terminator)
    std::vector<std::uint8_t> slack;                 // the bytes the reader steps over after `length` (kept as read)
    bool group() const { return flags[0] != 0; }
    MemcardChunk* find(std::uint32_t tag);           // depth first, this chunk included
    const MemcardChunk* find(std::uint32_t tag) const;
};

struct MemcardSave {
    bool wrapped = true;                    // the MC02 wrapper is present (every retail SKATER.P has it)
    std::array<std::uint8_t, kMemcardWrapperSize> wrapper{}; // as read; the encoder rewrites magic, sizes and both CRCs
    std::vector<std::uint8_t> payload;      // the payload image as read: bytes outside the tree are written back unchanged
    MemcardChunk root;                      // MEMCARD_ROOT
    MemcardChunk* find(std::uint32_t tag) { return root.find(tag); }
    const MemcardChunk* find(std::uint32_t tag) const { return root.find(tag); }
};

// A whole SKATER.P (wrapped) or a bare payload. Throws std::runtime_error on a bad size, chunk tree or (check_crc) CRC.
MemcardSave decode_memcard_save(std::span<const std::uint8_t> file, bool check_crc = true);
// The file bytes: the tree laid out again (lengths, slack, terminators), CRCs recomputed. A save decoded and encoded unchanged
// gives back its exact bytes.
std::vector<std::uint8_t> encode_memcard_save(const MemcardSave&);
void write_memcard_save(const std::filesystem::path&, const MemcardSave&); // atomic replace
// Crash-safe replace of `path`: the bytes go to a sibling temp file, are flushed to disk (FlushFileBuffers), and the temp
// file then replaces `path` in one rename, so a crash or power loss leaves either the old file or the new one.
void write_file_atomic(const std::filesystem::path& path, std::span<const std::uint8_t> bytes);
// An empty save: MEMCARD_ROOT (version 0x401... as given) with no components; the payload zero-filled.
MemcardSave make_memcard_save(std::uint32_t root_version);
// One chunk on its own (header, body, slack): the form the component codecs written before MemcardChunk read and write
// (native_unlock_save.hpp, native_challenge_status_save.hpp).
std::vector<std::uint8_t> encode_memcard_chunk(const MemcardChunk&);
MemcardChunk decode_memcard_chunk(std::span<const std::uint8_t>);

// Reading a leaf's tuples in order. Each read checks the tuple's width; values are big-endian as stored.
class TupleReader {
public:
    explicit TupleReader(const MemcardChunk& leaf) : tuples_(&leaf.tuples) {}
    std::size_t remaining() const { return tuples_->size() - at_; }
    std::size_t position() const { return at_; }
    std::span<const std::uint8_t> bytes(std::size_t width);   // exactly `width` bytes
    std::span<const std::uint8_t> any();                      // whatever width comes next
    std::uint8_t u8();
    bool flag() { return u8() != 0; }
    std::uint32_t u32();
    std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
    std::uint64_t u64();
    float f32();
    std::string text(std::size_t width);                      // a fixed-width text field, up to its first zero
private:
    const std::vector<std::vector<std::uint8_t>>* tuples_;
    std::size_t at_ = 0;
};
// Building a leaf's tuples in order (the encoder adds the terminator).
class TupleWriter {
public:
    void bytes(std::span<const std::uint8_t> b) { tuples.emplace_back(b.begin(), b.end()); }
    void u8(std::uint8_t v) { tuples.push_back({v}); }
    void flag(bool v) { u8(v ? 1 : 0); }
    void u32(std::uint32_t v);
    void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
    void u64(std::uint64_t v);
    void f32(float v);
    void text(std::string_view s, std::size_t width);         // zero-padded to `width`
    std::vector<std::vector<std::uint8_t>> tuples;
};

} // namespace skate3::assets
