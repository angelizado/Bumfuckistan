// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/missions/challenge_natives.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace skate3::missions {
namespace {

using V = ChallengeValue;
using Args = std::span<const ChallengeValue>;
using Out = std::vector<ChallengeValue>;

// Lua::Binding::GetInt / GetFloat / GetBool / GetString with TU3's defaults.
int geti(Args a, std::size_t i, int def = 0) {
    if (i >= a.size()) return def;
    if (a[i].kind == V::Kind::Number) return static_cast<int>(a[i].n);
    if (a[i].kind == V::Kind::String) { try { return std::stoi(a[i].s); } catch (...) {} }
    return def;
}
double getf(Args a, std::size_t i, double def = 0) {
    if (i >= a.size() || a[i].kind != V::Kind::Number) return def;
    return a[i].n;
}
bool getb(Args a, std::size_t i, bool def = false) {
    if (i >= a.size() || a[i].kind == V::Kind::Nil) return def;
    return a[i].truthy();
}
std::string gets(Args a, std::size_t i, std::string def = {}) {
    if (i >= a.size()) return def;
    if (a[i].kind == V::Kind::String) return a[i].s;
    if (a[i].kind == V::Kind::Number) { std::ostringstream o; o << a[i].n; return o.str(); }
    return def;
}
bool is_string(Args a, std::size_t i) { return i < a.size() && (a[i].kind == V::Kind::String || a[i].kind == V::Kind::Number); }
V num(double v) { return V::number(v); }
V boolean(bool v) { return V::boolean(v); }
// A light handle (TU3 pushes a light userdata: highlight / presentation / objective groups); a table keeps it a Lua value.
// TU3 pushes manager objects as light userdata; the port's are small ids, tagged by kind in the high bits.
V handle(const char* type, int id) {
    const std::uint64_t tag = std::string_view(type) == "presentation" ? 1 : std::string_view(type) == "highlights" ? 2
                            : std::string_view(type) == "indicators"   ? 3 : 4;
    return V::handle((tag << 24) | static_cast<std::uint64_t>(id & 0xFFFFFF));
}
int handle_id(Args a, std::size_t i) { return i < a.size() && a[i].kind == V::Kind::Handle ? static_cast<int>(a[i].key & 0xFFFFFF) : -1; }
std::string locator_of(Args a, std::size_t i) {
    if (i >= a.size()) return {};
    if (const auto* l = a[i].get("Locator")) return l->s;
    if (a[i].kind == V::Kind::String) return a[i].s;
    return {};
}

} // namespace

std::uint32_t tu3_hash32(std::string_view text) {
    // GetHashValue32: ChangeState 0x82D05F10 hashes the same way (seed 0x84222325, h = (435 * h) ^ c). INFERRED that the HUD
    // group / location hashes use this routine; the port only compares names.
    std::uint32_t h = 0x84222325u;
    for (const unsigned char c : text) h = (435u * h) ^ c;
    return h;
}

void register_challenge_natives(ChallengeRuntime& rt, ChallengeGame& g, ChallengeContext& c) {
    // ---------------------------------------------------------------- enums (Lua::Binding::BindEnum<...>)
    {
        std::map<std::pair<std::string, std::string>, std::vector<std::pair<std::string, double>>> tables;
#define X(module, table, name, value) tables[{module, table}].emplace_back(name, value);
#include "challenge_enums.inc"
#undef X
        // Effects.eChallengeEffect 0x82D5B600 (registered with the Effects table at 0x823277AC)
        tables[{"Effects", "eChallengeEffect"}] = {{"OOB", 0}, {"FadeIn", 1}, {"FadeOut", 2}, {"FadeOutFadeIn", 3}};
        // ==== Death Race ==== Skate 2's tables the race graph reads (the Rust port's binding_table.rs): TU3 has none of these.
        tables[{"Race", "eRaceType"}] = {{"StandAlone", 0}, {"TrickForTime", 1}, {"FollowMe", 2}, {"Getaway", 3}, {"RandomLegs", 4}, {"GrindRace", 5}};
        tables[{"Race", "eRaceGateAudio"}] = {{"Standard", 0}, {"Shortcut", 1}, {"FinishLap", 2}, {"Finish", 3}};
        tables[{"Race", "eRaceMusicProgress"}] = {{"HALFWAY", 0}, {"THREEQUARTERS", 1}, {"STRAIGHTAWAY", 2}, {"BIGMOMENT", 3}};
        tables[{"VisualIndicators", "eChallengeIndicators"}] = {{"None", 0}, {"Obstacle", 1}, {"RaceNextGate", 2}, {"RaceGates", 3}, {"RaceFinish", 4},
            {"SpotNextGates", 5}, {"SpotGates", 6}, {"SpotFinish", 7}, {"ChallengeBoundary", 8}, {"FollowMeTarget", 9}, {"Teleporter", 10}, {"PinchPoint", 11}};
        tables[{"ChallengeMusic", "eSk8MissionMusicTrigger"}] = {{"Countdown", 0}, {"Start", 1}, {"HalfWay", 2}, {"ThreeQuarters", 3}, {"StraightAway", 4},
            {"Abort", 5}, {"AlmostOver", 6}, {"Over", 7}, {"Win", 8}, {"Lose", 9}, {"JumpShort", 10}};
        for (const auto& [k, v] : tables) rt.add_enum(k.first, k.second, v);
    }
    const auto add = [&](const char* m, const char* n, ChallengeNative f) { rt.add_native(m, n, std::move(f)); };
    const auto none = [](ChallengeRuntime&, Args) -> Out { return {}; };
    const auto ret_false = [](ChallengeRuntime&, Args) -> Out { return {boolean(false)}; };
    const auto trace = [&c](std::string s) { if (c.trace.size() < 4096) c.trace.push_back(std::move(s)); };

    // ---------------------------------------------------------------- Challenge (ModuleChallenge)
    add("Challenge", "GetGameMode", [&c](ChallengeRuntime&, Args) -> Out { return {num(c.game_mode)}; }); // 0x828401D0
    add("Challenge", "GetChallengeType", [&c](ChallengeRuntime&, Args) -> Out { return {num(c.challenge_type)}; }); // 0x8283FEF0
    add("Challenge", "GetPlayerName", [&g](ChallengeRuntime&, Args a) -> Out { return {V::string(g.player_name(geti(a, 0, 0)))}; });
    add("Challenge", "CompleteChallenge", [&c, trace](ChallengeRuntime&, Args a) -> Out { // 0x8283FD00
        c.challenge_completed = true;
        c.completion = geti(a, 1, 0);
        trace("Challenge.CompleteChallenge " + std::to_string(c.completion));
        return {};
    });
    add("Challenge", "NotifyChallengeRunning", none);              // 0x82840600: audio / ChallengeAudioManager state 11
    add("Challenge", "NotifyChallengeCompleteForObjectives", none); // 0x82840130: message 465417748 to objectives
    add("Challenge", "SendPlayerRoundResult", none);               // 0x8283FF98: online result message
    add("Challenge", "SendPlayerOverallResult", none);             // 0x82840070: online result message
    add("Challenge", "OpenLoadingScreen", [&g](ChallengeRuntime&, Args a) -> Out { g.loading_screen(true, getb(a, 0, false)); return {}; }); // 0x82840578
    add("Challenge", "CloseLoadingScreen", [&g](ChallengeRuntime&, Args) -> Out { g.loading_screen(false, false); return {}; });           // 0x82840460
    add("Challenge", "GetTeleportFadeInProgress", [&g](ChallengeRuntime&, Args) -> Out { return {V::boolean(g.teleport_fade_in_progress())}; }); // 0x828402D0 (+52 of the teleport manager)

    // ---------------------------------------------------------------- ChallengeManager
    add("ChallengeManager", "GetSkaterCount", [&g](ChallengeRuntime&, Args) -> Out { return {num(g.player_count())}; }); // 0x828446E0
    add("ChallengeManager", "GetNumHumanSkaters", [&g](ChallengeRuntime&, Args) -> Out { return {num(g.player_count())}; }); // 0x82844760
    add("ChallengeManager", "SetPlayer", [&g, trace](ChallengeRuntime&, Args a) -> Out { // 0x828448C8: message 1221864495
        trace("ChallengeManager.SetPlayer " + std::to_string(geti(a, 0)));
        g.set_active_player(geti(a, 0));
        return {};
    });
    add("ChallengeManager", "SwitchCamera", [&g](ChallengeRuntime&, Args a) -> Out { g.set_input_player(geti(a, 0)); return {}; }); // 0x82844960
    add("ChallengeManager", "SetManualsAreConnectors", [&g](ChallengeRuntime&, Args a) -> Out { // 0x828443F8: players[+116] (scoring connector rule)
        // RECOVERED (TU3 828443F8): the bool argument stored at the player's row byte +0x74, for any graph (TU3's own too: the
        // career's street contests call it with true when a round starts). Skate 2 graph: the Rust port's players.rs (on, player).
        g.manuals_are_connectors(geti(a, 1, g.local_player()), getb(a, 0, true));
        return {};
    });

    // ---------------------------------------------------------------- GameMode (debug tweakables, retail values)
    add("GameMode", "OneUpSpeedRounds", ret_false);    // 0x82839358
    add("GameMode", "SkateSpeedRounds", ret_false);    // 0x82839358
    add("GameMode", "SpotBattleHOMRoundOverride", ret_false); // 0x82839358
    add("GameMode", "SpotBattleHOMNumRounds", [](ChallengeRuntime&, Args) -> Out { return {num(2)}; }); // 0x828393B8
    add("GameMode", "GetMinPlayersForVoting", [&g](ChallengeRuntime&, Args) -> Out { return {num(g.min_players_for_voting())}; }); // 0x828393E8

    // ---------------------------------------------------------------- Online (offline answers: IsNetworkGame() == 0)
    add("Online", "IsOnline", [&g](ChallengeRuntime&, Args) -> Out { return {boolean(g.online())}; }); // 0x82846248
    add("Online", "IsTeamChallenge", ret_false);          // 0x82846340
    add("Online", "IsPlayerDisconnected", [&g](ChallengeRuntime&, Args a) -> Out { return {boolean(g.player_disconnected(geti(a, 0)))}; }); // 0x82847208
    add("Online", "GetLocalPlayerID", [&g](ChallengeRuntime&, Args) -> Out { return {num(g.local_player())}; }); // 0x828466C8
    add("Online", "GetNumOnlineSkaters", [&g](ChallengeRuntime&, Args) -> Out { return {num(g.player_count())}; }); // 0x82846778
    add("Online", "GetSkaterName", [&g](ChallengeRuntime&, Args a) -> Out { return {V::string(g.player_name(geti(a, 0)))}; }); // 0x828464C8
    add("Online", "GetTeam", [](ChallengeRuntime&, Args) -> Out { return {num(1)}; }); // 0x828463D8: players[+112] + 1 (team 0)
    add("Online", "GetGhostID", [](ChallengeRuntime&, Args) -> Out { return {num(6)}; }); // 0x82847998
    add("Online", "SwitchCamera", [&g](ChallengeRuntime&, Args a) -> Out { g.set_input_player(geti(a, 0)); return {}; }); // 0x82844960
    add("Online", "OnlineChallengeRoundSyncPoint", [&g, trace](ChallengeRuntime& r, Args a) -> Out { // 0x82846E58: network game only
        trace("Online.OnlineChallengeRoundSyncPoint " + std::to_string(geti(a, 0)) + " " + locator_of(a, 1));
        g.online_round_sync_point(r, geti(a, 0), locator_of(a, 1));
        return {};
    });
    add("Online", "OnlineChallengeComplete", [&g, trace](ChallengeRuntime& r, Args a) -> Out { // 0x82846878: network game only
        trace("Online.OnlineChallengeComplete (" + std::to_string(a.size()) + " arguments)");
        g.online_challenge_complete(r, a);
        return {};
    });
    add("Online", "UnpauseSim", none);                    // 0x828471B8: pulls the online sign-in pause
    add("Online", "LeaveGame", [&c, trace](ChallengeRuntime&, Args) -> Out { // 0x828465E0: Flow message 15 (back to the FE)
        c.challenge_completed = true;
        trace("Online.LeaveGame");
        return {};
    });
    // Voting (ChallengeVotingManager): InitVoting creates the "voting" HUD group, StartVoting opens it; offline nobody else votes.
    // ==== online ==== A Skate 2 graph votes as the Rust port's challenge/voting.rs (VOT:120-206): StopVoting averages the
    // connected non-votee players' scores (OK = 1 for one who did not vote) in f32 and posts votingcomplete { PlayerID, Score }.
    add("Online", "InitVoting", [&c, &g](ChallengeRuntime&, Args) -> Out {
        if (g.skate2_graph()) c.voting.initialized = true;
        return {};
    });
    add("Online", "DeInitVoting", [&c, &g](ChallengeRuntime&, Args) -> Out {
        if (g.skate2_graph() && c.voting.initialized) {
            c.voting.initialized = false;
            c.voting.clear();
        }
        return {};
    });
    add("Online", "StartVoting", [&c, &g](ChallengeRuntime&, Args a) -> Out {
        if (!g.skate2_graph() || !c.voting.initialized) return {};
        if (c.voting.in_voting) c.voting.clear();
        c.voting.votee = geti(a, 0);
        c.voting.local_player = g.network_local_player();
        c.voting.in_voting = true;
        return {};
    });
    add("Online", "StopVoting", [&c, &g, trace](ChallengeRuntime& r, Args) -> Out {
        if (!g.skate2_graph() || !c.voting.initialized) return {};
        int count = 0, total = 0;
        for (int p = 0; p < std::clamp(g.player_count(), 0, 9); ++p)
            if (p != c.voting.votee && !g.player_disconnected(p)) {
                ++count;
                total += c.voting.scores[static_cast<std::size_t>(p)];
            }
        const float average = count == 0 ? 0.f : static_cast<float>(total) / static_cast<float>(count);
        V m = V::table();
        m.set("PlayerID", num(static_cast<float>(c.voting.votee)));
        m.set("Score", num(average));
        trace("Online.StopVoting votee " + std::to_string(c.voting.votee) + " average " + std::to_string(average));
        r.post("votingcomplete", m);
        c.voting.clear();
        return {};
    });
    add("Online", "SetPlayersChoice", none);

    // ---------------------------------------------------------------- AI (Party Play competitors are all players)
    add("AI", "SelectCharacters", none);                 // 0x8284B338: ChallengeAIManager picks pros (none in Party Play)
    add("AI", "LoadPaths", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; }); // 0x8284A440 returns 0
    add("AI", "UnloadPaths", none);
    add("AI", "FilterPaths", none);
    add("AI", "FilterReset", none);
    add("AI", "GetNumCompetitors", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; });
    // 0x8284ADC8 / 0x8284AF20: a human player's skater -> message 2034883265 (pin 1 / 0); HOST: inactive players are not drawn
    add("AI", "PinAI", [&g](ChallengeRuntime&, Args a) -> Out { g.pin_player(geti(a, 0), true); return {}; });
    add("AI", "UnpinAI", [&g](ChallengeRuntime&, Args a) -> Out { g.pin_player(geti(a, 0), false); return {}; });
    add("AI", "ClearBehavior", none);
    add("AI", "SetPreferredAIPathSkillLevel", none);
    add("AI", "SetScoreBiasMultiplier", none);
    add("AI", "StartPath", none);
    add("AI", "UnspawnAI", none);
    add("AI", "FollowTrickPattern", ret_false);
    add("AI", "GetCharacterPercentageWillDoABDTrick", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; });
    add("AI", "SpawnAIAtLocation", [&g](ChallengeRuntime& r, Args a) -> Out { // 0x8284A248: a player's skater at a location
        g.teleport_player(r, geti(a, 0), locator_of(a, 1), geti(a, 0), true, 0, false);
        return {};
    });
    add("AI", "RepositionAI", [&g, trace](ChallengeRuntime& r, Args a) -> Out { // 0x8284A950 -> TeleportPlayer 0x82D54C90
        const int id = geti(a, 0);
        // ==== online ==== Skate 2 graph (the Rust port's natives.rs ai_reposition): transitionTime defaults to 1.0 and an
        // empty location falls back to the fourth argument's
        const bool s2 = g.skate2_graph();
        std::string locator = locator_of(a, 1);
        if (s2 && locator.empty()) locator = locator_of(a, 3);
        trace("AI.RepositionAI " + std::to_string(id) + " " + locator);
        g.teleport_player(r, id, locator, geti(a, 2, id), getb(a, 3, false), getf(a, 4, s2 ? 1.0 : 0.0), getb(a, 5, false));
        return {};
    });

    // ---------------------------------------------------------------- ChallengeTimer (cChallengeTimerManager)
    add("ChallengeTimer", "AddCountdownTimer", [](ChallengeRuntime& r, Args a) -> Out { return {num(r.add_timer(getf(a, 0)))}; }); // 0x82D5C230
    add("ChallengeTimer", "AddHUDCountdownTimer", [](ChallengeRuntime& r, Args a) -> Out { return {num(r.add_timer(getf(a, 0), true))}; }); // 0x82D5C378
    add("ChallengeTimer", "RemoveCountdownTimer", [](ChallengeRuntime& r, Args a) -> Out { r.remove_timer(geti(a, 0)); return {}; }); // 0x82D5C4E0
    add("ChallengeTimer", "RemoveHUDCountdownTimer", [](ChallengeRuntime& r, Args a) -> Out { r.remove_timer(geti(a, 0)); return {}; });
    add("ChallengeTimer", "ResetCountdownTimer", [](ChallengeRuntime& r, Args a) -> Out { r.reset_timer(geti(a, 0), getf(a, 1)); return {}; }); // 0x82D5C5C0

    // ---------------------------------------------------------------- HUD2 (HUDManager2 state)
    const auto hud_changed = [&g]() { g.hud_changed(); };
    add("HUD2", "GetGroupHash", [](ChallengeRuntime&, Args a) -> Out { return {num(tu3_hash32(gets(a, 0)))}; }); // 0x8284FCC8
    add("HUD2", "CreateGroup", [&c, &g](ChallengeRuntime& r, Args a) -> Out { // 0x8284FD78
        const bool existed = c.hud.groups.contains(gets(a, 0));
        auto& grp = c.hud.groups[gets(a, 0)];
        grp.components.clear();
        if (a.size() > 2)
            for (const auto& item : a[2].items) if (item.kind == V::Kind::Number) grp.components.push_back(static_cast<int>(item.n));
        // HUDManager2 loads the group's movies, then sends hudloaded { GroupHash } (ChallengeGame::hud_group_created)
        g.hud_group_created(r, gets(a, 0), static_cast<double>(tu3_hash32(gets(a, 0))), grp.components.size(), existed);
        grp.loaded = true;
        g.hud_changed();
        return {handle("hudgroup", static_cast<int>(tu3_hash32(gets(a, 0)) & 0x7FFFFFFF))};
    });
    add("HUD2", "DeleteGroup", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x8284FFD8
        c.hud.groups.erase(gets(a, 0));
        std::erase(c.hud.active, gets(a, 0));
        hud_changed();
        return {};
    });
    add("HUD2", "SetActiveGroup", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x82850080 AddGroupToActive
        const auto n = gets(a, 0);
        if (std::find(c.hud.active.begin(), c.hud.active.end(), n) == c.hud.active.end()) c.hud.active.push_back(n);
        hud_changed();
        return {};
    });
    add("HUD2", "RemoveGroupFromActive", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { std::erase(c.hud.active, gets(a, 0)); hud_changed(); return {}; });
    add("HUD2", "Show", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x82850138: component visible flag
        if (auto it = c.hud.groups.find(gets(a, 0)); it != c.hud.groups.end()) {
            it->second.shown[geti(a, 1)] = getb(a, 2, false);
            if (geti(a, 1) == 15 && getb(a, 2, false)) ++c.hud.dpo.show_serial; // DPOHUD shown (again): a run's bar
        }
        // the in-game HUD group "main" (always there in TU3, not a challenge group): its TrickDisplayHUD (gHUDComponentNames[8]) is
        // the trick text / score / multiplier movie; HUDManager2::Update sends it OnHide (SetScreenState 19) and its update stops
        if (gets(a, 0) == "main" && geti(a, 1) == 8) c.hud.trick_display = getb(a, 2, false);
        hud_changed();
        return {};
    });
    const auto central = [&c, hud_changed](ChallengeHud::Central::Kind kind, Args a) {
        auto& m = c.hud.central;
        m.kind = kind;
        m.id = gets(a, 0);
        m.type = geti(a, 1, 0);
        m.args = {};
        if (kind == ChallengeHud::Central::Kind::Custom) {
            // 0x82850968 -> 0x82664038: the third argument is one parameter string, handed to the localizer's formatter
            // (0x8290C9A0) with the message id; INFERRED: a comma-separated list (the graphs build it with '%s,%d').
            const std::string list = is_string(a, 2) ? gets(a, 2) : std::string();
            std::size_t from = 0;
            for (std::size_t i = 0; i < m.args.size(); ++i) {
                const auto comma = i + 1 < m.args.size() ? list.find(',', from) : std::string::npos;
                m.args[i] = from <= list.size() ? list.substr(from, comma == std::string::npos ? std::string::npos : comma - from) : std::string();
                if (comma == std::string::npos) break;
                from = comma + 1;
            }
            m.audio = geti(a, 3, 0);
        } else {
            for (std::size_t i = 0; i < 4; ++i) m.args[i] = is_string(a, 2 + i) ? gets(a, 2 + i) : std::string();
            m.audio = kind == ChallengeHud::Central::Kind::Modified ? (getb(a, 6, false) ? 1 : 0) : geti(a, 6, 0);
        }
        ++m.serial;
        if (kind == ChallengeHud::Central::Kind::Modified) c.hud.modified_visible = true;
        hud_changed();
    };
    add("HUD2", "ShowCentralMessage", [central](ChallengeRuntime&, Args a) -> Out { central(ChallengeHud::Central::Kind::Plain, a); return {}; }); // 0x82850618
    add("HUD2", "ShowModifiedCentralMessage", [central](ChallengeRuntime&, Args a) -> Out { // 0x82850770 (nothing for a non-string id)
        if (is_string(a, 0)) central(ChallengeHud::Central::Kind::Modified, a);
        return {};
    });
    add("HUD2", "ShowCustomCentralMessage", [central](ChallengeRuntime&, Args a) -> Out { central(ChallengeHud::Central::Kind::Custom, a); return {}; }); // 0x82850968
    // Team messages: teams are online only (Online.IsTeamChallenge is false offline); shown like the plain message.
    add("HUD2", "ShowTeamCentralMessage", [central](ChallengeRuntime&, Args a) -> Out { central(ChallengeHud::Central::Kind::Plain, a); return {}; });
    add("HUD2", "ShowCustomTeamCentralMessage", [central](ChallengeRuntime&, Args a) -> Out { central(ChallengeHud::Central::Kind::Custom, a); return {}; });
    add("HUD2", "ClearModifiedCentralMessage", [&c, hud_changed](ChallengeRuntime&, Args) -> Out { c.hud.modified_visible = false; hud_changed(); return {}; }); // 0x828508E0
    add("HUD2", "StartCountdown", [&c, &g, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x82850468: "countdown" value, shown
        g.hud_clock_started(); // ==== online 1-Up turn ==== before the group is looked up, as the Rust port's start_countdown
        if (!c.hud.groups.contains(gets(a, 0))) return {};
        c.hud.countdown.value = geti(a, 1);
        c.hud.countdown.on = true;
        ++c.hud.countdown.serial;
        hud_changed();
        return {};
    });
    add("HUD2", "StartTimer", [&c, &g, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x82850540: "timer" follows a timer id
        g.hud_clock_started(); // ==== online 1-Up turn ==== before the group is looked up, as the Rust port's start_timer
        const auto group = c.hud.groups.find(gets(a, 0));
        if (group == c.hud.groups.end()) return {};
        c.hud.timer.timer_id = geti(a, 1);
        c.hud.timer.on = true;
        c.hud.timer.group = group->first;
        group->second.shown[0] = true; // the timer instance's visible byte (+8 = 1)
        hud_changed();
        return {};
    });
    add("HUD2", "ShowSkateMessage", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x82850F18 "throwdownmessage": letters
        if (!c.hud.groups.contains(gets(a, 0))) return {};
        c.hud.skate.letters = geti(a, 1);
        c.hud.skate.on = getb(a, 2, true);
        c.hud.skate.flag = getb(a, 3, false);
        ++c.hud.skate.serial;
        hud_changed();
        return {};
    });
    // Leaderboard (LeaderboardHUDData, challenge_natives.hpp): rows are player ids. RECOVERED writes: SetRank 0x82851598 row+0,
    // SetInt 0x82851680 row+4, SetFloat 0x828517D0 row+16, SetIgnoreStatus 0x82851708 row+57, SetPlayerHighlight 0x82851B20 row+56,
    // LeaderboardSetTurn 0x828513C8 row+58 (only: that row on, the others off), each marking the data dirty (+560).
    const auto row = [&c](int id) -> ChallengeHud::Row* {
        auto& lb = c.hud.leaderboard;
        if (lb.rows.empty()) lb.reset();
        if (id < 0 || id >= static_cast<int>(lb.rows.size())) return nullptr;
        return &lb.rows[static_cast<std::size_t>(id)];
    };
    const auto dirty = [&c, hud_changed]() { ++c.hud.leaderboard.serial; hud_changed(); };
    add("HUD2", "LeaderboardHUDInit", [&c, &g, dirty](ChallengeRuntime&, Args a) -> Out { // 0x82851018
        auto& lb = c.hud.leaderboard;
        if (lb.rows.empty()) lb.reset();
        lb.menu_type = geti(a, 1); // +556
        // +412. TU3 holds six rows (its games are six players); HOST: this port's online games hold eight, as the movie's row clips do
        // (player_0 .. player_7), so a seventh and an eighth player get their rows too.
        lb.count = std::clamp(geti(a, 2), 0, 8);
        for (int i = static_cast<int>(lb.rows.size()); i < lb.count; ++i) { auto& r = lb.rows.emplace_back(); r.rank = i + 1; r.index = i; }
        lb.teams = getb(a, 3, false); // +562
        // Simulation::GetLocalPlayerID. ==== online ==== a network game: this game's own player, whoever the view is on. Not
        // local_player() (Online.GetLocalPlayerID), which follows Online.SwitchCamera: a board set up in the tick the camera went
        // to the turn player highlighted that player's row on every console (the user, 2026-11-27: "other players points listed
        // in the thing as mine and vise versa").
        const int local = g.online() ? g.network_local_player() : g.input_player();
        for (int i = 0; i < lb.count; ++i) {
            auto& r = lb.rows[static_cast<std::size_t>(i)];
            r.name = "#" + g.player_name(i); // "#%s" of the PlayersBackEnd name
            r.highlight = i == local;        // row+56
            r.team = 0;                      // INFERRED: the players table's team (+0x70), 0 offline
        }
        dirty();
        return {};
    });
    add("HUD2", "LeaderboardHUDReset", [&c, dirty](ChallengeRuntime&, Args) -> Out { c.hud.leaderboard.reset(); dirty(); return {}; }); // 0x82851978 -> 0x8266A5D0
    add("HUD2", "LeaderboardHUDSetRank", [row, dirty](ChallengeRuntime&, Args a) -> Out { if (auto* r = row(geti(a, 1))) r->rank = geti(a, 2); dirty(); return {}; });
    add("HUD2", "LeaderboardHUDSetInt", [row, dirty](ChallengeRuntime&, Args a) -> Out { if (auto* r = row(geti(a, 1))) r->value = geti(a, 2); dirty(); return {}; });
    add("HUD2", "LeaderboardHUDSetFloat", [row, dirty](ChallengeRuntime&, Args a) -> Out { if (auto* r = row(geti(a, 1))) r->fvalue = getf(a, 2); dirty(); return {}; });
    add("HUD2", "LeaderboardHUDSetPlayerHighlight", [row, dirty](ChallengeRuntime&, Args a) -> Out { if (auto* r = row(geti(a, 1, 0))) r->highlight = getb(a, 2, true); dirty(); return {}; });
    add("HUD2", "LeaderboardHUDSetIgnoreStatus", [row, dirty](ChallengeRuntime&, Args a) -> Out { if (auto* r = row(geti(a, 1))) r->ignored = getb(a, 2, false); dirty(); return {}; });
    add("HUD2", "LeaderboardHUDSetVariantString", [&c, dirty](ChallengeRuntime&, Args a) -> Out { c.hud.leaderboard.variant = gets(a, 1); dirty(); return {}; }); // 0x82851AA0 -> +424
    add("HUD2", "LeaderboardHUDSetTeamRank", none);  // teams: online only
    add("HUD2", "LeaderboardHUDSetTeamScore", none);
    add("HUD2", "LeaderboardSetTurn", [&c, &g, row, dirty](ChallengeRuntime&, Args a) -> Out { // 0x828513C8
        const int id = geti(a, 1);
        const bool on = getb(a, 2, true), only = getb(a, 3, on);
        if (on && only) g.hud_turn_named(id); // ==== online 1-Up turn ==== (the Rust port: is_turn && exclusive, both true by default)
        if (!only) { if (auto* r = row(id)) r->turn = on; }
        else for (int i = 0; i < c.hud.leaderboard.count; ++i) c.hud.leaderboard.rows[static_cast<std::size_t>(i)].turn = (i == id) && on;
        dirty();
        return {};
    });
    // ABD (S.K.A.T.E.): the set trick, the copy attempt and the already-been-done list (cSkateChallengeManager +228 / +272 / list).
    // SetTrickRefresh / CopyTrickRefresh / SetListRefresh: an item's HAL name (TrickScoringSettings), the gesture of its first input
    // and 180 x |completed air 180s|; an empty item is "#", "none", 0.
    const auto abd_trick = [&g](const std::optional<SkateTrackers::Item>& item, bool gesture) {
        ChallengeHud::Abd::Trick t;
        if (!item || item->trick < 0) return t;
        t.hal = g.trick_hal(item->trick);
        if (gesture) t.gesture = g.trick_gesture(item->trick);
        // ==== online ==== a Skate 2 graph keeps the |half turns| in the item, -1 without an air
        t.spin = 180 * (g.skate2_graph() ? std::max(item->spin, 0) : std::abs(item->spin));
        return t;
    };
    add("HUD2", "ABDHUDRefreshSetTrick", [&c, abd_trick, hud_changed](ChallengeRuntime&, Args) -> Out { // 0x82852858 (+272 mSetItem)
        c.hud.abd.set = abd_trick(c.skate.set, true);
        ++c.hud.abd.set_serial;
        hud_changed();
        return {};
    });
    add("HUD2", "ABDHUDRefreshCopyTrick", [&c, abd_trick, hud_changed](ChallengeRuntime&, Args) -> Out { // 0x828528D0 (+228 mAttemptItem)
        c.hud.abd.copy = abd_trick(c.skate.attempt, true);
        ++c.hud.abd.copy_serial;
        hud_changed();
        return {};
    });
    add("HUD2", "ABDHUDRefreshTrickList", [&c, &g, abd_trick, hud_changed](ChallengeRuntime&, Args) -> Out { // 0x82852678
        // row i = ring slot i (storage order, not recency) for i < the item limit (at most 5); the count ends at the limit, "#" rows
        // included (SetHalName sets the count to index + 1)
        c.hud.abd.list.clear();
        const int limit = std::clamp(c.skate.list_limit, 0, 5);
        for (int i = 0; i < limit; ++i) {
            const auto slot = static_cast<std::size_t>(i);
            std::optional<SkateTrackers::Item> item;
            if (g.skate2_graph()) { // ==== online ==== Skate 2's ring of five entries (SkateTrackers::ring), by slot
                const auto& e = c.skate.ring[slot];
                if (e.used) item = SkateTrackers::Item{e.trick, -1, e.spin, e.switched};
            } else if (slot < c.skate.already_done.size()) {
                item = c.skate.already_done[slot];
            }
            c.hud.abd.list.push_back(abd_trick(item, false));
        }
        ++c.hud.abd.list_serial;
        hud_changed();
        return {};
    });
    add("HUD2", "ABDHUDSetListVisible", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x82852AF0 (+16, dirty +2355)
        c.hud.abd.list_visible = getb(a, 1, true);
        ++c.hud.abd.visible_serial;
        hud_changed();
        return {};
    });
    add("HUD2", "ABDHUDClearList", [&c, hud_changed](ChallengeRuntime&, Args) -> Out { // 0x82852948: the rows "#", count 0
        c.hud.abd.list.clear();
        ++c.hud.abd.list_serial;
        hud_changed();
        return {};
    });
    add("HUD2", "DPOSetTitle", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { c.hud.dpo.title = gets(a, 1); hud_changed(); return {}; });
    add("HUD2", "DPOSetFormatType", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { c.hud.dpo.format = geti(a, 1); hud_changed(); return {}; });
    add("HUD2", "DPOSetIcon", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { c.hud.dpo.icon = geti(a, 1); hud_changed(); return {}; });
    add("HUD2", "DPOSetParams", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { // 0x82852D20: a missing number is 0
        c.hud.dpo.a = getf(a, 1); c.hud.dpo.b = getf(a, 2); ++c.hud.dpo.params_serial; hud_changed(); return {}; });
    add("HUD2", "DPOSetTeamColour", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { const int t = geti(a, 1, -1); c.hud.dpo.colour = t == 0 ? 0 : t == 1 ? 1 : 2; hud_changed(); return {}; });

    // ---------------------------------------------------------------- FrontEnd (results screen, dialogs)
    add("FrontEnd", "Results_SetNumPlayers", [&c, hud_changed](ChallengeRuntime&, Args a) -> Out { c.results.players = geti(a, 0); c.results.rows.resize(static_cast<std::size_t>(std::max(0, c.results.players))); hud_changed(); return {}; });
    add("FrontEnd", "Results_SetMainTitle", [&c](ChallengeRuntime&, Args a) -> Out { c.results.title = gets(a, 0); return {}; });
    add("FrontEnd", "Results_SetColTitle", [&c](ChallengeRuntime&, Args a) -> Out {
        const int i = geti(a, 0);
        if (i >= 0 && i < 16) { if (static_cast<int>(c.results.columns.size()) <= i) c.results.columns.resize(static_cast<std::size_t>(i) + 1); c.results.columns[static_cast<std::size_t>(i)] = gets(a, 1); }
        return {};
    });
    add("FrontEnd", "Results_SetResultsMenuType", [&c](ChallengeRuntime&, Args a) -> Out { c.results.menu_type = geti(a, 0); return {}; });
    add("FrontEnd", "Results_SetActiveResultsMenu", [&c](ChallengeRuntime&, Args a) -> Out { c.results.active_menu = geti(a, 0, 0); return {}; });
    // Results_SetPlayerData 0x82854CD8 (index, ...): the row's values as passed (place, name / player id, ints, the float).
    add("FrontEnd", "Results_SetPlayerData", [&c, &g](ChallengeRuntime&, Args a) -> Out {
        const int i = geti(a, 0);
        if (i < 0 || i > 15) return {};
        if (static_cast<int>(c.results.rows.size()) <= i) c.results.rows.resize(static_cast<std::size_t>(i) + 1);
        auto& r = c.results.rows[static_cast<std::size_t>(i)];
        r.values.assign(a.begin() + 1, a.end());
        r.name = g.player_name(geti(a, 5, i)); // the 6th argument defaults to the row index: the player whose name shows
        return {};
    });
    add("FrontEnd", "Results_SetPlayerScoreIgnored", [&c](ChallengeRuntime&, Args a) -> Out {
        const int i = geti(a, 0);
        if (i >= 0 && i < static_cast<int>(c.results.rows.size())) c.results.rows[static_cast<std::size_t>(i)].ignored = getb(a, 1, false);
        return {};
    });
    add("FrontEnd", "Results_SetSecondLBPlayerScoreIgnored", none);
    add("FrontEnd", "SetEndChallengeOption", [&c](ChallengeRuntime&, Args a) -> Out { // 0x82855548: slot Int -> option
        const int slot = geti(a, 0);
        if (slot >= 0 && slot < 8) { if (static_cast<int>(c.results.end_options.size()) <= slot) c.results.end_options.resize(static_cast<std::size_t>(slot) + 1, -1); c.results.end_options[static_cast<std::size_t>(slot)] = geti(a, 1); }
        return {};
    });
    add("FrontEnd", "OpenContinueRetryDialog", [&c, &g, trace](ChallengeRuntime&, Args a) -> Out { // 0x82854360: FE state 4 (end challenge)
        c.results.open = true;
        c.results.dialog = "continue_retry";
        c.results.retry_allowed = getb(a, 0, false);
        c.results.continue_allowed = getb(a, 1, c.results.retry_allowed);
        trace("FrontEnd.OpenContinueRetryDialog");
        g.hud_changed();
        return {};
    });
    add("FrontEnd", "OpenPressADialog", [&c, &g, trace](ChallengeRuntime&, Args a) -> Out { // 0x828545D0: FE state 32 (partyplay_start)
        c.results.dialog = "press_a";
        c.results.press_a_player = geti(a, 0, 1);
        c.results.press_a_round = geti(a, 1, 1);
        trace("FrontEnd.OpenPressADialog player " + std::to_string(c.results.press_a_player) + " round " + std::to_string(c.results.press_a_round));
        g.hud_changed();
        return {};
    });

    // ---------------------------------------------------------------- Skate (cSkateChallengeManager)
    add("Skate", "ResetSkateTrackers", [&c](ChallengeRuntime&, Args) -> Out { // 0x82847BB0
        c.skate.current = -1;
        for (auto& i : c.skate.already_done) i = {};
        c.skate.already_done.clear();
        c.skate.attempt.reset();
        c.skate.set.reset();
        // Skate 2 (skate.rs reset): index -1, the first `limit` ring entries empty
        c.skate.ring_index = -1;
        for (int i = 0; i < std::clamp(c.skate.list_limit, 0, 5); ++i) c.skate.ring[static_cast<std::size_t>(i)].used = false;
        return {};
    });
    add("Skate", "ResetAttemptItem", [&c](ChallengeRuntime&, Args) -> Out { c.skate.attempt.reset(); return {}; }); // 0x82848340 (+228 = 0)
    add("Skate", "ResetSetItem", [&c](ChallengeRuntime&, Args) -> Out { c.skate.set.reset(); return {}; });         // 0x82848360 (+272 = 0)
    add("Skate", "SetAlreadyBeenDoneListItemLimit", [&c](ChallengeRuntime&, Args a) -> Out { c.skate.list_limit = std::min(geti(a, 0, 5), 5); return {}; }); // 0x82848218: min(n, 5)
    add("Skate", "AddTrickToAlreadyBeenDoneList", [&c, &g](ChallengeRuntime&, Args a) -> Out { // 0x82848188 -> 0x8256CE20
        const int trick = geti(a, 0), player = geti(a, 1);
        if (g.skate2_graph()) {
            // ==== online ==== skate.rs add_trick_to_already_been_done: repeated = an occupied entry of the first `limit`
            // with the same trick AND the same absolute half-spin count; else the next ring entry and the set item, and
            // pattern 0 armed with it.
            const auto air = g.finished_air(player);
            const int spin = air ? air->first : -1;
            const bool switched = air && air->second;
            const int limit = std::clamp(c.skate.list_limit, 0, 5);
            for (int i = 0; i < limit; ++i) {
                const auto& e = c.skate.ring[static_cast<std::size_t>(i)];
                if (e.used && e.trick == trick && e.spin == spin) return {boolean(false)};
            }
            c.skate.ring_index += 1;
            if (c.skate.ring_index == c.skate.list_limit) c.skate.ring_index = 0;
            const int at = std::clamp(c.skate.ring_index, 0, 4);
            c.skate.ring[static_cast<std::size_t>(at)] = {true, trick, spin, switched};
            c.skate.set = SkateTrackers::Item{trick, player, spin, switched};
            c.skate.current = at;
            c.skate.already_done.clear(); // the HUD list, oldest to newest
            for (int k = 1; k <= limit; ++k) {
                const auto& e = c.skate.ring[static_cast<std::size_t>((at + k) % std::max(limit, 1))];
                if (e.used) c.skate.already_done.push_back({e.trick, -1, e.spin, e.switched});
            }
            g.trick_pattern(true, trick);
            return {boolean(true)};
        }
        SkateTrackers::Item item{trick, player, g.completed_air_180s(player), false};
        // RECOVERED (0x8256CE20): refused when the trick with the same spin count is in the first `limit` slots; else the ring of
        // `limit` 44-byte slots advances (index = (index + 1) mod limit, -1 at first) and the slot is written
        const int limit = std::clamp(c.skate.list_limit, 1, 5);
        for (int i = 0; i < limit && i < static_cast<int>(c.skate.already_done.size()); ++i) {
            const auto& d = c.skate.already_done[static_cast<std::size_t>(i)];
            if (d.trick == trick && d.spin == item.spin) return {boolean(false)}; // already been done
        }
        if (const auto t = g.last_trick(player)) item.flag = t->second;
        c.skate.current = (c.skate.current + 1) % limit;
        if (static_cast<int>(c.skate.already_done.size()) <= c.skate.current) c.skate.already_done.resize(static_cast<std::size_t>(c.skate.current) + 1);
        c.skate.already_done[static_cast<std::size_t>(c.skate.current)] = item;
        c.skate.set = item; // the set trick the followers copy (+272)
        return {boolean(true)};
    });
    add("Skate", "UpdateAttemptItem", [&c, &g](ChallengeRuntime&, Args a) -> Out { // 0x82848278: the attempt (+228..+268)
        if (g.skate2_graph()) { // skate.rs update_attempt_item: the finished air's |spin| (-1 without one) and switched start
            const auto air = g.finished_air(geti(a, 1));
            c.skate.attempt = SkateTrackers::Item{geti(a, 0), geti(a, 1), air ? air->first : -1, air && air->second};
            return {};
        }
        SkateTrackers::Item item{geti(a, 0), geti(a, 1), g.completed_air_180s(geti(a, 1)), false}; // the attempt's spin count, as the list's
        if (const auto t = g.last_trick(geti(a, 1))) item.flag = t->second;
        c.skate.attempt = item;
        return {};
    });
    add("Skate", "MatchedPattern", [&c, &g](ChallengeRuntime&, Args a) -> Out { // 0x82847C08
        if (g.skate2_graph()) {
            // ==== online ==== skate.rs skate_matched_pattern: pattern 0 matched on the player's frame of this tick and its
            // finished air's |spin| (0 without one) equal to the newest ring entry's (entry 0 while empty)
            const int player = geti(a, 0);
            if (!g.has_frame(player)) return {boolean(false)};
            const auto air = g.finished_air(player);
            const auto& current = c.skate.ring[static_cast<std::size_t>(std::clamp(c.skate.ring_index, 0, 4))];
            return {boolean(g.pattern_matched(player) && current.spin == (air ? air->first : 0))};
        }
        // TU3: the player's current trick (+9840, absolute value) equals the set item's trick (+36 of the current ABD row) and the
        // flip-in flags (+5764 / +5767 gated by +14626 / +14629) are set. INFERRED: last_trick() gives the scorable id and flag.
        const auto t = g.last_trick(geti(a, 0));
        const bool ok = t && t->second && c.skate.set && std::abs(t->first) == c.skate.set->trick;
        return {boolean(ok)};
    });
    add("Skate", "ChallengeCompleted", [&g](ChallengeRuntime&, Args) -> Out { // 0x8283D650 (a debug flag)
        if (g.skate2_graph()) g.trick_pattern(false, -1); // ==== online ==== Skate 2: DeactivateTrickPattern(0)
        return {};
    });
    add("Skate", "StartSkatePath", none);     // 0x82847FB8: AI pros only
    add("Skate", "SetPlayerRank", none);
    add("Skate", "SetPlayerOrder", none);

    // ---------------------------------------------------------------- Trick
    add("Trick", "GetTrickTypeFromScorableID", [&g](ChallengeRuntime&, Args a) -> Out { return {num(g.trick_type(geti(a, 0)))}; }); // 0x8283D850
    add("Trick", "GetTrickIndexFromScorableID", [&g](ChallengeRuntime&, Args a) -> Out { return {num(g.trick_index(geti(a, 0)))}; }); // 0x8283D8F8
    add("Trick", "GetTrickName", [&g](ChallengeRuntime&, Args a) -> Out { return {V::string(g.trick_name(geti(a, 0)))}; }); // 0x8283DAB8
    add("Trick", "GetHOMScore", [&g](ChallengeRuntime&, Args a) -> Out { return {num(g.hom_score(geti(a, 0)))}; }); // 0x8283DDE0
    add("Trick", "GetCompletedAir180Count", [&g](ChallengeRuntime&, Args a) -> Out { // 0x8283DA20
        if (g.skate2_graph()) { const auto air = g.finished_air(geti(a, 0)); return {num(air ? air->first : 0)}; } // this tick's air, 0 without
        return {num(g.completed_air_180s(geti(a, 0)))};
    });
    add("Trick", "GetCompletedSequenceScore", [&g](ChallengeRuntime&, Args a) -> Out { return {num(g.completed_sequence_score(geti(a, 0)))}; }); // 0x8283DC98
    add("Trick", "IsInAirWithValidLaunchTrick", [&g](ChallengeRuntime&, Args a) -> Out { return {boolean(g.in_air_with_valid_launch(geti(a, 0)))}; }); // 0x8283CC30

    // ---------------------------------------------------------------- Results / Random / Teams / Pause / misc
    add("Results", "SetWinner", [&c](ChallengeRuntime&, Args a) -> Out { c.winner = geti(a, 0, -1); return {}; }); // 0x82857260
    add("Results", "SetWinningTeam", [&c](ChallengeRuntime&, Args a) -> Out { c.winning_team = geti(a, 0) - 1; return {}; }); // 0x828572B0
    add("Random", "GetRandomNumber", [&g](ChallengeRuntime&, Args a) -> Out { // 0x828479F0: (int)GetRandom(1, n + 1)
        return {num(static_cast<int>(g.random(1.0, static_cast<double>(geti(a, 0) + 1))))};
    });
    add("Random", "GetRandomNumberRange", [&g](ChallengeRuntime&, Args a) -> Out { // 0x82847AB8: (int)GetRandom(lo, hi + 1)
        return {num(static_cast<int>(g.random(geti(a, 0), static_cast<double>(geti(a, 1) + 1))))};
    });
    add("Teams", "GetName", [](ChallengeRuntime&, Args a) -> Out { return {V::string("Team " + std::to_string(geti(a, 0)))}; }); // 0x828383B8 (online teams)
    add("Pause", "DisablePauseMenuAndBackpack", [&c](ChallengeRuntime&, Args) -> Out { c.pause_disabled = true; return {}; });  // 0x82840A28
    add("Pause", "EnablePauseMenuAndBackpack", [&c](ChallengeRuntime&, Args) -> Out { c.pause_disabled = false; return {}; }); // 0x82840A58
    add("Progression", "LockForPresentation", none);
    add("Progression", "UnlockFromPresentation", none);
    add("Debug", "IsDebugEnabled", ret_false);                 // 0x82839358
    add("Debug", "DebugTextTimed", none);
    add("Debug", "DebugTextPermanent", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; });
    add("Debug", "RemoveTextPermanent", none);
    add("Entity", "DoesSkaterExist", [&g](ChallengeRuntime&, Args a) -> Out { return {boolean(g.skater_exists(geti(a, 0)))}; }); // 0x8283C1B8
    add("Telemetry", "BeginNewRound", none);
    add("Telemetry", "RoundFinished", none);
    add("Telemetry", "SendAttempt", none);
    add("Transition", "EndTransition", none);
    add("Trigger", "ResetTriggerVolumeState", [&g](ChallengeRuntime&, Args a) -> Out { // ==== online ==== Skate 2: SC:3313
        if (g.skate2_graph() && !a.empty()) g.reset_trigger_volume(a[0]);
        return {};
    });
    add("HOM", "EnableHOMVisuals", [&c, &g](ChallengeRuntime&, Args a) -> Out { // 0x82856BE8 -> +0x2C: Hall of Meat's bone-break presentation
        c.hom_visuals = getb(a, 0, false);
        if (g.skate2_graph()) g.hom_visuals(getb(a, 0, true)); // ==== online ==== Skate 2 hom.rs: the local skater's HoM effect
        return {};
    });
    // ==== online ==== Skate 2's HOM.GetHOMScore (players.rs: world.hom_wipeout_score); TU3 graphs keep it unbound
    add("HOM", "GetHOMScore", [&g](ChallengeRuntime& r, Args a) -> Out {
        if (g.skate2_graph()) return {num(g.hom_wipeout_score())};
        return r.missing_native("HOM.GetHOMScore", a);
    });
    add("ChallengeReplay", "GetLastFrameNumberWritten", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; });
    add("SessionMarker", "SetSessionMarker", [&g](ChallengeRuntime&, Args) -> Out { g.session_marker(true); return {}; });
    add("SessionMarker", "ClearSessionMarker", [&g](ChallengeRuntime&, Args) -> Out { g.session_marker(false); return {}; });
    add("DMO", "ResetChallengeDMOs", [&g](ChallengeRuntime&, Args) -> Out { g.reset_dmos(); return {}; });
    add("DMO", "RequestOwnershipOfAllDMOs", none);
    add("DMO", "ReleaseOwnershipOfAllDMOs", none);
    add("DMO", "SetDMOOwnershipByGrabbing", none);
    // ChallengeSpeech: the speech audio is not ported (no-op).
    for (const char* n : {"PlayNPCSpeechUsingAttribute", "PlayNPCSpeechUsingOverrideAttribute", "PlaySkaterSpeech", "StartThrowdownChallenge",
                          "StartTurnNotification", "OneUpSuccessNotification", "OneUpFailureNotification", "PlayNPCSpeech"})
        add("ChallengeSpeech", n, none);

    // ---------------------------------------------------------------- asset load / presentation / NIS / highlights / effects
    add("ChallengeAsset", "IsChallengeAssetLoadComplete", [](ChallengeRuntime&, Args) -> Out { return {boolean(true)}; }); // assets are resident
    add("ChallengeAsset", "ActivateChallengeAssetLoadScreen", none);   // 0x8274CA90 (an empty stub)
    add("ChallengeAsset", "DeactivateChallengeAssetLoadScreen", none); // 0x8274CA90
    add("ChallengePresentation", "AddPresentationGroup", [&c](ChallengeRuntime&, Args) -> Out { return {handle("presentation", c.next_handle++)}; });
    add("ChallengePresentation", "AddPresentationEvent", [&g](ChallengeRuntime&, Args a) -> Out { // 0x82856EE0
        if (a.size() > 1) g.presentation_add_event(handle_id(a, 0), a[1]);
        return {};
    });
    add("ChallengePresentation", "StartPresentation", [&g](ChallengeRuntime& r, Args a) -> Out { g.play_presentation(r, handle_id(a, 0)); return {}; });
    add("NIS", "EnterNISUsingDefinition", [&g](ChallengeRuntime& r, Args a) -> Out { g.enter_nis(r, a.empty() ? V{} : a[0]); return {}; }); // 0x828490C8
    add("NIS", "ResetNISPlayerIndexes", none);
    add("NIS", "SubmitNISPlayerIndex", none);
    add("HighlightReel", "CreateHighlightGroup", [&c](ChallengeRuntime&, Args) -> Out { return {handle("highlights", c.next_handle++)}; });
    add("HighlightReel", "DestroyHighlightGroup", none);
    add("HighlightReel", "AddHighlightUsingDefinition", [&c](ChallengeRuntime&, Args) -> Out { return {num(c.next_handle++)}; });
    add("HighlightReel", "RemoveHighlight", none);
    add("HighlightReel", "RemoveAllHighlights", none);
    add("HighlightReel", "GetNumberOfHighlights", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; });
    add("HighlightReel", "PlayHighlightReel", [&g](ChallengeRuntime& r, Args a) -> Out { g.play_highlights(r, handle_id(a, 0)); return {}; });
    add("HighlightReel", "PlayHighlightReelWithSpecifiedOrder", [&g](ChallengeRuntime& r, Args a) -> Out { g.play_highlights(r, handle_id(a, 0)); return {}; });
    add("Effects", "StartEffect", [&g](ChallengeRuntime& r, Args a) -> Out { g.start_effect(r, geti(a, 0), getf(a, 1)); return {}; }); // 0x82D5B7B8
    add("Effects", "ResetEffect", [&g](ChallengeRuntime& r, Args a) -> Out { g.reset_effect(r, geti(a, 0)); return {}; }); // 0x82D5B860
    add("VisualIndicators", "CreateGroup", [&c](ChallengeRuntime&, Args) -> Out { return {handle("indicators", c.next_handle++)}; }); // 0x82D50598
    add("VisualIndicators", "DeleteGroup", [&c, &g](ChallengeRuntime&, Args a) -> Out { // 0x82D50628: its gates too
        if (c.trigger_indicators.erase(handle_id(a, 0))) { ++c.trigger_indicator_serial; g.hud_changed(); }
        g.indicator_group_delete(handle_id(a, 0));
        return {};
    });
    add("VisualIndicators", "AddIndicator", [&g](ChallengeRuntime&, Args a) -> Out { // 0x82D500A8
        if (a.size() > 1) g.indicator_add(handle_id(a, 0), a[1]);
        return {};
    });
    add("VisualIndicators", "RemoveIndicator", [&g](ChallengeRuntime&, Args a) -> Out { // 0x82D500F8
        if (a.size() > 1) g.indicator_remove(handle_id(a, 0), a[1]);
        return {};
    });
    add("VisualIndicators", "SetObjectiveVisualIndicator", none);
    // ---------------------------------------------------------------- ==== Death Race ==== (the Skate 2 race graph r_2_2_dr_ur_02_ol)
    // The natives only that graph calls, as the Skate 2 Rust port has them (challenge/race.rs, natives.rs, indicators.rs,
    // timers.rs; side-session notes online-deathrace-rust.md section 2.3). The race manager is ChallengeContext::race.
    add("Race", "ResetRaceStats", [&c](ChallengeRuntime&, Args) -> Out { c.race.reset(); return {}; });                       // 0x82894268
    add("Race", "AddPlayerToRace", [&c](ChallengeRuntime&, Args a) -> Out { c.race.add_player(geti(a, 0)); return {}; });       // 0x82893F40
    add("Race", "FinishPlayer", [&c](ChallengeRuntime&, Args a) -> Out {                                                         // 0x82893FD8
        if (auto* p = c.race.player_at(geti(a, 0))) { p->finished = true; p->finished_time = static_cast<float>(getf(a, 1)); }
        return {};
    });
    add("Race", "PlayerDisconnected", [&c](ChallengeRuntime&, Args a) -> Out { if (auto* p = c.race.player_at(geti(a, 0))) p->disconnected = true; return {}; }); // 0x82894090
    add("Race", "RegisterPlayerTimer", [&c](ChallengeRuntime&, Args a) -> Out { if (auto* p = c.race.player_at(geti(a, 0))) p->race_timer_id = geti(a, 1); return {}; }); // 0x82894128
    add("Race", "SetPlayerProgress", [&c](ChallengeRuntime&, Args a) -> Out {                                                    // 0x828941C0
        if (auto* p = c.race.player_at(geti(a, 0))) { p->current_leg = static_cast<std::uint32_t>(geti(a, 1)); p->current_gate = static_cast<std::uint32_t>(geti(a, 2)); }
        return {};
    });
    // Race.StartRaceStats(tLocationID, heat) 0x828942E8: a race from a location the game knows, over the heat's legs: each leg's
    // SplitTimeTriggers' volume centres ((0,0,0) for a volume that is not loaded, as there).
    add("Race", "StartRaceStats", [&c, &g, trace](ChallengeRuntime&, Args a) -> Out {
        const auto start = g.location_position(locator_of(a, 0));
        if (!start || a.size() < 2) { trace("Race.StartRaceStats: no start location " + locator_of(a, 0)); return {}; }
        std::vector<std::vector<RaceManager::V3>> legs;
        if (const auto* list = a[1].get("Legs"))
            for (const auto& leg : list->items) {
                std::vector<RaceManager::V3> gates;
                if (const auto* triggers = leg.get("SplitTimeTriggers"))
                    for (const auto& volume : triggers->items) gates.push_back(g.trigger_volume_centre(volume.s).value_or(RaceManager::V3{}));
                legs.push_back(std::move(gates));
            }
        c.race.tu3 = !g.skate2_graph();
        c.race.start_race(*start, legs);
        std::size_t gates = 0;
        for (const auto& leg : legs) gates += leg.size();
        trace("Race.StartRaceStats " + std::to_string(legs.size()) + " leg(s), " + std::to_string(gates) + " gate(s)");
        return {};
    });
    add("Race", "StopRaceStats", [&c](ChallengeRuntime&, Args) -> Out { c.race.tracking = false; return {}; });                 // 0x82894440
    add("Race", "GetEstimatedTimeToFinish", [&c](ChallengeRuntime&, Args a) -> Out { return {num(c.race.estimated_time_to_finish(geti(a, 0)))}; }); // 0x828944C0
    add("Race", "GetRank", [&c](ChallengeRuntime&, Args a) -> Out { return {num(c.race.rank(geti(a, 0)))}; });                 // 0x82894548
    add("Race", "GetRacerDistance", [&g](ChallengeRuntime&, Args a) -> Out {                                                    // 0x8288EA60
        const auto centre = g.trigger_volume_centre(gets(a, 1));
        const auto base = g.tester_base(geti(a, 0));
        return {num(centre && base ? RaceManager::length(*base, *centre) : 0.0)};
    });
    // The race manager's update (cChallengeRaceManager::Update 0x825C2500), once a challenge tick after the timers: the ranks,
    // and the rows of the leaderboard HUD it writes (rank, time, the finished flag; -1 in the int of a racer who left).
    rt.after_timers = [&rt, &c, &g] {
        const auto rows = c.race.update([&g](int id) { return g.tester_base(id); },
                                        [&rt](int id) { const auto f = rt.timer_frames(id); return f ? static_cast<float>(*f) * 0.016666668f : -1.0f; });
        if (rows.empty()) return;
        for (const auto& row : rows) {
            if (row.player < 0 || static_cast<std::size_t>(row.player) >= c.hud.leaderboard.rows.size()) continue;
            auto& r = c.hud.leaderboard.rows[static_cast<std::size_t>(row.player)];
            if (row.rank) r.rank = *row.rank;
            if (row.time) r.fvalue2 = *row.time; // the row's time (+20), which the RankNameTime layout shows
            r.flag = row.finished || !c.race.tu3; // +59: a race time, not a gap (Skate 2's rows are shown as plain times)
            if (row.disconnected) r.value = -1;
        }
        ++c.hud.leaderboard.serial;
        g.hud_changed();
    };
    // Map icons (MapBackEndManager::AddChallengeObjectIcon at the volume's centre): the port's map has no challenge icons.
    for (const char* n : {"AddRaceGate", "AddRaceCheckPoint", "AddRaceFinish"})
        add("Map", n, [&c](ChallengeRuntime&, Args) -> Out { return {handle("map", c.next_handle++)}; });
    add("Map", "RemoveRaceObject", none);
    add("Icon", "SetVisibility", none); // TU3's race_shared shows / hides the gates' map icons (the handles above): no map icons here
    // The gates' ribbons: AddTriggerIndicator(group, volume, indicatorType, ribbon) / RemoveTriggerIndicator(group, volume) /
    // RemoveByType(group, type). Kept for the host to draw (ChallengeContext::trigger_indicators); no effect on the facts.
    add("VisualIndicators", "AddTriggerIndicator", [&c, &g](ChallengeRuntime&, Args a) -> Out {
        ChallengeContext::TriggerIndicator mark{geti(a, 2)};
        if (a.size() > 3 && a[3].raw.size() >= 0x28)
            for (std::size_t b = 0; b < 8; ++b) { mark.ribbon = mark.ribbon << 8 | a[3].raw[8 + b]; mark.colour = mark.colour << 8 | a[3].raw[0x20 + b]; }
        c.trigger_indicators[handle_id(a, 0)][gets(a, 1)] = mark;
        ++c.trigger_indicator_serial;
        g.hud_changed();
        return {};
    });
    add("VisualIndicators", "RemoveTriggerIndicator", [&c, &g](ChallengeRuntime&, Args a) -> Out {
        if (const auto group = c.trigger_indicators.find(handle_id(a, 0)); group != c.trigger_indicators.end()) group->second.erase(gets(a, 1));
        ++c.trigger_indicator_serial;
        g.hud_changed();
        return {};
    });
    add("VisualIndicators", "RemoveByType", [&c, &g](ChallengeRuntime&, Args a) -> Out {
        if (const auto group = c.trigger_indicators.find(handle_id(a, 0)); group != c.trigger_indicators.end())
            std::erase_if(group->second, [&](const auto& entry) { return entry.second.type == geti(a, 1); });
        ++c.trigger_indicator_serial;
        g.hud_changed();
        return {};
    });
    add("VisualIndicators", "AddFollowIndicator", none);    // FollowMe races only
    add("VisualIndicators", "RemoveFollowIndicator", none);
    // Count-up timers and the timers' time: seconds = ticks * 0.016666668 as a float, -1 for an unknown id (timers.rs time()).
    add("ChallengeTimer", "AddCountupTimer", [](ChallengeRuntime& r, Args) -> Out { return {num(r.add_countup_timer())}; }); // 0x82DB3CC8
    const auto timer_time = [](ChallengeRuntime& r, Args a) -> Out {
        const auto frames = r.timer_frames(geti(a, 0));
        return {num(frames ? static_cast<double>(static_cast<float>(*frames) * 0.016666668f) : -1.0)};
    };
    add("ChallengeTimer", "GetCountupTime", timer_time);   // 0x82DA8580
    add("ChallengeTimer", "GetCountdownTime", timer_time);
    add("ChallengeTimer", "PauseTimer", [](ChallengeRuntime& r, Args a) -> Out { r.pause_timer(geti(a, 0), true); return {V{}}; });    // 0x82DA5700
    add("ChallengeTimer", "UnpauseTimer", [](ChallengeRuntime& r, Args a) -> Out { r.pause_timer(geti(a, 0), false); return {V{}}; }); // 0x82DA5768
    add("ChallengeTimer", "RemoveCountupTimer", [](ChallengeRuntime& r, Args a) -> Out { r.remove_timer(geti(a, 0)); return {}; });
    // The finish's fixed camera: SwitchChallengeCamera(active, tLocationID) (an unknown location changes nothing there).
    add("ChallengeManager", "SwitchChallengeCamera", [&c, &g](ChallengeRuntime&, Args a) -> Out {
        c.challenge_camera.active = getb(a, 0, false);
        c.challenge_camera.locator = locator_of(a, 1);
        ++c.challenge_camera.serial;
        g.hud_changed();
        return {};
    });
    // The frame facts of a racer (skate.rs: finished_grind_length, in_a_current_trick, skateboard_airborne).
    add("Trick", "GetCompletedGrindDistance", [&g](ChallengeRuntime&, Args a) -> Out { return {num(g.completed_grind_distance(geti(a, 0)))}; });
    add("Trick", "IsDoingTrick", [&g](ChallengeRuntime&, Args a) -> Out { return {boolean(g.doing_trick(geti(a, 0)))}; });
    add("Trick", "IsSkaterInAir", [&g](ChallengeRuntime&, Args a) -> Out { return {boolean(g.skater_in_air(geti(a, 0)))}; });
    add("Time", "GetVisualGameTick", [&g](ChallengeRuntime&, Args) -> Out { return {num(g.visual_game_tick())}; });            // 0x82887138
    // NIS.EnterOnlineNISUsingDefinition(definition, fallback, scene = nil, transition, holdCamera, enableSkip) 0x828958B0: the
    // first definition, or the second when the first names no scene, with its scene replaced by a given one; the game's own
    // enter_nis then plays it or reports the notification (the rule for a Skate 2 scene at a Skate 3 spot is the host's).
    add("NIS", "EnterOnlineNISUsingDefinition", [&g](ChallengeRuntime& r, Args a) -> Out {
        if (a.size() < 2) return {};
        const auto scene_of = [](const V& d) { const auto* s = d.get("SceneName"); return s ? s->s : std::string(); };
        V definition = scene_of(a[0]).empty() ? a[1] : a[0];
        if (a.size() > 2 && a[2].kind == V::Kind::String) definition.set("SceneName", V::string(a[2].s));
        g.enter_nis(r, definition);
        return {};
    });
    add("NIS", "PreloadNIS", none);
    add("NIS", "ClearPreloadedNIS", none);
    // Sound, speech, replay, save and the AI racers: nothing behind them in an online race.
    for (const char* n : {"PlayMusic", "UpdateLapRaceMusic"}) add("ChallengeMusic", n, none);
    add("ChallengeSpeech", "PlayFollowMeWarningSpeech", none);
    add("ChallengeReplay", "ResetReplayBuffer", none);
    add("ChallengeSave", "GetSaveData", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; }); // the challenge's saved best: none online
    add("ChallengeSave", "SetSaveData", none);
    // TU3's race_shared prints the count ("Loaded %d AI paths"): an online race has no AI racers, so 0. The Skate 2 graph keeps
    // its nil (the Rust port's binding; that race is checked against it tick for tick).
    add("AI", "LoadRaceHeatPaths", [&g](ChallengeRuntime&, Args) -> Out { return g.skate2_graph() ? Out{} : Out{num(0)}; });
    add("AI", "StartLapPaths", none);
    // ==== Death Race ==== TU3's race_shared online: SimulPlay is the offline split-screen mode (TU3's offline answer: no,
    // challenge/src/offline_natives.cpp); an online race keeps no personal best (as ChallengeSave above: HOST, nothing is saved).
    add("SimulPlay", "IsInSimulPlay", ret_false);
    add("ChallengeStatus", "GetHighScore", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; });
    add("ChallengeStatus", "SetHighScore", none);
    add("Online", "SetLeaderboardTime", none); // race_shared's cleanup_heat: Xbox LIVE's race leaderboard (the servers here keep none)
    add("AI", "GetPathCount", [](ChallengeRuntime&, Args) -> Out { return {num(0)}; });
    for (const char* n : {"SetupObjectiveHUDData", "SetupDistanceHUDData", "ShowChallengeCompleteMessage", "ShowChallengeFailedMessage"}) add("HUD2", n, none);
    for (const char* n : {"FailAllObjectiveStatus", "ForceObjectiveComplete"}) add("Objectives", n, none);
    // Results_SetPlayerStatus(row, text id) / Results_SetPlayerTime(row, time): a race's status and time columns (eResultsLBType
    // DeathRace: place, name, time), beside the row Results_SetPlayerData wrote (race_shared writes both after it).
    const auto result_row = [&c](int row) -> ChallengeResults::Row* {
        if (row < 0 || row >= 16) return nullptr;
        if (c.results.rows.size() <= static_cast<std::size_t>(row)) c.results.rows.resize(static_cast<std::size_t>(row) + 1);
        return &c.results.rows[static_cast<std::size_t>(row)];
    };
    add("FrontEnd", "Results_SetPlayerStatus", [result_row](ChallengeRuntime&, Args a) -> Out {
        if (auto* r = result_row(geti(a, 0))) r->status = gets(a, 1);
        return {};
    });
    add("FrontEnd", "Results_SetPlayerTime", [result_row, &g](ChallengeRuntime&, Args a) -> Out {
        if (auto* r = result_row(geti(a, 0))) r->time = static_cast<float>(getf(a, 1));
        g.hud_changed();
        return {};
    });

    // Objectives: 1-Up's score objective (MakeObjectives 0x82C609B8). INFERRED for now: an objective group handle per call.
    add("Objectives", "MakeObjectives", [&c](ChallengeRuntime&, Args a) -> Out { // 0x82C609B8: the challenge's objectives for a player
        const int id = c.next_handle++;
        c.objective_groups[id] = {geti(a, 0, -1), true};
        return {num(id)};
    });
    add("Objectives", "MakeOnlineBonusObjective", [&c](ChallengeRuntime&, Args) -> Out { return {num(c.next_handle++)}; });
    add("Objectives", "DeleteObjectiveGroup", [&c](ChallengeRuntime&, Args a) -> Out { c.objective_groups.erase(geti(a, 0, -1)); return {}; });
    add("Objectives", "ResetObjectives", none);
    add("Objectives", "ResetObjective", none);
    add("Objectives", "SetEvaluationStatus", [&c](ChallengeRuntime&, Args a) -> Out { // 0x82C61500
        if (auto it = c.objective_groups.find(geti(a, 0, -1)); it != c.objective_groups.end()) it->second.enabled = getb(a, 1, false);
        return {};
    });
    add("Objectives", "GetObjectiveHALText", [](ChallengeRuntime&, Args) -> Out { return {V::string("")}; });
}

void challenge_sequence_complete(ChallengeRuntime& rt, ChallengeContext& c, int player, double score, bool wipedout, double start_tick) {
    V m = V::table();
    m.set("PlayerID", num(player));
    m.set("SequenceScore", num(score));
    m.set("Wipedout", boolean(wipedout));
    m.set("StartTick", num(start_tick)); // race_shared formats it: without it its handler stops there
    rt.post("sequencecomplete", m);
    if (wipedout) return;
    for (const auto& [id, grp] : c.objective_groups) {
        if (grp.player != player || !grp.enabled) continue;
        V o = V::table();
        o.set("ObjectiveGroup", num(id));
        o.set("ObjectiveIndex", num(0));
        o.set("PlayerID", num(player));
        rt.post("objectivecomplete", o);
    }
}

void ChallengeGame::hud_group_created(ChallengeRuntime& rt, const std::string&, double hash, std::size_t, bool) {
    V m = V::table();
    m.set("GroupHash", num(hash));
    rt.post("hudloaded", m);
}

// ==================================================================== ChallengeFades
void ChallengeFades::start_effect(int effect, double seconds, const Post& post) { // StartEffect 0x82D5BEB0
    if (effect < 0 || effect > 3) return;
    // (effect != OOB also sets two game flags, +104 byte 130 and +108 bit 8; 0x82D5BFB0 clears them. Not ported.)
    if (slots_[2].persistent) {
        if (effect == 2) finished(2, post); // already out: the FadeOut's effectfinished again
        else if (effect != 0) slots_[2] = {};
    }
    auto& s = slots_[static_cast<std::size_t>(effect)];
    s.time = s.total = static_cast<float>(seconds);
    s.active = true;
}
void ChallengeFades::reset_effect(int effect) { // ResetEffect 0x82D5B860 -> 0x82D5BFB0
    if (effect < 0 || effect > 3) return;
    auto& s = slots_[static_cast<std::size_t>(effect)];
    if (s.active) s.finishing = true;
}
bool ChallengeFades::teleport(double seconds, Move move, const Post& post) { // TeleportPlayer 0x82D54C90
    if (seconds > 0.001 || in_transition_) {
        queue_.push_back(std::move(move));
        if (!in_transition_) {
            in_transition_ = true;
            fade_in_seconds_ = static_cast<float>(seconds) * 0.5f;
            // TU3 asks its ITeleportManager (vt+20, with the location's hash) first and, when that answers true, teleports at
            // once and only waits the 30 updates. What that test is was not found; the port always fades out (INFERRED).
            start_effect(2, seconds * 0.5, post);
        }
        return true;
    }
    move();
    return false;
}
void ChallengeFades::reset_effect(int effect, const Post& post) {
    if (!skate2_rules) return reset_effect(effect);
    if (effect < 0 || effect > 3) return;
    auto& s = slots_[static_cast<std::size_t>(effect)];
    if (!s.active) return;
    s = {};
    finished(effect, post);
}
void ChallengeFades::finished(int effect, const Post& post) {
    V m = V::table();
    m.set("Effect", num(effect));
    post("effectfinished", m);
    if (skate2_rules) return; // the teleport manager hears it when the queue delivers it: received()
    received(effect, post);
}
void ChallengeFades::received(int effect, const Post& post) {
    if (!in_transition_) return; // the teleport manager's listener 0x82D55940
    if (effect == 2) {
        for (auto& mv : std::exchange(queue_, {})) mv(); // 0x82D55FA8
        wait_ = 30;
    } else if (effect == 1) {
        in_transition_ = false;
        wait_ = 0;
        for (auto& mv : std::exchange(queue_, {})) mv();
        post("teleporttransitionfinished", V::table()); // message -2012647376, 16 bytes: no fields
    }
}
void ChallengeFades::loading_screen(bool open, bool instant) {
    if (open) { // 0x82840578 (the fader's +2 / +4 hold test is not ported)
        reasons_ |= 2u;
        if (alpha_ < 1.f) speed_ = instant ? 1.f : 0.04f;
        return;
    }
    reasons_ &= ~2u; // 0x825E6BF8(fader, 1, false)
    if (reasons_ == 0 && (alpha_ > 0.f || speed_ > 0.f)) speed_ = std::exchange(instant_out_, false) ? -1.f : -0.04f;
}
void ChallengeFades::update(const Post& post) {
    amount_ = 0.f;
    if (skate2_rules) {
        // teleport::update before effects::update: the fade in starts after 30 updates and takes its first step in the same one
        if (in_transition_ && wait_ > 0 && --wait_ == 0) start_effect(1, fade_in_seconds_, post);
        for (int i = 0; i < 4; ++i) {
            auto& s = slots_[static_cast<std::size_t>(i)];
            if (!s.active) continue;
            s.time -= 0.016666668f;
            const float half = s.total * 0.5f;
            float amount = 0.f;
            if (i == 1) amount = s.total > 0.f ? s.time / s.total : 0.f;
            else if (i == 2) amount = s.persistent || s.total <= 0.f ? 1.f : (s.total - s.time) / s.total;
            else if (i == 3) amount = half <= 0.f ? 0.f : s.time <= half ? s.time / half : (s.total - s.time) / half;
            if (i != 0) amount_ = std::max(amount_, std::clamp(amount, 0.f, 1.f));
            if (s.time < 0.001f) {
                if (i == 2) { if (!s.persistent) { s.persistent = true; finished(2, post); } }
                else { s = {}; finished(i, post); }
            }
        }
    } else {
    for (int i = 0; i < 4; ++i) { // 0x82D5BB80
        auto& s = slots_[static_cast<std::size_t>(i)];
        if (s.finishing) { s = {}; finished(i, post); continue; }
        if (!s.active) continue;
        if (s.delay != 0) {
            if (--s.delay == 0 && s.active) s.finishing = true; // 0x82D5BFB0
            continue;
        }
        s.time -= 0.016666668f;
        const float half = s.total * 0.5f;
        float amount = 0.f;
        if (i == 1) amount = s.total > 0.f ? s.time / s.total : 0.f;
        else if (i == 2) amount = s.persistent || s.total <= 0.f ? 1.f : (s.total - s.time) / s.total;
        else if (i == 3) amount = half <= 0.f ? 0.f : s.time <= half ? s.time / half : (s.total - s.time) / half;
        if (i != 0) amount_ = std::clamp(amount, 0.f, 1.f); // OOB sends its own message (the out-of-bounds effect, not a fade)
        if (s.time <= 0.f) {
            if (i == 2) { if (!s.persistent) { s.persistent = true; finished(2, post); } }
            else s.delay = 5;
        }
    }
    if (in_transition_ && wait_ > 0 && --wait_ == 0) start_effect(1, fade_in_seconds_, post); // 0x82D55A20
    }
    fe_carry_ += 1.f / 60.f;
    while (fe_carry_ >= 1.f / 30.f - 1e-6f) {
        fe_carry_ -= 1.f / 30.f;
        if (speed_ == 0.f) continue;
        alpha_ += speed_;
        if (alpha_ >= 1.f) { alpha_ = 1.f; speed_ = 0.f; }
        else if (alpha_ <= 0.f) { alpha_ = 0.f; speed_ = 0.f; }
    }
}

// ==================================================================== HeadlessPartyGame
// Party Play holds 4 players, an online game 8 (online/protocol.hpp MAX_PLAYERS: the lab's --online rounds)
HeadlessPartyGame::HeadlessPartyGame(int players) : players_(std::clamp(players, 1, 8)) {}

std::string HeadlessPartyGame::player_name(int id) const {
    if (id < 0 || id >= players_) return {};
    return "Player " + std::to_string(id + 1);
}
void HeadlessPartyGame::set_input_player(int id) { input_ = id; log_.push_back("input player " + std::to_string(id)); }
void HeadlessPartyGame::set_active_player(int id) { active_ = id; log_.push_back("active player " + std::to_string(id)); }
// cChallengeTeleportManager::TeleportPlayer 0x82D54C90 (ChallengeFades::teleport): a transition > 0.001 s queues the teleport
// behind one FadeOut (t / 2); the queue moves when it ends, 30 updates later a FadeIn (t / 2) runs and its end sends one
// teleporttransitionfinished. Otherwise the player moves at once. PhysOutModule_MissionSystem::Update 0x82DF18B0 posts skaterteleportcomplete { PlayerID } the next sim frame
// for a skater whose physics output says it was teleported. INFERRED (research/PARTY_PLAY.md): spot_battle / hall_of_meat's
// countdown re-teleports everyone on every skaterteleportcomplete (it could never finish if each repeat reported again), while
// 1up's setup_run waits for one from every competitor, also those put back at the waiting spot they already stand at. The one
// reading under which both run: a player teleported again to the same locator in the same graph state entry is not reported.
void HeadlessPartyGame::teleport_player(ChallengeRuntime& r, int id, const std::string& locator, int, bool, double seconds, bool set_local) {
    log_.push_back("teleport player " + std::to_string(id) + " -> " + locator + (seconds > 0.001 ? " (faded)" : "") + (set_local ? " (local)" : ""));
    const auto entry = r.state_entries();
    const auto move = [this, id, locator, entry, set_local]() {
        const auto last = teleported_.find(id);
        const bool repeat = last != teleported_.end() && last->second.first == entry && last->second.second == locator;
        teleported_[id] = {entry, locator};
        at_[id] = locator;
        if (set_local) { set_input_player(id); set_active_player(id); } // SetLocalIndex + the SetPlayer message (0x82D54C90)
        if (repeat) return;
        V m = V::table();
        m.set("PlayerID", V::number(id));
        delayed_.push_back({1, {"skaterteleportcomplete", m}});
    };
    fades_.teleport(seconds, move, [&r](const std::string& message, V fields) { r.post(message, std::move(fields)); });
}
void HeadlessPartyGame::start_effect(ChallengeRuntime& r, int effect, double seconds) {
    fades_.start_effect(effect, seconds, [&r](const std::string& message, V fields) { r.post(message, std::move(fields)); });
}
void HeadlessPartyGame::play_presentation(ChallengeRuntime&, int group) {
    V m = V::table();
    m.set("ChallengePresentationGroup", V::handle((1ull << 24) | static_cast<std::uint64_t>(group)));
    delayed_.push_back({1, {"presentationeventgroupfinished", m}});
}
void HeadlessPartyGame::enter_nis(ChallengeRuntime&, const ChallengeValue&) { delayed_.push_back({1, {"nischallengenotify", V::table()}}); }
void HeadlessPartyGame::play_highlights(ChallengeRuntime&, int) { delayed_.push_back({1, {"highlightreelcomplete", V::table()}}); }
int HeadlessPartyGame::hom_score(int id) const { const auto it = hom_.find(id); return it == hom_.end() ? 0 : it->second; }
int HeadlessPartyGame::trick_type(int scorable) const { return scorable >= 100 ? 1 : 2; } // lab: < 100 flip tricks, else air
std::string HeadlessPartyGame::trick_name(int scorable) const { return "trick" + std::to_string(scorable); }
std::optional<std::pair<int, bool>> HeadlessPartyGame::last_trick(int id) const {
    const auto it = last_trick_.find(id);
    if (it == last_trick_.end()) return std::nullopt;
    return it->second;
}
double HeadlessPartyGame::random(double lo, double hi) {
    seed_ = seed_ * 1664525u + 1013904223u;
    return lo + (hi - lo) * ((seed_ >> 8) / 16777216.0);
}
void HeadlessPartyGame::hud_changed() {
    if (context && context->hud.central.serial != last_central_) {
        last_central_ = context->hud.central.serial;
        const auto& m = context->hud.central;
        std::string s = "central " + m.id;
        for (const auto& x : m.args) if (!x.empty()) s += " [" + x + "]";
        log_.push_back(s);
    }
}

void HeadlessPartyGame::policy(ChallengeRuntime& rt) {
    const std::string st = rt.state();
    if (st != policy_state_) { policy_state_ = st; policy_frames_ = 0; }
    const int f = ++policy_frames_;
    const int p = active_;
    const auto field_str = [&](const char* n) -> std::string {
        const auto v = self ? self->field(n) : std::nullopt;
        return v && v->kind == V::Kind::String ? v->s : std::string();
    };
    const auto volumes = [&]() {
        std::vector<std::string> out;
        if (const auto v = self ? self->field("SpotVolumes") : std::nullopt)
            for (const auto& i : v->items) if (i.kind == V::Kind::String) out.push_back(i.s);
        return out;
    };
    const auto post = [&](const char* msg, std::vector<std::pair<std::string, V>> fields) {
        V m = V::table();
        for (auto& [k, v] : fields) m.set(k, v);
        log_.push_back(std::string("auto ") + msg + " (player " + std::to_string(p) + ")");
        rt.post(msg, m);
    };
    const double skill_score = 5000.0 - 1500.0 * p;
    // ==== Death Race ==== TU3's race_shared (not the Skate 2 graph's, which the lab ends by its time limit): every racer rides
    // the heat's gates in order, then its legs' split triggers (the finish), player 0 fastest; each gate entered, then left.
    if (st == "run_heat" && !skate2_mode && context && context->challenge_type == 19) {
        if (f == 1) {
            ++race_heat_;
            race_gates_ = 0; // the gates marked as the heat starts, each with the ribbon the script gave it
            for (const auto& [group, marks] : context->trigger_indicators)
                race_gates_ += static_cast<int>(std::count_if(marks.begin(), marks.end(), [](const auto& m) { return m.second.type != 0 && m.second.ribbon != 0; }));
        }
        std::vector<std::string> course;
        if (const auto heats = self ? self->field("RaceHeats") : std::nullopt; heats && race_heat_ >= 1 && race_heat_ <= static_cast<int>(heats->items.size()))
            if (const auto* legs = heats->items[static_cast<std::size_t>(race_heat_ - 1)].get("Legs"))
                for (const auto& leg : legs->items) {
                    if (const auto* gates = leg.get("Gates"))
                        for (const auto& gate : gates->items)
                            if (const auto* v = gate.get("GateVolume"); v && v->kind == V::Kind::String) course.push_back(v->s);
                    if (const auto* splits = leg.get("SplitTimeTriggers"))
                        for (const auto& v : splits->items) if (v.kind == V::Kind::String) course.push_back(v.s);
                }
        for (int racer = 0; racer < players_; ++racer)
            for (std::size_t k = 0; k < course.size(); ++k) {
                const int at = 40 + static_cast<int>(k) * 45 + racer * 10;
                const auto message = [&](const char* name) {
                    V m = V::table();
                    m.set("VolumeID", V::string(course[k]));
                    m.set("PlayerID", V::number(racer));
                    log_.push_back(std::string("auto ") + name + " " + course[k] + " (racer " + std::to_string(racer) + ")");
                    rt.post(name, m);
                };
                if (f == at) message("triggerentercollision");
                if (f == at + 10) message("triggerexitcollision");
                if (f == at + 20 && k == 0) challenge_sequence_complete(rt, *context, racer, skill_score, false); // a line landed on the way
            }
        return;
    }
    if (st == "wait_for_scoring" || st == "wait_for_copy" || st == "perform_run" || st == "challenge_running") at_[p].clear(); // skating off
    // Hall of Meat bails: types 31 / 33 (TU3's type 33 battles carry no ScoringBoundary), or a TU3 record shaped like one
    const bool hom = (context && (context->challenge_type == 31 || context->challenge_type == 33)) ||
                     (!skate2_mode && self && self->field("ScoringBoundary") && !self->field("NumSequencesToEndTurn"));
    if (st == "wait_for_leader" || st == "wait_for_follower") {
        if (f == 20) post("triggerexitcollision", {{"VolumeID", V::string(field_str("TurnBasedStartVolume"))}, {"PlayerID", V::number(p)}});
    } else if (st == "wait_for_scoring" || st == "wait_for_copy") {
        if (f == 10) for (const auto& v : volumes()) post("triggerentercollision", {{"VolumeID", V::string(v)}, {"PlayerID", V::number(p)}});
        if (f == 30) {
            const int trick = st == "wait_for_scoring" ? set_trick_++
                            : (p == 0 && context && context->skate.set ? context->skate.set->trick : 60 + p);
            last_trick_[p] = {trick, true};
            air_now_.insert(p);
            post("aircompleted", {{"PlayerID", V::number(p)}, {"FirstScorableId", V::number(trick)}, {"Wipedout", V::number(0)}});
        }
    } else if (st == "perform_run" || (st == "challenge_running" && !hom)) {
        if (st == "challenge_running" && f == 10) {
            const auto v = volumes();
            if (!v.empty()) post("triggerentercollision", {{"VolumeID", V::string(v[0])}, {"PlayerID", V::number(p)}});
            post("sequencebegin", {{"PlayerID", V::number(p)}});
        }
        if (f == 60 && context) {
            seq_[p] = skill_score;
            log_.push_back("auto line " + std::to_string(static_cast<int>(skill_score)) + " (player " + std::to_string(p) + ")");
            challenge_sequence_complete(rt, *context, p, skill_score, false);
        }
    } else if (st == "challenge_running") { // hall_of_meat
        if (f == 20) {
            hom_[p] = static_cast<int>(skill_score);
            last_hom_ = skill_score;
            post("wipeout", {{"PlayerID", V::number(p)}, {"IsAPhysicsTeleport", V::boolean(false)}});
            post("bonesbroken", {{"PlayerID", V::number(p)}});
        }
        if (f == 90) post("wipeoutalmostover", {{"PlayerID", V::number(p)}, {"TimeToTeleport", V::number(1)}});
        if (f == 120) post("wipeoutover", {{"PlayerID", V::number(p)}});
    }
}

void HeadlessPartyGame::online_challenge_complete(ChallengeRuntime&, std::span<const ChallengeValue> arguments) {
    const std::function<std::string(const V&, int)> dump = [&dump](const V& v, int depth) -> std::string {
        if (v.kind == V::Kind::Number) { std::ostringstream o; o << v.n; return o.str(); }
        if (v.kind == V::Kind::String) return '"' + v.s + '"';
        if (v.kind == V::Kind::Bool) return v.b ? "true" : "false";
        if (v.kind == V::Kind::Nil) return "nil";
        if (depth <= 0) return "{..}";
        std::string out = "{";
        for (const auto& item : v.items) out += (out.size() > 1 ? ", " : "") + dump(item, depth - 1);
        for (const auto& [name, field] : v.fields) out += (out.size() > 1 ? ", " : "") + name + "=" + dump(field, depth - 1);
        return out + "}";
    };
    std::string line = "online complete";
    for (const auto& v : arguments) line += " " + dump(v, 3);
    if (context) line += " board " + std::to_string(context->hud.leaderboard.count);
    if (race_heat_ > 0) line += " gates " + std::to_string(race_gates_);
    log_.push_back(std::move(line));
}

void HeadlessPartyGame::add_script_line(const std::string& line) {
    std::istringstream in(line);
    Event e;
    if (!(in >> e.frame >> e.message)) return;
    if (e.message.starts_with("#")) return;
    for (std::string kv; in >> kv;) {
        const auto eq = kv.find('=');
        if (eq != std::string::npos) e.fields.emplace_back(kv.substr(0, eq), kv.substr(eq + 1));
    }
    script_.push_back(std::move(e));
}

void HeadlessPartyGame::frame(ChallengeRuntime& rt, int frame) {
    frame_ = frame;
    if (skate2_mode) rt.skate2_rules = true;
    air_now_.clear();
    fades_.update([&rt](const std::string& message, V fields) { rt.post(message, std::move(fields)); });
    for (auto it = delayed_.begin(); it != delayed_.end();) {
        if (--it->first <= 0) { rt.post(it->second.first, it->second.second); it = delayed_.erase(it); }
        else ++it;
    }
    for (const auto& e : script_) {
        if (e.frame != frame) continue;
        if (e.message == "end") { finished_ = true; continue; }
        V m = V::table();
        int player = active_;
        for (const auto& [k, v] : e.fields) {
            if (v == "$active") m.set(k, V::number(active_));
            else if (v == "$input") m.set(k, V::number(input_));
            else if (v == "true" || v == "false") m.set(k, V::boolean(v == "true"));
            else { // a number only when all of it is one (a volume id such as 2c70170600220350 stays a string)
                std::size_t used = 0;
                double n = 0.0;
                try { n = std::stod(v, &used); } catch (...) { used = 0; }
                if (used == v.size() && used > 0) m.set(k, V::number(n)); else m.set(k, V::string(v));
            }
            if (k == "PlayerID") player = static_cast<int>(m.fields.back().second.n);
        }
        if (e.message == "hom") { hom_[player] = static_cast<int>(m.get("Score") ? m.get("Score")->n : 0); continue; }
        if (e.message == "trick") { // set the player's last trick (scorable, flip-in flag) before an aircompleted
            last_trick_[player] = {static_cast<int>(m.get("Scorable") ? m.get("Scorable")->n : -1), true};
            continue;
        }
        // a scripted sequence goes out as the game's does (challenge_sequence_complete: the message and the player's objective
        // groups' objectivecomplete), with what Trick.GetCompletedSequenceScore answers
        if (e.message == "sequencecomplete" && context) {
            const double score = m.get("SequenceScore") ? m.get("SequenceScore")->n : 0.0;
            const bool wiped = m.get("Wipedout") && m.get("Wipedout")->kind == V::Kind::Bool && m.get("Wipedout")->b;
            seq_[player] = score;
            log_.push_back("post sequencecomplete " + std::to_string(static_cast<int>(score)) + " (player " + std::to_string(player) + ")");
            challenge_sequence_complete(rt, *context, player, score, wiped);
            continue;
        }
        log_.push_back("post " + e.message);
        rt.post(e.message, m);
    }
    if (auto_play) policy(rt);
    // The press-A screen (A -> hudcomplete) and the end dialog (A -> hudcontinue) answered after half a second.
    if (context && !context->results.dialog.empty()) {
        if (++dialog_frames_ >= 30) {
            dialog_frames_ = 0;
            const std::string d = std::exchange(context->results.dialog, {});
            if (d == "press_a") { log_.push_back("press A (player " + std::to_string(context->results.press_a_player) + ", round " + std::to_string(context->results.press_a_round) + ")"); rt.post("hudcomplete", V::table()); }
            else if (rematches > 0) { --rematches; log_.push_back("end dialog: retry"); context->results.open = false; rt.post("hudretry", V::table()); }
            else { log_.push_back("end dialog: continue"); context->results.open = false; rt.post("hudcontinue", V::table()); }
        }
    } else dialog_frames_ = 0;
    if (context && context->challenge_completed && !finished_) { finished_ = true; log_.push_back("challenge complete"); }
}

} // namespace skate3::missions
