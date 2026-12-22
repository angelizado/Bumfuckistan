// SPDX-License-Identifier: GPL-3.0-only
// skate3_skate2_marquee_dump [SKATE2_ISO_OR_DATA_FOLDER]
// Read-only investigation tool: lists entries in Skate 2's marquee.big (and createacharacter.big),
// finds recipe-related paths, and dumps the format of a sample of recipe files (first bytes, size,
// XML vs binary detection). Used to determine how Skate 2 stores marquee skater recipes before
// building a recipe -> Skate2Look converter for the free-play skater selection.
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/assets/game_volume.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool starts_with(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool contains_substr(const std::string& s, const std::string& sub) {
    return s.find(sub) != std::string::npos;
}

void dump_bytes(const std::vector<std::uint8_t>& data, std::size_t max = 64) {
    const std::size_t n = std::min(max, data.size());
    for (std::size_t i = 0; i < n; ++i) {
        if (i > 0 && i % 16 == 0) std::printf("\n  ");
        std::printf("%02x ", data[i]);
    }
    if (data.size() > max) std::printf("... (%zu bytes total)", data.size());
    std::printf("\n");
}

bool looks_like_xml(const std::vector<std::uint8_t>& data) {
    if (data.size() < 5) return false;
    // Skip BOM / whitespace
    std::size_t i = 0;
    if (data.size() >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) i = 3;
    while (i < data.size() && std::isspace(static_cast<unsigned char>(data[i]))) ++i;
    return i < data.size() && data[i] == '<';
}

void dump_entry_format(const skate3::assets::Skate2Big& big, const std::string& path) {
    const auto data = big.read(path);
    if (!data) {
        std::printf("  [FAILED TO READ]\n");
        return;
    }
    std::printf("  size=%zu  xml=%s\n  first bytes: ", data->size(), looks_like_xml(*data) ? "YES" : "no");
    dump_bytes(*data, 48);
    if (looks_like_xml(*data)) {
        // Print first 200 chars of text
        std::string text(data->begin(), data->end());
        const std::size_t show = std::min<std::size_t>(200, text.size());
        std::printf("  text preview: %.200s\n", text.c_str());
        (void)show;
    }
}

} // namespace

int main(int argc, char** argv) {
    using namespace skate3::assets;
    namespace fs = std::filesystem;

    fs::path skate2_path;
    if (argc >= 2) {
        skate2_path = argv[1];
    } else {
        const auto found = find_skate2_data();
        if (!found) {
            std::fprintf(stderr, "No Skate 2 data found. Pass the ISO path or data folder as argument,\n"
                                 "or set SKATE2_DATA env var, or put a 'skate 2 data' folder beside the game.\n");
            return 2;
        }
        skate2_path = *found;
    }

    std::printf("Skate 2 path: %s\n", skate2_path.string().c_str());

    // If it's an ISO, mount it and use <iso>\data
    fs::path data_dir = skate2_path;
    std::error_code ec;
    if (skate3::io::is_regular_file(skate2_path, ec) && identify_container(skate2_path) == ContainerKind::disc_image) {
        std::printf("Mounting ISO...\n");
        try {
            mount_container(skate2_path);
            data_dir = skate2_path / "data";
            std::printf("Mounted. Data dir: %s\n", data_dir.string().c_str());
        } catch (const std::exception& e) {
            std::fprintf(stderr, "Failed to mount ISO: %s\n", e.what());
            return 1;
        }
    }

    // Open the character archives
    std::printf("Opening Skate2Characters from %s...\n", data_dir.string().c_str());
    const auto chars = Skate2Characters::open(data_dir);
    if (!chars) {
        std::fprintf(stderr, "Skate2Characters::open returned nullptr (no createacharacter.big or marquee.big found)\n");
        return 1;
    }
    std::printf("Opened: %s\n", chars->describe().c_str());

    // List marquee.big entries
    const Skate2Big* marquee = chars->big("marquee");
    if (marquee) {
        std::printf("\n=== marquee.big: %zu entries ===\n", marquee->size());
        const auto all = marquee->entries();
        
        // Categorize entries
        std::vector<std::string> recipe_paths, model_paths, texture_paths, other_paths;
        for (const auto& p : all) {
            const std::string lp = lower(p);
            if (contains_substr(lp, "recipe") || contains_substr(lp, ".xml") || contains_substr(lp, ".vlt"))
                recipe_paths.push_back(p);
            else if (contains_substr(lp, ".rx2") || contains_substr(lp, "model") || contains_substr(lp, "mesh"))
                model_paths.push_back(p);
            else if (contains_substr(lp, ".xbx") || contains_substr(lp, ".dds") || contains_substr(lp, "texture"))
                texture_paths.push_back(p);
            else
                other_paths.push_back(p);
        }
        
        std::printf("  recipe/xml/vlt paths: %zu\n", recipe_paths.size());
        std::printf("  model/rx2 paths:      %zu\n", model_paths.size());
        std::printf("  texture paths:        %zu\n", texture_paths.size());
        std::printf("  other paths:          %zu\n", other_paths.size());
        
        // Print recipe paths (these are what we care about)
        if (!recipe_paths.empty()) {
            std::printf("\n--- Recipe/XML/VLT paths in marquee.big ---\n");
            for (const auto& p : recipe_paths) std::printf("  %s\n", p.c_str());
        }
        
        // Also search for anything with "marquee" or "character" in the name
        std::vector<std::string> char_paths;
        for (const auto& p : all) {
            const std::string lp = lower(p);
            if (contains_substr(lp, "marquee") || contains_substr(lp, "character") || contains_substr(lp, "skater"))
                char_paths.push_back(p);
        }
        if (!char_paths.empty()) {
            std::printf("\n--- Paths containing 'marquee'/'character'/'skater' ---\n");
            for (const auto& p : char_paths) std::printf("  %s\n", p.c_str());
        }
        
        // Dump format of first few recipe files
        if (!recipe_paths.empty()) {
            std::printf("\n--- Format of first 5 recipe files ---\n");
            for (std::size_t i = 0; i < std::min<std::size_t>(5, recipe_paths.size()); ++i) {
                std::printf("\n[%s]\n", recipe_paths[i].c_str());
                dump_entry_format(*marquee, recipe_paths[i]);
            }
        }
        
        // Also dump a few model paths to understand the pattern
        if (!model_paths.empty()) {
            std::printf("\n--- Sample model paths (first 10) ---\n");
            for (std::size_t i = 0; i < std::min<std::size_t>(10, model_paths.size()); ++i)
                std::printf("  %s\n", model_paths[i].c_str());
        }
        
        // Look for any .bin or unknown extension files that might be recipes
        std::vector<std::string> bin_paths;
        for (const auto& p : all) {
            const std::string lp = lower(p);
            if (contains_substr(lp, ".bin") || contains_substr(lp, ".dat") || contains_substr(lp, ".rec"))
                bin_paths.push_back(p);
        }
        if (!bin_paths.empty()) {
            std::printf("\n--- .bin/.dat/.rec paths (possible binary recipes) ---\n");
            for (const auto& p : bin_paths) std::printf("  %s\n", p.c_str());
            if (!bin_paths.empty()) {
                std::printf("\n--- Format of first 3 binary files ---\n");
                for (std::size_t i = 0; i < std::min<std::size_t>(3, bin_paths.size()); ++i) {
                    std::printf("\n[%s]\n", bin_paths[i].c_str());
                    dump_entry_format(*marquee, bin_paths[i]);
                }
            }
        }
    } else {
        std::printf("\nNo marquee.big found.\n");
    }

    // Also check createacharacter.big for comparison
    const Skate2Big* cas = chars->big("createacharacter");
    if (cas) {
        std::printf("\n=== createacharacter.big: %zu entries ===\n", cas->size());
        const auto all = cas->entries();
        std::vector<std::string> recipe_paths;
        for (const auto& p : all) {
            const std::string lp = lower(p);
            if (contains_substr(lp, "recipe") || contains_substr(lp, ".xml"))
                recipe_paths.push_back(p);
        }
        std::printf("  recipe/xml paths: %zu\n", recipe_paths.size());
        if (!recipe_paths.empty()) {
            std::printf("--- Sample recipe paths (first 10) ---\n");
            for (std::size_t i = 0; i < std::min<std::size_t>(10, recipe_paths.size()); ++i)
                std::printf("  %s\n", recipe_paths[i].c_str());
        }
    }

    std::printf("\nDone.\n");
    return 0;
}
