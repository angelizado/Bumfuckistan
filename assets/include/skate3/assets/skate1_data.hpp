#pragma once
// ==== Free Play characters ==== Skate 1's own game data, read in place at run time (research/CREATE_A_SKATER.md "Items from
// Skate 2 and Skate 1"). Skate 1's character archives (data/content/createacharacter.big, data/content/marquee.big) are EA BIG
// archives in the same EB BIG v3 container as Skate 3's (assets/big_archive.hpp BigArchive), not Skate 2's BIGF/BIG4. This header
// wraps BigArchive with the same interface Skate2Big exposes (assets/skate2_data.hpp) so the marquee-skater build path can serve
// both games. Nothing is converted or copied: an entry is read from the user's Skate 1 data when a look asks for it.
#include "skate3/assets/big_archive.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

// Wraps BigArchive (Skate 1's EB BIG v3 container) with the Skate2Big interface: '\\' and '/' are the same, case does not matter.
class Skate1Big {
public:
    // Reads the name table only. Throws std::runtime_error("BIG: ...").
    explicit Skate1Big(const std::filesystem::path&);
    const std::filesystem::path& path() const { return big_.path(); }
    std::size_t size() const { return big_.entries().size(); }
    bool contains(std::string_view path) const;
    // The entry's bytes, RefPack decoded. nullopt when the archive has no such entry; throws when it cannot be read.
    std::optional<std::vector<std::uint8_t>> read(std::string_view path) const;
    // Every entry path, in index order. Paths use '/' as BigArchive stores them.
    std::vector<std::string> entries() const;
    // Entry paths whose lowercased form starts with `prefix` ('/' and '\\' are the same). Empty prefix lists all.
    std::vector<std::string> entries_with_prefix(std::string_view prefix) const;

private:
    BigArchive big_;
};

// The character archives of a Skate 1 data folder (the one that holds content/): opened on first use, kept.
class Skate1Characters {
public:
    // `data`: <Skate 1 data>/data. nullptr when it has neither character archive.
    static std::shared_ptr<const Skate1Characters> open(const std::filesystem::path& data);
    // A file of the category's archive ("createacharacter" or "marquee"); the path as the game spells it.
    std::optional<std::vector<std::uint8_t>> read(std::string_view category, std::string_view path) const;
    bool has(std::string_view category) const;
    // The category's archive itself, for listing entries. nullptr when the category has no archive.
    const Skate1Big* big(std::string_view category) const;
    std::string describe() const;

private:
    std::unique_ptr<Skate1Big> cas_, marquee_;
};

} // namespace skate3::assets
