#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::render {

// ==== shader caches ==== (user 2026-12-11: "the vulkan files in ...\local\cache, are they the only shader caches" -> "Yes, do it":
// delete the old ones). The map pipelines' cache is one file per shader build, device and driver (vk_renderer.cpp map_cache_path:
// "vulkan-map-<map.vert>-<variants>-<vendor>-<device>-<driver>[-bc][-L..][-lib].cache"), and nothing deleted the files of older
// builds or the ".<pid>.tmp" a save left when the game was closed mid-write: a player's local/cache had grown to 3.7 GB, 69 MB
// of it in use. At start-up (once a run) the game keeps
//   - its current file;
//   - the most recently used other one, if used in the last week: another GPU, shader safe mode or an A / B shader switch has its
//     own key, and switching back should not compile the whole set again (the current file is touched when loaded, so a file's
//     time is when it was last used);
//   - a .tmp younger than an hour (another instance in the same folder may be saving it);
// and deletes every other vulkan-map-* file. Nothing else in the folder is touched.
struct ShaderCacheFile {
    std::string name;            // file name only
    std::int64_t age_seconds = 0; // since its last write (its last use, for a cache this game has loaded)
};

inline constexpr std::string_view kShaderCachePrefix = "vulkan-map-";
inline constexpr std::int64_t kShaderCacheKeepOtherSeconds = 7 * 24 * 3600;
inline constexpr std::int64_t kShaderCacheTempSeconds = 3600;

// The names among `files` to delete, given the current cache's file name.
inline std::vector<std::string> stale_shader_caches(std::vector<ShaderCacheFile> files, std::string_view current) {
    const auto ends_with = [](std::string_view s, std::string_view tail) { return s.size() >= tail.size() && s.substr(s.size() - tail.size()) == tail; };
    std::vector<std::string> out;
    std::vector<const ShaderCacheFile*> others;
    for (const ShaderCacheFile& f : files) {
        const std::string_view name = f.name;
        if (!name.starts_with(kShaderCachePrefix) || name == current) continue;
        if (ends_with(name, ".tmp")) {
            if (f.age_seconds > kShaderCacheTempSeconds) out.push_back(f.name);
        } else if (ends_with(name, ".cache")) others.push_back(&f);
    }
    std::sort(others.begin(), others.end(), [](const ShaderCacheFile* a, const ShaderCacheFile* b) {
        return a->age_seconds != b->age_seconds ? a->age_seconds < b->age_seconds : a->name < b->name;
    });
    for (std::size_t i = 0; i < others.size(); ++i)
        if (i > 0 || others[i]->age_seconds > kShaderCacheKeepOtherSeconds) out.push_back(others[i]->name);
    return out;
}

} // namespace skate3::render
