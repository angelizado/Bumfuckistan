// SPDX-License-Identifier: GPL-3.0-only
// ==== skate.Reel ==== reel.hpp. HOST (Community Edition).
#include "skate3/replay/studio/reel.hpp"

#include "skate3/io/long_path.hpp"
#include "skate3/replay/demo_file.hpp"
#include "skate3/replay/studio/bundle.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace skate3::replay::studio {

namespace {
std::string lower_extension(const std::filesystem::path& f) {
    auto e = f.extension().string();
    for (auto& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return e;
}
void add_demos(const std::filesystem::path& folder, std::vector<ReelItem>& out) {
    std::error_code ec;
    for (skate3::io::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const auto f = folder / it->path().filename();
        std::error_code e2;
        if (lower_extension(f) != ".s3demo" || skate3::io::is_directory(f, e2)) continue;
        try {
            const auto h = demo::read(f, true).header;
            ReelItem item;
            item.file = f;
            item.name = f.stem().string();
            item.map = std::filesystem::path(h.map).stem().string();
            if (h.clip && h.clip->second > h.clip->first) item.seconds = static_cast<double>(h.clip->second - h.clip->first) / 60.0;
            item.written = skate3::io::last_write_time(f, e2);
            item.thumb = h.thumb;
            out.push_back(std::move(item));
        } catch (const std::exception&) {} // not a demo this build reads
    }
}
} // namespace

std::vector<ReelItem> reel_list(const std::filesystem::path& demos, const std::filesystem::path& replays) {
    std::vector<ReelItem> out;
    add_demos(demos, out);
    std::error_code ec;
    for (skate3::io::directory_iterator it(demos, ec), end; !ec && it != end; it.increment(ec)) { // its subfolders (PBs ...), as Load Demo
        const auto d = demos / it->path().filename();
        std::error_code e2;
        if (skate3::io::is_directory(d, e2) && lower_extension(d) != ".s3demo") add_demos(d, out);
    }
    for (skate3::io::directory_iterator it(replays, ec), end; !ec && it != end; it.increment(ec)) {
        const auto f = replays / it->path().filename();
        std::error_code e2;
        if (lower_extension(f) != kProjectSuffix || skate3::io::is_directory(f, e2)) continue;
        try {
            const auto m = read_bundle_manifest(f);
            if (m.string("format") != "skate3-replay-project") continue;
            ReelItem item;
            item.demo = false;
            item.file = f;
            item.name = f.stem().string(); // Load Replay's label (the manifest's name is the one it was saved under)
            item.map = std::filesystem::path(m.string("map")).stem().string();
            item.seconds = m.number("seconds", -1.0);
            item.thumb = demo::from_hex(m.string("thumb"));
            item.written = skate3::io::last_write_time(f, e2);
            out.push_back(std::move(item));
        } catch (const std::exception&) {}
    }
    std::stable_sort(out.begin(), out.end(), [](const ReelItem& a, const ReelItem& b) { return a.written > b.written; });
    return out;
}

std::string reel_length_text(double seconds) {
    return seconds < 0.0 ? std::string() : demo::length_text(static_cast<std::uint64_t>(std::llround(seconds * 60.0)));
}

} // namespace skate3::replay::studio
