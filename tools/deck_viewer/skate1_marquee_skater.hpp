#pragma once
// ==== Free Play characters ==== Skate 1's marquee skaters in Skate 3's free play selection, built from Skate 1's own
// marquee.big .recipe files (binary v4 format, parsed by recipe_components()) at run time. Cached to
// private/cas/skate1_marquee/<recipe>.s3skater like the Skate 2 marquee skaters are.
#include "skate1_skater.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/skate1_data.hpp"
#include "skate3/assets/skate1_world.hpp"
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

// Every skater recipe name in Skate 1's marquee.big (data/content/recipe/marquee/<name>.recipe).
// Non-skater recipes (hand, photographer_mike, tutorial_skater, a_hero_skater) are skipped.
// Empty when Skate 1 data is not found or marquee.big is unreadable.
inline std::vector<std::string> skate1_marquee_recipes() {
    const auto data_path = assets::find_skate1_data();
    if (!data_path) return {};
    try {
        const auto chars = assets::Skate1Characters::open(*data_path);
        if (!chars) return {};
        const assets::Skate1Big* marquee = chars->big("marquee");
        if (!marquee) return {};
        static const std::string prefix = "data/content/recipe/marquee/";
        static const char* kSkip[] = {"hand", "photographer_mike", "tutorial_skater", "a_hero_skater"};
        std::vector<std::string> out;
        for (const auto& entry : marquee->entries_with_prefix(prefix)) {
            if (entry.size() <= prefix.size() + 7) continue;
            if (entry.compare(entry.size() - 7, 7, ".recipe") != 0) continue;
            std::string name = entry.substr(prefix.size(), entry.size() - prefix.size() - 7);
            if (name.empty()) continue;
            bool skip = false;
            for (const char* s : kSkip) if (name == s) { skip = true; break; }
            if (skip) continue;
            out.push_back(std::move(name));
        }
        std::sort(out.begin(), out.end());
        return out;
    } catch (const std::exception&) {
        return {};
    }
}

// Whether a Skate 1 marquee recipe exists.
inline bool skate1_marquee_recipe_available(const std::string& recipe) {
    const auto data_path = assets::find_skate1_data();
    if (!data_path) return false;
    try {
        const auto chars = assets::Skate1Characters::open(*data_path);
        if (!chars) return false;
        const assets::Skate1Big* marquee = chars->big("marquee");
        if (!marquee) return false;
        return marquee->contains("data/content/recipe/marquee/" + recipe + ".recipe");
    } catch (const std::exception&) {
        return false;
    }
}

// Builds a Skate 1 marquee skater from his .recipe file. Returns nullopt when the recipe cannot be read or parsed.
inline std::optional<Skate1Skater> build_skate1_marquee_skater(
    const std::string& recipe,
    const assets::Skate1Characters& data,
    const assets::CasBankContext& banks,
    const std::unordered_map<std::string, std::array<float, 16>>* skate3_binds = nullptr) {

    const assets::Skate1Big* marquee = data.big("marquee");
    if (!marquee) return std::nullopt;

    const auto bytes = marquee->read("data/content/recipe/marquee/" + recipe + ".recipe");
    if (!bytes) return std::nullopt;

    skate3::online::Skate2Look look;
    look.category = "marquee";
    try {
        look.components = skate3::online::recipe_components(*bytes, &look.schema);
    } catch (const std::exception& e) {
        std::cout << "SKATE1_MARQUEE " << recipe << " recipe parse failed: " << e.what() << '\n';
        return std::nullopt;
    }
    look.customized = false;
    look.male = true;

    // The recipe's own .xml (schema 5.5): its <mat> entries name each material asset's Attribulator class. The classes
    // tell a board component from a worn one (normalSpecMapBoardMaterialClass vs normalSpecMapClothMaterialClass on the
    // same "Equipment" slot). The FE constants in these files are the same boilerplate on every recipe (probe 2026-12-22),
    // so only the class names are read.
    std::unordered_map<std::uint64_t, std::string> material_classes;
    if (const auto xml = marquee->read("data/content/recipe/marquee/" + recipe + ".xml")) {
        const std::string text(xml->begin(), xml->end());
        for (std::size_t at = text.find("<mat "); at != std::string::npos; at = text.find("<mat ", at + 1)) {
            const auto id_at = text.find("id=\"", at), type_at = text.find("type=\"", at);
            if (id_at == std::string::npos || type_at == std::string::npos) break;
            const auto id_end = text.find('"', id_at + 4), type_end = text.find('"', type_at + 6);
            if (id_end == std::string::npos || type_end == std::string::npos) break;
            try {
                material_classes[std::stoull(text.substr(id_at + 4, id_end - id_at - 4), nullptr, 16)] =
                    text.substr(type_at + 6, type_end - type_at - 6);
            } catch (const std::exception&) {}
        }
    }

    return build_skate1_skater(look, data, banks, skate3_binds, &material_classes);
}

// Cached build: saves to <dir>/<recipe>.s3skater with a .key sidecar.
inline std::optional<std::filesystem::path> skate1_marquee_skater_cached(
    const std::string& recipe,
    const std::function<const assets::CasBankContext*()>& banks,
    const std::unordered_map<std::string, std::array<float, 16>>* skate3_binds = nullptr,
    const std::filesystem::path& dir = "private/cas/skate1_marquee") {

    const auto data_path = assets::find_skate1_data();
    if (!data_path) { std::cout << "SKATE1_MARQUEE no Skate 1 data: " << recipe << " is not built\n"; return std::nullopt; }

    std::error_code ec;
    const auto model = dir / (recipe + ".s3skater");
    const auto base = (dir / recipe).string();

    std::ostringstream key;
    key << "skate1_marquee_skater 6\n" // v6: every mesh descriptor drawn, each with its vertex buffer's material instance
        << (skate3_binds ? "rebind 1\n" : "rebind 0\n") // (v5 read only min(descriptors, instances), dropping bone-palette-split
        << data_path->string() << '\n';                 // draws — dem_bones' legs, ip_eric's and ip_mike1's shoes; v5 also introduced
                                                        // the recipe's own board left out and the hair cut-out from the transparency
                                                        // map). The key records whether the Skate 3 inverse-bind rebind ran, so a
                                                        // build without it never satisfies one with it
    try {
        const auto chars = assets::Skate1Characters::open(*data_path);
        if (chars) {
            if (const assets::Skate1Big* marquee = chars->big("marquee")) {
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
        const auto chars = assets::Skate1Characters::open(*data_path);
        if (!chars) throw std::runtime_error("no Skate 1 character archives");
        const assets::CasBankContext* context = banks();
        if (!context) throw std::runtime_error("no native bank inputs (db.big + shaders_final.big)");

        const auto built = build_skate1_marquee_skater(recipe, *chars, *context, skate3_binds);
        if (!built) throw std::runtime_error("recipe not readable or parseable");

        skate3::io::create_directories(dir, ec);
        assets::save_skater_model(built->model, model);
        assets::save_material_maps(built->maps, base + ".native.s3matx");
        assets::save_material_maps({}, base + ".materials.s3matx");
        skate3::io::ofstream(base + ".key", std::ios::binary) << key.str();

        std::cout << "SKATE1_MARQUEE " << recipe << " built: " << built->parts << " parts, "
                  << built->model.skin->joint_names.size() << " joints, " << built->banks << " native banks in "
                  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms";
        for (const auto& n : built->notes) std::cout << " | " << n;
        std::cout << '\n';
        return model;
    } catch (const std::exception& e) {
        std::cout << "SKATE1_MARQUEE " << recipe << " not built: " << e.what() << '\n';
        return std::nullopt;
    }
}

// Display name: "Alex_chalmers" -> "Alex Chalmers", "Ambient_Skater_01" -> "AI Skater 01",
// "ip_eric" -> "Eric", "ip_mike1" -> "Mike", "Big_black" -> "Big Black"
inline std::string skate1_display_name(const std::string& recipe) {
    std::string lower_name = recipe;
    for (char& c : lower_name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lower_name.starts_with("ambient_skater_")) {
        return "AI Skater " + recipe.substr(15); // Ambient_Skater_01 -> "AI Skater 01"
    }
    std::string out = lower_name.starts_with("ip_") ? recipe.substr(3) : recipe;
    // strip a trailing digit (ip_mike1 -> "Mike")
    if (!out.empty() && std::isdigit(static_cast<unsigned char>(out.back()))) out.pop_back();
    bool cap = true;
    for (char& c : out) {
        if (c == '_') { c = ' '; cap = true; }
        else if (cap) { c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); cap = false; }
    }
    return out;
}

} // namespace skate3::viewer::host
