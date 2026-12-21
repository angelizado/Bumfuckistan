// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== online ==== Death Race: Sk8::Challenge::cChallengeRaceManager as the Skate 2 Rust port has it (its challenge/race.rs,
// which names the Skate 2 routines: ctor 0x825BEC78, Update 0x825C2500, UpdateHUD 0x825B0B90, the sort 0x825AD648). A race
// heat's legs (each a start point and its split-time gates' trigger volume centres), every racer's progress, estimated time
// to finish and rank, and the rows of the race's leaderboard HUD. The Skate 2 race graph drives it through the Race natives
// (challenge_natives.cpp); the host updates it once a challenge tick, after the timers.
// HOST: the Rust port computes the lengths with its VMX stand-ins (a fused dot product, a refined reciprocal square root);
// here they are plain float sums and sqrt. The estimates only order the racers, so a difference needs two racers within a
// rounding step of each other.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace skate3::missions {

struct RaceManager {
    using V3 = std::array<float, 3>;
    static constexpr float kSplitTimeDivisor = 9.0f; // kRaceSplitTimeDivisor
    static constexpr int kUpdateFrames = 30;         // kRaceUpdateFrames: the HUD frames per full update

    struct Player { // tPlayerRaceInfo
        int racer_id = 0;
        float estimated_time_to_finish = 0.f, estimated_split_time = 0.f, finished_time = -1.f;
        int rank = -1, race_timer_id = -1;
        std::uint32_t current_leg = 0, current_gate = 0;
        bool finished = false, disconnected = false;
    };
    struct Leg { // tLegInfo: the leg's start point, then its gates' centres
        std::vector<V3> gates;
        float total_distance = 0.f;
    };
    // One row of the leaderboard HUD the update writes (UpdateHUD): which fields changed is the caller's to note.
    struct HudRow { int player = 0; std::optional<int> rank; std::optional<float> time; bool disconnected = false, finished = false; };

    std::vector<Leg> legs;
    bool tracking = false; // TrackingRace
    // Skate 3's own manager (TU3 Update 0x82560170, UpdateHUD 0x82560468, GetDistanceToFinish 0x82560790) where it differs from
    // Skate 2's: a gate already behind the racer is passed over, the splits run on after the leader's finish, and the board gets
    // every racer's split (the leader's 0) with its finished flag, never the leader's running time.
    bool tu3 = false;
    V3 start_point{}, end_point{};
    std::vector<Player> players;
    int frames_since_last_hud_update = 0, hud_leader_id = 0;
    bool has_leaderboard = false; // StartRace gave it the HUD group's leaderboard

    void reset() { *this = RaceManager{}; }                                    // Reset 0x825BDCF0
    void add_player(int racer_id) { Player p; p.racer_id = racer_id; players.push_back(p); } // AddPlayerToRace 0x825BDD30
    Player* player_at(int index) { return index >= 0 && static_cast<std::size_t>(index) < players.size() ? &players[static_cast<std::size_t>(index)] : nullptr; }
    const Player* racer(int racer_id) const {
        for (const auto& p : players) if (p.racer_id == racer_id) return &p;
        return nullptr;
    }
    float estimated_time_to_finish(int racer_id) const { const auto* p = racer(racer_id); return p ? p->estimated_time_to_finish : 0.f; } // 0x825B0A78
    int rank(int racer_id) const { const auto* p = racer(racer_id); return p ? p->rank : -1; }                                       // 0x825B0B08

    static float length(const V3& a, const V3& b) {
        const float x = b[0] - a[0], y = b[1] - a[1], z = b[2] - a[2];
        return std::sqrt(x * x + y * y + z * z);
    }
    // StartRace 0x825C3D38 with tLegInfo::AddGates 0x825BED08: each leg starts where the one before ended.
    void start_race(const V3& start, const std::vector<std::vector<V3>>& leg_gate_centres) {
        start_point = start;
        legs.assign(leg_gate_centres.size(), Leg{});
        V3 point = start;
        for (std::size_t i = 0; i < legs.size(); ++i) {
            auto& leg = legs[i];
            leg.gates.push_back(point);
            for (const auto& centre : leg_gate_centres[i]) leg.gates.push_back(centre);
            for (std::size_t k = 1; k < leg.gates.size(); ++k) leg.total_distance += length(leg.gates[k - 1], leg.gates[k]);
            point = leg.gates.back();
        }
        end_point = point;
        tracking = true;
        frames_since_last_hud_update = 0;
        hud_leader_id = 0;
        has_leaderboard = true;
    }
    // GetDistanceToFinish 0x825B5F58: along the current leg from its next gate, then the later legs whole.
    float distance_to_finish(const V3& position, std::uint32_t leg, std::uint32_t gate) const {
        if (leg >= legs.size()) return 0.f;
        const Leg& current = legs[leg];
        std::size_t next = static_cast<std::size_t>(gate) + 1;
        float distance = 0.f;
        // GetProjectedDistanceFromGate 0x825B10D8 (TU3 0x82560A88): to the gate along the direction from the gate before it (plain to
        // the first); below 0 past the gate.
        for (; next < current.gates.size(); ++next) {
            const V3& at = current.gates[next];
            if (next == 0) distance = length(position, at);
            else {
                const V3& before = current.gates[next - 1];
                float dx = at[0] - before[0], dy = at[1] - before[1], dz = at[2] - before[2];
                const float squared = dx * dx + dy * dy + dz * dz;
                constexpr float bad = 1.0e-6f; // Math::NormalizeSafe's kBadMagnitude (0x358637BD)
                if (squared - bad * bad > 0.f) { const float inverse = 1.f / std::sqrt(squared); dx *= inverse; dy *= inverse; dz *= inverse; }
                else dx = dy = dz = 0.f;
                distance = (at[0] - position[0]) * dx + (at[1] - position[1]) * dy + (at[2] - position[2]) * dz;
            }
            if (!tu3 || distance >= 0.f) break;
            distance = 0.f;
        }
        distance = std::fabs(distance);
        // GetDistanceFromEndGate 0x825B0DA8: gate to gate from the next one to the last.
        for (std::size_t k = next + 1; k < current.gates.size(); ++k) distance += length(current.gates[k - 1], current.gates[k]);
        for (std::size_t later = static_cast<std::size_t>(leg) + 1; later < legs.size(); ++later) distance += legs[later].total_distance;
        return distance;
    }
    // SortPlayerInfoOnEstimatedTimeToFinish 0x825AD648: finished racers by rank, racing ones by estimate, disconnected ones by rank.
    static bool sorts_before(const Player& first, const Player& second) {
        if (first.finished) return !second.finished || first.rank < second.rank;
        if (second.finished) return false;
        if (!first.disconnected) return second.disconnected || first.estimated_time_to_finish < second.estimated_time_to_finish;
        return second.disconnected && first.rank < second.rank;
    }
    // Update 0x825C2500: each racer's estimate from its base position (cTriggerTester::GetBasePosition), then ranks and split
    // times in sort order (eastl::quick_sort of at most eight: its insertion sort), then the HUD rows.
    // base(racer id) = that player's tester base this tick (none: no skater); timer(id) = ChallengeTimer time in seconds.
    std::vector<HudRow> update(const std::function<std::optional<V3>(int)>& base, const std::function<float(int)>& timer) {
        std::vector<HudRow> rows;
        if (!tracking) return rows;
        for (auto& player : players) {
            if (player.disconnected) continue;
            const auto at = base(player.racer_id);
            if (!at) continue;
            player.estimated_time_to_finish = player.finished ? 0.f : distance_to_finish(*at, player.current_leg, player.current_gate) / kSplitTimeDivisor;
        }
        std::vector<Player> sorted = players;
        for (std::size_t i = 1; i < sorted.size(); ++i) {
            const Player value = sorted[i];
            std::size_t j = i;
            while (j > 0 && sorts_before(value, sorted[j - 1])) { sorted[j] = sorted[j - 1]; --j; }
            sorted[j] = value;
        }
        const float leader = sorted.empty() ? 0.f : sorted.front().estimated_time_to_finish;
        const float leader_finish = tu3 && !sorted.empty() && sorted.front().finished ? sorted.front().finished_time : 0.f;
        int rank = 1;
        for (const auto& entry : sorted)
            for (auto& player : players)
                if (player.racer_id == entry.racer_id) {
                    player.rank = rank;
                    player.estimated_split_time = player.estimated_time_to_finish - leader + (leader_finish > 0.f ? timer(player.race_timer_id) - leader_finish : 0.f);
                    ++rank;
                    break;
                }
        // UpdateHUD 0x825B0B90: every kRaceUpdateFrames the ranks and times (the leader's race time, the others' split times,
        // finish times once finished); between, the leader's time alone.
        if (has_leaderboard) {
            if (frames_since_last_hud_update < kUpdateFrames) {
                if (const auto* lead = !tu3 && hud_leader_id >= 0 && static_cast<std::size_t>(hud_leader_id) < players.size() ? &players[static_cast<std::size_t>(hud_leader_id)] : nullptr;
                    lead && !lead->finished && !lead->disconnected) {
                    HudRow row;
                    row.player = lead->racer_id;
                    row.time = timer(lead->race_timer_id);
                    rows.push_back(row);
                }
            } else {
                for (const auto& player : players) {
                    HudRow row;
                    row.player = player.racer_id;
                    row.rank = player.rank;
                    row.finished = player.finished;
                    if (player.disconnected) { row.disconnected = true; row.time = 0.f; }
                    else if (!tu3 && player.rank == 1) {
                        hud_leader_id = player.racer_id;
                        row.time = player.finished ? player.finished_time : timer(player.race_timer_id);
                    } else row.time = player.finished ? player.finished_time : player.estimated_split_time;
                    rows.push_back(row);
                }
                frames_since_last_hud_update = 0;
            }
            ++frames_since_last_hud_update;
        }
        return rows;
    }
};

} // namespace skate3::missions
