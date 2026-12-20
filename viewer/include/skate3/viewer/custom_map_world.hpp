// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// HOST (Community Edition, research/CUSTOM_MAPS.md): a custom map straight from its .blend. The game runs Blender in the
// background on the file (the exporter script is built into the exe), keeps what it wrote in local/cache/maps until the .blend
// changes, and reads it (assets/custom_map.hpp). Nothing of the retail game is converted: the cache holds the player's own map.
// A map pack (.s3map, made by the add-on to share a map) is read as it is, with no Blender.
#include "skate3/assets/custom_map.hpp"
#include "skate3/collision.hpp"
#include "skate3/viewer/map_pack.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::viewer {

// A map could not be made ready. what() is a sentence for the player (the game shows it in its popup); `log` is the export's
// output file when Blender ran.
struct CustomMapError : std::runtime_error {
    explicit CustomMapError(const std::string& message, std::filesystem::path log_file = {}) : std::runtime_error(message), log(std::move(log_file)) {}
    std::filesystem::path log;
};

struct CustomMapWorld {
    std::string name;             // the .blend's name without the extension: the map's stem in the game ("ExamplePlaza")
    std::filesystem::path blend;  // absolute: the .blend, or the map pack
    std::filesystem::path cache;  // the exported file it was read from (a pack: the pack)
    std::string identity;         // custom_map_identity(blend) at the time of the export: the collision cache key
    std::string watch;            // custom_map_watch(blend) when it was loaded: the reload check
    bool exported = false;        // Blender ran for this load (false: the cache was current)
    double export_seconds = 0.0;
    assets::custom_map::File file;
};

// ==== Skater XL maps ==== (research/SKATERXL_MAPS.md) a map file of Skater XL's (a Unity bundle, no extension) read in place
// (assets/skaterxl_map.hpp): the first 8 bytes of an existing file are read. Never Blender, never a cache.
bool is_skaterxl_map(const std::filesystem::path& map);
// ==== map packs ==== (.s3map, assets/custom_map.hpp pack_version; the add-on's Pack for Sharing) a map ready to play in one file,
// read in place: never Blender, never a cache. It may hold the map's .blend too (for whoever wants to change the map).
inline bool is_map_pack(const std::filesystem::path& map) {
    auto ext = map.extension().string();
    for (char& c : ext) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    return ext == ".s3map";
}
inline bool is_custom_map(const std::filesystem::path& map) {
    auto ext = map.extension().string();
    for (char& c : ext) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    if (ext == ".blend" || ext == ".s3map") return true;
    if (ext == ".skate" || ext == ".big" || ext == ".s3cm" || ext == ".s3demo") return false;
    return is_skaterxl_map(map);
}
// A custom map's name in the game: a .blend's or a map pack's stem (a map and its pack are one map, online too); a Skater XL
// map's whole file name (dots are part of those names).
std::string custom_map_name(const std::filesystem::path& map);
// The Skater XL map folders the game reads: only the folders the player linked (set_skaterxl_linked_folders); Documents\SkaterXL
// is not read by itself. Folders that are not there are left out; a folder named twice is listed once.
std::vector<std::filesystem::path> skaterxl_map_folders();
// The player's own Skater XL map folders (config.ini [maps] `skaterxl_maps`, the launcher's Folder... picker; --skaterxl-maps):
// `list` is one folder or several separated by ';' (spaces and quotes round each are ignored). Replaces the earlier list.
void set_skaterxl_linked_folders(std::string_view list);
// "blend|<absolute path>|<size>|<time>": changes whenever the file is saved again. Empty when the file is not there.
std::string custom_map_identity(const std::filesystem::path& blend);

// blender.exe: `configured` (config.ini `blender = ...`; the file itself or its folder) when it exists, else the environment
// variable SKATE3_BLENDER, the newest "Blender x.y" under Program Files\Blender Foundation, blender on PATH, the Steam install.
std::optional<std::filesystem::path> find_blender(const std::filesystem::path& configured = {});
// Runs a command line with no window, its output going to `log`: the exit code, or nullopt (and `error`) when it could not start or
// ran out of time (then it is stopped). ==== blend export ==== Blender for a demo's .blend, as for a custom map's export.
std::optional<unsigned long> run_hidden_command(std::wstring command, const std::filesystem::path& log, unsigned timeout_seconds, std::string& error);

struct CustomMapSettings {
    std::filesystem::path cache_dir = "local/cache/maps"; // the exported maps and the exporter script
    std::filesystem::path blender;                        // config.ini `blender`; empty = look for it
    unsigned timeout_seconds = 1200;                       // a map that takes longer than this to export is given up
    std::function<void(const std::string&)> log;           // lines for the game log (CUSTOM_MAP ...)
};
// The map of a .blend, exporting it with Blender first when its cache is missing or stale; a map pack's, read from the pack.
// Throws CustomMapError.
std::shared_ptr<const CustomMapWorld> load_custom_map(const std::filesystem::path& blend, const CustomMapSettings& = {});

// The .blend files and map packs under `dir` (itself and one folder deep: maps/Name.blend, maps/Name/Name.s3map), sorted by
// name. Blender's own backups (.blend1) and files of a folder called "backup" are not listed. A .blend and a pack of one name
// in one folder are one map: only custom_map_newest of them is listed. Skater XL maps are listed too: those under `dir` and
// those in skaterxl_map_folders() (themselves and one folder deep).
std::vector<std::filesystem::path> find_custom_maps(const std::filesystem::path& dir);
// A map's .blend and its pack side by side (Name.blend and Name.s3map in one folder: the add-on packs beside the .blend, Open
// Map Pack unpacks beside the pack): the one saved last, the pack when both have the same time (it needs no Blender). A map
// without the other file, or any other map: itself.
std::filesystem::path custom_map_newest(const std::filesystem::path& map);
// What the game watches to reload a map the player saves again: custom_map_identity of the map's file and of the other file
// of its .blend / pack pair (it may not be there yet).
std::string custom_map_watch(const std::filesystem::path& map);
// The map's gameplay hash (map_pack.hpp): a pack's sealed one, a .blend's from its last export; empty for a map never loaded, a
// changed pack or a Skater XL map. Online games of custom maps are keyed on it, so only players with the very same map (as
// skated: its walls, rails, surfaces, markers and challenge settings) meet.
std::string custom_map_gameplay_hash(const std::filesystem::path& map, const std::filesystem::path& cache_dir = "local/cache/maps");
// ==== map packs ==== `skate 3.exe --pack-map`: the map's .blend exported with Blender (into a folder of its own, not the game's
// cache) and packed and sealed as `out` (map_pack.hpp). Throws CustomMapError.
MapPackReport build_map_pack(const std::filesystem::path& blend, const std::filesystem::path& out, CustomMapSettings settings = {});
// The folder players put their maps in: "maps" in the working folder (a checkout); the game folder's start-up sets it to
// <game folder>\maps (that exe works in gamedata\cache\files, where no maps are).
inline std::filesystem::path& custom_maps_folder() { static std::filesystem::path dir = "maps"; return dir; }

// The picture of a map for the map list: the one in its current export, else in the last export still in the cache (the
// .blend was saved since); nullopt for a map that was never loaded (it has no export yet).
std::optional<assets::custom_map::Texture> custom_map_picture(const std::filesystem::path& blend, const std::filesystem::path& cache_dir = "local/cache/maps");
// A Skater XL map's colour grade (custom_map::ColourGrade, its HDRP Volume profile) as the post effect's 32 x 32 x 32 colour lookup
// (render::VulkanRenderer::set_colour_lut_texture; bloom.frag's layout: 1024 x 32, texel (g + 32 b, 1 - r)). HDRP grades the scene's
// linear light before its tone mapping; here the game's own image (after its tone curve) is taken back to linear light (2.2),
// graded in HDRP's order (white balance, contrast in LogC, colour filter, split toning, lift / gamma / gain, hue, saturation) and
// returned, values above 0.8 rolled off instead of clipped. INFERRED equivalence: the author's tone mapper is not reproduced.
assets::SkateTexture custom_map_grade_lut(const assets::custom_map::ColourGrade& grade);

// The pictures of many maps (custom_map_picture of each, in order), for the map lists every load builds: a Skater XL map's picture is
// decoded once a run (again only when its image file changes) and the ones not decoded yet are decoded on several threads.
std::vector<std::optional<assets::custom_map::Texture>> custom_map_pictures(const std::vector<std::filesystem::path>& maps,
                                                                            const std::filesystem::path& cache_dir = "local/cache/maps");

// A .blend saved after its last export (an older export of it is in the cache, the current one is not) exported again now with
// Blender (settings: its path, the cache, the log), so what reads a map without loading it (custom_map_last_markers,
// custom_map_gameplay_hash, custom_map_picture) sees the map as saved: a challenge box given a new title in Blender is listed by
// it. Nothing is done for a current export, a map never loaded (it is exported when it is), a map pack or a Skater XL map. One
// try per save of the .blend in a run: a failed export (or a failed load_custom_map) is logged and not run again until the
// .blend is saved again, and its last export is used meanwhile. True when it exported.
bool refresh_custom_map_export(const std::filesystem::path& blend, const CustomMapSettings& settings = {});
// The title and markers (spawns, challenge boxes) of a map as it is saved: a .blend's current export, made first when the
// .blend was saved after its last one (refresh_custom_map_export; another export still in the cache when that fails); nullopt
// for a map that was never loaded. For lists that name a map's places without loading it (the Challenge Map's locations,
// Party Play's, the online Custom Maps tab).
std::optional<assets::custom_map::File> custom_map_last_markers(const std::filesystem::path& blend, const CustomMapSettings& settings = {});

// The exporter script built into the exe (tools/blender/skate3_map_tools/export_map.py), as text.
std::string custom_map_exporter_script();
// The Blender command line that exports `blend` to `cache` with the exporter `script` (auto-run Python in the .blend is off).
std::wstring custom_map_export_command(const std::filesystem::path& blender, const std::filesystem::path& blend, const std::filesystem::path& script,
                                       const std::filesystem::path& cache);

// The map's solid triangles for the physics: TU3's collision builder run on them (skate3/park_collision.hpp
// bake_world_collision: welded, with the edge bytes that let wheels roll over seams), each with its material's surface word.
// The word's physics type comes from the surface name (assets::custom_map::surface), its audio tag from the game's own
// AudioSurfaceMap in `db_big`: the first material row whose rolling sound is the one the surface names, so wheels, landings and
// grinds sound as on that kind of ground in the retail worlds. Out-of-bounds triangles get physics type 6 (the respawn floor).
// `log` receives CUSTOM_MAP lines (the table of surfaces used, the builder's counts).
std::vector<Triangle> custom_map_collision(const CustomMapWorld&, const std::filesystem::path& db_big,
                                           const std::function<void(const std::string&)>& log = {});
// The surface word (bits 0..6 audio tag, 7..11 physics type) of a surface name with the game's AudioSurfaceMap rows.
std::uint16_t custom_map_surface_word(std::string_view surface, const std::vector<std::array<std::int32_t, 18>>& audio_rows);
// The 18-word AudioSurfaceMap material rows of db.big (empty when it cannot be read).
std::vector<std::array<std::int32_t, 18>> audio_surface_rows(const std::filesystem::path& db_big);

} // namespace skate3::viewer
