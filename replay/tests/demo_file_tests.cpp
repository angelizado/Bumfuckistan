// ==== demo files ==== demo_file.hpp: what is written comes back exactly (every float by its bits), a file cut short is
// read but marked incomplete, and a damaged or foreign file is refused.
#include "skate3/replay/demo_file.hpp"
#include "skate3/replay/history.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << '\n';
    if (!ok) ++failures;
}
bool throws(const std::filesystem::path& path) {
    try { (void)skate3::replay::demo::read(path); } catch (const std::runtime_error&) { return true; }
    return false;
}
} // namespace

int main() {
    namespace demo = skate3::replay::demo;
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "skate3_demo_file_tests";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    try {
        demo::Header header;
        header.build = "776197";
        header.map = "University.skate";
        header.physics = "hardcore";
        header.living_world = true;
        header.spawn = "294.640991,74.1171036,-432.601013";
        header.yaw = "114.540504";
        header.set("truck", "3e99999a");
        header.set("gestures", "18 7 12 10");
        header.set("stance", "regular");
        header.set("stance", "goofy"); // a key set twice keeps its place and the last value
        header.profile = "select\tArm\te58daa03f74c4aa1\t000053f903e38817\nscalar\ttruck\t0.7\nmale\t1\n";

        std::vector<demo::Row> rows;
        const demo::Basis a{{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}};
        const demo::Basis b{{{0.70710678f, 0.f, -0.70710678f}, {1e-9f, 0.99999994f, -0.f}, {0.70710678f, 3.4e-38f, 0.70710678f}}};
        for (int i = 0; i < 300; ++i) {
            demo::Row r;
            r.buttons = static_cast<std::uint16_t>(i * 257);
            r.left_trigger = static_cast<std::uint8_t>(i);
            r.right_trigger = static_cast<std::uint8_t>(255 - i % 256);
            r.left_x = static_cast<std::int16_t>(-32768 + i * 200);
            r.left_y = static_cast<std::int16_t>(32767 - i * 100);
            r.right_x = static_cast<std::int16_t>(i % 2 ? -1 : 1);
            r.right_y = static_cast<std::int16_t>(i * 7 - 1000);
            r.subtype_7 = i % 5 == 0;
            r.push = i % 3 ? 0.f : 1.f;
            r.steer = std::nextafter(static_cast<float>(i) / 300.f, 2.f);
            r.brake = i == 17 ? -0.f : i == 18 ? std::numeric_limits<float>::denorm_min() : 0.25f;
            if (i >= 2) r.camera = i < 100 || i % 4 ? a : b; // none for two ticks, then runs of the same basis and changes
            r.hash = 0x9e3779b97f4a7c15ull * static_cast<std::uint64_t>(i + 1);
            rows.push_back(r);
        }
        demo::Teleport first;
        first.tick = 0;
        for (std::size_t i = 0; i < 16; ++i) first.transform[i] = static_cast<float>(i) * 1.1f - 3.f;
        first.stance = 1;
        first.offboard = true;
        first.score = 100.f;
        demo::Teleport second = first;
        second.tick = 250;
        second.transform[13] = 74.1525f;
        second.stance = 0;
        second.offboard = false;
        second.on_board = true;

        const fs::path whole = dir / "whole.s3demo";
        {
            demo::Writer w;
            check(w.open(whole, header), "a demo file opens for writing");
            w.teleport(first);
            for (std::size_t i = 0; i < rows.size(); ++i) {
                if (i == 250) w.teleport(second);
                w.row(rows[i]);
            }
            check(w.ticks() == 300, "the writer counts its ticks");
        } // closed here: the end line
        const demo::File back = demo::read(whole);
        check(back.header == header, "the header comes back: build, map, play mode, living world, spawn text, set-up, profile text");
        check(back.header.settings.size() == 3 && back.header.setting("stance") && *back.header.setting("stance") == "goofy" &&
              *back.header.setting("gestures") == "18 7 12 10" && !back.header.setting("wheel"), "the set-up lines: by key, values with spaces");
        check(back.rows.size() == rows.size() && back.rows == rows, "all 300 tick rows come back bit for bit (pad, push / steer / brake, camera, checksum)");
        check(back.rows[0].camera == std::nullopt && back.rows[2].camera == a && back.rows[100].camera == b, "the camera basis: none, repeated and changed");
        check(demo::bits(back.rows[17].brake) == 0x80000000u && demo::bits(back.rows[18].brake) == 1u, "minus zero and the smallest float keep their bits");
        check(back.teleports.size() == 2 && back.teleports[0] == first && back.teleports[1] == second, "both teleports come back with their ticks");
        check(back.complete, "a closed recording is complete");
        check(demo::read(whole, true).rows.empty() && demo::read(whole, true).header == header, "header only: no rows are read");

        // cut short (the game closed mid-recording): readable, not complete
        std::string text;
        {
            std::ifstream in(whole, std::ios::binary);
            text.assign(std::istreambuf_iterator<char>(in), {});
        }
        const auto cut_at = text.rfind("\nt ", text.size() / 2);
        const fs::path cut = dir / "cut.s3demo";
        std::ofstream(cut, std::ios::binary) << text.substr(0, cut_at + 1);
        const demo::File partial = demo::read(cut);
        check(!partial.complete && !partial.rows.empty() && partial.rows.size() < rows.size() && partial.rows.back() == rows[partial.rows.size() - 1],
              "a recording cut short reads up to its last whole row and is marked incomplete (" + std::to_string(partial.rows.size()) + " rows)");

        // refused
        std::ofstream(dir / "foreign.s3demo", std::ios::binary) << "# Skate 3 native pad recording\n0 pad 0 0 0 0 0 0 0\n";
        check(throws(dir / "foreign.s3demo"), "a file that is not a demo is refused");
        std::ofstream(dir / "newer.s3demo", std::ios::binary) << "S3DEMO 3\nticks\nend 0\n";
        check(throws(dir / "newer.s3demo"), "another format version is refused");
        std::string damaged = text;
        damaged.replace(damaged.find("\nt ") + 3, 4, "zz q");
        std::ofstream(dir / "damaged.s3demo", std::ios::binary) << damaged;
        check(throws(dir / "damaged.s3demo"), "a damaged tick row is refused");
        std::string short_end = text;
        short_end.replace(short_end.rfind("end 300"), 7, "end 299");
        std::ofstream(dir / "count.s3demo", std::ios::binary) << short_end;
        check(throws(dir / "count.s3demo"), "an end line that disagrees with the rows is refused");
        check(throws(dir / "missing.s3demo"), "a missing file is refused");

        check(demo::length_text(59) == "0 s" && demo::length_text(60 * 83) == "1 min 23 s", "length text");
        check(demo::text_identity("a") != demo::text_identity("b") && demo::text_identity(header.profile) == demo::text_identity(back.header.profile), "the profile identity");

        { // ==== Realistic Mod ==== a "set" line changed during the run (its realistic_changes) is in every clip the history gives
            demo::History h;
            demo::Header start = header;
            start.set("realistic", "on,gravity=3fa00000");
            h.begin(start);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            h.set_setting("realistic_changes", "5=off");
            const auto clip = h.copy_clip(0, 10);
            check(clip && clip->header.setting("realistic") && *clip->header.setting("realistic") == "on,gravity=3fa00000" &&
                      clip->header.setting("realistic_changes") && *clip->header.setting("realistic_changes") == "5=off",
                  "a history's changed set line (the Realistic Mod's changes) is in its clips, the start's line kept");
        }

        // ---- version 2: a clip of a history (binary ticks, packed) ----
        demo::Header clip_header = header;
        clip_header.clip = std::make_pair(std::uint64_t{120}, std::uint64_t{240});
        clip_header.checks_every = 60;
        clip_header.unverifiable = "a challenge ran";
        clip_header.owner = {0x01, 0xab, 0x00, 0xff}; // ==== demo owner ==== the sealed box's bytes, as hex
        std::vector<std::uint8_t> track(5000);
        for (std::size_t i = 0; i < track.size(); ++i) track[i] = static_cast<std::uint8_t>(i * 7 % 251);
        const std::vector<demo::Teleport> events{first, second};
        // ==== round events ==== an online round's hold, wipeout limit, set and play area (and a kind this build does not know)
        const std::vector<demo::Note> notes{{3, "hold", "1"}, {40, "bail_limit", "40a00000"}, {41, "round_set", "c_2a_02_jam_branded|c_2a_02_jam_branded_props"},
                                            {42, "bounds", "online_fs_svm_waterfront"}, {50, "hold", "0"}, {60, "some_newer_kind", "with  spaces kept"},
                                            {300, "hold", "1"}};
        const fs::path v2 = dir / "clip.s3demo";
        std::string error;
        check(demo::save(v2, clip_header, rows, events, notes, track, &error), "a v2 clip is written (" + error + ")");
        check(!fs::exists(dir / "clip.s3demo.part"), "no part file is left");
        const demo::File clip = demo::read(v2);
        check(clip.header == clip_header, "the v2 header comes back: clip range, checks, why it cannot be verified, the owner line");
        check(clip.rows.size() == rows.size() && clip.complete, "every tick of the history comes back, complete");
        bool same = true, kept = true;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const auto& r = rows[i];
            const auto& c = clip.rows[i];
            same = same && c.buttons == r.buttons && c.left_trigger == r.left_trigger && c.right_trigger == r.right_trigger && c.left_x == r.left_x &&
                   c.left_y == r.left_y && c.right_x == r.right_x && c.right_y == r.right_y && c.subtype_7 == r.subtype_7 && demo::bits(c.push) == demo::bits(r.push) &&
                   demo::bits(c.steer) == demo::bits(r.steer) && demo::bits(c.brake) == demo::bits(r.brake) && c.camera == r.camera;
            const bool want = (i >= 120 && i < 240) || (i + 1) % 60 == 0 || i + 1 == rows.size();
            kept = kept && c.checked == want && (!want || c.hash == r.hash);
        }
        check(same, "the pads, controls and camera bases come back bit for bit");
        check(kept, "checksums: every tick inside the clip, every 60th and the last outside it");
        check(clip.teleports.size() == 2 && clip.teleports[0] == first && clip.teleports[1] == second, "the events come back");
        check(clip.notes.size() == notes.size() - 1 && std::equal(clip.notes.begin(), clip.notes.end(), notes.begin()),
              "the round events come back in order, values with their spaces; one past the last row is not written");
        { // ==== demo seals ==== a build without the key makes and checks none; with it a live run's clips are sealed, and a changed
          // byte, another build's key or a missing seal line fail
            check(!demo::can_seal() && demo::check_seal(v2) == demo::Seal::no_key, "a build without the seal key checks no seal");
            demo::SealKey key{};
            for (std::size_t i = 0; i < key.size(); ++i) key[i] = static_cast<std::uint8_t>(i * 13 + 1);
            demo::set_seal_key(key);
            check(demo::check_seal(v2) == demo::Seal::none, "a file saved without a seal is not sealed");
            const fs::path sealed = dir / "sealed.s3demo";
            check(demo::save(sealed, clip_header, rows, events, notes, track, &error, true), "a sealed clip is written (" + error + ")");
            check(demo::check_seal(sealed) == demo::Seal::valid, "its seal holds");
            const auto reread = demo::read(sealed);
            check(reread.header == clip_header && reread.rows.size() == rows.size() && reread.complete, "a sealed file reads as before (the seal line is skipped)");
            std::string bytes;
            { std::ifstream in(sealed, std::ios::binary); bytes.assign(std::istreambuf_iterator<char>(in), {}); }
            const auto write = [](const fs::path& p, const std::string& b) { std::ofstream out(p, std::ios::binary | std::ios::trunc); out << b; };
            auto changed = bytes;
            changed[changed.find("hardcore") + 7] = 'f';
            write(dir / "changed.s3demo", changed);
            check(demo::check_seal(dir / "changed.s3demo") == demo::Seal::broken, "one byte changed breaks the seal");
            write(dir / "stripped.s3demo", bytes.substr(0, bytes.size() - 70)); // "seal " + 64 hex digits + newline
            check(demo::check_seal(dir / "stripped.s3demo") == demo::Seal::none, "the seal line taken off: not sealed");
            auto other = key;
            other[0] ^= 1;
            demo::set_seal_key(other);
            check(demo::check_seal(sealed) == demo::Seal::broken, "another build's key does not hold it");
            demo::set_seal_key(key);
            demo::History h;
            h.begin(header, true);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            const auto live = demo::History::write_clip(*h.copy_clip(0, 10), dir / "live.s3demo");
            check(live.ok && live.sealed && demo::check_seal(dir / "live.s3demo") == demo::Seal::valid, "a live run's clip is sealed");
            h.begin(header);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            const auto scripted = demo::History::write_clip(*h.copy_clip(0, 10), dir / "scripted.s3demo");
            check(scripted.ok && !scripted.sealed && demo::check_seal(dir / "scripted.s3demo") == demo::Seal::none, "a run not begun sealable writes no seal");
            demo::set_seal_key({});
        }
        { // a history keeps its round events and gives them to every clip; a new run starts without them
            demo::History h;
            h.begin(header);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            h.note(demo::Note{2, "hold", "1"});
            h.note(demo::Note{8, "hold", "0"});
            const auto c = h.copy_clip(5, 10);
            check(c && c->notes.size() == 2 && c->notes[1] == demo::Note{8, "hold", "0"}, "a clip carries the history's round events");
            h.begin(header);
            check(h.notes().empty(), "a new run's history has no round events");
        }
        { // the HUD's notes before a clip: per kind only from its last full value on (a '+' value changes the one before it)
            demo::History h;
            h.begin(header);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            const std::vector<demo::Note> all{{0, "hud_dpo", "1|0|0|#|0|1"}, {1, "hold", "1"}, {1, "hud_trick", "k 1,2"}, {2, "hud_dpo", "-"},
                                              {3, "hud_trick", "+0=5"}, {4, "hud_trick", "k 7,8"}, {4, "hud_trick", "+1=9"}, {6, "hud_dpo", "1|5|0|#|0|1"},
                                              {7, "hud_trick", "+0=6"}};
            for (const auto& n : all) h.note(n);
            const auto c = h.copy_clip(5, 10);
            const std::vector<demo::Note> hud_kept{{1, "hold", "1"}, {2, "hud_dpo", "-"}, {4, "hud_trick", "k 7,8"}, {4, "hud_trick", "+1=9"},
                                               {6, "hud_dpo", "1|5|0|#|0|1"}, {7, "hud_trick", "+0=6"}};
            check(c && c->notes == hud_kept, "a clip keeps of the HUD notes before it only what its first tick shows, the round events all");
            check(h.notes().size() == all.size(), "the history itself keeps them all");
        }
        check(clip.track == track, "the presentation track comes back");
        check(demo::read(v2, true).rows.empty() && demo::read(v2, true).header == clip_header, "v2 header only: no rows");
        const auto raw_ticks = demo::encode_rows(rows, clip_header.clip, 60);
        check(demo::decode_rows(raw_ticks).size() == rows.size(), "the binary ticks decode to as many rows");
        // a long quiet history (the pad still, no camera reads): a tick is a byte or so, and packs to almost nothing
        std::vector<demo::Row> quiet(216000);
        for (std::size_t i = 0; i < quiet.size(); ++i) quiet[i].hash = 0x9e3779b97f4a7c15ull * i;
        const auto quiet_raw = demo::encode_rows(quiet, std::make_pair(std::uint64_t{208800}, std::uint64_t{216000}), 60);
        const auto quiet_packed = demo::pack(quiet_raw);
        std::cout << "  an hour of a still pad: " << quiet_raw.size() << " bytes raw, " << quiet_packed.size() << " packed\n";
        check(quiet_raw.size() < 216000 * 2 + 7200 * 8 + 3600 * 8 + 64 && quiet_packed.size() < quiet_raw.size(), "an hour of a still pad is small");
        check(demo::unpack(quiet_packed, quiet_raw.size()) == quiet_raw, "LZMS round trip");
        std::string v2text;
        { std::ifstream in(v2, std::ios::binary); v2text.assign(std::istreambuf_iterator<char>(in), {}); }
        std::string broken = v2text;
        const auto data_at = broken.find("data lzms ");
        broken[broken.find('\n', data_at) + 20] ^= 0x5A;
        std::ofstream(dir / "broken.s3demo", std::ios::binary) << broken;
        check(throws(dir / "broken.s3demo"), "damaged packed ticks are refused");
        std::ofstream(dir / "cutv2.s3demo", std::ios::binary) << v2text.substr(0, v2text.find('\n', data_at) + 40);
        check(throws(dir / "cutv2.s3demo"), "a v2 file cut inside its ticks is refused");

        // ==== demo names ==== Rename Demo's typed name as a file name
        std::string why;
        check(demo::History::clean_name("  My Best Line  ") == std::string("My Best Line"), "a typed name keeps its words, trimmed");
        check(demo::History::clean_name("kickflip.") == std::string("kickflip") && demo::History::clean_name("v1.2 line") == std::string("v1.2 line"),
              "trailing dots go (Windows drops them), dots inside stay");
        check(!demo::History::clean_name("   ", &why) && why == "the name is empty", "an empty name is refused");
        check(!demo::History::clean_name("a/b", &why) && why == "a file name cannot hold /" && !demo::History::clean_name("what?"),
              "characters a file name cannot hold are refused");
        check(!demo::History::clean_name("con") && !demo::History::clean_name("COM3") && !demo::History::clean_name("nul.txt") &&
                  demo::History::clean_name("COM10") && demo::History::clean_name("console"),
              "Windows device names are refused, longer names that start like them are not");
    } catch (const std::exception& e) {
        std::cout << "  FAIL exception: " << e.what() << '\n';
        ++failures;
    }
    fs::remove_all(dir, ec);
    std::cout << (failures ? "demo_file_tests FAILED\n" : "demo_file_tests passed\n");
    return failures ? 1 : 0;
}
