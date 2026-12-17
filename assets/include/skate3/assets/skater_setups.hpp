// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== skater setups ==== HOST (not TU3): saved looks of the player's skater (user, 2026-11-23: "in the edit skater menu before
// you actually enter edit skater have like a swap skater thing so u can save multiple skater setups have it show up in the the
// same menu for free play characters but when you swap it just swaps out that character in your main skater").
//
// A setup is a copy of the profile's Create-A-Skater record for the player (CAC slot 0, save_cac.hpp: parts, colours, morphs,
// graphics, stance, style, posture, gestures, truck and wheel settings, the recipe the game renders) and of the Edit Skaters
// card's portrait (TeamData slot 1, skater_photo.hpp), kept as one file per setup in a folder next to the profile save
// (`Skater Setups` beside SKATER.P). Swapping one in replaces the profile's slot 0 (and the portrait); nothing else of the
// profile changes. research/SKATER_SETUPS.md.
//
// The file (little-endian): "S3SETUP\0", u32 version 1, u32 name length + the name (UTF-8), u32 record length + the record
// (encode_cac_record), u32 portrait present (0 / 1) and when present u32 width, height, format, mips, u32 length + its bytes,
// then (2026-12-03, absent in older files) u32 length + the host text: the rings / necklaces worn beside a slot's first, the tattoos
// worn beside a zone's own one and the shop items' colours, which the profile's record cannot hold (CasSession::saved_host_text).
#include "skate3/assets/save_cac.hpp"
#include "skate3/assets/save_components.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

struct SkaterSetupData {
    std::string name;
    CacRecordData record;
    std::optional<SaveTeamData::Slot> portrait; // the Edit Skaters card photo (TeamData slot 1), when the player had one
    std::string host;                           // the readable record's host lines (see above); empty in files from before
};

std::vector<std::uint8_t> encode_skater_setup(const SkaterSetupData&);
// Throws std::runtime_error("skater setup: ...") for a file that is not one or is cut short.
SkaterSetupData decode_skater_setup(std::span<const std::uint8_t>);
// ==== saved skaters ==== (HOST, the launcher's export) the custom ids a setup's skater wears (custom cosmetic items 0xCE5C, mesh wear
// styles 0xCE5E, full characters 0xCE61): the record's worn parts and the host text's 16-digit hex ids (its part lines: stacked rings,
// necklaces, tattoos). Items only owned (bought, not worn) are left out. Sorted, each once. Throws as decode_skater_setup.
std::vector<std::uint64_t> skater_setup_custom_ids(std::span<const std::uint8_t> file);

struct SkaterSetup {
    std::string id;   // the file's stem: setup_001, setup_002 ... (the order they were saved in)
    std::string name;
};

class SkaterSetups {
public:
    explicit SkaterSetups(std::filesystem::path dir) : dir_(std::move(dir)) {}
    const std::filesystem::path& dir() const { return dir_; }
    // Every readable setup in the folder, oldest first (a file that does not read is left out and named in `problems`).
    std::vector<SkaterSetup> list(std::vector<std::string>* problems = nullptr) const;
    std::optional<SkaterSetupData> load(std::string_view id) const;
    // A new setup (the next free number); empty when it could not be written.
    std::string add(const SkaterSetupData&) const;
    bool write(std::string_view id, const SkaterSetupData&) const; // replaces that setup
    bool remove(std::string_view id) const;
    // "Skater N" with the first N no setup is named yet.
    static std::string next_name(const std::vector<SkaterSetup>&);
    static constexpr std::size_t kMaxName = 16; // as the game's other names (the team / teammate names)
    // The id of a setup whose record is byte for byte this one (encode_cac_record), if any.
    std::optional<std::string> find_record(const CacRecordData&, const std::string& host = {}) const;

private:
    std::filesystem::path file(std::string_view id) const { return dir_ / (std::string(id) + ".s3setup"); }
    std::filesystem::path dir_;
};

} // namespace skate3::assets
