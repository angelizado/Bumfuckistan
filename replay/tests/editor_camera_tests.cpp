// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/create_skater.hpp"
#include "skate3/replay/editor_screen.hpp"

#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace skate3;

namespace {
std::shared_ptr<const assets::AptMovieContext> test_movie() {
    auto asset = std::make_shared<assets::AptAsset>();
    asset->width = 1280;
    asset->height = 720;
    asset->milliseconds_per_frame = 33;
    auto& root = asset->characters.emplace_back().emplace();
    root.kind = assets::AptCharacter::Kind::sprite;
    root.frames.emplace_back();
    auto movie = std::make_shared<assets::AptMovieContext>();
    movie->asset = asset;
    return movie;
}

void expect(bool value, const char* detail) {
    if (!value) throw std::runtime_error(detail);
}

void check_advanced_free(double duration) {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = duration;
    model.avatars = [](double) { return replay::Avatars{{-4.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}}; };
    assets::ConfirmPopup popup(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.popup_screen = &popup;
    editor.open();
    const auto press = [&](replay::Pad pad) {
        editor.pad(pad, 0.1);
        editor.pad({}, 0.1);
    };
    const auto select = [&] { press({.buttons = 0x1000}); };
    const auto step_back = [&] { press({.rx = -32767}); };
    const auto answer = [&](int choice) {
        const auto chosen = popup.chosen;
        expect(bool(chosen), "confirmation callback was registered");
        popup.close();
        popup.update(1.0);
        chosen(choice);
    };

    select(); // enter the edit timeline
    step_back();
    select(); // open the picker on the clip's camera: the Game Camera (the editor opens on it: user 2026-12-20)
    for (int i = 0; i < 4; ++i) press({.buttons = 0x0002}); // Game (edit index 2) down to Advanced Free Camera (6)
    select();
    expect(!popup.is_open(), "an unedited Game Camera clip is replaced without asking (check_camera_overwrite)");
    expect(editor.take().camera.count() == 2, "Advanced Free Camera created a shared key");
    select(); // commit
    for (const auto& interval : editor.take().camera.intervals)
        expect(replay::camera_type(interval.selectors) == replay::CameraType::free, "both sides of the key use Free Camera");
    const double first_key = editor.take().param;

    step_back();
    expect(std::abs((first_key - editor.take().param) * duration * 30.0 - 1.0) < 1e-6,
           "right-stick step moves one source frame");
    select(); // the picker starts on Advanced Free Camera
    select(); // put another key in the same clip
    expect(!popup.is_open(), "adding a second Advanced Free key did not ask to replace the camera");
    expect(editor.take().camera.count() == 3, "one-frame spacing created a second key");
    select();
    const auto& channel = editor.take().camera;
    expect(!channel.hard_cut_after(0) && !channel.hard_cut_after(1), "both keys are in the same clip");
    for (const auto& interval : channel.intervals)
        expect(replay::camera_type(interval.selectors) == replay::CameraType::free, "the second key preserves the clip's camera");

    // A real camera change still prompts, and declining leaves both keys.
    step_back();
    select();
    press({.buttons = 0x0002}); // Advanced Free wraps to Follow
    select();
    expect(popup.is_open(), "switching cameras with keys requires confirmation");
    answer(0);
    expect(channel.count() == 3, "declining a camera change preserves both keys");
}
// (user 2026-12-18: "the anagalog stick doesnt work to move only the dpad does" in the X menu) over the editor, a popup / the help
// moves with the left stick as with the D-pad (FE keys 12..15), repeating while held
struct SpyScreen final : assets::RetailScreen {
    explicit SpyScreen(std::shared_ptr<const assets::AptMovieContext> m) : RetailScreen(std::move(m), "Spy", {}) {
        waits_for_intro_ = false; // (the test movie never calls IntroComplete)
    }
    std::vector<assets::FeInput> got;
protected:
    bool on_input(assets::FeInput in) override { got.push_back(in); return false; }
};

void check_stick_in_popups() {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = 5.0;
    SpyScreen help(movie);
    replay::EditorScreen editor(movie, model, true);
    editor.help_screen = &help;
    editor.open();
    help.open();
    help.update(1.0);
    editor.pad({.ly = -32767}, 0.1);
    expect(help.got == std::vector{assets::FeInput::down}, "the left stick pushed down moves down once");
    editor.pad({}, 0.1);
    editor.pad({.buttons = 0x0001}, 0.1);
    expect(help.got.size() == 2 && help.got[1] == assets::FeInput::up, "the D-pad still moves");
    for (int i = 0; i < 4; ++i) editor.pad({.buttons = 0x0001}, 0.1);
    expect(help.got.size() >= 3 && help.got.back() == assets::FeInput::up, "held, it repeats");
}

// HOST (user 2026-12-19: "make it so the triggers scrubbing in replay editor is based on tickspeed"): LT held 2 s at full pull scrubs
// at most 3 s of footage a second (a 120 s take: ~5.8 s with the ramp up), a short take as TU3 (0.005 of it a tick: a 5 s take ~2.9 s);
// the same at 30 and 240 frames a second.
double scrubbed_seconds(double duration, double fps) {
    const auto movie = test_movie();
    replay::EditorModel model;
    model.seconds = duration;
    replay::EditorScreen editor(movie, model, true);
    editor.open();
    for (int i = 0; i < 10; ++i) editor.pad({}, 0.1); // (the movie settles)
    const double before = editor.take().param;
    for (int i = 0; i < static_cast<int>(2.0 * fps); ++i) editor.pad({.left_trigger = 255}, 1.0 / fps);
    return (before - editor.take().param) * duration;
}
void check_trigger_scrub() {
    for (const double fps : {30.0, 240.0}) {
        const double long_take = scrubbed_seconds(120.0, fps), short_take = scrubbed_seconds(5.0, fps);
        std::printf("trigger scrub at %.0f fps: 120 s take %.2f s, 5 s take %.2f s in 2 s\n", fps, long_take, short_take);
        expect(long_take > 5.4 && long_take < 6.1, "a long take scrubs at 3 s of footage a second");
        expect(short_take > 2.6 && short_take < 3.05, "a short take scrubs as TU3 (0.005 of it a tick)");
    }
}
} // namespace

int main() {
    try {
        check_advanced_free(5.0);
        check_advanced_free(180.0);
        check_stick_in_popups();
        check_trigger_scrub();
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Replay camera regression: %s\n", e.what());
        return 1;
    }
}
