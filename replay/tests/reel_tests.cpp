// ==== skate.Reel ==== reel.hpp: the demos (and their subfolders) and saved replays in one list, newest first, with each one's map and
// length; a file this build cannot read, a folder named like a demo and other files are left out.
#include "skate3/replay/demo_file.hpp"
#include "skate3/replay/studio/bundle.hpp"
#include "skate3/replay/studio/reel.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << '\n';
    if (!ok) ++failures;
}
void write(const std::filesystem::path& f, const std::string& text) {
    std::filesystem::create_directories(f.parent_path());
    std::ofstream(f, std::ios::binary) << text;
}
} // namespace

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    using namespace skate3::replay::studio;
    const fs::path dir = argc > 1 ? fs::path(argv[1]) : fs::temp_directory_path() / "skate3_reel_tests";
    std::error_code ec;
    fs::remove_all(dir, ec);
    const auto demos = dir / "demos", replays = dir / "replay-edits";
    try {
        const auto now = fs::file_time_type::clock::now();
        const auto at = [&](const fs::path& f, int minutes_ago) { fs::last_write_time(f, now - std::chrono::minutes(minutes_ago)); };
        // a v2 demo's header: its map and clip (ticks at 60 a second); the reader stops at the ticks
        write(demos / "University-20261219-101500.s3demo", "S3DEMO 2\nbuild dev\nmap University.skate\nclip 600 3300\nticks\n");
        at(demos / "University-20261219-101500.s3demo", 30);
        write(demos / "PBs" / "pb-run.s3demo", "S3DEMO 2\nmap DownTown.skate\nclip 0 5400\nthumb ffd8a0\nticks\n"); // its picture (a JPEG in hex)
        at(demos / "PBs" / "pb-run.s3demo", 10);
        write(demos / "whole-run.s3demo", "S3DEMO 1\nmap University.skate\nticks\n"); // a v1 recording: no clip, no length
        at(demos / "whole-run.s3demo", 50);
        write(demos / "broken.s3demo", "not a demo\n");
        write(demos / "notes.txt", "S3DEMO 2\nmap University.skate\nticks\n");
        fs::create_directories(demos / "folder.s3demo");
        Bundle b;
        b.manifest = json::Value::object();
        b.manifest.set("format", "skate3-replay-project");
        b.manifest.set("name", "replay-2026-12-19_10-20-00");
        b.manifest.set("map", "Industrial.skate");
        b.manifest.set("seconds", 12.5);
        b.manifest.set("thumb", "0A0b");
        b.files.emplace_back("clip.s3demo", std::vector<std::uint8_t>{'x'});
        fs::create_directories(replays);
        write_bundle(replays / "my line.s3replay", b);
        at(replays / "my line.s3replay", 20);
        check(read_bundle_manifest(replays / "my line.s3replay").string("map") == "Industrial.skate", "a project's manifest alone");
        write(replays / "junk.s3replay", "S3REPLAY 1\nmanifest 99999\n{");

        const auto items = reel_list(demos, replays);
        check(items.size() == 4, "four readable items (" + std::to_string(items.size()) + ")");
        if (items.size() == 4) {
            check(items[0].name == "pb-run" && items[0].demo && items[0].map == "DownTown" && items[0].seconds == 90.0, "newest: the PBs subfolder's demo");
            check(items[0].thumb == std::vector<std::uint8_t>{0xff, 0xd8, 0xa0} && items[2].thumb.empty(), "a demo's picture (its thumb line)");
            check(items[1].name == "my line" && !items[1].demo && items[1].map == "Industrial" && items[1].seconds == 12.5, "then the saved replay");
            check(items[1].thumb == std::vector<std::uint8_t>{0x0a, 0x0b}, "a replay's picture (its manifest's thumb)");
            check(items[2].name == "University-20261219-101500" && items[2].map == "University" && items[2].seconds == 45.0, "then a demo with its clip");
            check(items[3].name == "whole-run" && items[3].seconds < 0.0, "a v1 demo has no length");
        }
        namespace demo = skate3::replay::demo;
        check(demo::to_hex(std::vector<std::uint8_t>{0x00, 0x7f, 0xff}) == "007fff" && demo::from_hex("zz").empty() && demo::from_hex("abc").empty(),
              "hex both ways, bad text empty");
        check(reel_length_text(90.0) == "1 min 30 s" && reel_length_text(45.0) == "45 s" && reel_length_text(-1.0).empty(), "length text");
        check(reel_list(dir / "none", dir / "none").empty(), "missing folders: nothing");
    } catch (const std::exception& e) {
        check(false, std::string("threw: ") + e.what());
    }
    fs::remove_all(dir, ec);
    std::cout << (failures ? "FAILED" : "all reel tests passed") << '\n';
    return failures ? 1 : 0;
}
