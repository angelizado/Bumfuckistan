// SPDX-License-Identifier: GPL-3.0-only
// skate3_skate1_dump [SKATE1_ISO_OR_DATA_FOLDER]
// Read-only investigation: list Skate 1's directories and BIG archives, search for character/skater/recipe data.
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

// Recursively list a directory using skate3::io (works with mounted ISOs)
void list_recursive(const std::filesystem::path& dir, const std::filesystem::path& base, int depth, std::vector<std::filesystem::path>& out) {
    if (depth > 6) return;
    std::error_code ec;
    skate3::io::directory_iterator it(dir, ec), end;
    if (ec) return;
    for (; it != end; ++it) {
        const auto& entry = *it;
        const auto path = entry.path();
        std::error_code ec2;
        if (skate3::io::is_directory(path, ec2)) {
            list_recursive(path, base, depth + 1, out);
        } else {
            out.push_back(path);
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    using namespace skate3::assets;
    namespace fs = std::filesystem;

    fs::path skate1_path;
    if (argc >= 2) {
        skate1_path = argv[1];
    } else {
        const auto found = find_skate1_data();
        if (!found) {
            std::fprintf(stderr, "No Skate 1 data found. Pass the ISO path or data folder as argument.\n");
            return 2;
        }
        skate1_path = *found;
    }

    std::printf("Skate 1 path: %s\n", skate1_path.string().c_str());

    const auto data_dir = resolve_skate1_data(skate1_path);
    if (!data_dir) {
        std::fprintf(stderr, "resolve_skate1_data returned nullopt\n");
        return 1;
    }
    std::printf("Data dir: %s\n", data_dir->string().c_str());

    // List all files recursively
    std::printf("\n=== All files in Skate 1 data ===\n");
    std::vector<fs::path> all_files;
    list_recursive(*data_dir, *data_dir, 0, all_files);
    std::printf("Total files: %zu\n", all_files.size());

    // Categorize
    std::vector<fs::path> big_files, recipe_files, character_files, model_files;
    for (const auto& p : all_files) {
        const std::string lp = lower(p.string());
        if (lp.ends_with(".big")) big_files.push_back(p);
        if (contains_substr(lp, "recipe") || contains_substr(lp, "big_cac")) recipe_files.push_back(p);
        if (contains_substr(lp, "character") || contains_substr(lp, "skater") || contains_substr(lp, "marquee") ||
            contains_substr(lp, "createacharacter") || contains_substr(lp, "cas")) character_files.push_back(p);
        if (contains_substr(lp, "model/") || lp.ends_with(".rx2")) model_files.push_back(p);
    }

    std::printf("\n=== BIG archives (%zu) ===\n", big_files.size());
    for (const auto& p : big_files) {
        std::error_code ec;
        std::printf("  %s (%lld bytes)\n", p.string().c_str(), (long long)skate3::io::file_size(p, ec));
    }

    std::printf("\n=== Recipe/CAC files (%zu) ===\n", recipe_files.size());
    for (const auto& p : recipe_files) std::printf("  %s\n", p.string().c_str());

    std::printf("\n=== Character/skater-related files (%zu, first 50) ===\n", character_files.size());
    for (std::size_t i = 0; i < std::min<std::size_t>(50, character_files.size()); ++i)
        std::printf("  %s\n", character_files[i].string().c_str());

    // Search inside each BIG archive for character-related entries
    std::printf("\n=== Searching inside BIG archives ===\n");
    for (const auto& big_path : big_files) {
        try {
            BigArchive big(big_path);
            std::vector<std::string> matches;
            for (const auto& e : big.entries()) {
                const std::string lp = lower(e.path);
                if (contains_substr(lp, "recipe") || contains_substr(lp, "marquee") ||
                    contains_substr(lp, "character") || contains_substr(lp, "skater") ||
                    contains_substr(lp, "big_cac") || contains_substr(lp, "pro_") ||
                    contains_substr(lp, "createacharacter")) {
                    matches.push_back(e.path);
                }
            }
            if (!matches.empty()) {
                std::printf("\n--- %s (%zu entries, %zu matches) ---\n", big_path.string().c_str(), big.entries().size(), matches.size());
                for (std::size_t i = 0; i < std::min<std::size_t>(60, matches.size()); ++i)
                    std::printf("  %s\n", matches[i].c_str());
                if (matches.size() > 60) std::printf("  ... and %zu more\n", matches.size() - 60);
            }
        } catch (const std::exception& e) {
            std::printf("  %s: unreadable: %s\n", big_path.string().c_str(), e.what());
        }
    }

    // Dump big_cac file formats (loose files)
    std::printf("\n=== big_cac file formats (loose) ===\n");
    const char* cac_exts[] = {".xml", ".recipe", ".parts", ".strings"};
    for (const char* ext : cac_exts) {
        const auto loose = *data_dir / "content" / "recipe" / "createacharacter" / (std::string("big_cac") + ext);
        std::error_code ec;
        if (skate3::io::exists(loose, ec)) {
            skate3::io::ifstream in(loose, std::ios::binary);
            std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::printf("\n[loose] big_cac%s\n", ext);
            std::printf("  size=%zu  xml=%s\n  first bytes: ", data.size(), looks_like_xml(data) ? "YES" : "no");
            dump_bytes(data, 48);
            if (looks_like_xml(data) && data.size() < 65536) {
                std::string text(data.begin(), data.end());
                std::printf("  text preview: %.300s\n", text.c_str());
            }
        }
    }

    // Also dump any .recipe files found in BIG archives
    std::printf("\n=== .recipe file formats (in BIGs) ===\n");
    for (const auto& big_path : big_files) {
        try {
            BigArchive big(big_path);
            int dumped = 0;
            for (const auto& e : big.entries()) {
                const std::string lp = lower(e.path);
                if ((lp.ends_with(".recipe") || contains_substr(lp, "big_cac")) && dumped < 5) {
                    std::printf("\n[%s] %s\n", big_path.filename().string().c_str(), e.path.c_str());
                    try {
                        const auto data = big.read(e);
                        std::printf("  size=%zu  xml=%s\n  first bytes: ", data.size(), looks_like_xml(data) ? "YES" : "no");
                        dump_bytes(data, 48);
                        if (looks_like_xml(data) && data.size() < 65536) {
                            std::string text(data.begin(), data.end());
                            std::printf("  text preview: %.300s\n", text.c_str());
                        }
                    } catch (const std::exception& ex) {
                        std::printf("  read failed: %s\n", ex.what());
                    }
                    ++dumped;
                }
            }
        } catch (...) {}
    }

    std::printf("\nDone.\n");
    return 0;
}
