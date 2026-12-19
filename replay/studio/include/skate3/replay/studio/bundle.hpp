// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== A replay project (.s3replay; user, 2026-11-30: "a recording project that packs the demo in and the project
// along with the cool shi"): one file with the ride (its demo clip: the run's inputs to re-run it, with its recorded frames), the
// Advanced Editor's edit and the FX pack files the edit uses, so it opens anywhere and renders through the demo renderer. HOST.
//
//   S3REPLAY 1
//   manifest <bytes>          then the bytes (JSON: "format", "name", "map", "edit", "packs", "thumb": a JPEG in hex), a newline
//   file <name> <bytes>       then the bytes, a newline (names: "clip.s3demo", "fx/<pack>/<file>", "thumb.png")
//   end
#pragma once

#include "skate3/replay/studio/json.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace skate3::replay::studio {

constexpr const char* kProjectSuffix = ".s3replay";

struct Bundle {
    json::Value manifest;
    std::vector<std::pair<std::string, std::vector<std::uint8_t>>> files;
    const std::vector<std::uint8_t>* file(std::string_view name) const {
        for (const auto& [n, bytes] : files) if (n == name) return &bytes;
        return nullptr;
    }
};

// Written to <file>.part and renamed (a project appears whole or not at all). Throws std::runtime_error with the reason.
void write_bundle(const std::filesystem::path&, const Bundle&);
// Throws std::runtime_error ("not a replay project", "cut short", ...).
Bundle read_bundle(const std::filesystem::path&);
// Only the manifest (the start of the file: skate.Reel lists projects without reading their rides). Throws as read_bundle.
json::Value read_bundle_manifest(const std::filesystem::path&);
Bundle bundle_from_bytes(const std::vector<std::uint8_t>&);
std::vector<std::uint8_t> bundle_bytes(const Bundle&);
// A file name a bundle may hold: relative, '/' separated, no "..", no drive (checked on read too).
bool safe_bundle_name(std::string_view);

} // namespace skate3::replay::studio
