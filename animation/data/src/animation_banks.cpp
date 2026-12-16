#include "skate3/anim/animation_banks.hpp"
#include "skate3/anim/sha256.hpp"
#include <stdexcept>

// Port of skate-data animation_banks.rs.
namespace skate3::anim {
namespace {
std::vector<std::filesystem::path>& extra_banks() {
    static std::vector<std::filesystem::path> paths;
    return paths;
}
} // namespace

void AnimationBanks::set_extra_banks(std::vector<std::filesystem::path> paths) { extra_banks() = std::move(paths); }

AnimationBanks AnimationBanks::load(const std::filesystem::path& asset_root) {
    AnimationBanks result;
    for (const char* name : {"OnBoard", "OffBoard"}) {
        const auto path = asset_root / "private" / "stock" / "data" / "anim" / (std::string(name) + ".abin");
        std::shared_ptr<abin::Bank> bank;
        try {
            bank = std::make_shared<abin::Bank>(abin::Bank::load(path));
        } catch (const abin::Error& e) {
            throw std::runtime_error(std::string(name) + ": " + e.what());
        }
        bank->validate_positional_parts();
        result.identities.push_back(sha256_hex(bank->bytes()));
        result.banks.push_back(std::move(bank));
    }
    const abin::Hierarchy* first = result.banks[0]->hierarchy();
    if (!first) throw std::runtime_error("OnBoard has no animation hierarchy");
    const abin::Hierarchy* second = result.banks[1]->hierarchy();
    if (!second) throw std::runtime_error("OffBoard has no animation hierarchy");
    if (!first->compatible_with(*second)) throw std::runtime_error("Skater animation bank hierarchies differ");
    for (const auto& path : extra_banks()) { // ==== trick packs ====
        std::shared_ptr<abin::Bank> bank;
        try {
            bank = std::make_shared<abin::Bank>(abin::Bank::load(path));
            bank->validate_positional_parts();
        } catch (const abin::Error& e) {
            throw std::runtime_error(path.filename().string() + ": " + e.what());
        }
        if (!bank->hierarchy() || !first->compatible_with(*bank->hierarchy()))
            throw std::runtime_error(path.filename().string() + ": its hierarchy differs from OnBoard's");
        result.identities.push_back(sha256_hex(bank->bytes()));
        result.banks.push_back(std::move(bank));
    }
    return result;
}

AnimationMetadata AnimationBanks::metadata() const {
    AnimationMetadata result = AnimationMetadata::from_bank(*banks[0], "OnBoard.abin", identities[0]);
    result.merge(AnimationMetadata::from_bank(*banks[1], "OffBoard.abin", identities[1]));
    for (std::size_t i = 2; i < banks.size(); ++i) // ==== trick packs ====
        result.merge(AnimationMetadata::from_bank(*banks[i], "TrickPack" + std::to_string(i - 2) + ".abin", identities[i]));
    return result;
}

} // namespace skate3::anim
