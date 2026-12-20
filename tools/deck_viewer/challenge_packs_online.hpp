// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== custom challenges online ==== (user 2026-12-10: "the smokey challenges, make em work online") a challenge pack's games as online
// games between Community Edition players with the same pack (research/modding/CUSTOM_CHALLENGES.md "Online"): the round host runs them
// as Party Play does (challenge_packs_party.hpp custom_of, online_challenge.hpp load_custom).
#include "challenge_packs_party.hpp"

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::viewer::challenge_packs {

// The pack's game of this id, nullopt when no pack has it.
inline std::optional<::party_play::Host::Custom> find_custom(const std::vector<Pack>& packs, std::string_view id) {
    for (const auto& p : packs)
        for (const auto& c : p.challenges)
            if (c.id == id) return custom_of(c);
    return std::nullopt;
}
// What a challenge's online key holds beyond its id ("only CE players with the same pack"): its rules (Host::custom_rules_key: the turn
// time, a Session Spot's scoring), the pack (id and version) and the challenge's own data as it is run (type, world, start, waiting spot,
// area), so two players meet only when their packs run the round the same way.
inline std::string online_rules(const Pack& p, const Challenge& c) {
    char at[256];
    std::snprintf(at, sizeof at, "/type=%d/world=%s/start=%.3f,%.3f,%.3f,%.2f/wait=%.3f,%.3f,%.3f,%.2f/area=%.1f,%.1f,%.1f", c.type, c.world.c_str(),
                  c.start.position[0], c.start.position[1], c.start.position[2], c.start.heading, c.wait.position[0], c.wait.position[1],
                  c.wait.position[2], c.wait.heading, c.area_half[0], c.area_half[1], c.area_half[2]);
    std::string key = ::party_play::Host::custom_rules_key(custom_of(c)) + "/pack=" + p.id + "@" + p.version + at;
    if (c.spot) { // only when set: the packs without one keep their keys
        std::snprintf(at, sizeof at, "/spot=%.3f,%.3f,%.3f,%.2f", c.spot->position[0], c.spot->position[1], c.spot->position[2], c.spot->heading);
        key += at;
    }
    if (!c.waits.empty()) { // the same: only a pack with seats gets "/waits="
        key += "/waits=";
        for (std::size_t k = 0; k < c.waits.size(); ++k) {
            const auto& w = c.waits[k];
            std::snprintf(at, sizeof at, "%s%.3f,%.3f,%.3f,%.2f", k ? ";" : "", w.position[0], w.position[1], w.position[2], w.heading);
            key += at;
        }
    }
    return key;
}

} // namespace skate3::viewer::challenge_packs
