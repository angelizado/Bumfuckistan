// SPDX-License-Identifier: GPL-3.0-only
// Original hud2/hudonlinevoting APT script API (see hud_skate.hpp). The movie draws everything.
#include "skate3/assets/hud_skate.hpp"
#include "skate3/assets/apt_script.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
namespace skate3::assets {

// ---------------------------------------------------------------- hud2/hudonlinevoting
HudVotingScreen::HudVotingScreen(std::shared_ptr<const AptMovieContext> movie) : movie_(std::move(movie)) {
    if (!movie_) throw std::runtime_error("Original hudonlinevoting movie missing");
    player_ = std::make_unique<AptPlayer>(movie_, this);
    player_->flush_actions();
    // the controller is the root's `screen` (screen = new hudonlinevoting(this)); OnLoaded's second argument is the clip here
    if (const auto controller = player_->variable(player_->root(), "screen"); !controller.is_undefined()) screen_ = controller;
    if (screen_.is_undefined()) throw std::runtime_error("Original hudonlinevoting controller missing");
}
HudVotingScreen::~HudVotingScreen() = default;
void HudVotingScreen::state(int n) {
    const AptValue args[] = {AptValue::of(n)};
    player_->call_method(screen_, "SetState", args);
    player_->flush_actions();
}
void HudVotingScreen::show(bool on) {
    if (on == shown_) return;
    shown_ = on;
    used_ = true;
    if (on) {
        vote_ = 1;      // StartVoting: OK again, dirty
        state(1);
        state(3 + vote_);
    } else {
        state(2);       // "hudoutro": the movie hides its root when it ends
    }
}
void HudVotingScreen::set_vote(int score) {
    score = std::clamp(score, 0, 3);
    if (!shown_ || score == vote_) return;
    vote_ = score;
    state(3 + vote_);
}
void HudVotingScreen::update(double seconds) {
    const auto step = std::max(1u, player_->milliseconds_per_frame()) / 1000.;
    clock_ += std::max(0., seconds);
    for (int n = 0; clock_ >= step && n < 16; ++n) { clock_ -= step; player_->advance(); }
}
// The movie shows and hides its own root (the intro's and the outro's frame actions), so it is drawn once it was used.
void HudVotingScreen::render(std::vector<render::UiVertex>& v, std::vector<render::UiBatch>& b) const { if (used_) player_->render(v, b); }
AptValue HudVotingScreen::global(std::string_view name) {
    if (name == "ScreenManager") return AptValue::path("_global.ScreenManager");
    if (name == "Screen_EdgeOffset") return AptValue::of(apt_hud_edge_offset());
    return {};
}
AptValue HudVotingScreen::invoke(const AptValue& object, std::string_view method, std::span<const AptValue> args) {
    if (object.text == "_global.ScreenManager" && method == "OnLoaded") { if (args.size() > 1) screen_ = args[1]; return {}; }
    missing_.insert(object.text + "." + std::string(method));
    return {};
}

// ---------------------------------------------------------------- hud2/hud_online_eventlog2
HudEventLogScreen::HudEventLogScreen(std::shared_ptr<const AptMovieContext> movie) : movie_(std::move(movie)) {
    if (!movie_) throw std::runtime_error("Original hud_online_eventlog2 movie missing");
    player_ = std::make_unique<AptPlayer>(movie_, this);
    player_->flush_actions();
    // the controller is the root's `onlineEventLog` (onlineEventLog = new hud_online_eventlog2(this)); OnLoaded's second argument here
    if (const auto controller = player_->variable(player_->root(), "onlineEventLog"); !controller.is_undefined()) screen_ = controller;
    if (screen_.is_undefined()) throw std::runtime_error("Original hud_online_eventlog2 controller missing");
    // ==== HUD Style ==== (user 2026-12-12: "when person switches there hud to skate 1/2 ui on they cant see chat") Skate 2's movie
    // leaves Initialise to its ScreenManager after OnLoaded: its constructor only registers, sets the hooks and runs Refresh, which
    // then has no lines (mLogEntries) and sets no text. Skate 3's constructor calls Initialise itself. A controller without its
    // lines gets Initialise here (the five lines kept, the screen shown), then Refresh, as Skate 2's front end does.
    if (screen_.object && screen_.object->props.find("mLogEntries") == screen_.object->props.end()) {
        player_->call_method(screen_, "Initialise", {});
        refresh();
    }
}
HudEventLogScreen::~HudEventLogScreen() = default;
void HudEventLogScreen::refresh() {
    const AptValue args[] = {AptValue::of(1)};
    player_->call_method(screen_, "SetState", args);
    player_->flush_actions();
    dirty_ = false;
}
void HudEventLogScreen::add(std::string text) {
    if (entries_.size() == kLines) entries_.erase(entries_.begin());
    entries_.push_back({std::move(text), 0, 0});
    dirty_ = true;
}
void HudEventLogScreen::clear() {
    if (entries_.empty()) return;
    entries_.clear();
    dirty_ = true;
}
void HudEventLogScreen::update(double seconds) {
    seconds = std::max(0., seconds);
    log_clock_ += seconds;
    for (int n = 0; log_clock_ >= 1. / 60. && n < 30; ++n) { // FE::OnlineEventLog::Update, once an FE update
        log_clock_ -= 1. / 60.;
        for (auto& e : entries_) {
            ++e.timer;
            if (e.timer == 20 && e.state != 2) e.state = 2;                       // shown: no refresh, the intro ends there itself
            else if (e.timer == 1180 && e.state != 1) { e.state = 1; dirty_ = true; }
        }
        const auto before = entries_.size();
        std::erase_if(entries_, [](const Entry& e) { return e.timer >= 1200; });
        if (entries_.size() != before) dirty_ = true;
    }
    if (log_clock_ > 0.5) log_clock_ = 0.; // a long frame: no catching up
    if (dirty_) refresh();
    const auto step = std::max(1u, player_->milliseconds_per_frame()) / 1000.;
    clock_ += seconds;
    for (int n = 0; clock_ >= step && n < 16; ++n) { clock_ -= step; player_->advance(); }
}
void HudEventLogScreen::render(std::vector<render::UiVertex>& v, std::vector<render::UiBatch>& b) const { player_->render(v, b); }
AptValue HudEventLogScreen::global(std::string_view name) {
    if (name == "ScreenManager") return AptValue::path("_global.ScreenManager");
    if (name == "EventLog") return AptValue::path("_global.EventLog");
    if (name == "Screen_EdgeOffset") return AptValue::of(apt_hud_edge_offset());
    return {};
}
std::string HudEventLogScreen::describe() {
    std::string out;
    for (std::size_t i = 0; i < kLines; ++i) {
        out += " line" + std::to_string(i) + "=";
        auto* label = player_->root().find("mcEventLog.mcEventLine" + std::to_string(i) + ".mcEventLine.labelEventLine");
        if (!label) { out += "(none)"; continue; }
        std::string text;
        for (const char16_t c : label->text()) text += c < 0x80 ? static_cast<char>(c) : '?';
        out += (label->visible() ? "shown '" : "hidden '") + text + "'";
    }
    if (!missing_.empty()) {
        out += " | not answered:";
        for (const auto& m : missing_) out += " " + m;
    }
    return out;
}
AptValue HudEventLogScreen::invoke(const AptValue& object, std::string_view method, std::span<const AptValue> args) {
    if (object.text == "_global.ScreenManager" && method == "OnLoaded") { if (args.size() > 1) screen_ = args[1]; return {}; }
    if (object.text == "_global.EventLog") {
        if (method == "GetNumEntries") return AptValue::of(static_cast<int>(entries_.size()));
        if (method == "GetLogEntries") {
            std::vector<AptValue> items;
            for (const auto& e : entries_) { items.push_back(AptValue::of(e.text)); items.push_back(AptValue::of(e.state)); }
            return AptValue::of(AptScript::make_array(std::move(items)));
        }
    }
    missing_.insert(object.text + "." + std::string(method));
    return {};
}
}
