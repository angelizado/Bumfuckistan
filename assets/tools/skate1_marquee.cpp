// SPDX-License-Identifier: GPL-3.0-only
// skate3_skate1_marquee [SKATE1_ISO] - dump Skate 1's marquee.big entries and recipe formats
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/big_archive.hpp"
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
    std::size_t i = 0;
    if (data.size() >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) i = 3;
    while (i < data.size() && std::isspace(static_cast<unsigned char>(data[i]))) ++i;
    return i < data.size() && data[i] == '<';
}
}

int main(int argc, char** argv) {
    using namespace skate3::assets;
    namespace fs = std::filesystem;

    fs::path skate1_path = argc >= 2 ? fs::path(argv[1]) : fs::path{};
    if (skate1_path.empty()) {
        const auto found = find_skate1_data();
        if (!found) { std::fprintf(stderr, "No Skate 1 data found.\n"); return 2; }
        skate1_path = *found;
    }
    const auto data_dir = resolve_skate1_data(skate1_path);
    if (!data_dir) { std::fprintf(stderr, "resolve_skate1_data failed\n"); return 1; }

    // Open marquee.big
    const auto marquee_path = *data_dir / "content" / "marquee.big";
    std::printf("Opening: %s\n", marquee_path.string().c_str());
    try {
        BigArchive marquee(marquee_path);
        std::printf("Entries: %zu\n\n", marquee.entries().size());

        // Categorize all entries
        std::vector<std::string> recipes, models, textures, xmls, tocs, others;
        for (const auto& e : marquee.entries()) {
            const std::string lp = lower(e.path);
            if (lp.ends_with(".recipe")) recipes.push_back(e.path);
            else if (lp.ends_with(".xml")) xmls.push_back(e.path);
            else if (lp.ends_with(".toc")) tocs.push_back(e.path);
            else if (contains_substr(lp, "model/") || lp.ends_with(".rx2") && contains_substr(lp, "model")) models.push_back(e.path);
            else if (contains_substr(lp, "texture/")) textures.push_back(e.path);
            else others.push_back(e.path);
        }

        std::printf("=== .recipe files (%zu) ===\n", recipes.size());
        for (const auto& p : recipes) std::printf("  %s\n", p.c_str());

        std::printf("\n=== .xml files (%zu) ===\n", xmls.size());
        for (std::size_t i = 0; i < std::min<std::size_t>(80, xmls.size()); ++i) std::printf("  %s\n", xmls[i].c_str());
        if (xmls.size() > 80) std::printf("  ... and %zu more\n", xmls.size() - 80);

        std::printf("\n=== .toc files (%zu) ===\n", tocs.size());
        for (const auto& p : tocs) std::printf("  %s\n", p.c_str());

        std::printf("\n=== model files (%zu, first 30) ===\n", models.size());
        for (std::size_t i = 0; i < std::min<std::size_t>(30, models.size()); ++i) std::printf("  %s\n", models[i].c_str());

        std::printf("\n=== other files (%zu, first 30) ===\n", others.size());
        for (std::size_t i = 0; i < std::min<std::size_t>(30, others.size()); ++i) std::printf("  %s\n", others[i].c_str());

        // Dump format of first few .recipe files
        std::printf("\n=== .recipe file formats (first 5) ===\n");
        for (std::size_t i = 0; i < std::min<std::size_t>(5, recipes.size()); ++i) {
            std::printf("\n[%s]\n", recipes[i].c_str());
            const auto* entry = marquee.find(recipes[i]);
            if (!entry) { std::printf("  not found\n"); continue; }
            try {
                const auto data = marquee.read(*entry);
                std::printf("  size=%zu  xml=%s\n  first bytes: ", data.size(), looks_like_xml(data) ? "YES" : "no");
                dump_bytes(data, 64);
                if (looks_like_xml(data) && data.size() < 65536) {
                    std::string text(data.begin(), data.end());
                    std::printf("  text preview: %.400s\n", text.c_str());
                }
            } catch (const std::exception& ex) {
                std::printf("  read failed: %s\n", ex.what());
            }
        }

        // Dump format of first few .xml files
        std::printf("\n=== .xml file formats (first 3) ===\n");
        for (std::size_t i = 0; i < std::min<std::size_t>(3, xmls.size()); ++i) {
            std::printf("\n[%s]\n", xmls[i].c_str());
            const auto* entry = marquee.find(xmls[i]);
            if (!entry) { std::printf("  not found\n"); continue; }
            try {
                const auto data = marquee.read(*entry);
                std::printf("  size=%zu  xml=%s\n", data.size(), looks_like_xml(data) ? "YES" : "no");
                if (looks_like_xml(data) && data.size() < 65536) {
                    std::string text(data.begin(), data.end());
                    std::printf("  text preview: %.400s\n", text.c_str());
                } else {
                    std::printf("  first bytes: ");
                    dump_bytes(data, 48);
                }
            } catch (const std::exception& ex) {
                std::printf("  read failed: %s\n", ex.what());
            }
        }

        // Dump the .toc files
        std::printf("\n=== .toc file formats ===\n");
        for (const auto& p : tocs) {
            std::printf("\n[%s]\n", p.c_str());
            const auto* entry = marquee.find(p);
            if (!entry) { std::printf("  not found\n"); continue; }
            try {
                const auto data = marquee.read(*entry);
                std::printf("  size=%zu  xml=%s\n", data.size(), looks_like_xml(data) ? "YES" : "no");
                if (data.size() < 65536) {
                    std::string text(data.begin(), data.end());
                    std::printf("  preview: %.500s\n", text.c_str());
                } else {
                    std::printf("  first bytes: ");
                    dump_bytes(data, 48);
                }
            } catch (const std::exception& ex) {
                std::printf("  read failed: %s\n", ex.what());
            }
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Failed to open marquee.big: %s\n", e.what());
        return 1;
    }

    std::printf("\nDone.\n");
    return 0;
}
