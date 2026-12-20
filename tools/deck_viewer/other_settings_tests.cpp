// ==== Game Settings > Mods > Other ==== Units for other_settings.hpp (the page's widgets, value lists and labels) and config.ini's msaa
// key (read, bad values, the write-back the Anti-Aliasing row does, read back as the next map does).
#include "other_settings.hpp"
#include "playtest_config.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace os = other_settings;
namespace pc = playtest_config;
namespace {
unsigned checks{};
void require(bool b, const std::string& message) { ++checks; if (!b) throw std::runtime_error(message); }
std::string read_bytes(const std::filesystem::path& p) { std::ifstream in(p, std::ios::binary); std::ostringstream s; s << in.rdbuf(); return s.str(); }
void write_bytes(const std::filesystem::path& p, const std::string& text) { std::ofstream out(p, std::ios::binary | std::ios::trunc); out << text; }
}

int main() {
    const auto dir = std::filesystem::temp_directory_path() / ("skate3_other_settings_tests_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        std::filesystem::create_directories(dir);

        // ---- frame-rate cap: 0 first, a hand-edited value joins the list in its place
        auto caps = os::fps_caps(300.f);
        require(caps.front() == 0.f && caps.size() == 10, "the caps start at off and a listed value adds nothing");
        require(os::fps_label(0.f) == "Off" && os::fps_label(144.f) == "144 FPS", "cap labels");
        caps = os::fps_caps(75.f);
        require(caps.size() == 11 && caps[2] == 60.f && caps[3] == 75.f && caps[4] == 90.f, "75 joins between 60 and 90");
        require(os::index_of(caps, 75.f) == 3 && os::index_of(caps, 0.f) == 0 && os::index_of(caps, 1000.f) == 10, "index_of is the nearest entry");

        // ---- anti-aliasing: the levels up to 8 the GPU takes, a request is a power of two within them
        require((os::msaa_levels(1) == std::vector<std::uint32_t>{1}), "no MSAA on the GPU: only off");
        require((os::msaa_levels(4) == std::vector<std::uint32_t>{1, 2, 4}), "a GPU with 4x");
        require((os::msaa_levels(64) == std::vector<std::uint32_t>{1, 2, 4, 8}), "the menu stops at 8x");
        require(os::msaa_label(1) == "Off" && os::msaa_label(4) == "4x", "msaa labels");
        require(os::msaa_level(4, 8) == 4 && os::msaa_level(6, 8) == 4 && os::msaa_level(16, 8) == 8 && os::msaa_level(8, 4) == 4 &&
                os::msaa_level(0, 8) == 1 && os::msaa_level(2, 1) == 1, "msaa_level: power of two, capped by the GPU and 8");

        // ---- brightness: the Up / Down grid
        const auto steps = os::exposure_steps();
        require(steps.size() == 25 && steps.front() == -3.f && steps.back() == 3.f, "exposure steps -3 to 3 by a quarter");
        require(os::exposure_steps()[os::index_of(steps, 0.f)] == 0.f && os::exposure_label(0.f) == "Default" && os::exposure_label(0.5f) == "+0.5 EV" &&
                os::exposure_label(-1.25f) == "-1.25 EV", "exposure labels");

        // ---- speed wobble / camera shake: x the real game
        require(os::amount_label(0.f) == "Off" && os::amount_label(1.f) == "Normal" && os::amount_label(1.5f) == "150%" && os::amount_label(.25f) == "25%", "amount labels");
        require(os::wobble_strengths(1.f).size() == 8 && os::wobble_strengths(4.f).size() == 9 && os::shake_levels(1.f).size() == 6, "wobble lists");
        require(os::number_text(.5f) == "0.5" && os::number_text(2.f) == "2" && os::number_text(1.5f) == "1.5", "number_text");
        require(os::prompt_labels().size() == 3 && std::string(os::prompt_key(0)) == "auto" && std::string(os::prompt_key(2)) == "playstation", "prompt keys");

        // ---- input delay: off, then 1 ms steps to 500 (config.ini's maximum); a hand-edited fraction joins the list
        auto delays = os::input_delays(0.f);
        require(delays.size() == 501 && delays.front() == 0.f && delays[1] == 1.f && delays[17] == 17.f && delays.back() == pc::input_delay_ms_max,
                "the delays start at off and end at the config maximum");
        require(std::is_sorted(delays.begin(), delays.end()) && std::adjacent_find(delays.begin(), delays.end()) == delays.end(), "the delays rise");
        delays = os::input_delays(40.5f);
        require(delays.size() == 502 && delays[os::index_of(delays, 40.5f)] == 40.5f && delays[os::index_of(delays, 40.5f) - 1] == 40.f, "40.5 ms joins after 40");
        require(os::input_delays(100.f).size() == 501 && os::index_of(os::input_delays(100.f), 100.f) == 100, "a listed delay adds nothing");
        require(os::input_delay_label(0.f) == "Off" && os::input_delay_label(17.f) == "17 ms" && os::input_delay_label(12.5f) == "12.5 ms" &&
                os::input_delay_label(500.f) == "500 ms", "input delay labels");
        float delay = 0.f;
        auto delay_row = os::choice_row("Input Delay",
            [&] { std::vector<std::string> out; for (const float ms : os::input_delays(delay)) out.push_back(os::input_delay_label(ms)); return out; },
            [&] { return os::index_of(os::input_delays(delay), delay); },
            [&](int i) { delay = os::input_delays(delay)[static_cast<std::size_t>(i)]; });
        delay_row.change(1); require(delay == 1.f && delay_row.text() == "1 ms", "right from off is 1 ms");
        delay_row.change(-1); delay_row.change(-1); require(delay == 500.f && delay_row.text() == "500 ms", "left from off wraps to the maximum");

        // ---- the widgets
        bool on = false;
        std::string note;
        auto toggle = os::toggle_row("Online Speed", [&] { return on; }, [&](bool v) { on = v; }, [&] { return note; });
        require(toggle.title == "Online Speed" && toggle.text() == "Off", "toggle shows Off");
        toggle.change(1);
        require(on && toggle.text() == "On", "left / right flips it");
        toggle.change(-1);
        require(!on, "and back");
        note = "next map";
        require(toggle.text() == "Off (next map)", "a pending note follows the value");

        int index = 0;
        const auto names = std::vector<std::string>{"Off", "2x", "4x"};
        auto choice = os::choice_row("Anti-Aliasing", [&] { return names; }, [&] { return index; }, [&](int i) { index = i; });
        require(choice.text() == "Off", "choice shows the entry");
        choice.change(1); require(index == 1 && choice.text() == "2x", "right steps on");
        choice.change(1); choice.change(1); require(index == 0, "right wraps round");
        choice.change(-1); require(index == 2 && choice.text() == "4x", "left wraps round");

        // ---- config.ini's msaa key
        const auto fresh = dir / "fresh.ini";
        auto config = pc::load(fresh);
        require(config.msaa && *config.msaa == 4, "the default file has msaa = 4");
        for (const auto& [text, expected] : std::vector<std::pair<std::string, int>>{{"off", 1}, {"OFF", 1}, {"none", 1}, {"0", 1}, {"1", 1}, {"2", 2}, {"4", 4}, {"8", 8}, {"16", 16}}) {
            const auto file = dir / "value.ini";
            write_bytes(file, "msaa = " + text + "\n");
            config = pc::load(file);
            require(config.msaa && *config.msaa == expected, "msaa = " + text + " reads");
        }
        for (const char* bad : {"3", "x", "32", "-4", "4x", ""}) {
            const auto file = dir / "bad.ini";
            write_bytes(file, std::string("msaa = ") + bad + "\n");
            require(!pc::load(file).msaa, std::string("msaa = ") + bad + " is refused");
        }
        require(pc::format_msaa(1) == "off" && pc::format_msaa(8) == "8", "format_msaa");
        // the row's write-back: a file without the key gets it before the first section; with it, that line only changes
        const auto old = dir / "old.ini";
        write_bytes(old, "max_fps = 300\n[dev]\ndebug_camera = off\n");
        require(pc::save_setting(old, "msaa", pc::format_msaa(1), "Anti-aliasing (MSAA)."), "save a missing key");
        require(read_bytes(old) == "max_fps = 300\n# Anti-aliasing (MSAA).\nmsaa = off\n\n[dev]\ndebug_camera = off\n", "the key goes above the first section");
        require(pc::save_setting(old, "msaa", pc::format_msaa(8), "Anti-aliasing (MSAA)."), "save over the key");
        require(read_bytes(old) == "max_fps = 300\n# Anti-aliasing (MSAA).\nmsaa = 8\n\n[dev]\ndebug_camera = off\n", "only that line changed");
        config = pc::load(old);
        require(config.msaa && *config.msaa == 8 && config.max_fps && *config.max_fps == 300.f, "read back as the next map reads it");

        // ---- ==== verbose log ==== the default file has it off; the Verbose Logging row's write-back reads back
        require(pc::load(fresh).verbose_log && !*pc::load(fresh).verbose_log, "the default file has verbose_log = off");
        require(pc::save_setting(fresh, "verbose_log", "on", pc::verbose_log_description) && pc::load(fresh).verbose_log == true, "verbose_log on reads back");
        require(pc::save_setting(fresh, "verbose_log", "off", pc::verbose_log_description) && pc::load(fresh).verbose_log == false, "and off again");
        // ---- the Input Delay row's write-back: the [dev] line the default file has changes in place and reads back
        require(pc::load(fresh).input_delay_ms && *pc::load(fresh).input_delay_ms == 0.f, "the default file has input_delay_ms = 0");
        const std::string fresh_text = read_bytes(fresh);
        require(pc::save_setting(fresh, "input_delay_ms", os::number_text(40.f), "Input delay."), "save the delay");
        const std::string saved_text = read_bytes(fresh);
        require(saved_text.size() == fresh_text.size() + 1 && saved_text.find("input_delay_ms = 40") != std::string::npos &&
                saved_text.find("input_delay_ms = 0") == std::string::npos, "only the [dev] line changed");
        config = pc::load(fresh);
        require(config.input_delay_ms && *config.input_delay_ms == 40.f, "the next map reads 40 ms");
        require(pc::save_setting(fresh, "input_delay_ms", os::number_text(12.5f), "Input delay.") && pc::load(fresh).input_delay_ms == 12.5f,
                "a fractional delay reads back");

        std::filesystem::remove_all(dir);
        std::cout << "other_settings_tests: " << checks << " checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::filesystem::remove_all(dir);
        std::cerr << "other_settings_tests FAILED: " << e.what() << "\n";
        return 1;
    }
}
