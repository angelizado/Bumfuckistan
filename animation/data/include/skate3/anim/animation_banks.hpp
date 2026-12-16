#pragma once
// Own both stock skater banks once (port of the Rust reference skate-data
// animation_banks.rs). Clip/tree names are disjoint; poses retain their bank
// identity because the banks share several reference-pose names.
#include "skate3/anim/abin.hpp"
#include "skate3/anim/animation_metadata.hpp"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace skate3::anim {

struct AnimationBanks {
    // [0] OnBoard, [1] OffBoard.
    std::vector<std::shared_ptr<const abin::Bank>> banks;
    // Lowercase SHA-256 of each bank file, same order.
    std::vector<std::string> identities;

    // Reads <asset_root>/private/stock/data/anim/{OnBoard,OffBoard}.abin,
    // validates positional parts and requires identical hierarchies.
    static AnimationBanks load(const std::filesystem::path& asset_root);
    // OnBoard metadata merged with OffBoard (name collisions are an error).
    AnimationMetadata metadata() const;
};

} // namespace skate3::anim
