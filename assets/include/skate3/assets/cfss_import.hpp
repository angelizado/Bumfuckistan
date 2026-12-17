// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== CFSS Importer ==== HOST (user, 2026-12-14: "launcher mod this time, have a new tab call it cfss importer it needs to be able to
// read cfss files, its a old format i made for rpcs3 ages ago, make it so it reads all the textures in this, make them into custom
// cosmetics, and then make swap skater that is the skater in the save file with the same name as the cfss file"; "always do player 1").
//
// A .cfss is a zip (the launcher unpacks it, launcher/backend/cfss.py) of:
//   config.json                     {"title", "date", "desc"}
//   skater.png                      a picture of the skater (the pack's thumb.png)
//   ALIAS_SKATER/SKATER.P           the PS3 profile save the skater is in (player 1: CAC slot 0)
//   CHARACTER_TEXTURES/0x<id>.psg   PS3 RW4 textures standing in for Create-A-Skater texture <id> (DXT1/3/5, linear A8R8G8B8)
// Each texture becomes a custom cosmetics item (custom_cosmetics.hpp) on the item it is the diffuse map of: the one the skater wears,
// else the first the game lists. The skater becomes a Swap Skater setup (skater_setups.hpp) named `name`, wearing those items.
#include "skate3/assets/cas_parts.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace skate3::assets {

struct CfssImport {
    std::string pack_id, setup_id, setup_name;
    std::size_t textures = 0, worn = 0; // worn: the setup's parts switched to pack items
    std::vector<std::string> items;    // "<item name> (0x<model>:0x<retail variant>)"
    std::vector<std::string> skipped;  // a texture that went on no item, and why
    std::string summary() const;
};

// `folder`: the unpacked .cfss. The pack is written to `pack_out` (emptied first: info.json, thumb.png, mod/), the setup to
// `setups_dir` (a setup of the same name is replaced). Throws std::runtime_error saying what is missing.
CfssImport import_cfss(const CasDb& db, const std::filesystem::path& folder, std::string name, const std::filesystem::path& pack_out,
                       const std::filesystem::path& setups_dir);

} // namespace skate3::assets
