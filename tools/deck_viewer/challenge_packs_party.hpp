// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== custom challenges ==== a challenge pack's games in Party Play (challenge_packs.hpp: the packs; party_play_host.hpp: the host).
#include "challenge_packs.hpp"
#include "party_play_host.hpp"
#include <skate3/assets/party_play_setup.hpp>

#include <cstdio>
#include <utility>
#include <vector>

namespace skate3::viewer::challenge_packs {

// A challenge as the game a Party Play host runs (Host::Custom: the retail game of its type with these spots over its own). The area
// is a box round the start, its "area" (a 1-Up has no volume; the other types' spot and out of bounds: a Spot Battle's line must touch
// it, so "anywhere" makes one score wherever it is landed, as the 1-Up it came from did).
inline ::party_play::Host::Custom custom_of(const Challenge& c) {
    ::party_play::Host::Custom g;
    g.id = c.id;
    g.type = c.type;
    g.title = c.title;
    g.start = rows_of(c.start);
    g.wait = rows_of(c.wait);
    for (const auto& w : c.waits) g.waits.push_back(rows_of(w));
    g.area = c.spot ? rows_of(*c.spot) : g.start;
    g.half = c.area_half;
    if (c.time_limit) g.fields.emplace_back("TimeLimit", ::party_play::V::number(*c.time_limit));
    // a Session Spot: the Spot Battle record with CumulativeScoring (as a custom map's session_spot box, custom_party_play.hpp): the
    // turn runs its whole TimeLimit and its lines add up. A Spot Battle turn ends with its first line (user, 2026-12-10: Smokey's
    // sessions as Spot Battles "only runs for 3 seconds before like blackscreening and going to the next round")
    if (c.session) g.fields.emplace_back("CumulativeScoring", ::party_play::V::boolean(true));
    // a manual map (Host::custom_manuals_rule reads it): the line keeps going through a manual, as Rock Blocks (Manual)
    if (c.manual) g.fields.emplace_back("SetManualAndWalkAsConnector", ::party_play::V::boolean(true));
    return g;
}
inline std::vector<::party_play::Host::Custom> customs_of(const std::vector<Pack>& packs) {
    std::vector<::party_play::Host::Custom> out;
    for (const auto& p : packs) for (const auto& c : p.challenges) out.push_back(custom_of(c));
    return out;
}
// The challenges as rows of the setup's lists: (list, row). world_title = the group (the Party Play map's header for them).
inline std::vector<std::pair<int, skate3::assets::PartyPlaySetupScreen::Location>> locations(const std::vector<Pack>& packs) {
    std::vector<std::pair<int, skate3::assets::PartyPlaySetupScreen::Location>> out;
    for (const auto& p : packs)
        for (const auto& c : p.challenges) {
            const int list = list_of(c.type);
            if (list < 0) continue;
            char at[96];
            std::snprintf(at, sizeof at, "%.3f,%.3f,%.3f", c.start.position[0], c.start.position[1], c.start.position[2]);
            skate3::assets::PartyPlaySetupScreen::Location row;
            row.challenge = c.id;
            row.title = "#" + c.title;
            row.world = c.world;
            row.start = at;
            row.arrival_heading = c.start.heading * 3.14159265f / 180.f;
            row.world_title = c.group;
            out.push_back({list, std::move(row)});
        }
    return out;
}

} // namespace skate3::viewer::challenge_packs
