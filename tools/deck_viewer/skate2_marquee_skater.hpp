#pragma once
// ==== Free Play characters ==== Skate 2's marquee skaters in Skate 3's free play selection, built from Skate 2's own
// marquee.big .recipe files (binary v7 format, the same recipe_components() parses for online play) at run time.
// The built skater is cached to private/cas/skate2_marquee/<recipe>.s3skater like a Skate 3 marquee pro is.
// Skeletons are compatible (127 shared bones, bit-identical RIG_TPOSE bind poses; research/ONLINE.md:740).
#include "skate2_skater.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/assets/skater_model.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/online/remote_look.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace skate3::viewer::host {

// Every skater recipe name in Skate 2's marquee.big (data\content\recipe\marquee\<name>.recipe).
// Props (z_*) are skipped. Empty when Skate 2 data is not found or marquee.big is unreadable.
inline std::vector<std::string> skate2_marquee_recipes() {
    const auto data_path = assets::find_skate2_data();
    if (!data_path) return {};
    try {
        const auto chars = assets::Skate2Characters::open(*data_path);
        if (!chars) return {};
        const assets::Skate2Big* marquee = chars->big("marquee");
        if (!marquee) return {};
        static const std::string prefix = "data\\content\\recipe\\marquee\\";
        std::vector<std::string> out;
        for (const auto& entry : marquee->entries_with_prefix(prefix)) {
            if (entry.size() <= prefix.size() + 7) continue;
            if (entry.compare(entry.size() - 7, 7, ".recipe") != 0) continue;
            std::string name = entry.substr(prefix.size(), entry.size() - prefix.size() - 7);
            if (name.empty() || name.starts_with("z_")) continue; // props, not skaters
            if (name.ends_with("_prop") || name == "cuz_can") continue; // prop variants
            out.push_back(std::move(name));
        }
        std::sort(out.begin(), out.end());
        return out;
    } catch (const std::exception&) {
        return {};
    }
}

// Whether a Skate 2 marquee recipe exists and can be listed.
inline bool skate2_marquee_recipe_available(const std::string& recipe) {
    const auto data_path = assets::find_skate2_data();
    if (!data_path) return false;
    try {
        const auto chars = assets::Skate2Characters::open(*data_path);
        if (!chars) return false;
        const assets::Skate2Big* marquee = chars->big("marquee");
        if (!marquee) return false;
        return marquee->contains("data\\content\\recipe\\marquee\\" + recipe + ".recipe");
    } catch (const std::exception&) {
        return false;
    }
}

// Builds a Skate 2 marquee skater from his .recipe file. The v7 binary recipe parses with the same
// recipe_components() the online path uses; marquee skaters carry no customizations, morphs or colours.
// Returns nullopt when the recipe cannot be read or parsed.
inline std::optional<Skate2Skater> build_skate2_marquee_skater(
    const std::string& recipe,
    const assets::Skate2Characters& data,
    const assets::CasBankContext& banks) {

    const assets::Skate2Big* marquee = data.big("marquee");
    if (!marquee) return std::nullopt;

    const auto bytes = marquee->read("data\\content\\recipe\\marquee\\" + recipe + ".recipe");
    if (!bytes) return std::nullopt;

    skate3::online::Skate2Look look;
    look.category = "marquee";
    try {
        look.components = skate3::online::recipe_components(*bytes, &look.schema);
    } catch (const std::exception& e) {
        std::cout << "SKATE2_MARQUEE " << recipe << " recipe parse failed: " << e.what() << '\n';
        return std::nullopt;
    }
    look.customized = false;
    look.male = true;

    return build_skate2_skater(look, data, banks);
}

// Cached build: saves to <dir>/<recipe>.s3skater with a .key sidecar (the Skate 2 ISO path + marquee.big
// size/mtime), the same pattern marquee_skater_cached() uses for Skate 3 pros. Returns the model path.
inline std::optional<std::filesystem::path> skate2_marquee_skater_cached(
    const std::string& recipe,
    const std::function<const assets::CasBankContext*()>& banks,
    const std::filesystem::path& dir = "private/cas/skate2_marquee") {

    const auto data_path = assets::find_skate2_data();
    if (!data_path) { std::cout << "SKATE2_MARQUEE no Skate 2 data: " << recipe << " is not built\n"; return std::nullopt; }

    std::error_code ec;
    const auto model = dir / (recipe + ".s3skater");
    const auto base = (dir / recipe).string();

    std::ostringstream key;
    key << "skate2_marquee_skater 1\n" << data_path->string() << '\n';
    try {
        const auto chars = assets::Skate2Characters::open(*data_path);
        if (chars) {
            if (const assets::Skate2Big* marquee = chars->big("marquee")) {
                key << marquee->path().string() << '\n'
                    << skate3::io::file_size(marquee->path(), ec) << '\n'
                    << skate3::io::last_write_time(marquee->path(), ec).time_since_epoch().count() << '\n';
            }
        }
    } catch (...) {}

    {
        skate3::io::ifstream in(base + ".key", std::ios::binary);
        std::stringstream had;
        had << in.rdbuf();
        if (in && had.str() == key.str() && skate3::io::exists(model, ec) &&
            skate3::io::exists(base + ".native.s3matx", ec) &&
            skate3::io::exists(base + ".materials.s3matx", ec))
            return model;
    }

    try {
        const auto began = std::chrono::steady_clock::now();
        const auto chars = assets::Skate2Characters::open(*data_path);
        if (!chars) throw std::runtime_error("no Skate 2 character archives");
        const assets::CasBankContext* context = banks();
        if (!context) throw std::runtime_error("no native bank inputs (db.big + shaders_final.big)");

        const auto built = build_skate2_marquee_skater(recipe, *chars, *context);
        if (!built) throw std::runtime_error("recipe not readable or parseable");

        skate3::io::create_directories(dir, ec);
        assets::save_skater_model(built->model, model);
        assets::save_material_maps(built->maps, base + ".native.s3matx");
        assets::save_material_maps({}, base + ".materials.s3matx");
        skate3::io::ofstream(base + ".key", std::ios::binary) << key.str();

        std::cout << "SKATE2_MARQUEE " << recipe << " built: " << built->parts << " parts, "
                  << built->model.skin->joint_names.size() << " joints, " << built->banks << " native banks in "
                  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms";
        for (const auto& n : built->notes) std::cout << " | " << n;
        std::cout << '\n';
        return model;
    } catch (const std::exception& e) {
        std::cout << "SKATE2_MARQUEE " << recipe << " not built: " << e.what() << '\n';
        return std::nullopt;
    }
}

// Display name: "tony_hawk" -> "Tony Hawk", "security_03" -> "Security Guard", "ai_skater_01" -> "AI Skater 01"
inline std::string skate2_display_name(const std::string& recipe) {
    if (recipe == "security_03") return "Security Guard";
    if (recipe.starts_with("ai_skater_")) return "AI Skater " + recipe.substr(10);
    std::string out = recipe;
    bool cap = true;
    for (char& c : out) {
        if (c == '_') { c = ' '; cap = true; }
        else if (cap) { c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); cap = false; }
    }
    return out;
}

} // namespace skate3::viewer::host
