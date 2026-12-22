#pragma once
// ==== online ==== Skate 2's own game data, read in place at run time (research/ONLINE.md "Other players' skaters").
// A Skate 2 Rust port player's look names part models and textures of Skate 2's character archives
// (data/content/createacharacter.big, data/content/marquee.big). Those are EA BIG archives with a named table
// (magic BIGF or BIG4), not Skate 3's EB container: +0 magic, +8 u32 BE entry count, +12 u32 BE header size, then per
// entry {u32 BE offset, u32 BE stored size, zero-terminated name with backslashes}; a payload is RefPack when its first
// two bytes say so, else stored (Rust crates/skate2-formats/src/big.rs, mount.rs is_refpack). The hashed .bh sidecar
// beside some archives lists the same entries and is not needed.
// Nothing is converted or copied: an entry is read from the user's Skate 2 data when a look asks for it.
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace skate3::assets {

class Skate2Big {
public:
    // Reads the name table only. Throws std::runtime_error("Skate 2 BIG: ...").
    explicit Skate2Big(const std::filesystem::path&);
    const std::filesystem::path& path() const { return path_; }
    std::size_t size() const { return entries_.size(); }
    // '/' and '\\' are the same, case does not matter.
    bool contains(std::string_view path) const;
    // The entry's bytes, RefPack decoded. nullopt when the archive has no such entry; throws when it cannot be read.
    // Thread-safe (a file handle per call).
    std::optional<std::vector<std::uint8_t>> read(std::string_view path) const;
    // Every entry path in the archive, in name-table order. Paths use '\\' as the game spells them.
    std::vector<std::string> entries() const;
    // Entry paths whose lowercased form starts with `prefix` ('/' and '\\' are the same). Empty prefix lists all.
    std::vector<std::string> entries_with_prefix(std::string_view prefix) const;

private:
    struct Entry { std::uint64_t offset = 0; std::uint32_t size = 0; };
    static std::string key(std::string_view path);
    std::filesystem::path path_;
    std::uint64_t file_size_ = 0;
    std::unordered_map<std::string, Entry> entries_;
};

// The character archives of a Skate 2 data folder (the one that holds content/ and db/): opened on first use, kept.
class Skate2Characters {
public:
    // `data`: <Skate 2 data>/data. nullptr when it has neither character archive.
    static std::shared_ptr<const Skate2Characters> open(const std::filesystem::path& data);
    // A file of the category's archive ("createacharacter" or "marquee"); the path as the game spells it.
    std::optional<std::vector<std::uint8_t>> read(std::string_view category, std::string_view path) const;
    bool has(std::string_view category) const;
    // The category's archive itself, for listing entries. nullptr when the category has no archive.
    const Skate2Big* big(std::string_view category) const;
    std::string describe() const;
    // Skate 2's Create-A-Skater body zones: per zone the keyword the names of its mesh morph targets start with (empty: no
    // such zone, or the table could not be read). From data/db/db.big's skater vault, the class the game's CASMorph reads
    // (0x7F47CA62F4100F41: the layout's int at +4 is the zone, its text at +0 the keyword; Rust
    // crates/skate2-core/src/rendering/character_morph.rs CharacterMorph::load).
    const std::array<std::string, 21>& morph_zones() const { return zones_; }

private:
    std::unique_ptr<Skate2Big> cas_, marquee_;
    std::array<std::string, 21> zones_;
    std::string zones_note_;
};

class AttribDatabase;
// ==== skate 2 world ==== Skate 2's skater vault (data/db/db.big: data/db/skater.vlt + .bin, every class and its collections),
// read once per data folder and kept. Throws when db.big does not hold it.
std::shared_ptr<const AttribDatabase> skate2_vault(const std::filesystem::path& data);

} // namespace skate3::assets
