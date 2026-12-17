// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== custom maps ==== (research/CUSTOM_MAPS.md "Challenge boxes") The challenge boxes of a custom map as challenges the game
// can run. The game has no data of its own for them, so each box borrows a retail challenge of its type as its TEMPLATE:
//  - the retail state graph (the game's own Lua, read from the player's db.big) and the template's records run unchanged;
//  - the catalogue entry (missions::Mission) is the template's with the box's own places put in: its trigger volumes keep the
//    template's ids (the script and the objective predicates name volumes by id) but take the box's shapes, its start
//    locators keep their names but take the box's start marker, and the district is the custom map's;
//  - the few values the script reads from the records and that must be the box's own (its name, which keys results and high
//    scores; its title; its targets and times; no retail intro scene, indicators or props) are put over the records while the
//    challenge runs (assets::ChallengeDb overrides through challenge::ChallengeAlias);
//  - an objective's completion test (the predicate the game evaluates every tick) is the retail one, or one of the same shape
//    written here for the box's own trick groups and score.
// Nothing is written to the game's files and nothing of them is converted. A box's id is "cm_<map>_<object>".
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/challenge_db.hpp"
#include "skate3/assets/custom_map.hpp"
#include "skate3/challenge/graph_data.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/missions/runtime.hpp"
#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace skate3::viewer::host::custom_challenges {

// A line an AI skater rides (the leader of a Follow the Leader, a racer of a Death Race): world points on the ground and
// the speed along them. tools/deck_viewer/custom_challenge_lines.hpp turns it into the game's AI path nodes.
struct Route {
    std::vector<std::array<float, 3>> points;
    float speed = 7.f;   // metres per second
    bool leader = false; // the Follow the Leader's leader rides it (else a challenge rider: a racer)
};

struct Set {
    std::vector<missions::Mission> missions;                               // appended to the catalogue while the map is loaded
    std::map<std::string, challenge::ChallengeAlias, std::less<>> aliases;  // challenge::set_challenge_aliases
    std::set<std::string, std::less<>> ids;                                 // every challenge of the set (an Own the Lot's lot has no alias)
    std::map<std::string, std::string, std::less<>> templates;              // each one's retail template (its sign-up indicator is the template's)
    std::map<std::string, std::vector<Route>, std::less<>> routes;          // AI lines by challenge: the leader's, or one per racer
    std::map<std::string, std::pair<float, float>, std::less<>> contest_rates; // ChallengeBridge::contest_rates: a contest's score to beat
    std::vector<std::string> log;                                           // CUSTOM_CHALLENGE lines
    bool has(std::string_view id) const { return ids.find(id) != ids.end(); }
};

inline std::string challenge_id(const std::string& map, const std::string& object) {
    std::string out = "cm_";
    for (const std::string* part : {&map, &object}) {
        for (const char c : *part) out += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : '_';
        if (part == &map) out += '_';
    }
    return out;
}
// A locator at `position` facing `heading` (radians, 0 = +Z): row major, rows = right, up, forward, position.
inline std::array<float, 16> placement(const std::array<float, 3>& position, float heading) {
    const float s = std::sin(heading), c = std::cos(heading);
    return {c, 0.f, -s, 0.f, 0.f, 1.f, 0.f, 0.f, s, 0.f, c, 0.f, position[0], position[1], position[2], 1.f};
}
inline void set_box(missions::Volume& volume, const assets::custom_map::Object::Box& box) {
    volume.center = box.centre;
    volume.half = box.half;
    volume.axes = box.axes;
    volume.supported = true;
    volume.unsupported_reason.clear();
}
// `box` grown by `metres` on every side.
inline assets::custom_map::Object::Box grown(assets::custom_map::Object::Box box, float metres) {
    for (float& h : box.half) h += metres;
    return box;
}
// An upright box in the game's axes: half sizes along x, up and z.
inline assets::custom_map::Object::Box upright(const std::array<float, 3>& centre, float half_x, float half_up, float half_z) {
    assets::custom_map::Object::Box b;
    b.centre = centre;
    b.axes = {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}};
    b.half = {half_x, half_up, half_z};
    return b;
}
inline bool inside(const assets::custom_map::Object::Box& box, const std::array<float, 3>& p) {
    for (std::size_t a = 0; a < 3; ++a) {
        float d = 0.f;
        for (std::size_t k = 0; k < 3; ++k) d += (p[k] - box.centre[k]) * box.axes[a][k];
        if (std::fabs(d) > box.half[a]) return false;
    }
    return true;
}
// The volume ids an objective predicate names: ObjectiveTrigger.EnteredVolume("<decimal id>", ...) / IsInVolume(...).
inline std::set<std::uint64_t> predicate_volumes(const missions::Mission& mission) {
    std::set<std::uint64_t> out;
    for (const auto& objective : mission.objectives) {
        const std::string& s = objective.source;
        for (std::size_t at = 0; (at = s.find("Volume(\"", at)) != std::string::npos;) {
            at += 8;
            std::size_t end = at;
            while (end < s.size() && std::isdigit(static_cast<unsigned char>(s[end]))) ++end;
            if (end > at && end < s.size() && s[end] == '"') out.insert(std::stoull(s.substr(at, end - at)));
        }
    }
    return out;
}

namespace detail {
using Ref = assets::ChallengeDb::Ref;
using Box = assets::custom_map::Object::Box;
using Object = assets::custom_map::Object;

// The first part of a kind among a challenge's children, else nullptr; every part of a kind in name order.
inline const Object* part(const std::vector<const Object*>& children, std::string_view kind) {
    for (const auto* c : children) if (c->role == "challenge_part" && c->prop("s3_part") == kind) return c;
    return nullptr;
}
inline std::vector<const Object*> parts(const std::vector<const Object*>& children, std::string_view kind) {
    std::vector<const Object*> out;
    for (const auto* c : children) if (c->role == "challenge_part" && c->prop("s3_part") == kind) out.push_back(c);
    std::sort(out.begin(), out.end(), [](const Object* a, const Object* b) { return a->name < b->name; });
    return out;
}
inline const missions::Mission* by_id(const missions::Catalog& retail, std::string_view id) {
    for (const auto& m : retail.missions) if (m.id == id) return &m;
    return nullptr;
}
// The first retail challenge among `ids` that `usable` accepts, else the first of `family` that it accepts.
template <class Usable> const missions::Mission* pick(const missions::Catalog& retail, std::initializer_list<const char*> ids, std::string_view family, Usable&& usable) {
    for (const char* id : ids)
        if (const auto* m = by_id(retail, id); m && usable(*m)) return m;
    for (const auto& m : retail.missions)
        if (m.family == family && usable(m)) return &m;
    return nullptr;
}
// What every type shares: the template copy with the box's identity, district and start; the retail places and words that
// mean nothing on a custom map are dropped.
inline missions::Mission base(const missions::Mission& tmpl, const std::string& id, const Object& box, const std::string& district, const std::array<float, 16>& start) {
    missions::Mission m = tmpl;
    m.id = id;
    m.title = box.prop("s3_title", box.name);
    m.description = box.prop("s3_description", m.title);
    m.district = district;
    m.start = start;
    m.challenge_start = start;
    m.signup_half_extent = std::clamp(box.number("s3_signup_radius", 3.f), 1.f, 40.f);
    m.start_slots.assign(std::max<std::size_t>(m.start_slots.size(), 1), start);
    for (auto& [name, slots] : m.locator_slots) slots.assign(std::max<std::size_t>(slots.size(), 1), start);
    m.leader_start.reset();
    m.endpoint_indicator.reset();
    m.spline_indicators.clear();
    m.signup_camera.reset();
    m.teleport.reset();
    m.required_hulls.clear();
    m.asset_group.clear(); // the props placed at the template's own spot
    m.lot_activity_keys.clear();
    m.lot_parent_key = 0;
    for (auto& objective : m.objectives) { // the retail speech lines and hint callouts of the template's place
        objective.activation_events.clear();
        objective.hints.clear();
    }
    return m;
}
// The places skaters start from: `places[0]` the player, the next ones the AI skaters in id order. Every locator of the
// template takes them (the script names its start locator; a custom challenge has the one grid).
inline void set_grid(missions::Mission& m, const std::vector<std::array<float, 16>>& places) {
    m.start_slots = places;
    for (auto& [name, slots] : m.locator_slots) {
        const auto count = std::max(slots.size(), places.size());
        slots = places;
        slots.resize(count, places.back());
    }
}
inline std::array<float, 16> start_of(const Object& box, const std::vector<const Object*>& children) {
    if (const auto* marker = part(children, "start")) return placement(marker->origin, marker->heading());
    // No start marker: 2 m in front of the box (its local -Y side), facing it, on the box's floor.
    const auto b = box.box();
    const std::array<float, 3> front{b.centre[0] - b.axes[1][0] * (b.half[1] + 2.f), b.centre[1] - b.half[2], b.centre[2] - b.axes[1][2] * (b.half[1] + 2.f)};
    return placement(front, std::atan2(b.axes[1][0], b.axes[1][2]));
}
// The records a list field of `from` names (a RefSpec array), in its order.
inline std::vector<Ref> follow(const assets::ChallengeDb& db, const Ref& from, std::string_view list) {
    Ref owner;
    const auto* value = db.field(from, assets::attrib_hash64(list), &owner);
    return value && value->array ? db.follow_all(owner, *value) : std::vector<Ref>{};
}
// Every objective record of the challenge: the members of its Owned and Kill It groups, and of a plain Objectives list.
inline std::vector<Ref> objective_records(const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
    std::vector<Ref> out;
    for (const char* list : {"ObjectivesOwned", "ObjectivesKilledIt"})
        for (const auto& group : follow(db, records.global_data, list))
            if (group)
                for (const auto& objective : follow(db, group, "Objectives")) if (objective) out.push_back(objective);
    for (const auto& objective : follow(db, records.global_data, "Objectives")) if (objective) out.push_back(objective);
    return out;
}
// A tTriggerVolumeInstanceID value's volume id: the last 8 of its 16 bytes.
inline std::uint64_t volume_id(std::span<const std::uint8_t> raw) {
    std::uint64_t id = 0;
    if (raw.size() >= 16) for (std::size_t i = 8; i < 16; ++i) id = id << 8 | raw[i];
    return id;
}
inline std::uint64_t volume_field(const assets::ChallengeDb& db, const Ref& record, std::string_view name) {
    const auto* value = record ? db.field(record, assets::attrib_hash64(name)) : nullptr;
    return value && !value->array ? volume_id(value->raw) : 0;
}
// The records' overrides every type needs: the box's own name and title; no retail intro scene, indicators, speech, props.
inline void common_overrides(const assets::ChallengeDb& db, const challenge::ChallengeRecords& records, const std::string& id, const std::string& title) {
    db.override_text(records.definition, assets::attrib_hash64("Name"), id);
    db.override_text(records.global_data, assets::attrib_hash64("Title"), title);
    for (const char* list : {"IntroPresentationEvents", "OutroPresentationEvents", "RestartPresentationEvents", "VisualIndicators"}) {
        db.override_empty_array(records.local_data, assets::attrib_hash64(list));
        db.override_empty_array(records.global_data, assets::attrib_hash64(list));
    }
    db.override_empty_array(records.local_data, 0x2E5DDC8A3CBEFE6Eull);  // a living-world operation on a retail volume
    db.override_empty_array(records.global_data, 0x915C7BF8B06D5A58ull); // the reset list of the retail place's props
    for (const auto& objective : objective_records(db, records)) {
        db.override_empty_array(objective, assets::attrib_hash64("VisualIndicators"));
        db.override_empty_array(objective, 0xE73C9CF0F75A6FCDull); // ActivationEvents: speech and callouts of the retail place
    }
}
// PointRequirement of the first group of a group list field ("ObjectivesOwned" / "ObjectivesKilledIt") of the global data.
inline void override_group_points(const assets::ChallengeDb& db, const challenge::ChallengeRecords& records, const char* list, float points) {
    const auto groups = follow(db, records.global_data, list);
    if (!groups.empty() && groups.front()) db.override_number(groups.front(), assets::attrib_hash64("PointRequirement"), points);
}
inline void add(Set& set, missions::Mission mission, challenge::ChallengeAlias alias) {
    set.ids.insert(mission.id);
    set.templates[mission.id] = alias.template_id;
    set.aliases[mission.id] = std::move(alias);
    set.missions.push_back(std::move(mission));
}
inline std::vector<std::string> split(const std::string& text) { // comma separated names, blanks dropped
    std::vector<std::string> out;
    std::string word;
    const auto flush = [&] {
        while (!word.empty() && word.back() == ' ') word.pop_back();
        if (!word.empty()) out.push_back(word);
        word.clear();
    };
    for (const char c : text) {
        if (c == ',' || c == ';' || c == '|') flush();
        else if (c != ' ' || !word.empty()) word += c;
    }
    flush();
    return out;
}
inline std::string words(std::string name) { // "grabs_tweak" -> "Grabs Tweak"
    std::replace(name.begin(), name.end(), '_', ' ');
    bool start = true;
    for (char& c : name) {
        if (start) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        start = c == ' ';
    }
    return name;
}
inline bool lua_name(const std::string& text) { // safe inside a Lua string literal
    return !text.empty() && std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isalnum(c) || c == '_' || c == ' ' || c == '-'; });
}
// ---- objective predicates (the body of `function(vars) ... end`, as the retail ones are)
// The Lua test "a trick of one of these groups was done this frame"; no group: any trick of a sequence.
inline std::string trick_test(const std::vector<std::string>& groups) {
    std::string out;
    for (const auto& g : groups)
        if (lua_name(g)) out += (out.empty() ? "" : " or ") + std::string("Tricks.DidSpecificTrickGroupThisFrame( \"") + g + "\" )";
    return out.empty() ? "ObjectiveLocomotion.IsInSequence()" : "(" + out + ")";
}
// The retail photo / film predicate (photo_univ_08_0, film_univ_06_0): a trick of the groups inside the volume, in one
// sequence that is then landed; a bail, a session marker or leaving the board starts over.
inline std::string trick_in_volume(std::uint64_t volume, const std::vector<std::string>& groups) {
    return "InitVars(vars,\"Start\",false) InitVars(vars,\"IsTricking\",false) InitVars(vars,\"IsComplete\",false)\n"
           "local Vol1 = ObjectiveTrigger.IsInVolume(\"" + std::to_string(volume) + "\", \"custom\");\n"
           "local TrickA = " + trick_test(groups) + ";\n"
           "local SeqComplete = ObjectiveLocomotion.SequenceCompleted();\n"
           "if( ObjectiveLocomotion.IsInSequence() ) then vars.Start = true end\n"
           "if( vars.Start ) then\n"
           "  if( Vol1 and TrickA ) then vars.IsTricking = true end\n"
           "  vars.IsComplete = SeqComplete and vars.IsTricking\n"
           "  if( not vars.IsComplete ) then\n"
           "    if( Wipeout.IsWipingOut() or ObjectiveSessionMarker.JustUsedSessionMarker() or ObjectiveLocomotion.WentOffBoard() or SeqComplete ) then\n"
           "      vars.Start = false vars.IsTricking = false vars.IsComplete = false end end\n"
           "  return vars.IsComplete\n"
           "end\n"
           "return false";
}
// Hall of Meat: a bail that passes through the volume and scores at least `score` (ObjectiveHOM.GetScore: this bail's Hall of
// Meat score, as the bail HUD shows it), complete once the bail is over.
inline std::string bail_in_volume(std::uint64_t volume, int score) {
    return "InitVars(vars,\"InArea\",false) InitVars(vars,\"Scored\",false)\n"
           "if( Wipeout.IsWipingOut() ) then\n"
           "  if( ObjectiveTrigger.IsInVolume(\"" + std::to_string(volume) + "\", \"custom\") ) then vars.InArea = true end\n"
           "  if( vars.InArea and ObjectiveHOM.GetScore() >= " + std::to_string(score) + " ) then vars.Scored = true end\n"
           "  return vars.Scored and Wipeout.IsWipeoutOver()\n"
           "end\n"
           "vars.InArea = false vars.Scored = false\n"
           "return false";
}
inline std::string trick_label(const std::vector<std::string>& groups, const char* verb) {
    if (groups.empty()) return std::string(verb) + " a trick on the spot";
    std::string names;
    for (const auto& g : groups) names += (names.empty() ? "" : " / ") + words(g);
    return std::string(verb) + " on the spot: " + names;
}
// Chaikin corner cutting (the ends stay): a drawn polyline as a line a skater can steer along.
inline std::vector<std::array<float, 3>> smoothed(std::vector<std::array<float, 3>> p, int passes = 2) {
    const auto mix = [](const std::array<float, 3>& a, const std::array<float, 3>& b, float t) {
        return std::array<float, 3>{a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t};
    };
    for (int pass = 0; pass < passes && p.size() > 2; ++pass) {
        std::vector<std::array<float, 3>> q{p.front()};
        for (std::size_t i = 0; i + 1 < p.size(); ++i) {
            if (i > 0) q.push_back(mix(p[i], p[i + 1], 0.25f));
            if (i + 2 < p.size()) q.push_back(mix(p[i], p[i + 1], 0.75f));
        }
        q.push_back(p.back());
        p = std::move(q);
    }
    return p;
}
inline float heading_of(const std::array<float, 3>& from, const std::array<float, 3>& to) { return std::atan2(to[0] - from[0], to[2] - from[2]); }
inline std::vector<std::array<float, 3>> lifted(std::vector<std::array<float, 3>> p, float metres) {
    for (auto& v : p) v[1] += metres; // an AI path node is the deck's point, a little over the ground
    return p;
}
inline void put32(std::vector<std::uint8_t>& raw, std::size_t at, std::uint32_t v) { for (std::size_t k = 0; k < 4; ++k) raw[at + k] = static_cast<std::uint8_t>(v >> (24 - 8 * k)); }
inline void putf(std::vector<std::uint8_t>& raw, std::size_t at, float v) { put32(raw, at, std::bit_cast<std::uint32_t>(v)); }
} // namespace detail

// ---- Own the Spot: the box is the spot (tricks done in it score); `boundary` is the area to stay in; `start`.
inline bool add_own_the_spot(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map,
                             const std::string& district, const missions::Catalog& retail) {
    // A template with one spot: a trigger boundary the script names and exactly one volume its objective names.
    const auto* tmpl = detail::pick(retail, {}, "own_the_spots", [](const missions::Mission& m) {
        return m.start && m.spot_trigger_volume_id && predicate_volumes(m).size() == 1 && !m.owned_objectives.empty() && !m.killed_it_groups.empty();
    });
    if (!tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail Own the Spot to run it on"); return false; }
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    auto m = detail::base(*tmpl, id, box, district, detail::start_of(box, children));
    const auto spot = box.box();
    const auto* boundary_part = detail::part(children, "boundary");
    const auto boundary = boundary_part ? boundary_part->box() : grown(spot, 10.f);
    const auto spot_ids = predicate_volumes(*tmpl);
    for (auto& volume : m.volumes) set_box(volume, spot_ids.contains(volume.id) ? spot : boundary);
    const float own = std::max(1.f, box.number("s3_own_score", 500.f)), kill = std::max(own, box.number("s3_kill_score", own * 3.f));
    m.owned_point_requirement = static_cast<std::uint32_t>(own);
    if (!m.killed_it_groups.empty()) m.killed_it_groups.front().point_requirement = static_cast<std::uint32_t>(kill);
    m.spot = missions::Mission::SpotRequirements{own, kill};
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": Own the Spot on " + tmpl->id + " (own " + std::to_string(static_cast<int>(own)) + ", kill " +
                      std::to_string(static_cast<int>(kill)) + ", " + std::to_string(m.volumes.size()) + " volumes, " + (boundary_part ? "its own boundary" : "boundary = the spot + 10 m") + ")");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title, own, kill](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
        detail::override_group_points(db, records, "ObjectivesOwned", own);
        detail::override_group_points(db, records, "ObjectivesKilledIt", kill);
    }});
    return true;
}

// ---- Hall of Meat: a bail through the box that scores `own_score` owns it, `kill_score` kills it; `start`.
inline bool add_hall_of_meat(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map,
                             const std::string& district, const missions::Catalog& retail) {
    // One Owned objective made of volumes and the wipeout only; no time limit, no camera place of its own.
    const auto* tmpl = detail::pick(retail, {"hom_dwtn_02_sp", "hom_univ_05_sp"}, "hall_of_meats", [](const missions::Mission& m) {
        return m.start && m.owned_objectives.size() == 1 && !predicate_volumes(m).empty();
    });
    if (!tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail Hall of Meat to run it on"); return false; }
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    auto m = detail::base(*tmpl, id, box, district, detail::start_of(box, children));
    const auto area = box.box();
    const auto named = predicate_volumes(*tmpl);
    for (auto& volume : m.volumes) set_box(volume, named.contains(volume.id) ? area : grown(area, 10.f));
    const int own = std::max(1, static_cast<int>(box.number("s3_own_score", 2000.f))), kill = std::max(own, static_cast<int>(box.number("s3_kill_score", static_cast<float>(own) * 3.f)));
    const std::uint64_t volume = *named.begin();
    std::set<std::uint32_t> owned(m.owned_objectives.begin(), m.owned_objectives.end());
    for (const auto i : m.owned_objectives)
        if (i < m.objectives.size()) { m.objectives[i].source = detail::bail_in_volume(volume, own); m.objectives[i].label_hint = "Bail in the area for " + std::to_string(own) + " points"; }
    for (const auto& group : m.killed_it_groups)
        for (const auto i : group.objectives)
            if (i < m.objectives.size() && !owned.contains(i)) { m.objectives[i].source = detail::bail_in_volume(volume, kill); m.objectives[i].label_hint = "Bail in the area for " + std::to_string(kill) + " points"; }
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": Hall of Meat on " + tmpl->id + " (a bail in the box: own " + std::to_string(own) + ", kill " + std::to_string(kill) + " points)");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
    }});
    return true;
}

// ---- Own the Lot: the box is the lot. It has one activity, the retail "score points in the lot" one: `own_score` points
// inside the box within `time_limit` seconds; `boundary` (else the box + 10 m) is the area to stay in; `start`.
inline bool add_own_the_lot(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map,
                            const std::string& district, const missions::Catalog& retail) {
    const auto* lot_tmpl = detail::pick(retail, {"otl_dwtn_02"}, "own_the_lots", [](const missions::Mission& m) { return m.start.has_value() && !m.lot_activity_keys.empty(); });
    const auto* tmpl = detail::pick(retail, {"otl_dwtn_02_accu_02", "otl_indu_01_accu_01", "otl_univ_04_accu_01", "otl_bbx_01_accu_01"}, "", [](const missions::Mission& m) {
        return m.lot_parent_key != 0 && m.volumes.size() == 2 && predicate_volumes(m).size() == 1;
    });
    if (!lot_tmpl || !tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail Own the Lot to run it on"); return false; }
    const auto children = file.children(box);
    const std::string lot_id = challenge_id(map, box.name), id = lot_id + "_activity";
    const auto start = detail::start_of(box, children);
    auto lot = detail::base(*lot_tmpl, lot_id, box, district, start);
    lot.volumes.clear();
    lot.lot_activity_keys = {assets::attrib_hash64(id)};
    auto m = detail::base(*tmpl, id, box, district, start);
    m.lot_parent_key = assets::attrib_hash64(lot_id);
    const auto area = box.box();
    const auto* boundary_part = detail::part(children, "boundary");
    const auto boundary = boundary_part ? boundary_part->box() : grown(area, 10.f);
    const auto named = predicate_volumes(*tmpl);
    for (auto& volume : m.volumes) set_box(volume, named.contains(volume.id) ? area : boundary);
    const float points = std::max(1.f, box.number("s3_own_score", 3000.f)), seconds = std::clamp(box.number("s3_time_limit", 180.f), 20.f, 3600.f);
    m.title = "Score " + std::to_string(static_cast<int>(points)) + " in " + lot.title;
    m.description = m.title;
    for (auto& objective : m.objectives) objective.label_hint = "Score " + std::to_string(static_cast<int>(points)) + " points in the lot";
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + lot_id + " \"" + lot.title + "\": Own the Lot on " + lot_tmpl->id + ", its activity " + id + " on " + tmpl->id + " (" +
                      std::to_string(static_cast<int>(points)) + " points in " + std::to_string(static_cast<int>(seconds)) + " s)");
    set.ids.insert(lot_id); // the lot is a catalogue entry only (its script is empty): no alias, so its activity's values stay in place
    set.templates[lot_id] = lot_tmpl->id;
    set.missions.push_back(std::move(lot));
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title, points, seconds](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
        db.override_number(records.local_data, assets::attrib_hash64("FreeskateRequiredPoints"), points);
        db.override_number(records.local_data, assets::attrib_hash64("TimeLimit"), seconds);
    }});
    return true;
}

// ---- 1-Up: the player and a pro take turns of `time_limit` seconds, each beating the other's score; `pro_score` is how
// strong the pro is (the score he reaches on a hard turn); `start`.
inline bool add_one_up(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map,
                       const std::string& district, const missions::Catalog& retail) {
    // A pro 1-Up with no volumes of its own (the script needs its one competitor: without him it ends at once).
    const auto* tmpl = detail::pick(retail, {"1up_sksc_01", "1up_bbpk_01", "1up_dwtn_01"}, "1ups", [](const missions::Mission& m) { return m.start.has_value(); });
    if (!tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail 1-Up to run it on"); return false; }
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    auto m = detail::base(*tmpl, id, box, district, detail::start_of(box, children));
    for (auto& volume : m.volumes) set_box(volume, box.box());
    const float seconds = std::clamp(box.number("s3_time_limit", 25.f), 10.f, 90.f), pro = std::clamp(box.number("s3_pro_score", 800.f), 50.f, 1000000.f);
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": 1-Up on " + tmpl->id + " (turns of " + std::to_string(static_cast<int>(seconds)) + " s, the pro scores up to about " +
                      std::to_string(static_cast<int>(pro)) + ")");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title, seconds, pro](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
        db.override_number(records.local_data, assets::attrib_hash64("TimeLimit"), seconds);
        // the pro's four difficulty steps (retail 1up_sksc_01: 350 / 350 / 800 / 800)
        db.override_number(records.local_data, assets::attrib_hash64("AIPathScoreThresholdMedium"), std::round(pro * 0.45f));
        db.override_number(records.local_data, assets::attrib_hash64("AIPathScoreThresholdHard"), std::round(pro * 0.45f));
        db.override_number(records.local_data, assets::attrib_hash64("AIPathScoreThresholdVeryHard"), pro);
        db.override_number(records.local_data, assets::attrib_hash64("AIPathScoreThresholdExtreme"), pro);
    }});
    return true;
}

// ---- Street / Tranny contest: one round of `round_time` seconds in the box, best single sequence. With `own_score` the
// player has to beat a contestant who scores exactly that; without it, taking part owns it. `start`.
inline bool add_contest(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map, const std::string& district,
                        const missions::Catalog& retail, const assets::ChallengeDb* db, bool street) {
    // The one-round contest of the game: one boundary, no spot volumes, no indicators, crowds or props.
    const auto* tmpl = detail::pick(retail, {"vert_ind_01"}, "", [](const missions::Mission& m) { return m.start.has_value(); });
    const auto records = tmpl && db ? challenge::find_challenge(*db, tmpl->id) : std::nullopt;
    const auto rounds = records ? detail::follow(*db, records->local_data, "ContestRounds") : std::vector<detail::Ref>{};
    if (!tmpl || rounds.empty() || !rounds.front()) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail contest to run it on"); return false; }
    const auto boundary = detail::volume_field(*db, rounds.front(), "RoundBoundary");
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    auto m = detail::base(*tmpl, id, box, district, detail::start_of(box, children));
    m.family = street ? "street" : "vert";
    std::erase_if(m.volumes, [&](const missions::Volume& v) { return v.id != boundary; }); // the crowd and second-round volumes of the retail place
    for (auto& volume : m.volumes) set_box(volume, box.box());
    const float seconds = std::clamp(box.number("s3_round_time", 90.f), 16.f, 600.f), own = std::max(0.f, box.number("s3_own_score", 0.f));
    // the model contestant's best sequence of a best-single round is 0.45 x rate x round time (ChallengeBridge::start_contest_ai)
    if (own > 0.f) set.contest_rates[id] = {own / (0.45f * seconds), own / (0.45f * seconds)};
    if (!detail::parts(children, "spot").empty()) set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": its spot boxes are not used (a sequence scores anywhere in the contest box)");
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": " + (street ? "Street" : "Tranny") + " contest on " + tmpl->id + " (one round of " + std::to_string(static_cast<int>(seconds)) + " s, " +
                      (own > 0.f ? "score to beat " + std::to_string(static_cast<int>(own)) : std::string("no score to beat")) + (m.volumes.empty() ? ", NO boundary volume" : "") + ")");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title, seconds, own](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
        for (const auto& round : detail::follow(db, records.local_data, "ContestRounds")) {
            if (!round) continue;
            db.override_number(round, assets::attrib_hash64("RoundTime"), seconds);
            db.override_number(round, assets::attrib_hash64("AIScoreAdjustment"), 1.0);
            db.override_empty_array(round, assets::attrib_hash64("VisualIndicators"));
            db.override_empty_array(round, assets::attrib_hash64("IntroPresentationEvents"));
        }
        if (own <= 0.f) db.override_empty_array(records.global_data, assets::attrib_hash64("Competitors"));
    }});
    return true;
}

// ---- Photo: land a trick (of the `trick` groups, any when empty) inside the box; the photographer stands at `camera`.
inline bool add_photo(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map,
                      const std::string& district, const missions::Catalog& retail) {
    const auto* tmpl = detail::pick(retail, {"photo_univ_08"}, "photos", [](const missions::Mission& m) {
        return m.start && m.objectives.size() == 1 && m.killed_it_groups.empty() && predicate_volumes(m).size() == 1;
    });
    if (!tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail Photo to run it on"); return false; }
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    auto m = detail::base(*tmpl, id, box, district, detail::start_of(box, children));
    const auto spot = box.box();
    const auto* boundary_part = detail::part(children, "boundary");
    const auto boundary = boundary_part ? boundary_part->box() : grown(spot, 15.f);
    const auto named = predicate_volumes(*tmpl);
    for (auto& volume : m.volumes) set_box(volume, named.contains(volume.id) ? spot : boundary);
    const auto groups = detail::split(box.prop("s3_trick"));
    for (auto& objective : m.objectives) {
        objective.source = detail::trick_in_volume(*named.begin(), groups);
        objective.label_hint = box.prop("s3_objective", detail::trick_label(groups, "Land"));
    }
    // Where the photographer stands and the way he faces: the camera part, else 8 m in front of the box at head height.
    std::array<float, 3> eye{spot.centre[0] - spot.axes[1][0] * (spot.half[1] + 8.f), spot.centre[1] - spot.half[2] + 1.6f, spot.centre[2] - spot.axes[1][2] * (spot.half[1] + 8.f)};
    if (const auto* camera = detail::part(children, "camera")) eye = camera->origin;
    std::array<float, 3> look{spot.centre[0] - eye[0], 0.f, spot.centre[2] - eye[2]};
    if (const float length = std::hypot(look[0], look[2]); length > 1e-4f) { look[0] /= length; look[2] /= length; } else look = {0.f, 0.f, 1.f};
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": Photo on " + tmpl->id + " (" + m.objectives.front().label_hint + "; the photographer at " + std::to_string(eye[0]) + ", " +
                      std::to_string(eye[1]) + ", " + std::to_string(eye[2]) + ")");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title, eye, look](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
        // The objective's HighlightDefinition (144 bytes): a header, the success scene (+16: its name, +22 "placed", +32 the
        // place, +48 the direction) and the failure scene (+80). The scene stays the template's; its place is the camera part.
        constexpr std::uint64_t highlight = 0x928F9D693922D585ull;
        for (const auto& objective : detail::objective_records(db, records)) {
            const auto* base = db.field(objective, highlight);
            if (!base || base->array || base->raw.size() < 144) continue;
            std::vector<std::uint8_t> raw(base->raw.begin(), base->raw.end());
            std::string scene = "photo_generic_mid";
            const std::uint32_t pointer = std::uint32_t{raw[16]} << 24 | std::uint32_t{raw[17]} << 16 | std::uint32_t{raw[18]} << 8 | raw[19];
            if (pointer && pointer < base->heap.size()) {
                const auto* begin = reinterpret_cast<const char*>(base->heap.data()) + pointer;
                const std::string named_scene(begin, std::find(begin, reinterpret_cast<const char*>(base->heap.data()) + base->heap.size(), '\0'));
                if (!named_scene.empty()) scene = named_scene;
            }
            std::vector<std::uint8_t> heap(4, 0); // pointer 0 is the null text
            heap.insert(heap.end(), scene.begin(), scene.end());
            heap.push_back(0);
            const auto empty = static_cast<std::uint32_t>(heap.size());
            heap.insert(heap.end(), 4, 0);
            detail::put32(raw, 16, 4);
            raw[20] = 0; raw[21] = 0; raw[22] = 1; raw[23] = 0;
            for (std::size_t k = 0; k < 3; ++k) { detail::putf(raw, 32 + 4 * k, eye[k]); detail::putf(raw, 48 + 4 * k, look[k]); }
            detail::put32(raw, 44, 0);
            detail::put32(raw, 80, empty);
            db.override_bytes(objective, highlight, std::move(raw), std::move(heap));
        }
    }});
    return true;
}

// ---- Film: land tricks inside the box, one clip per trick group of `tricks` (two clips; no group: any trick).
inline bool add_film(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map,
                     const std::string& district, const missions::Catalog& retail) {
    const auto* tmpl = detail::pick(retail, {"film_univ_06"}, "films", [](const missions::Mission& m) {
        return m.start && m.objectives.size() == 2 && m.killed_it_groups.empty() && !predicate_volumes(m).empty();
    });
    if (!tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail Film to run it on"); return false; }
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    auto m = detail::base(*tmpl, id, box, district, detail::start_of(box, children));
    const auto spot = box.box();
    const auto* boundary_part = detail::part(children, "boundary");
    const auto boundary = boundary_part ? boundary_part->box() : grown(spot, 15.f);
    const auto named = predicate_volumes(*tmpl);
    for (auto& volume : m.volumes) set_box(volume, named.contains(volume.id) ? spot : boundary);
    const auto groups = detail::split(box.prop("s3_tricks"));
    if (groups.size() > m.objectives.size()) set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": only its first " + std::to_string(m.objectives.size()) + " trick groups are filmed");
    for (std::size_t i = 0; i < m.objectives.size(); ++i) {
        // one clip per group; with one group (or none) the second row is the same line landed clean
        const std::vector<std::string> clip = groups.empty() ? std::vector<std::string>{} : std::vector<std::string>{groups[std::min(i, groups.size() - 1)]};
        m.objectives[i].source = detail::trick_in_volume(*named.begin(), clip);
        m.objectives[i].label_hint = (i < groups.size() || (groups.empty() && i == 0)) ? detail::trick_label(clip, "Film") : "Land the line clean";
    }
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": Film on " + tmpl->id + " (" + m.objectives.front().label_hint + " | " + m.objectives.back().label_hint + ")");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
    }});
    return true;
}

// ---- Follow the Leader: the curve is the leader's route. He rides it at `speed` (m/s); the player has to stay within
// `max_distance` of him and enter the `end` box (default: around the route's end) after he did. `start` (default: behind him).
inline bool add_follow_the_leader(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map,
                                  const std::string& district, const missions::Catalog& retail) {
    // One volume (the end box, the leader's and the player's), Reda as the leader.
    const auto* tmpl = detail::pick(retail, {"ftl_univ_02"}, "follow_the_leaders", [](const missions::Mission& m) {
        return m.start && m.volumes.size() == 1 && m.follow_end_volume_id && m.follow_max_distance_meters;
    });
    if (!tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail Follow the Leader to run it on"); return false; }
    if (box.points.size() < 2) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": a Follow the Leader is drawn as a curve (its route); this object has none"); return false; }
    const auto line = detail::smoothed(box.points);
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    const float heading = detail::heading_of(line[0], line[1]);
    const auto leader = placement(line.front(), heading);
    std::array<float, 16> start = placement({line[0][0] - std::sin(heading) * 4.f, line[0][1], line[0][2] - std::cos(heading) * 4.f}, heading);
    if (const auto* marker = detail::part(children, "start")) start = placement(marker->origin, marker->heading());
    auto m = detail::base(*tmpl, id, box, district, start);
    m.leader_start = leader;
    detail::set_grid(m, {start, leader});
    const auto* end_part = detail::part(children, "end");
    const auto end = end_part ? end_part->box() : upright({line.back()[0], line.back()[1] + 2.f, line.back()[2]}, 4.f, 2.5f, 4.f);
    for (auto& volume : m.volumes) set_box(volume, end);
    const float distance = std::clamp(box.number("s3_max_distance", 15.f), 3.f, 500.f), speed = std::clamp(box.number("s3_speed", 7.f), 2.f, 14.f);
    m.follow_max_distance_meters = distance;
    for (auto& objective : m.objectives) {
        objective.label_hint = box.prop("s3_objective", "Follow the leader to the finish");
        objective.failures.clear(); // the template's own distance (in its script text): the host's rule on `max_distance` applies instead
    }
    set.routes[id] = {Route{detail::lifted(line, 0.1f), speed, true}};
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": Follow the Leader on " + tmpl->id + " (a route of " + std::to_string(line.size()) + " points at " + std::to_string(static_cast<int>(speed)) +
                      " m/s, stay within " + std::to_string(static_cast<int>(distance)) + " m, " + (end_part ? "its own end box" : "end box at the route's end") + ")");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title, distance](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
        db.override_number(records.local_data, assets::attrib_hash64("FTLMaxFollowDistance"), distance);
    }});
    return true;
}

// ---- Death Race: the curve is the race line, its `gate` boxes the gates in name order (the last one is the finish).
// `racers` AI skaters ride the line at `ai_speed` (m/s); `time_limit` ends the race, finishing under `kill_time` kills it.
inline bool add_death_race(Set& set, const assets::custom_map::File& file, const assets::custom_map::Object& box, const std::string& map, const std::string& district,
                           const missions::Catalog& retail, const assets::ChallengeDb* db) {
    if (box.points.size() < 2) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": a Death Race is drawn as a curve (its race line); this object has none"); return false; }
    // A race of one heat and one leg whose only split time is the finish: its gate list can be cut to the box's gates.
    const missions::Mission* tmpl = nullptr;
    std::vector<std::uint64_t> gate_ids; // the template's gate volumes in gate order, the finish last
    std::size_t competitors = 0;
    for (const char* candidate : {"race_univ_01", "race_dwtn_01", "race_indu_02"}) {
        const auto* m = detail::by_id(retail, candidate);
        const auto records = m && db ? challenge::find_challenge(*db, m->id) : std::nullopt;
        if (!records) continue;
        const auto heats = detail::follow(*db, records->local_data, "RaceHeats");
        const auto legs = !heats.empty() && heats.front() ? detail::follow(*db, heats.front(), "Legs") : std::vector<detail::Ref>{};
        if (legs.empty() || !legs.front()) continue;
        std::vector<std::uint64_t> ids;
        for (const auto& gate : detail::follow(*db, legs.front(), "Gates")) ids.push_back(detail::volume_field(*db, gate, "GateVolume"));
        if (ids.empty() || std::find(ids.begin(), ids.end(), 0ull) != ids.end()) continue;
        tmpl = m;
        gate_ids = std::move(ids);
        if (const auto* list = db->field(records->global_data, assets::attrib_hash64("Competitors")); list && list->array) competitors = list->array->items.size();
        break;
    }
    if (!tmpl) { set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": no retail Death Race to run it on"); return false; }
    auto line = detail::smoothed(box.points);
    const auto children = file.children(box);
    const std::string id = challenge_id(map, box.name);
    // the gates: the box's own in name order, else one finish across the end of the line
    std::vector<detail::Box> gates;
    for (const auto* gate : detail::parts(children, "gate")) gates.push_back(gate->box());
    if (gates.empty()) gates.push_back(upright({line.back()[0], line.back()[1] + 2.5f, line.back()[2]}, 5.f, 2.5f, 5.f));
    if (gates.size() > gate_ids.size()) {
        set.log.push_back("CUSTOM_CHALLENGE " + box.name + ": " + std::to_string(gates.size()) + " gates, the retail race it runs on has " + std::to_string(gate_ids.size()) +
                          ": the gates before the finish past that number are left out");
        const auto finish = gates.back();
        gates.resize(gate_ids.size() - 1);
        gates.push_back(finish);
    }
    std::vector<std::size_t> keep; // the template's gate records in use: the first ones, and its finish for the last gate
    for (std::size_t i = 0; i + 1 < gates.size(); ++i) keep.push_back(i);
    keep.push_back(gate_ids.size() - 1);
    const float heading = detail::heading_of(line[0], line[1]);
    std::array<float, 16> start = placement(line.front(), heading);
    if (const auto* marker = detail::part(children, "start")) start = placement(marker->origin, marker->heading());
    auto m = detail::base(*tmpl, id, box, district, start);
    std::vector<missions::Volume> volumes;
    for (std::size_t i = 0; i < keep.size(); ++i)
        for (const auto& volume : m.volumes)
            if (volume.id == gate_ids[keep[i]]) { volumes.push_back(volume); set_box(volumes.back(), gates[i]); break; }
    m.volumes = std::move(volumes);
    // the grid: the player on the start marker, the racers beside him (right, left, further right ...)
    const int racers = std::clamp(static_cast<int>(box.number("s3_racers", 3.f)), 0, static_cast<int>(std::min<std::size_t>(competitors, 5)));
    const float speed = std::clamp(box.number("s3_ai_speed", 7.f), 2.f, 16.f);
    const std::array<float, 3> right{start[0], 0.f, start[2]}, forward{start[8], 0.f, start[10]}, origin{start[12], start[13], start[14]};
    std::vector<std::array<float, 16>> grid{start};
    std::vector<Route> routes;
    // the line the racers ride has to end inside the finish (their finish is its trigger)
    if (!inside(gates.back(), {line.back()[0], gates.back().centre[1], line.back()[2]})) line.push_back({gates.back().centre[0], line.back()[1], gates.back().centre[2]});
    for (int k = 1; k <= racers; ++k) {
        const float side = static_cast<float>((k + 1) / 2) * 2.f * (k % 2 ? 1.f : -1.f);
        const std::array<float, 3> at{origin[0] + right[0] * side, origin[1], origin[2] + right[2] * side};
        auto slot = start;
        slot[12] = at[0]; slot[14] = at[2];
        grid.push_back(slot);
        Route route;
        route.speed = speed * (1.f - 0.05f * static_cast<float>(k - 1)); // each a little slower than the one before: they do not ride in a stack
        route.points.push_back(at);
        for (const auto& p : line) // from his grid place onto the line: its points ahead of him
            if ((p[0] - at[0]) * forward[0] + (p[2] - at[2]) * forward[2] > 3.f || route.points.size() > 1) route.points.push_back(p);
        route.points = detail::lifted(std::move(route.points), 0.1f);
        routes.push_back(std::move(route));
    }
    detail::set_grid(m, grid);
    if (!routes.empty()) set.routes[id] = std::move(routes);
    const float limit = std::clamp(box.number("s3_time_limit", 180.f), 10.f, 3600.f), kill = std::clamp(box.number("s3_kill_time", limit * 0.5f), 1.f, limit);
    const std::string title = m.title;
    set.log.push_back("CUSTOM_CHALLENGE " + id + " \"" + title + "\": Death Race on " + tmpl->id + " (" + std::to_string(gates.size()) + " gates with the finish, " + std::to_string(racers) + " racers at " +
                      std::to_string(static_cast<int>(speed)) + " m/s, time limit " + std::to_string(static_cast<int>(limit)) + " s, kill time " + std::to_string(static_cast<int>(kill)) + " s, " +
                      std::to_string(m.volumes.size()) + " volumes)");
    detail::add(set, std::move(m), challenge::ChallengeAlias{tmpl->id, [id, title, keep, racers, limit, kill](const assets::ChallengeDb& db, const challenge::ChallengeRecords& records) {
        detail::common_overrides(db, records, id, title);
        std::vector<std::size_t> riders;
        for (int k = 0; k < racers; ++k) riders.push_back(static_cast<std::size_t>(k));
        db.override_array_keep(records.global_data, assets::attrib_hash64("Competitors"), riders);
        for (const auto& heat : detail::follow(db, records.local_data, "RaceHeats")) {
            if (!heat) continue;
            db.override_number(heat, assets::attrib_hash64("TimeLimit"), limit);
            db.override_number(heat, assets::attrib_hash64("KilledItTime"), kill);
            db.override_zero(heat, assets::attrib_hash64("NISFlythroughDefinition")); // the retail place's fly-through and outro scenes
            db.override_zero(heat, assets::attrib_hash64("NISOutroDefinition"));
            for (const auto& leg : detail::follow(db, heat, "Legs"))
                if (leg) db.override_array_keep(leg, assets::attrib_hash64("Gates"), keep);
        }
    }});
    return true;
}

// Every challenge box of the map. `district` is what the game calls the map's district (WorldDirectory::district_of); `db`
// is the game's challenge database (the types that read their template's records need it).
inline Set build(const assets::custom_map::File& file, const std::string& map, const std::string& district, const missions::Catalog& retail,
                 const assets::ChallengeDb* db = nullptr) {
    Set set;
    for (const auto& object : file.objects) {
        if (object.role != "challenge") continue;
        const std::string type = object.prop("s3_challenge");
        if (type == "own_the_spot") add_own_the_spot(set, file, object, map, district, retail);
        else if (type == "hall_of_meat") add_hall_of_meat(set, file, object, map, district, retail);
        else if (type == "own_the_lot") add_own_the_lot(set, file, object, map, district, retail);
        else if (type == "one_up") add_one_up(set, file, object, map, district, retail);
        else if (type == "street_contest" || type == "tranny_contest") add_contest(set, file, object, map, district, retail, db, type == "street_contest");
        else if (type == "photo") add_photo(set, file, object, map, district, retail);
        else if (type == "film") add_film(set, file, object, map, district, retail);
        else if (type == "follow_the_leader") add_follow_the_leader(set, file, object, map, district, retail);
        else if (type == "death_race") add_death_race(set, file, object, map, district, retail, db);
        else if (type == "skate") set.log.push_back("CUSTOM_CHALLENGE " + object.name + ": S.K.A.T.E. is a Party Play game (Party Play lists it under the map's name)");
        else if (type == "session_spot") set.log.push_back("CUSTOM_CHALLENGE " + object.name + ": a Session Spot is a Party Play / online game (Party Play lists it with the Spot Battles)");
        else set.log.push_back("CUSTOM_CHALLENGE " + object.name + ": type \"" + type + "\" is not known to this build");
    }
    return set;
}

// ---- locations: a custom map in the Challenge Map's Locations list, as a DLC world is. One entry per map (its title);
// its rows are the map's spawn points, "Start" the default one. `file` is the map as loaded or as last exported; without
// one (a map that was never loaded) there is only "Start". A row's id is "fe:cm_<map>_<spawn>" ("fe:" = a location row to
// the game; the default spawn's is "fe:cm_<map>_"), `district` what the game calls the map's district.
inline missions::MapDistrict map_district(const std::string& map, const std::string& district, const assets::custom_map::File* file) {
    missions::MapDistrict d;
    d.world = district;
    d.title = file && !file->title.empty() ? file->title : detail::words(map);
    d.helper = "Custom map";
    const auto* start = file ? file->default_spawn() : nullptr;
    missions::MapLocation first;
    first.id = "fe:" + challenge_id(map, "");
    first.title = "Start";
    first.description = d.title;
    first.locator = start ? start->name : std::string();
    first.transform = start ? placement(start->origin, start->heading()) : placement({0.f, 0.f, 0.f}, 0.f);
    d.locations.push_back(std::move(first));
    if (file)
        for (const auto& o : file->objects) {
            if (o.role != "spawn" || &o == start) continue;
            missions::MapLocation row;
            row.id = "fe:" + challenge_id(map, o.name);
            row.title = o.prop("s3_title", detail::words(o.name));
            row.description = d.title;
            row.locator = o.name;
            row.transform = placement(o.origin, o.heading());
            d.locations.push_back(std::move(row));
        }
    return d;
}
inline bool custom_location(std::string_view id) { return id.starts_with("fe:cm_"); }

// ---- results: a custom map's own, never the retail save
// Which boxes were owned (tier 1) or killed (tier 2) and the best score of each, in local/custom-maps/<map>.results (one
// "<id><TAB><tier><TAB><best score>" line per box). The retail career and profile never hear of a custom challenge.
class Results {
public:
    struct Entry { int tier = 0; float best = 0.f; };
    Results() = default;
    explicit Results(std::filesystem::path file) : file_(std::move(file)) {
        io::ifstream in(file_);
        for (std::string line; std::getline(in, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
            if (line.empty() || line.front() == '#' || b == std::string::npos) continue;
            Entry e;
            e.tier = std::atoi(line.substr(a + 1, b - a - 1).c_str());
            e.best = std::strtof(line.substr(b + 1).c_str(), nullptr);
            entries_[line.substr(0, a)] = e;
        }
    }
    float best(std::string_view id) const { const auto it = entries_.find(id); return it == entries_.end() ? 0.f : it->second.best; }
    const std::map<std::string, Entry, std::less<>>& entries() const { return entries_; }
    void complete(std::string_view id, bool killed) {
        auto& e = entries_[std::string(id)];
        e.tier = std::max(e.tier, killed ? 2 : 1);
        save();
    }
    void set_best(std::string_view id, float score) {
        auto& e = entries_[std::string(id)];
        if (!(score > e.best)) return;
        e.best = score;
        save();
    }

private:
    void save() const {
        if (file_.empty()) return;
        std::error_code ec;
        io::create_directories(file_.parent_path(), ec);
        io::ofstream out(file_, std::ios::trunc);
        out << "# Custom map results: challenge id, tier (1 owned, 2 killed), best score\n";
        for (const auto& [id, e] : entries_) out << id << '\t' << e.tier << '\t' << e.best << '\n';
    }
    std::filesystem::path file_;
    std::map<std::string, Entry, std::less<>> entries_;
};

} // namespace skate3::viewer::host::custom_challenges
