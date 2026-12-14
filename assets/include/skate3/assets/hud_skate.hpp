// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "skate3/assets/apt_renderer.hpp"
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace skate3::assets {
// The HUD movies of an online game that Party Play does not host (S.K.A.T.E.'s trick panel is hud_abd.hpp; the letters,
// the DPO bar and Hall of Meat's score are hud_party.hpp): the vote on a run and the online event log.

// The original hud2/hudonlinevoting movie: the vote on another player's run (component OnlineVotingHUD), with the four face
// buttons and the vote now chosen.
// RECOVERED (movie bytecode, *_hudonlinevoting.txt; the Skate 2 port's turn_hud.rs for the component, side-session notes
// online-voting-hud.md): the screen reads no data and calls no native but ScreenManager.OnLoaded. SetState 1 Show(true) (plays
// "hudintro", which makes the root visible), 2 Show(false) (plays "hudoutro", which hides it), 3 + score the vote: BAD 0
// "weak", OK 1 "ok", GOOD 2 "sweet", SICK 3 "gnarly". Skate 3's movie words them Fail, Whatevs, Tight and Sick and puts
// them on the pad's diamond at A, B, X and Y (seen: score 0 lights the bottom label, 2 the left one). The component sends
// 1 on show and then, for a dirty vote, 3 + score;
// every StartVoting resets the vote to OK and marks it dirty, so a show is followed by 4.
class HudVotingScreen final : public AptHost {
public:
    explicit HudVotingScreen(std::shared_ptr<const AptMovieContext>);
    ~HudVotingScreen() override;
    void show(bool on);       // a vote starts (the local vote back to OK) / ends
    void set_vote(int score); // the local player's vote, 0 BAD .. 3 SICK
    std::function<const AptTextureBinding*(std::string_view)> textures; // the four buttons' glyphs ("button_A_hud.Texture" ...)
    const AptTextureBinding* image_texture(std::string_view name) const override { return textures ? textures(name) : nullptr; }
    bool showing() const { return shown_; }
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    const std::set<std::string>& missing() const { return missing_; }
    AptValue global(std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int);
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    bool shown_{}, used_{};
    int vote_ = 1;
    double clock_{};
    std::set<std::string> missing_;
};

// The original hud2/hud_online_eventlog2 movie (template HUD2_OnlineEventLog, HUD component onlineeventlog of the "onlinehuds"
// group, up for the whole online state): the five lines of online notices at the top left, FE::OnlineEventLog.
// RECOVERED (movie bytecode, private/hud-data/actions/*_hud_online_eventlog2.txt): the constructor moves mScreen by
// Screen_EdgeOffset, registers (ScreenManager.OnLoaded), keeps mcEventLog.mcEventLine0..4 and runs Refresh. Refresh reads
// EventLog.GetNumEntries() and EventLog.GetLogEntries() = [text0, state0, text1, state1, ...]: state 0 plays that line's
// "intro", 1 its "outro", anything else stops it on "shown"; the line's mcEventLine.labelEventLine gets the text (autoSize
// "left") and the lines past the entries hide theirs. SetState 1 Refresh, 2 Show(true), 3 Show(false).
// The log (the Skate 2 port's event_log.rs, Skate 2's FE::OnlineEventLog: AddEvent 0x82619AF0, Update 0x82639BD8; TU3's own is
// not traced, the movie is the same): a new line starts in its intro and a full log drops its oldest; each FE update (60 Hz) a
// line's timer counts: shown from 20, its outro from 1180, gone at 1200. A change of the lines is one Refresh.
class HudEventLogScreen final : public AptHost {
public:
    static constexpr std::size_t kLines = 5; // NUM_LOG_ENTRIES
    explicit HudEventLogScreen(std::shared_ptr<const AptMovieContext>);
    ~HudEventLogScreen() override;
    void add(std::string text); // AddEvent: the line as shown ("#" literal or an ID_ key)
    void clear();               // Clear (the game left, the connection lost)
    std::size_t lines() const { return entries_.size(); }
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    const std::set<std::string>& missing() const { return missing_; }
    // HOST test aid: each line's labelEventLine as the movie holds it (text, shown or hidden), then the natives and globals the
    // movie asked for that this port does not answer
    std::string describe();
    AptValue global(std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    struct Entry { std::string text; unsigned timer = 0; int state = 0; }; // eEventLogState: 0 intro, 1 outro, 2 shown
    void refresh();
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    std::vector<Entry> entries_; // oldest first
    bool dirty_ = false;
    double clock_{}, log_clock_{};
    std::set<std::string> missing_;
};
}
