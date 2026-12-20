// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition): custom maps from .blend files (custom_map_world.hpp, research/CUSTOM_MAPS.md).
#include "skate3/viewer/custom_map_world.hpp"
#include "skate3/viewer/map_pack.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/assets/skaterxl_map.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/park_collision.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <set>
#include <string_view>
#include <thread>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace fs = std::filesystem;

namespace skate3::viewer {
namespace data {
// tools/blender/skate3_map_tools/export_map.py, one string per line (viewer/cmake/embed_text.cmake writes this at build time).
extern const char* const custom_map_exporter_lines[];
extern const unsigned custom_map_exporter_line_count;
} // namespace data

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    return s;
}
std::uint64_t fnv1a(std::string_view text, std::uint64_t h = 1469598103934665603ull) {
    for (const unsigned char c : text) { h ^= c; h *= 1099511628211ull; }
    return h;
}
std::string hex(std::uint64_t v) {
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(v));
    return text;
}
std::string read_text(const fs::path& p) {
    io::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}
// "5.2" of "Blender 5.2" as 5002 (so 4.10 sorts above 4.2); -1 for a folder that is not a Blender version.
int version_rank(const std::string& folder) {
    const auto at = folder.find_first_of("0123456789");
    if (lower(folder).rfind("blender", 0) != 0 || at == std::string::npos) return -1;
    char* end = nullptr;
    const long major = std::strtol(folder.c_str() + at, &end, 10);
    const long minor = end && *end == '.' ? std::strtol(end + 1, nullptr, 10) : 0;
    return static_cast<int>(major * 1000 + minor);
}
std::optional<fs::path> existing_exe(fs::path p) {
    std::error_code ec;
    if (p.empty()) return std::nullopt;
    if (io::is_directory(p, ec)) p /= "blender.exe";
    if (io::is_regular_file(p, ec)) return fs::absolute(p, ec);
    return std::nullopt;
}
std::string env(const char* name) {
    char* value = nullptr;
    std::size_t n = 0;
    std::string out;
    if (_dupenv_s(&value, &n, name) == 0 && value) out = value;
    std::free(value);
    return out;
}
// Runs a command line with no window, its output going to `log`. The exit code, or nullopt when it could not start or ran out of time.
std::optional<DWORD> run_hidden(std::wstring command, const fs::path& log, unsigned timeout_seconds, std::string& error) {
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    const HANDLE out = CreateFileW(io::long_path(log).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) { error = "could not write " + log.string(); return std::nullopt; }
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = out;
    si.hStdError = out;
    si.hStdInput = nullptr;
    PROCESS_INFORMATION pi{};
    const BOOL started = CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(out);
    if (!started) { error = "Blender could not be started (Windows error " + std::to_string(GetLastError()) + ")"; return std::nullopt; }
    const DWORD waited = WaitForSingleObject(pi.hProcess, timeout_seconds * 1000u);
    std::optional<DWORD> code;
    if (waited == WAIT_OBJECT_0) {
        DWORD exit_code = 1;
        GetExitCodeProcess(pi.hProcess, &exit_code);
        code = exit_code;
    } else {
        TerminateProcess(pi.hProcess, 1);
        error = "Blender took longer than " + std::to_string(timeout_seconds / 60) + " minutes and was stopped";
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code;
}
std::wstring quoted(const fs::path& p) { return L"\"" + p.wstring() + L"\""; }

} // namespace

std::optional<unsigned long> run_hidden_command(std::wstring command, const fs::path& log, unsigned timeout_seconds, std::string& error) {
    return run_hidden(std::move(command), log, timeout_seconds, error);
}

// --disable-autoexec before the .blend: a map from another player must not run the Python it carries (drivers, registered texts),
// whatever the player's own Blender preference says; the exporter (--python) still runs.
std::wstring custom_map_export_command(const fs::path& blender, const fs::path& blend, const fs::path& script, const fs::path& cache) {
    return quoted(blender) + L" -b --disable-autoexec " + quoted(blend) + L" --python " + quoted(script) + L" -- " + quoted(cache);
}

std::string custom_map_exporter_script() {
    std::string text;
    for (unsigned i = 0; i < data::custom_map_exporter_line_count; ++i) { text += data::custom_map_exporter_lines[i]; text += '\n'; }
    return text;
}

std::string custom_map_identity(const fs::path& blend) {
    std::error_code ec;
    const auto path = fs::absolute(blend, ec).lexically_normal();
    const auto size = io::file_size(path, ec);
    if (ec) return {};
    const auto time = io::last_write_time(path, ec);
    if (ec) return {};
    return "blend|" + lower(path.generic_string()) + "|" + std::to_string(size) + "|" + std::to_string(time.time_since_epoch().count());
}

bool is_skaterxl_map(const fs::path& map) {
    std::error_code ec;
    return io::is_regular_file(map, ec) && assets::skaterxl::is_map(map);
}

std::string custom_map_name(const fs::path& map) {
    const auto ext = lower(map.extension().string());
    return ext == ".blend" || ext == ".s3map" ? map.stem().string() : assets::skaterxl::map_name(map);
}

namespace {
// The other file of a map's .blend / pack pair in its folder (it may not be there); empty for any other map.
fs::path pair_of(const fs::path& map) {
    const auto ext = lower(map.extension().string());
    if (ext != ".blend" && ext != ".s3map") return {};
    fs::path other = map;
    other.replace_extension(ext == ".blend" ? ".s3map" : ".blend");
    return other;
}
} // namespace

fs::path custom_map_newest(const fs::path& map) {
    const fs::path other = pair_of(map);
    std::error_code ec, other_ec;
    if (other.empty() || !io::is_regular_file(other, other_ec)) return map;
    if (!io::is_regular_file(map, ec)) return other;
    const auto mine = io::last_write_time(map, ec), theirs = io::last_write_time(other, other_ec);
    if (ec || other_ec || mine == theirs) return is_map_pack(map) ? map : other; // the same time (Open Map Pack): the pack
    return mine > theirs ? map : other;
}

std::string custom_map_watch(const fs::path& map) {
    const fs::path other = pair_of(map);
    return custom_map_identity(map) + (other.empty() ? "" : "+" + custom_map_identity(other));
}

namespace {
std::vector<fs::path>& skaterxl_linked() { static std::vector<fs::path> folders; return folders; }
} // namespace

void set_skaterxl_linked_folders(std::string_view list) {
    auto& folders = skaterxl_linked();
    folders.clear();
    while (!list.empty()) {
        const auto cut = list.find(';');
        std::string_view one = list.substr(0, cut);
        list = cut == std::string_view::npos ? std::string_view{} : list.substr(cut + 1);
        while (!one.empty() && (one.front() == ' ' || one.front() == '\t' || one.front() == '"')) one.remove_prefix(1);
        while (!one.empty() && (one.back() == ' ' || one.back() == '\t' || one.back() == '"')) one.remove_suffix(1);
        if (!one.empty()) folders.push_back(fs::path(std::u8string(one.begin(), one.end()))); // config.ini is UTF-8
    }
}

std::vector<fs::path> skaterxl_map_folders() {
    // only the folders the player linked (user, 2026-11-29: "remove the hardcode for the skaterxl maps ... when i link shi it
    // bugs out and shows 2"): Documents\SkaterXL is no longer read by itself
    std::vector<fs::path> out;
    std::set<std::string> seen; // a folder linked twice: listed once
    for (const auto& folder : skaterxl_linked()) {
        std::error_code ec;
        if (!io::is_directory(folder, ec)) continue;
        if (seen.insert(lower(folder.lexically_normal().string())).second) out.push_back(folder);
    }
    return out;
}

std::optional<fs::path> find_blender(const fs::path& configured) {
    if (auto p = existing_exe(configured)) return p;
    if (auto p = existing_exe(env("SKATE3_BLENDER"))) return p;
    std::error_code ec;
    for (const char* root_var : {"ProgramW6432", "ProgramFiles"}) {
        const std::string root = env(root_var);
        if (root.empty()) continue;
        const fs::path foundation = fs::path(root) / "Blender Foundation";
        fs::path best;
        int best_rank = -1;
        for (io::directory_iterator it(foundation, ec), end; !ec && it != end; it.increment(ec)) {
            const int rank = version_rank(it->path().filename().string());
            if (rank > best_rank && io::is_regular_file(it->path() / "blender.exe", ec)) { best = it->path() / "blender.exe"; best_rank = rank; }
        }
        if (best_rank >= 0) return best;
    }
    wchar_t found[MAX_PATH * 4];
    if (SearchPathW(nullptr, L"blender.exe", nullptr, static_cast<DWORD>(std::size(found)), found, nullptr) > 0) return fs::path(found);
    for (const char* root_var : {"ProgramFiles(x86)", "ProgramW6432"})
        if (const std::string root = env(root_var); !root.empty())
            if (auto p = existing_exe(fs::path(root) / "Steam" / "steamapps" / "common" / "Blender" / "blender.exe")) return p;
    return std::nullopt;
}

namespace {
// The export of a .blend as it is saved now: the name carries everything the export depends on (the file as saved, the
// exporter, the file format).
fs::path cache_file(const fs::path& dir, const std::string& name, const std::string& identity) {
    const std::string key = hex(fnv1a(custom_map_exporter_script(), fnv1a(identity + "|v" + std::to_string(assets::custom_map::format_version))));
    return dir / (name + "-" + key + ".s3cm");
}
bool export_of(const std::string& file, const std::string& name) { // "<name>-<16 hex digits>.s3cm"
    return file.size() == name.size() + 1 + 16 + 5 && file.rfind(name + "-", 0) == 0 && file.ends_with(".s3cm");
}
// A path as one string that two spellings of it share: no \\?\ prefix, '/' separators, lower case (an export names its .blend as
// Blender was given it).
std::string path_key(const fs::path& p) { return lower(io::plain_path(p).lexically_normal().generic_string()); }
// Whether `file`, an export named for the stem of `blend`, is an export of that .blend: its INFO names that .blend, or a .blend
// that is no longer there (the map was moved or renamed). Maps of one name in different folders (maps\a\MAP.blend,
// maps\b\MAP.blend) share the stem of their exports' names; each keeps its own exports. An export that cannot be read: true
// (anyone's to replace).
bool export_belongs(const fs::path& file, const fs::path& blend) {
    std::string named;
    try { named = assets::custom_map::load(file, true).blend; } catch (const std::exception&) { return true; }
    if (named.empty()) return true;
    const fs::path source(std::u8string(named.begin(), named.end())); // (the exporter writes UTF-8)
    if (path_key(source) == path_key(blend)) return true;
    std::error_code ec;
    return !io::is_regular_file(source, ec);
}
} // namespace

namespace {
// The exports of a .blend in the cache: the current one first, then any other of its own (export_belongs).
std::vector<fs::path> exports_of(const fs::path& blend_in, const fs::path& cache_dir) {
    std::error_code ec;
    const fs::path blend = fs::absolute(blend_in, ec).lexically_normal();
    const fs::path dir = fs::absolute(cache_dir, ec);
    const std::string name = blend.stem().string();
    std::vector<fs::path> out;
    if (is_map_pack(blend)) return out; // (a pack is no export: map_pack.hpp reads it)
    std::string current_key;
    if (const auto identity = custom_map_identity(blend); !identity.empty())
        if (const auto current = cache_file(dir, name, identity); io::is_regular_file(current, ec)) { out.push_back(current); current_key = path_key(current); }
    for (io::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (export_of(it->path().filename().string(), name) && path_key(it->path()) != current_key && export_belongs(it->path(), blend)) out.push_back(it->path());
    return out;
}

// The .blend identities (custom_map_identity) whose export failed this run, or that refresh_custom_map_export tried: not run again
// until the .blend is saved again.
std::mutex& tried_lock() { static std::mutex lock; return lock; }
std::set<std::string>& tried_exports() { static std::set<std::string> tried; return tried; }

// Blender run on `blend` in the background with the exporter built into the exe, writing `cache` (cache_file of its name and
// identity); this map's other exports in `dir` (another save, an older exporter) are removed once it has, never before (a failed
// export leaves the last one for the lists). The seconds it took. Throws CustomMapError: the exporter's own words when it ran.
double export_blend(const fs::path& blend, const std::string& name, const fs::path& dir, const fs::path& cache, const CustomMapSettings& settings) {
    const auto say = [&](const std::string& line) { if (settings.log) settings.log(line); };
    std::error_code ec;
    const auto blender = find_blender(settings.blender);
    if (!blender)
        throw CustomMapError("Blender was not found. Custom maps are read from their .blend files with Blender: install it from blender.org, or put "
                             "the path to blender.exe in config.ini (blender = ...).");
    const std::string script = custom_map_exporter_script();
    const fs::path script_file = dir / "export_map.py";
    if (read_text(script_file) != script) {
        io::ofstream out(script_file, std::ios::binary | std::ios::trunc);
        out.write(script.data(), static_cast<std::streamsize>(script.size()));
        if (!out) throw CustomMapError("The map exporter could not be written to " + script_file.string() + ".");
    }
    const fs::path log = dir / (name + "-export.log");
    say("CUSTOM_MAP exporting " + blend.string() + " with " + io::plain_path(*blender).string());
    const auto began = std::chrono::steady_clock::now();
    std::string error;
    const std::wstring command = custom_map_export_command(*blender, blend, script_file, cache);
    const auto code = run_hidden(command, log, settings.timeout_seconds, error);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    // The exporter's own lines (S3MAP ...) say what went wrong in words meant for the player.
    std::string reason, last;
    bool exporter_ran = false;
    {
        std::istringstream lines(read_text(log));
        for (std::string line; std::getline(lines, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("S3MAP", 0) != 0) continue;
            exporter_ran = true;
            say("CUSTOM_MAP " + line);
            if (line.rfind("S3MAP ERROR: ", 0) == 0) reason += (reason.empty() ? "" : " ") + line.substr(13);
            if (line.rfind("S3MAP FAILED: ", 0) == 0) last = line.substr(14);
        }
    }
    if (!code) throw CustomMapError(error, log);
    if (*code != 0 || !io::is_regular_file(cache, ec)) {
        // Blender gives up before the exporter runs when it cannot read the file at all.
        if (reason.empty() && !exporter_ran) reason = "Blender could not open the file. It is damaged, or it was saved with a newer Blender than the one installed.";
        if (reason.empty()) reason = !last.empty() && last != "fix the errors above" ? last : "Blender stopped with code " + std::to_string(*code) + ".";
        throw CustomMapError("The map " + name + " could not be read from its .blend: " + reason + " (details: " + log.string() + ")", log);
    }
    // older exports of this map (another save of the .blend, an older exporter) are of no use any more
    const std::string kept = path_key(cache);
    for (io::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (export_of(it->path().filename().string(), name) && path_key(it->path()) != kept && export_belongs(it->path(), blend)) {
            std::error_code removed;
            io::remove(it->path(), removed);
        }
    say("CUSTOM_MAP exported in " + std::to_string(static_cast<int>(seconds * 1000.0)) + " ms -> " + cache.string());
    return seconds;
}
} // namespace

bool refresh_custom_map_export(const fs::path& blend_in, const CustomMapSettings& settings) {
    const auto say = [&](const std::string& line) { if (settings.log) settings.log(line); };
    std::error_code ec;
    if (is_map_pack(blend_in) || is_skaterxl_map(blend_in)) return false;
    const fs::path blend = fs::absolute(blend_in, ec).lexically_normal();
    const std::string identity = custom_map_identity(blend);
    if (identity.empty()) return false;
    const fs::path dir = fs::absolute(settings.cache_dir, ec);
    const std::string name = blend.stem().string();
    const fs::path current = cache_file(dir, name, identity);
    if (io::is_regular_file(current, ec)) return false;      // its export is current
    if (exports_of(blend, settings.cache_dir).empty()) return false; // never loaded: it is exported when it is
    {
        std::lock_guard guard(tried_lock());
        if (!tried_exports().insert(identity).second) return false; // tried this run: the .blend has not been saved since
    }
    say("CUSTOM_MAP " + name + " was saved after its last export (" + blend.string() + "): exporting it again for the lists");
    try {
        export_blend(blend, name, dir, current, settings);
        return true;
    } catch (const CustomMapError& e) {
        say(std::string("CUSTOM_MAP ") + e.what() + " The lists keep its last export.");
    }
    return false;
}

namespace {
// A Skater XL map's picture file: the image beside it with its name (+ .png / .jpg), else the only image in its folder (mod.io
// puts one beside each map); empty when it has none.
fs::path skaterxl_picture_file(const fs::path& map) {
    std::error_code ec;
    fs::path image;
    for (const char* ext : {".png", ".jpg", ".jpeg"}) {
        fs::path candidate = map;
        candidate += ext;
        if (io::is_regular_file(candidate, ec)) { image = candidate; break; }
    }
    if (image.empty()) {
        std::vector<fs::path> images;
        for (io::directory_iterator it(map.parent_path(), ec), end; !ec && it != end; it.increment(ec)) {
            const auto ext = lower(it->path().extension().string());
            if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") images.push_back(it->path());
        }
        if (images.size() == 1) image = images.front();
    }
    return image;
}
// An image file decoded with Windows' own codecs, at most `max_side` pixels a side. Rows top-down, RGBA8.
std::optional<assets::custom_map::Texture> picture_from_image(const fs::path& image, double max_side);
// A Skater XL map's picture (skaterxl_picture_file), at most 512 pixels a side.
std::optional<assets::custom_map::Texture> skaterxl_picture(const fs::path& map) {
    const fs::path image = skaterxl_picture_file(map);
    if (image.empty()) return std::nullopt;
    return picture_from_image(image, 512.0);
}
std::optional<assets::custom_map::Texture> picture_from_image(const fs::path& image, double max_side) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::optional<assets::custom_map::Texture> out;
    {
        using Microsoft::WRL::ComPtr;
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICBitmapScaler> scaler;
        ComPtr<IWICFormatConverter> converter;
        UINT w = 0, h = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) &&
            SUCCEEDED(factory->CreateDecoderFromFilename(io::long_path(image).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
            SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&w, &h)) && w && h) {
            const double fit = std::min(1.0, max_side / std::max(w, h));
            const UINT fw = std::max(1u, static_cast<UINT>(w * fit + 0.5)), fh = std::max(1u, static_cast<UINT>(h * fit + 0.5));
            std::vector<std::uint8_t> pixels(std::size_t(fw) * fh * 4);
            if (SUCCEEDED(factory->CreateBitmapScaler(&scaler)) && SUCCEEDED(scaler->Initialize(frame.Get(), fw, fh, WICBitmapInterpolationModeFant)) &&
                SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
                SUCCEEDED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
                SUCCEEDED(converter->CopyPixels(nullptr, fw * 4, static_cast<UINT>(pixels.size()), pixels.data()))) {
                assets::custom_map::Texture t;
                t.name = "skaterxl_picture";
                t.width = fw;
                t.height = fh;
                t.rgba = std::move(pixels);
                out = std::move(t);
            }
        }
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return out;
}
} // namespace

std::optional<assets::custom_map::Texture> custom_map_picture(const fs::path& blend, const fs::path& cache_dir) {
    if (is_skaterxl_map(blend)) return skaterxl_picture(blend);
    if (is_map_pack(blend)) {
        try { return read_map_pack(blend, true, map_pack_key()).picture; } catch (const std::exception&) { return std::nullopt; }
    }
    for (const auto& file : exports_of(blend, cache_dir))
        if (auto picture = assets::custom_map::load_picture(file)) return picture;
    return std::nullopt;
}

std::vector<std::optional<assets::custom_map::Texture>> custom_map_pictures(const std::vector<fs::path>& maps, const fs::path& cache_dir) {
    // HOST speed (2026-11-26): every load lists every map with its picture (the Challenge Map's Locations, New Park); decoding the
    // 106 Skater XL maps' pictures one at a time was 3.3 s of each load. Kept for the run, keyed by the image file and its time.
    struct Kept { fs::path image; fs::file_time_type stamp; std::optional<assets::custom_map::Texture> picture; };
    static std::mutex lock;
    static std::map<fs::path, Kept> kept;
    std::vector<std::optional<assets::custom_map::Texture>> out(maps.size());
    std::vector<std::size_t> todo;
    std::vector<std::pair<fs::path, fs::file_time_type>> sources(maps.size());
    for (std::size_t i = 0; i < maps.size(); ++i) {
        if (!is_skaterxl_map(maps[i])) { out[i] = custom_map_picture(maps[i], cache_dir); continue; } // (.blend maps: their export's)
        std::error_code ec;
        sources[i].first = skaterxl_picture_file(maps[i]);
        if (!sources[i].first.empty()) sources[i].second = io::last_write_time(sources[i].first, ec);
        std::lock_guard guard(lock);
        if (const auto it = kept.find(maps[i]); it != kept.end() && it->second.image == sources[i].first && it->second.stamp == sources[i].second)
            out[i] = it->second.picture;
        else todo.push_back(i);
    }
    std::atomic<std::size_t> next{0};
    const auto work = [&] {
        for (std::size_t k; (k = next++) < todo.size();) {
            const auto i = todo[k];
            out[i] = sources[i].first.empty() ? std::nullopt : skaterxl_picture(maps[i]);
            std::lock_guard guard(lock);
            kept[maps[i]] = Kept{sources[i].first, sources[i].second, out[i]};
        }
    };
    std::vector<std::thread> pool;
    const auto threads = std::min<std::size_t>(std::clamp(std::thread::hardware_concurrency(), 1u, 8u), todo.size());
    for (std::size_t t = 1; t < threads; ++t) pool.emplace_back(work);
    work();
    for (auto& t : pool) t.join();
    return out;
}

assets::SkateTexture custom_map_grade_lut(const assets::custom_map::ColourGrade& g) {
    using V = std::array<double, 3>;
    const auto luma = [](const V& c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; };
    const auto apply = [](const double* m, const V& c) {
        return V{m[0] * c[0] + m[1] * c[1] + m[2] * c[2], m[3] * c[0] + m[4] * c[1] + m[5] * c[2], m[6] * c[0] + m[7] * c[1] + m[8] * c[2]};
    };
    // white balance: HDRP's ColorUtils.ColorBalanceToLMSCoeffs, applied in LMS (Unity's Colors.hlsl matrices)
    static constexpr double to_lms[9] = {3.90405e-1, 5.49941e-1, 8.92632e-3, 7.08416e-2, 9.63172e-1, 1.35775e-3, 2.31082e-2, 1.28021e-1, 9.36245e-1};
    static constexpr double from_lms[9] = {2.85847e+0, -1.62879e+0, -2.48910e-2, -2.10182e-1, 1.15820e+0, 3.24281e-4, -4.18120e-2, -1.18169e-1, 1.06867e+0};
    V balance{1.0, 1.0, 1.0};
    if (g.temperature != 0.f || g.tint != 0.f) {
        const double t1 = g.temperature / 65.0, t2 = g.tint / 65.0;
        const double x = 0.31271 - t1 * (t1 < 0.0 ? 0.1 : 0.05);
        const double y = 2.87 * x - 3.0 * x * x - 0.27509507 + t2 * 0.05;
        const double X = x / y, Y = 1.0, Z = (1.0 - x - y) / y;
        const V lms{0.7328 * X + 0.4296 * Y - 0.1624 * Z, -0.7036 * X + 1.6975 * Y + 0.0061 * Z, 0.0030 * X + 0.0136 * Y + 0.9834 * Z};
        balance = {0.949237 / lms[0], 1.03542 / lms[1], 1.08728 / lms[2]};
    }
    // contrast in LogC (ALEXA, HDRP's grading space) about its middle grey
    const auto to_logc = [](double v) { return v > 0.011361 ? 0.244161 * std::log10(5.555556 * v + 0.047996) + 0.386036 : 5.301883 * v + 0.092819; };
    const auto from_logc = [](double v) {
        return v > 5.301883 * 0.011361 + 0.092819 ? (std::pow(10.0, (v - 0.386036) / 0.244161) - 0.047996) / 5.555556 : (v - 0.092819) / 5.301883;
    };
    constexpr double kMidGrey = 0.4135884;
    const double contrast = g.contrast / 100.0 + 1.0, saturation = g.saturation / 100.0 + 1.0;
    // lift / gamma / gain: HDRP's ColorUtils.PrepareLiftGammaGain
    const auto prepare = [&](const std::array<float, 4>& v, double offset) {
        V c{v[0], v[1], v[2]};
        const double l = luma(c);
        for (auto& x : c) x = x - l + offset;
        return c;
    };
    const V lift = prepare(g.lift, g.lift[3]), gain = prepare(g.gain, g.gain[3] + 1.0);
    V inverse_gamma = prepare(g.gamma, g.gamma[3] + 1.0);
    for (auto& x : inverse_gamma) x = 1.0 / std::max(x, 1e-3);
    const V filter{std::pow(std::max(g.colour_filter[0], 0.f), 2.2), std::pow(std::max(g.colour_filter[1], 0.f), 2.2), std::pow(std::max(g.colour_filter[2], 0.f), 2.2)};
    const auto soft_light = [](double base, double blend) {
        return blend < 0.5 ? 2.0 * base * blend + base * base * (1.0 - 2.0 * blend) : std::sqrt(base) * (2.0 * blend - 1.0) + 2.0 * base * (1.0 - blend);
    };
    const auto grade = [&](V c) {
        for (auto& x : c) x = std::pow(x, 2.2);                    // the game's image to linear light
        c = apply(from_lms, [&] { V l = apply(to_lms, c); for (int k = 0; k < 3; ++k) l[static_cast<std::size_t>(k)] *= balance[static_cast<std::size_t>(k)]; return l; }());
        for (auto& x : c) x = from_logc((to_logc(x) - kMidGrey) * contrast + kMidGrey);
        for (int k = 0; k < 3; ++k) c[static_cast<std::size_t>(k)] = std::max(0.0, c[static_cast<std::size_t>(k)] * filter[static_cast<std::size_t>(k)]);
        if (g.split_toning) { // (in gamma space, as HDRP and Adobe do it)
            V gamma_c = c;
            for (auto& x : gamma_c) x = std::pow(x, 1.0 / 2.2);
            const double l = std::clamp(luma({std::clamp(gamma_c[0], 0.0, 1.0), std::clamp(gamma_c[1], 0.0, 1.0), std::clamp(gamma_c[2], 0.0, 1.0)}) + g.split_balance / 100.0, 0.0, 1.0);
            for (int k = 0; k < 3; ++k) {
                const auto i = static_cast<std::size_t>(k);
                gamma_c[i] = soft_light(gamma_c[i], 0.5 + (g.split_shadows[i] - 0.5) * (1.0 - l));
                gamma_c[i] = soft_light(gamma_c[i], 0.5 + (g.split_highlights[i] - 0.5) * l);
            }
            for (int k = 0; k < 3; ++k) c[static_cast<std::size_t>(k)] = std::pow(std::max(gamma_c[static_cast<std::size_t>(k)], 0.0), 2.2);
        }
        for (int k = 0; k < 3; ++k) {
            const auto i = static_cast<std::size_t>(k);
            const double v = c[i] * gain[i] + lift[i];
            c[i] = (v < 0.0 ? -1.0 : 1.0) * std::pow(std::abs(v), inverse_gamma[i]);
        }
        if (g.hue_shift != 0.f) { // a turn of the hue about the grey axis
            const double a = g.hue_shift * 3.14159265358979 / 180.0, cs = std::cos(a), sn = std::sin(a), k = (1.0 - cs) / 3.0, q = std::sqrt(1.0 / 3.0) * sn;
            const double m[9] = {cs + k, k - q, k + q, k + q, cs + k, k - q, k - q, k + q, cs + k};
            c = apply(m, c);
        }
        const double l = luma(c);
        for (auto& x : c) x = l + saturation * (x - l);
        for (auto& x : c) {
            x = std::max(x, 0.0);
            if (x > 0.8) x = 0.8 + 0.2 * std::tanh((x - 0.8) / 0.2); // (a shoulder: what HDRP's tone mapping does past white)
            x = std::pow(x, 1.0 / 2.2);
        }
        return c;
    };
    assets::SkateTexture out;
    out.name = "custom_map_grade";
    out.width = 1024;
    out.height = 32;
    out.rgba.resize(std::size_t{1024} * 32 * 4);
    for (std::uint32_t y = 0; y < 32; ++y)
        for (std::uint32_t z = 0; z < 32; ++z)
            for (std::uint32_t x = 0; x < 32; ++x) {
                const V c = grade({1.0 - y / 31.0, x / 31.0, z / 31.0}); // (bloom.frag: column g + 32 b, row 1 - r)
                auto* d = out.rgba.data() + (std::size_t{y} * 1024 + z * 32 + x) * 4;
                for (std::size_t k = 0; k < 3; ++k) d[k] = static_cast<std::uint8_t>(std::lround(std::clamp(c[k], 0.0, 1.0) * 255.0));
                d[3] = 255;
            }
    return out;
}

std::optional<assets::custom_map::File> custom_map_last_markers(const fs::path& blend, const CustomMapSettings& settings) {
    if (is_skaterxl_map(blend)) return std::nullopt; // (read only when loaded: listing ~200 bundles would read them all)
    if (is_map_pack(blend)) {
        try { return read_map_pack(blend, true, map_pack_key()); } catch (const std::exception&) { return std::nullopt; } // (a changed pack: not listed)
    }
    refresh_custom_map_export(blend, settings); // saved since its last export: the lists show it as saved
    for (const auto& file : exports_of(blend, settings.cache_dir))
        try { return assets::custom_map::load(file, true); } catch (const std::exception&) {}
    return std::nullopt;
}

std::shared_ptr<const CustomMapWorld> load_custom_map(const fs::path& blend_in, const CustomMapSettings& settings) {
    const auto say = [&](const std::string& line) { if (settings.log) settings.log(line); };
    std::error_code ec;
    const fs::path blend = fs::absolute(blend_in, ec).lexically_normal();
    if (!io::is_regular_file(blend, ec)) throw CustomMapError("The map " + blend_in.filename().string() + " was not found.");
    auto world = std::make_shared<CustomMapWorld>();
    world->name = blend.stem().string();
    world->blend = blend;
    world->identity = custom_map_identity(blend);
    world->watch = custom_map_watch(blend);
    if (is_map_pack(blend)) { // ==== map packs ==== the map as the game packed it, opened and checked: no Blender, no cache
        world->cache = blend;
        const auto began = std::chrono::steady_clock::now();
        try {
            world->file = read_map_pack(blend, false, map_pack_key());
        } catch (const std::exception& e) {
            throw CustomMapError("The map pack " + blend.filename().string() + " can't be played: " + e.what() + ".");
        }
        say("CUSTOM_MAP " + world->name + ": read from its map pack " + blend.string() + " in " +
            std::to_string(static_cast<int>(std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() * 1000.0)) + " ms (" +
            std::to_string(world->file.vertices.size()) + " vertices, " + std::to_string(world->file.textures.size()) + " textures)");
        if (world->file.vertices.empty()) throw CustomMapError("The map " + world->name + " has nothing to draw.");
        if (world->file.collision.empty()) throw CustomMapError("The map " + world->name + " has nothing to skate on (no solid mesh).");
        return world;
    }
    if (is_skaterxl_map(blend)) { // ==== Skater XL maps ==== read in place every load (no Blender, no cache)
        world->name = custom_map_name(blend);
        assets::skaterxl::LoadOptions options;
        options.log = settings.log;
        try {
            world->file = assets::skaterxl::load_map(blend, options);
        } catch (const std::exception& e) {
            throw CustomMapError("The Skater XL map " + world->name + " could not be read: " + e.what());
        }
        return world;
    }
    const fs::path dir = fs::absolute(settings.cache_dir, ec);
    io::create_directories(dir, ec);
    world->cache = cache_file(dir, world->name, world->identity);
    if (!io::is_regular_file(world->cache, ec)) {
        world->exported = true;
        try {
            world->export_seconds = export_blend(blend, world->name, dir, world->cache, settings);
        } catch (const CustomMapError&) {
            std::lock_guard guard(tried_lock()); // (the lists do not run it again until the .blend is saved again)
            tried_exports().insert(world->identity);
            throw;
        }
    } else say("CUSTOM_MAP " + world->name + ": the cached export is current (" + world->cache.filename().string() + ")");
    try {
        world->file = assets::custom_map::load(world->cache);
    } catch (const std::exception& e) {
        io::remove(world->cache, ec); // a damaged cache: the next load exports again
        throw CustomMapError("The map " + world->name + " could not be loaded: " + e.what());
    }
    if (world->file.vertices.empty()) throw CustomMapError("The map " + world->name + " has nothing to draw.");
    if (world->file.collision.empty()) throw CustomMapError("The map " + world->name + " has nothing to skate on (no solid mesh).");
    return world;
}

std::string custom_map_gameplay_hash(const fs::path& map, const fs::path& cache_dir) {
    // kept for the run by the file's identity (the online list asks for every map's at each start)
    static std::mutex lock;
    static std::map<std::string, std::string> kept;
    std::string source;
    if (is_map_pack(map)) source = custom_map_identity(map);
    else if (!is_skaterxl_map(map)) {
        const auto exports = exports_of(map, cache_dir);
        if (exports.empty()) return {};
        source = custom_map_identity(exports.front());
    } else return {};
    if (source.empty()) return {};
    {
        std::lock_guard guard(lock);
        if (const auto it = kept.find(source); it != kept.end()) return it->second;
    }
    std::string hash;
    try {
        hash = is_map_pack(map) ? map_pack_gameplay_hash(map, map_pack_key()) : gameplay_hash_of_export(exports_of(map, cache_dir).front());
    } catch (const std::exception&) { return {}; }
    std::lock_guard guard(lock);
    kept[source] = hash;
    return hash;
}

MapPackReport build_map_pack(const fs::path& blend_in, const fs::path& out, CustomMapSettings settings) {
    std::error_code ec;
    const fs::path blend = fs::absolute(blend_in, ec).lexically_normal();
    if (lower(blend.extension().string()) != ".blend") throw CustomMapError("Pack a map's .blend: " + blend.filename().string() + " is not one.");
    // Blender's export goes to a folder of its own, gone afterwards (the game's cache is not touched)
    const fs::path temp = fs::temp_directory_path(ec) / ("s3pack-" + std::to_string(GetCurrentProcessId()) + "-" +
                                                        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    settings.cache_dir = temp;
    struct Cleanup { fs::path dir; ~Cleanup() { std::error_code e; io::remove_all(dir, e); } } cleanup{temp};
    const auto world = load_custom_map(blend, settings);
    MapPackReport report;
    try {
        report = write_map_pack(world->cache, out, world->name, map_pack_key());
    } catch (const std::exception& e) {
        throw CustomMapError("The map " + world->name + " could not be packed: " + e.what() + ".");
    }
    report.picture = "Blender's view from above";
    // ==== the picture camera ==== a Map Picture camera (role "picture", the add-on's): this game, started again hidden on the new
    // pack, draws the map from it (--picture-camera); its screenshot becomes the pack's picture, the map lists' thumbnail
    const auto& objects = world->file.objects;
    if (std::none_of(objects.begin(), objects.end(), [](const auto& o) { return o.role == "picture"; })) return report;
    wchar_t self[MAX_PATH * 4];
    const DWORD n = GetModuleFileNameW(nullptr, self, static_cast<DWORD>(std::size(self)));
    if (!n || n >= std::size(self)) { report.picture += " (the game's own path was not found)"; return report; }
    const fs::path shot = temp / "picture.png", log = temp / "picture.log";
    io::create_directories(temp / "profile", ec);
    // (a profile and career save of its own: the picture run never touches the player's; its output goes to `log`, so the game
    // folder's last_run.log stays the player's last game's)
    const std::wstring command = quoted(fs::path(self)) + L" retail " + quoted(fs::absolute(out, ec)) +
                                 L" --physical-skater --hidden --mute-audio --no-controller --no-hud --picture-camera --frames 150 --window-size 1024x1024"
                                 L" --profile-dir " + quoted(temp / "profile") + L" --career-progress-save " + quoted(temp / "profile" / "career.s3host") +
                                 L" --screenshot " + quoted(shot);
    if (settings.log) settings.log("CUSTOM_MAP picture: drawing " + world->name + " from its Map Picture camera");
    std::string error;
    const auto code = run_hidden(command, log, 300, error);
    std::optional<assets::custom_map::Texture> picture;
    if (code && *code == 0 && io::is_regular_file(shot, ec)) picture = picture_from_image(shot, 512.0);
    if (!picture) {
        report.picture += " (the game could not draw it from the Map Picture camera" + (error.empty() ? std::string() : ": " + error) + ")";
        return report;
    }
    try {
        replace_map_pack_picture(out, *picture, map_pack_key());
        report.picture = "drawn in the game from the Map Picture camera (" + std::to_string(picture->width) + " x " + std::to_string(picture->height) + ")";
        report.bytes = io::file_size(out, ec);
    } catch (const std::exception& e) {
        report.picture += std::string(" (the game's picture could not be put in: ") + e.what() + ")";
    }
    return report;
}

std::vector<fs::path> find_custom_maps(const fs::path& dir) {
    std::vector<fs::path> out;
    std::error_code ec;
    // a Skater XL map file has no extension of its own (a dot in its name is part of the name): pictures, archives, notes and
    // the C# assemblies some maps carry beside them are not opened
    const auto skaterxl_candidate = [](const fs::path& p) {
        static const char* const skip[] = {".png", ".jpg", ".jpeg", ".txt", ".zip", ".dll", ".json", ".xml", ".rar", ".7z", ".pdb", ".data", ".md", ".blend1",
                                           ".s3cm", ".tmp"};
        const auto ext = lower(p.extension().string());
        return std::none_of(std::begin(skip), std::end(skip), [&](const char* e) { return ext == e; });
    };
    const auto add = [&](const fs::path& p) {
        std::error_code e;
        if (!io::is_regular_file(p, e)) return;
        const auto ext = lower(p.extension().string());
        if (ext == ".blend" || ext == ".s3map") { // (no \\?\ prefix: Blender is given this path)
            if (custom_map_newest(p) == p) out.push_back(io::plain_path(p)); // a .blend and its pack: the newer one
        } else if (skaterxl_candidate(p) && is_skaterxl_map(p)) out.push_back(io::plain_path(p));
    };
    const auto scan = [&](const fs::path& folder) {
        for (io::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->is_directory(ec)) {
                const auto name = lower(it->path().filename().string());
                if (name == "backup" || name == "__macosx") continue;
                std::error_code inner;
                for (io::directory_iterator sub(it->path(), inner), sub_end; !inner && sub != sub_end; sub.increment(inner)) add(sub->path());
            } else add(it->path());
        }
        ec.clear();
    };
    scan(dir);
    for (const auto& folder : skaterxl_map_folders()) scan(folder);
    // one file reached twice (a linked folder inside another linked folder, or the maps folder linked too): listed once
    std::set<std::string> seen;
    out.erase(std::remove_if(out.begin(), out.end(), [&](const fs::path& p) { return !seen.insert(lower(p.lexically_normal().string())).second; }),
              out.end());
    std::sort(out.begin(), out.end(), [](const fs::path& a, const fs::path& b) { return lower(custom_map_name(a)) < lower(custom_map_name(b)); });
    return out;
}

std::vector<std::array<std::int32_t, 18>> audio_surface_rows(const fs::path& db_big) {
    // the AudioSurfaceMap material table (viewer/src/grain_audio_assets.hpp reads the same rows for the wheels' sound)
    constexpr std::uint64_t kClass = 0xC1831BDB6CB1B1EAull, kCollection = 0xC489459A0C07D154ull, kField = 0x4CA607558B1CF440ull;
    std::vector<std::array<std::int32_t, 18>> out;
    try {
        const auto db = assets::shared_attrib_database(db_big);
        const auto* map = db->find_collection(kClass, kCollection);
        const auto field = map ? db->resolve_field(*map, kField) : std::nullopt;
        if (!field || !field->value || !field->value->array) return out;
        for (const auto row : field->value->array->items) {
            if (row.size() != 72) return {};
            std::array<std::int32_t, 18> words{};
            for (std::size_t i = 0; i < words.size(); ++i)
                words[i] = static_cast<std::int32_t>((std::uint32_t(row[i * 4]) << 24) | (std::uint32_t(row[i * 4 + 1]) << 16) | (std::uint32_t(row[i * 4 + 2]) << 8) | row[i * 4 + 3]);
            out.push_back(words);
        }
    } catch (const std::exception&) { return {}; }
    return out;
}

std::uint16_t custom_map_surface_word(std::string_view name, const std::vector<std::array<std::int32_t, 18>>& rows) {
    const auto& surface = assets::custom_map::surface(name);
    // the audio tag is the material row + 1 (seven bits; 0 = no material)
    std::uint32_t tag = 0;
    for (std::size_t row = 0; row < rows.size() && row < 126; ++row)
        if (rows[row][1] == surface.rolling) { tag = static_cast<std::uint32_t>(row) + 1; break; }
    return static_cast<std::uint16_t>((surface.physics << 7) | tag);
}

std::vector<Triangle> custom_map_collision(const CustomMapWorld& world, const fs::path& db_big, const std::function<void(const std::string&)>& log) {
    const auto say = [&](const std::string& line) { if (log) log(line); };
    const auto rows = audio_surface_rows(db_big);
    if (rows.empty()) say("CUSTOM_MAP the game's AudioSurfaceMap was not read from " + db_big.string() + ": surfaces have no sound");
    std::vector<std::uint16_t> words(world.file.materials.size());
    std::vector<std::size_t> used(world.file.materials.size());
    for (std::size_t m = 0; m < words.size(); ++m) words[m] = custom_map_surface_word(world.file.materials[m].surface, rows);
    std::vector<WorldBakeTriangle> in;
    in.reserve(world.file.collision.size());
    for (const auto& t : world.file.collision) {
        WorldBakeTriangle out;
        for (std::size_t k = 0; k < 3; ++k) out.points[k] = Vec3{t.points[k][0], t.points[k][1], t.points[k][2]};
        out.surface = (t.flags & 1u) ? static_cast<std::uint16_t>(6u << 7) : words[t.material]; // 1 = out of bounds: the respawn floor
        out.mesh = t.object;
        if (!(t.flags & 1u)) ++used[t.material];
        in.push_back(out);
    }
    ParkFuseStats stats;
    auto triangles = bake_world_collision(in, 0.02f, &stats);
    std::size_t out_of_bounds = 0;
    for (const auto& t : world.file.collision) out_of_bounds += t.flags & 1u;
    if (out_of_bounds) say("CUSTOM_MAP out of bounds: " + std::to_string(out_of_bounds) + " triangles of physics type 6 (touching them respawns the skater)");
    for (std::size_t m = 0; m < words.size(); ++m)
        if (used[m])
            say("CUSTOM_MAP surface " + world.file.materials[m].name + " = " + world.file.materials[m].surface + ": physics type " +
                std::to_string((words[m] >> 7) & 31) + ", audio tag " + std::to_string(words[m] & 127) + ", " + std::to_string(used[m]) + " triangles");
    say("CUSTOM_MAP collision: " + std::to_string(stats.triangles) + " triangles from " + std::to_string(in.size()) + " (" + std::to_string(stats.welded) +
        " vertices welded, " + std::to_string(stats.degenerate) + " degenerate, " + std::to_string(stats.coincident) + " coincident faces removed), edges " +
        std::to_string(stats.matched_edges) + " matched (" + std::to_string(stats.resting_edges) + " resting on a face) / " + std::to_string(stats.unmatched_edges) + " open");
    return triangles;
}

} // namespace skate3::viewer
