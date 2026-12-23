#pragma once

#include <skate3/game_files.hpp>

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

namespace skate3::ps4 {
inline std::optional<std::filesystem::path> configure_game_files_root(const std::filesystem::path& config) {
    std::ifstream input(config);
    std::string value;
    if (!std::getline(input, value) || value.empty() || value.size() > 4096) return std::nullopt;
    if (value.back() == '\r') value.pop_back();
    if (value.empty()) return std::nullopt;
    const std::filesystem::path root(value);
    if (!root.is_absolute()) return std::nullopt;
    skate3::game_files::set_root(root);
    return skate3::game_files::root();
}

inline bool can_read_one_byte(const std::filesystem::path& path) {
    if (path.empty()) return false;
    std::ifstream input(path, std::ios::binary);
    char byte{};
    input.read(&byte, 1);
    return input.gcount() == 1;
}
}
