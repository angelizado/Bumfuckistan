// SPDX-License-Identifier: GPL-3.0-only
// The natives TU3 binds into a challenge's Lua state (Lua::Module* functions, registered by name tables in the TU3 image), ported
// for the challenges Party Play runs (stategraphs skate, 1up, spot_battle, hall_of_meat). Each native says what TU3 does
// (address) and what the port does. Natives that only touch online play, AI pros, speech, telemetry or debug text are explicit
// no-ops with their TU3 result. Research: research/PARTY_PLAY.md "Natives".
//
// The HUD and results natives keep TU3's HUD data (HUDManager2 groups, LeaderboardHUDData, central message, countdown / timer,
// ABD and DPO data, the results screen rows) in ChallengeHud / ChallengeResults; the host draws them. World actions (moving a
// skater, switching the active player, fades, highlight reels, presentations) go to ChallengeGame, which posts the completion
// messages the graphs wait for.
#pragma once
#include "skate3/missions/challenge_runtime.hpp"
#include "skate3/missions/challenge_race.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace skate3::missions {

std::uint32_t tu3_hash32(std::string_view text); // GetHashValue32 (HUD group names, location names)

struct ChallengeHud {
    struct Group {
        std::vector<int> components;   // HUD2.eHUDComponent values (CreateGroup)
        std::map<int, bool> shown;      // HUD2.Show(group, component, on)
        bool loaded = false;            // hudloaded sent
        bool operator==(const Group&) const = default;
    };
    std::map<std::string, Group> groups;
    std::vector<std::string> active;    // HUDManager2::AddGroupToActive order
    struct Central {                    // the "central" HUD instance (0x82663F38 / 0x826640F0 / 0x82664038)
        std::string id;                 // HAL id (or literal) of the message
        int type = 0;                   // the int argument (HUD2.eMessageColour / message kind)
        std::array<std::string, 4> args;
        int audio = 0;                  // ShowCentralMessage's last int / Modified's bool
        enum class Kind { Plain, Modified, Custom } kind = Kind::Plain;
        int serial = 0;                 // bumps on every new message
        bool operator==(const Central&) const = default;
    } central;
    bool modified_visible = false;      // ShowModifiedCentralMessage until ClearModifiedCentralMessage
    struct Countdown { int value = 0; bool on = false; int serial = 0; bool operator==(const Countdown&) const = default; } countdown; // HUD2.StartCountdown -> "countdown"
    // HUD2.StartTimer 0x82850540 (R): the group's "timer" data follows the timer id and the instance becomes visible (+8 = 1);
    // HUD2.Show(group, TimerHUD (0), false) hides it again (S.K.A.T.E.'s wait_for_copy / wait_for_scoring stateexit) while the
    // ChallengeTimer itself keeps running.
    struct Timer { int timer_id = -1; bool on = false; std::string group; bool operator==(const Timer&) const = default; } timer;
    // LeaderboardHUDData (RECOVERED: Reset 0x8266A5D0, the HUD2 Leaderboard* natives 0x82851018.. and the readers 0x8265DBC8 /
    // 0x8265DFD8 / 0x8265E510): six 60-byte rows at +12, [row+0] rank, +4 int, +8 team, +12 player index, +16 / +20 floats,
    // +24 "#name" (32), +56 local / highlight, +57 ignored, +58 turn, +59 flag; +412 count, +424 variant, +556 layout, +560 dirty,
    // +562 teams, +563 show players.
    struct Row {
        std::string name = "#";
        int rank = 0;
        int value = 0;                  // LeaderboardHUDSetInt (+4)
        int team = -1;                  // +8
        int index = 0;                  // +12
        double fvalue = 0, fvalue2 = 0; // LeaderboardHUDSetFloat (+16), +20
        bool highlight = false, ignored = false, turn = false, flag = false; // +56 / +57 / +58 / +59
        bool operator==(const Row&) const = default;
    };
    struct Leaderboard {
        int menu_type = 0;              // HUD2.eLeaderboardHUDMenuType (+556)
        int count = 0;                  // +412
        bool teams = false;             // +562
        bool show_players = true;       // +563
        std::vector<Row> rows;          // one per player id (six in TU3)
        std::string variant;            // LeaderboardHUDSetVariantString (+424)
        int serial = 0;                 // bumped on every change (TU3's +560 dirty byte)
        void reset() { // 0x8266A5D0
            count = 0; teams = false; show_players = true; variant.clear();
            rows.assign(6, {});
            for (int i = 0; i < 6; ++i) { rows[static_cast<std::size_t>(i)].rank = i + 1; rows[static_cast<std::size_t>(i)].index = i; }
            ++serial;
        }
        bool operator==(const Leaderboard&) const = default;
    } leaderboard;
    struct SkateLetters { int letters = 0; bool on = false; bool flag = false; int serial = 0; bool operator==(const SkateLetters&) const = default; } skate; // ShowSkateMessage
    // ABDHUDData (S.K.A.T.E.'s set / copy tricks and the already-been-done list; research/PARTY_PLAY.md section 14). RECOVERED (HUD2
    // ABDHUDRefresh* 0x82852858 / 0x828528D0 / 0x82852678, ABDHUDSetListVisible 0x82852AF0): a trick is its HAL name, the gesture of
    // its first input (gFETrickGuideGestures[TrickButtonInputs[0]]) and its spin in degrees (180 x |completed air 180s|); an empty
    // one is "#" / "none" / 0. The serials stand for the data's dirty bytes (+2352 list, +2353 set, +2354 copy, +2355 list visible)
    // that the ABD component's Update 0x826675E0 turns into the movie's states 4 / 5 / 6 / 7-8.
    struct Abd {
        struct Trick {
            std::string hal = "#", gesture = "none";
            int spin = 0;
            bool operator==(const Trick&) const = default;
        };
        Trick set, copy;
        std::vector<Trick> list;        // the already-been-done rows: one per list slot up to the item limit, "#" when empty
        bool list_visible = true;
        int list_serial = 0, set_serial = 0, copy_serial = 0, visible_serial = 0;
        bool operator==(const Abd&) const = default;
    } abd;
    // HUD2.Show('main', TrickDisplayHUD, on) 0x82850138: the in-game HUD group's trick display (trickdisplay2: trick text, score,
    // multiplier). S.K.A.T.E. turns it off in setup_skate and on again in complete.
    bool trick_display = true;
    // DPOHUD's data block 0 (ctor 0x8266ADA8; research/PARTY_PLAY.md section 15): the host builds the texts as 0x8266AF68 does, each
    // when its value changes after the first DPOSetParams (params_serial counts them). show_serial counts HUD2.Show(group, DPOHUD
    // (15), true) calls, also those while the bar is up already (the 1-Up's setup_run shows it again at every run of a round).
    struct Dpo { std::string title = "#"; int format = 0, icon = 0; double a = 0, b = 0; int colour = 2; int params_serial = 0; int show_serial = 0; bool operator==(const Dpo&) const = default; } dpo;
    bool operator==(const ChallengeHud&) const = default; // (==== TAS HUD ==== a TAS run keeps one a tick, shared while it does not change)
};

struct ChallengeResults {               // FrontEnd.Results_* (the challenge results screen data, FEResults)
    bool open = false;
    int menu_type = -1, active_menu = -1;
    int players = 0;
    std::string title;
    std::vector<std::string> columns;
    // ==== Death Race ==== status: Results_SetPlayerStatus (ID_CHALLENG_RESULT_STATUS_WON ...); time: Results_SetPlayerTime (-1 unset)
    struct Row { std::string name; std::vector<ChallengeValue> values; bool ignored = false; std::string status; float time = -1.f; };
    std::vector<Row> rows;
    std::vector<int> end_options;       // FrontEnd.SetEndChallengeOption (eSk8BEEndMissionOptions)
    std::string dialog;                 // OpenContinueRetryDialog / OpenPressADialog: "continue_retry" / "press_a"
    int press_a_player = 0, press_a_round = 0; // OpenPressADialog(player + 1, round): FE state 32 +60 / +64 (partyplay_start)
    bool retry_allowed = false, continue_allowed = false; // OpenContinueRetryDialog(+61, +60)
};

// cSkateChallengeManager (S.K.A.T.E.'s trackers).
struct SkateTrackers {
    struct Item { int trick = -1; int player = -1; int spin = 0; bool flag = false; };
    std::vector<Item> already_done;     // AddTrickToAlreadyBeenDoneList
    int list_limit = 5;                 // SetAlreadyBeenDoneListItemLimit / ABDListItemLimit
    int current = -1;                   // +220
    std::optional<Item> attempt, set;   // +228 attempt item, +272 set item
    // ==== online ==== A Skate 2 graph (ChallengeGame::skate2_graph): Skate 2's cSkateChallengeManager as the Rust port has
    // it (challenge/skate.rs SkateChallengeManager): a ring of five entries, `ring_index` the newest (-1 empty), an entry
    // occupied while `used` (its pattern length 1). `already_done` then mirrors the ring oldest to newest (the HUD list).
    struct Entry { bool used = false; int trick = -1; int spin = 0; bool switched = false; };
    std::array<Entry, 5> ring{};
    int ring_index = -1;
};

// ==== online ==== Skate 2's VotingManager (the Rust port's challenge/voting.rs): Online.InitVoting / StartVoting / StopVoting /
// DeInitVoting of a Skate 2 graph; the host feeds each tick's votes (update). Scores: BAD 0, OK 1, GOOD 2, SICK 3.
struct ChallengeVoting {
    bool initialized = false, in_voting = false;
    int votee = 0, local_player = 0;
    std::array<int, 9> scores{1, 1, 1, 1, 1, 1, 1, 1, 1};
    void clear() { in_voting = false; votee = 0; local_player = 0; scores.fill(1); }
    // voting::update: a tick's frames in player order, each (player, vote, local).
    void update(int player, int vote, bool local) {
        if (!initialized || !in_voting || player == votee) return;
        if (player >= 0 && player < 8) scores[static_cast<std::size_t>(player)] = vote;
        if (local) scores[8] = vote;
    }
};

struct ChallengeContext {
    int game_mode = 2;                  // Challenge.GameMode (0x828401D0): PartyPlay = 2
    std::string challenge_name;
    int challenge_type = -1;
    ChallengeHud hud;
    ChallengeResults results;
    SkateTrackers skate;
    ChallengeVoting voting;             // ==== online ==== a Skate 2 graph's votes
    // ==== Death Race ==== (the Skate 2 race graph) the race manager, the gates' indicators the script asked for
    // (VisualIndicators.AddTriggerIndicator: group handle -> volume id -> its mark) and the fixed
    // camera of ChallengeManager.SwitchChallengeCamera (the finish). The host draws the last two.
    RaceManager race;
    // eChallengeIndicators, and the tSplineBankObject's ribbon_indicator (+8) and ribbon_spline_colour (+0x20) keys (RECOVERED
    // 82D4F390; 0 = the script gave none, as Skate 2's graph): race_shared gives the next gate its own, the one after it
    // RaceGateGreyRibbon, the finish RaceFinalGateRibbon.
    struct TriggerIndicator { int type = 0; std::uint64_t ribbon = 0, colour = 0; };
    std::map<int, std::map<std::string, TriggerIndicator>> trigger_indicators;
    int trigger_indicator_serial = 0;
    struct ChallengeCamera { bool active = false; std::string locator; int serial = 0; } challenge_camera;
    bool pause_disabled = false;        // Pause.DisablePauseMenuAndBackpack
    // ChallengeHOMManager +0x2C (HOM.EnableHOMVisuals 0x82856BE8 -> 0x82569450): the Hall of Meat bail presentation (the homscoring HUD
    // on each bail, broken-bone slow motion). The activity's start (0x82568EE0, I: the name) turns it on for types 31 / 33 (Hall of Meat)
    // and off otherwise; the graphs then switch it.
    bool hom_visuals = false;
    int winner = -1, winning_team = -1; // Results.SetWinner / SetWinningTeam
    bool challenge_completed = false;   // Challenge.CompleteChallenge
    int completion = -1;                // its EActivityCompletionType
    int next_handle = 1;                // light handles for highlight / presentation / objective / indicator groups
    struct ObjectiveGroup { int player = -1; bool enabled = false; };
    std::map<int, ObjectiveGroup> objective_groups; // Objectives.MakeObjectives(playerID) groups
    std::vector<std::string> trace;     // native calls the host may log
};

// What the natives need from the game (TU3: PlayersBackEnd, GameInputManager, cChallengeTeleportManager, effects, scoring).
class ChallengeGame {
public:
    virtual ~ChallengeGame() = default;
    // PlayersBackEnd (dword_83067068, 168-byte rows: +32 name): Party Play's players, ids 0..count-1.
    virtual int player_count() const = 0;
    virtual std::string player_name(int id) const = 0;
    // GameInputManager vt+32 / vt+40: the player whose camera / input is current (Online.GetLocalPlayerID, SwitchCamera).
    virtual int input_player() const = 0;
    virtual void set_input_player(int id) = 0;
    // ChallengeManager.SetPlayer: message 1221864495 -> PartyPlayUI 0x8289B0B8 (that player's skater and controller).
    virtual void set_active_player(int id) = 0;
    // cChallengeTeleportManager::TeleportPlayer 0x82D54C90 (AI.RepositionAI): move player `id` to a locator; the game posts
    // skaterteleportcomplete { PlayerID } (and teleporttransitionfinished after a faded one) when done. `set_local` (RepositionAI's
    // 6th argument, TeleportPlayer's last): once moved, that player becomes the local one (SetLocalIndex, and in Party Play the
    // SetPlayer message 1221864495); a faded batch does it when its queue moves (0x82D55FA8, +64).
    virtual void teleport_player(ChallengeRuntime&, int id, const std::string& locator, int pos, bool reposition_marker,
                                 double transition_seconds, bool set_local) = 0;
    // cChallengeEffectsManager::StartEffect 0x82D5BEB0: OOB / FadeIn / FadeOut / FadeOutFadeIn over `seconds`; the game posts
    // effectfinished { Effect } when it ends.
    virtual void start_effect(ChallengeRuntime&, int effect, double seconds) = 0;
    // Effects.ResetEffect 0x82D5B860 -> 0x82D5BFB0: an active slot finishes on the next update (effectfinished { Effect }).
    virtual void reset_effect(ChallengeRuntime&, int) {}
    // Challenge.OpenLoadingScreen 0x82840578 (`instant`) / CloseLoadingScreen 0x82840460: the FE fader (FrontEndManager).
    virtual void loading_screen(bool, bool) {}
    // AI.PinAI 0x8284ADC8 / UnpinAI 0x8284AF20: for a human player's skater (not a network game) the simulation broadcaster gets
    // message 2034883265 with the pin byte 1 / 0; it carries no player id (AI skaters get skater flag 0x4000000 instead).
    virtual void pin_player(int, bool) {}
    // VisualIndicators (cVisualIndicatorManager): AddIndicator 0x82D500A8 -> cVisualIndicatorGroup::AddVisualIndicator 0x82D4F720
    // (a tVisualEditorData item: 80 bytes, +0 type 0 location / 1 spline, +0x10 spline guid, +0x18 the locator, +0x20 the
    // ribbon_indicator RefSpec, +0x38 the ribbon_spline_colour RefSpec; one node per locator), RemoveIndicator 0x82D500F8 ->
    // RemoveVisualIndicator 0x82D4F7E8 (by locator / guid), DeleteGroup 0x82D50628 (every node). `group` = CreateGroup's id.
    virtual void indicator_add(int, const ChallengeValue&) {}
    virtual void indicator_remove(int, const ChallengeValue&) {}
    virtual void indicator_group_delete(int) {}
    // Challenge.GetTeleportFadeInProgress 0x828402D0: the teleport manager's transition flag (+52).
    virtual bool teleport_fade_in_progress() const { return false; }
    // Presentations / NIS / highlight reels: the game posts presentationeventgroupfinished, nischallengenotify and
    // highlightreelcomplete when they end (the port shows none yet and completes them at once).
    virtual void play_presentation(ChallengeRuntime&, int group) = 0;
    // NIS.EnterNISUsingDefinition 0x828490C8 with the challenge's tNISPlaybackDefinition (SceneName ...): an empty SceneName posts
    // nischallengenotify at once (R); otherwise the game plays the scene and posts it once the NIS has faded back.
    virtual void enter_nis(ChallengeRuntime&, const ChallengeValue& definition) = 0;
    // ChallengePresentation group:AddPresentationEvent 0x82856EE0 -> cChallengePresentationGroup::AddPresentationEvent 0x82DBB458.
    virtual void presentation_add_event(int, const ChallengeValue&) {}
    virtual void play_highlights(ChallengeRuntime&, int group) = 0;
    // Scoring (the player's PhysOut scoring data).
    virtual int hom_score(int id) const = 0;                    // Trick.GetHOMScore (+13532)
    virtual int completed_air_180s(int id) const = 0;           // Trick.GetCompletedAir180Count
    virtual double completed_sequence_score(int id) const = 0;  // Trick.GetCompletedSequenceScore
    virtual bool in_air_with_valid_launch(int id) const = 0;    // Trick.IsInAirWithValidLaunchTrick
    // Scorable table 0x820862A8 (24-byte rows): type at +0x10, name at +0x14.
    virtual int trick_type(int scorable) const = 0;
    virtual std::string trick_name(int scorable) const = 0;
    // TrickScoringSettings(trick): the scoring_trick's HAL name and the gFETrickGuideGestures name of its first input (ABDHUDData).
    virtual std::string trick_hal(int scorable) const { return trick_name(scorable); }
    virtual std::string trick_gesture(int scorable) const { (void)scorable; return "none"; }
    virtual int trick_index(int scorable) const = 0;           // TrickScoringSettings::LookupTrick
    // The player's current trick for Skate.MatchedPattern / UpdateAttemptItem: scorable id (+9840) and flip-in flags.
    virtual std::optional<std::pair<int, bool>> last_trick(int id) const = 0;
    virtual double random(double lo, double hi) = 0;            // Sk8::IRandom::GetRandom
    virtual void session_marker(bool set) = 0;
    virtual void reset_dmos() = 0;
    virtual void hud_changed() {}                               // a HUD / results native ran (the host redraws)
    // ==== online 1-Up turn ==== (the Skate 2 Rust port since 0.3.5, challenge/leaderboard_hud.rs) HUD2.LeaderboardSetTurn made
    // `player` the one row whose turn it is (isTurn and exclusive), and HUD2.StartCountdown / HUD2.StartTimer ran: an online
    // round of Skate 3's own 1-Up graph names its turn player with the first and starts that player's facts afresh at all
    // three (online_challenge.hpp Host). Anything else: nothing.
    virtual void hud_turn_named(int /*player*/) {}
    virtual void hud_clock_started() {}
    // ==== online ==== a network game (TU3 IsNetworkGame; research/ONLINE.md): the Online natives answer for it. Offline
    // (Party Play) keeps the answers above: not online, the local player is the input player, nobody is disconnected.
    virtual bool online() const { return false; }                 // Online.IsOnline 0x82846248
    virtual int local_player() const { return input_player(); }   // Online.GetLocalPlayerID 0x828466C8
    virtual bool player_disconnected(int) const { return false; } // Online.IsPlayerDisconnected 0x82847208
    // Online.OnlineChallengeRoundSyncPoint 0x82846E58 (round, location): every game waits there for the others; once all are
    // there each game's own skater goes to the location's spawn point for its player (the Rust port's sync teleport).
    virtual void online_round_sync_point(ChallengeRuntime&, int /*round*/, const std::string& /*location*/) {}
    // Online.OnlineChallengeComplete 0x82846878: the local game's challenge is over; its arguments are the result(s).
    virtual void online_challenge_complete(ChallengeRuntime&, std::span<const ChallengeValue> /*arguments*/) {}
    // GameMode.GetMinPlayersForVoting 0x828393E8 (retail 3): a round of that many players votes on each run.
    virtual int min_players_for_voting() const { return 3; }
    // Entity.DoesSkaterExist 0x8283C1B8: the player has a skater (online: not one who left).
    virtual bool skater_exists(int id) const { return id >= 0 && id < player_count(); }
    // HUD2.CreateGroup made (or met again) the group `name`: HUDManager2 loads its movies and sends hudloaded { GroupHash }.
    // The port's HUD is drawn by the host, so by default the message is posted at once; an online round posts it on its
    // next tick.
    virtual void hud_group_created(ChallengeRuntime&, const std::string& name, double hash, std::size_t components, bool existed);

    // ==== online ==== A SKATE 2 state graph (S.K.A.T.E. / Spot Battle / Hall of Meat of a Skate 3 online game, built by
    // skate2_challenge.hpp) runs on the Skate 2 natives as the Rust port has them (its challenge/natives.rs, skate.rs,
    // players.rs, voting.rs), not TU3's. False (default): every native keeps its TU3 behaviour above.
    virtual bool skate2_graph() const { return false; }
    // The player's skater this tick (the Rust port's world.skaters: every connected player has a frame).
    virtual bool has_frame(int id) const { return id >= 0 && id < player_count(); }
    // That frame's finished air: (|player_spin180_count|, started_switched); none when no air finished this tick.
    virtual std::optional<std::pair<int, bool>> finished_air(int) const { return std::nullopt; }
    // Sk8::Score::HasPatternMatched(frame, 0): in_sequence ? current[0] || (sequence_completed && finished[0]) : the latter.
    virtual bool pattern_matched(int) const { return false; }
    // The physics' trick pattern 0 (scoring.patterns): armed with one EXACT_TRICK item by AddTrickToAlreadyBeenDoneList,
    // off with Skate.ChallengeCompleted. Every simulated skater (here: the local one) matches its lines against it.
    virtual void trick_pattern(bool /*active*/, int /*trick_index*/) {}
    // ChallengeManager.SetManualsAreConnectors(on, player): that player's row (its scoring's manual connector rule; the game
    // applies the local skater's).
    virtual void manuals_are_connectors(int /*player*/, bool /*on*/) {}
    // HOM.EnableHOMVisuals(on): the local skater's Hall of Meat bail effect.
    virtual void hom_visuals(bool /*on*/) {}
    // HOM.GetHOMScore(): world.hom_wipeout_score, the local game's last bail score.
    virtual double hom_wipeout_score() const { return 0.0; }
    // Trigger.ResetTriggerVolumeState(volume): every player's tester re-enters that volume in the next trigger pass.
    virtual void reset_trigger_volume(const ChallengeValue&) {}
    // This game's own index in the challenge (Simulation network local player: StartVoting's local_player).
    virtual int network_local_player() const { return local_player(); }
    // ==== Death Race ==== what the Race natives and the race manager read (the Rust port's challenge/race.rs):
    // the player's trigger tester base this tick (cTriggerTester::GetBasePosition; none without a skater),
    virtual std::optional<std::array<float, 3>> tester_base(int /*id*/) const { return std::nullopt; }
    // a trigger volume's centre by its id (the bounding volume's translation through the instance transform),
    virtual std::optional<std::array<float, 3>> trigger_volume_centre(const std::string& /*volume*/) const { return std::nullopt; }
    // a location's position (cLocationManager::GetLocationPosition),
    virtual std::optional<std::array<float, 3>> location_position(const std::string& /*locator*/) const { return std::nullopt; }
    // and the frame facts Trick.GetCompletedGrindDistance / IsDoingTrick / IsSkaterInAir read.
    virtual double completed_grind_distance(int /*id*/) const { return 0.0; }
    virtual bool doing_trick(int /*id*/) const { return false; }
    virtual bool skater_in_air(int /*id*/) const { return false; }
    virtual double visual_game_tick() const { return 0.0; } // Time.GetVisualGameTick: Simulation::mTick
};

void register_challenge_natives(ChallengeRuntime&, ChallengeGame&, ChallengeContext&);

// The screen fades of a challenge, one object per game (research/PARTY_PLAY.md section 7):
// - cChallengeEffectsManager (StartEffect 0x82D5BEB0, update 0x82D5BB80, finish 0x82D5BFB0): four 20-byte slots (OOB, FadeIn,
//   FadeOut, FadeOutFadeIn) of active / finishing / time / total / persistent / delay. Each 60 Hz update takes 1/60 off a running
//   slot and sends the fade amount: FadeIn t / T, FadeOut (T - t) / T (1 once it stays persistent), FadeOutFadeIn out over the
//   first half and in over the second. A FadeOut that runs out stays at 1 and sends effectfinished at once; the others wait 5
//   updates, then finish, and the update after that clears the slot and sends effectfinished { Effect }. Starting any effect but
//   OOB while the FadeOut stays clears it (a second FadeOut only repeats its effectfinished).
// - cChallengeTeleportManager's faded teleports (TeleportPlayer 0x82D54C90, effect listener 0x82D55940, update 0x82D55A20): a
//   transition > 0.001 s (or any teleport while one runs) is queued; the first starts FadeOut(t / 2); its effectfinished moves
//   the queue and waits 30 updates, then FadeIn(t / 2); the FadeIn's effectfinished ends the transition, moves anything queued
//   since and sends teleporttransitionfinished (a message with no fields).
// - The FE loading fader (OpenLoadingScreen 0x82840578, CloseLoadingScreen 0x82840460 -> 0x825E6BF8): open sets reason bit 1
//   and, below full, a speed of 1 (instant) or 0.04; close clears the bit and with no reason left runs it out at -0.04.
// INFERRED: the fade amount is the black over the game for that update (it is sent again every update, 0 when nothing runs);
// the fader steps once per 30 Hz FE update (as the FE blur ramp in the port) and stops at 0 / 1.
class ChallengeFades {
public:
    using Post = std::function<void(const std::string& message, ChallengeValue fields)>;
    using Move = std::function<void()>;
    // ==== online ==== The Skate 2 engine's rules, as the Rust port has them (its challenge/effects.rs and teleport.rs), for
    // a round that has to run tick for tick like that port's: an effect ends when its time is below 0.001 s and reports at
    // once (TU3: at 0, the fade in five updates later); ResetEffect reports at once; the teleport manager hears an
    // effect's end when the queue delivers it (received()) and starts its fade in before that update's effects step.
    bool skate2_rules = false;
    void start_effect(int effect, double seconds, const Post&);
    void reset_effect(int effect);
    void reset_effect(int effect, const Post&); // skate2_rules: effectfinished now
    void received(int effect, const Post&);     // skate2_rules: effectfinished { Effect } was delivered
    // true when the move waits for a transition (it runs later from update / an effect's end), false when it ran now
    bool teleport(double seconds, Move, const Post&);
    void loading_screen(bool open, bool instant);
    void update(const Post&);       // one 60 Hz game update
    bool transition() const { return in_transition_; }
    float effect_amount() const { return amount_; }
    // HOST: the out-of-bounds static. TU3's OOB effect (slot 0) posts cMsgOutOfBoundaryAmount 0xA5BE2E3B to the same noise
    // pass as the teleport static (handler 827A9C60, research/SESSION_MARKER.md); here the share of OutOfBoundsTime gone while
    // the slot counts down, full at the end (the graph then sends the player back). INFERRED ramp: linear over the countdown.
    float oob_amount() const {
        const auto& s = slots_[0];
        return s.active && s.total > 0.f ? std::clamp(1.f - s.time / s.total, 0.f, 1.f) : 0.f;
    }
    float loading_alpha() const { return alpha_; }
    float black() const { return 1.f - (1.f - amount_) * (1.f - alpha_); }

private:
    struct Slot { bool active = false, finishing = false, persistent = false; float time = 0, total = 0; int delay = 0; };
    void finished(int effect, const Post&);
    std::array<Slot, 4> slots_{};
    float amount_ = 0;
    bool in_transition_ = false;
    float fade_in_seconds_ = 0;
    int wait_ = 0;
    std::vector<Move> queue_;
    float alpha_ = 0, speed_ = 0, fe_carry_ = 0;
    unsigned reasons_ = 0;
    bool instant_out_ = false;
};

// The game finished a line for `player` (the ScoreModule's sequence complete): posts sequencecomplete { PlayerID, SequenceScore,
// Wipedout, StartTick }, then objectivecomplete { ObjectiveGroup, ObjectiveIndex = 0 } for each enabled objective group of that player (1-Up's
// objective 1up_sequence_anywhere: kind 5, predicate `return true`, completes on every finished line). INFERRED order: TU3's
// objective manager evaluates on its own tick after the score feed.
void challenge_sequence_complete(ChallengeRuntime&, ChallengeContext&, int player, double score, bool wipedout, double start_tick = 0);

// A scripted game for console runs and tests (the lab): players "Player 1".., instant teleports / effects / presentations,
// and a script of timed events (posted as the messages the graphs handle):
//   FRAME message key=value ...      e.g.  300 aircompleted PlayerID=$active FirstScorableId=12 Wipedout=0
//   FRAME hudcontinue | hudretry      (the results screen's buttons)
// `$active` is the active player, `$input` the input player.
class HeadlessPartyGame final : public ChallengeGame {
public:
    explicit HeadlessPartyGame(int players);
    void add_script_line(const std::string&);
    // Auto-play: each player acts on the graph's waiting states (skate: leave the start volume, enter the spot, land a flip
    // trick; 1up / spot_battle: score a line; hall_of_meat: bail). Player p scores 5000 - 1500 p; in S.K.A.T.E. player 0 copies
    // every trick and the others miss.
    bool auto_play = false;
    bool online_mode = false; // ==== online ==== the lab's --online: the Online natives answer as in a network game (player 0 local)
    int rematches = 0;  // the end dialog answers Retry / Rematch (hudretry) this many times before Continue
    std::shared_ptr<const ChallengeDataProvider> self;
    void frame(ChallengeRuntime&, int frame);
    bool finished() const { return finished_; }
    std::vector<std::string> take_log() { return std::exchange(log_, {}); }
    ChallengeContext* context = nullptr;

    int player_count() const override { return players_; }
    std::string player_name(int id) const override;
    int input_player() const override { return input_; }
    void set_input_player(int id) override;
    void set_active_player(int id) override;
    void teleport_player(ChallengeRuntime&, int id, const std::string& locator, int pos, bool marker, double seconds, bool set_local) override;
    void start_effect(ChallengeRuntime&, int effect, double seconds) override;
    void reset_effect(ChallengeRuntime&, int effect) override { fades_.reset_effect(effect); }
    void loading_screen(bool open, bool instant) override { fades_.loading_screen(open, instant); }
    bool teleport_fade_in_progress() const override { return fades_.transition(); }
    const ChallengeFades& fades() const { return fades_; }
    void play_presentation(ChallengeRuntime&, int group) override;
    void enter_nis(ChallengeRuntime&, const ChallengeValue&) override;
    void play_highlights(ChallengeRuntime&, int group) override;
    int hom_score(int id) const override;
    int completed_air_180s(int) const override { return 0; }
    double completed_sequence_score(int id) const override { const auto it = seq_.find(id); return it == seq_.end() ? 0 : it->second; }
    bool in_air_with_valid_launch(int) const override { return false; }
    int trick_type(int scorable) const override;
    std::string trick_name(int scorable) const override;
    int trick_index(int scorable) const override { return scorable; }
    std::optional<std::pair<int, bool>> last_trick(int id) const override;
    double random(double lo, double hi) override;
    void session_marker(bool) override {}
    void reset_dmos() override {}
    void hud_changed() override;
    bool online() const override { return online_mode; }
    int local_player() const override { return online_mode ? 0 : input_; }
    // ==== online 1-Up turn ==== what the HUD natives told the game (the lab's --one-up-online reads them)
    std::vector<int> turns_named;
    int clock_starts = 0;
    void hud_turn_named(int player) override { turns_named.push_back(player); }
    void hud_clock_started() override { ++clock_starts; }
    void online_round_sync_point(ChallengeRuntime&, int, const std::string&) override { delayed_.push_back({1, {"onlinesynccomplete", ChallengeValue::table()}}); }
    int min_players_for_voting() const override { return online_mode ? 99 : 3; } // as the online host: no voting
    // ==== Death Race ==== the lab logs what a script reports (Online.OnlineChallengeComplete's arguments, its rows as written)
    void online_challenge_complete(ChallengeRuntime&, std::span<const ChallengeValue> arguments) override;
    // ==== Death Race ==== a headless race is tracked from the world's origin (Race.StartRaceStats needs its start location): the
    // racers have no positions, so their places come from the finishing order alone
    std::optional<std::array<float, 3>> location_position(const std::string& locator) const override {
        return locator.empty() ? std::nullopt : std::optional<std::array<float, 3>>(std::array<float, 3>{});
    }
    // ==== online ==== the lab's --skate2: a Skate 2 graph (ChallengeGame::skate2_graph). The lab also sets the runtime's
    // skate2_rules before start (frame() sets it too). Auto-play's airs land with no spin; the copying player's line holds the
    // armed pattern's trick.
    bool skate2_mode = false;
    bool skate2_graph() const override { return skate2_mode; }
    std::optional<std::pair<int, bool>> finished_air(int id) const override {
        if (!air_now_.contains(id)) return std::nullopt;
        return std::make_pair(0, false);
    }
    bool pattern_matched(int id) const override {
        const auto it = last_trick_.find(id);
        return air_now_.contains(id) && pattern_ >= 0 && it != last_trick_.end() && it->second.first == pattern_;
    }
    void trick_pattern(bool active, int trick) override { pattern_ = active ? trick : -1; }
    double hom_wipeout_score() const override { return last_hom_; }

private:
    struct Event { int frame; std::string message; std::vector<std::pair<std::string, std::string>> fields; };
    int players_ = 2, input_ = 0, active_ = 0;
    std::vector<Event> script_;
    std::vector<std::pair<int, std::pair<std::string, ChallengeValue>>> delayed_; // frames left, message
    std::map<int, int> hom_;
    std::map<int, std::pair<int, bool>> last_trick_;
    std::map<int, std::string> at_;                    // the locator each player stands at ("" once the player skates off)
    std::map<int, std::pair<std::uint64_t, std::string>> teleported_; // each player's last teleport: graph state entry, locator
    ChallengeFades fades_;                             // TU3's effects / faded teleports / loading fader
    std::uint32_t seed_ = 12345;
    bool finished_ = false;
    int frame_ = 0;
    std::vector<std::string> log_;
    int last_central_ = 0;
    int dialog_frames_ = 0;
    std::map<int, double> seq_;
    std::set<int> air_now_;   // skate2_mode: players whose air finished this frame
    int pattern_ = -1;        // skate2_mode: the armed trick pattern
    double last_hom_ = 0;     // skate2_mode: HOM.GetHOMScore
    std::string policy_state_;
    int policy_frames_ = 0, set_trick_ = 10;
    int race_heat_ = 0, race_gates_ = 0;       // ==== Death Race ==== the heat run_heat plays (counted at each entry)
    void policy(ChallengeRuntime&);
};

} // namespace skate3::missions
