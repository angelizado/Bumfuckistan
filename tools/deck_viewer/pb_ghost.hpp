// SPDX-License-Identifier: GPL-3.0-only
// ==== PB Leaderboard ==== the PB ghost (HOST, Community Edition; user, 2026-12-11: "a compare against ghost would be sick"). The
// session's best run that has a demo skates beside the player's run, see-through. Its demo's track (the Replay Editor's recorded
// frames, one per history tick: the skater's joint palette, the board's bodies, the hips) is read on a worker and kept packed
// (replay::ActorPose: 20 bytes a joint); each drawn frame poses a reserved extra actor pair (a skater, a board: main.cpp
// pb_ghost_first) at the PB run's tick that is as far into that run as the player is into his own, blended between the two recorded
// frames around it as the Replay Editor blends them (replay::Recorder::sample). The recorded joints go on the ghost's skin by name
// (the demo's "skater_joints"); a joint the demo does not have rides its nearest ancestor that it has (the rule of
// DebugViewer::set_character_joint_poses_named).
#pragma once

#include "skate3/io/long_path.hpp"
#include "skate3/replay/capture.hpp"
#include "skate3/replay/demo_file.hpp"
#include "skate3/replay/track.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace pb_ghost {

using Mat4 = std::array<float, 16>; // column-major, translation in [12..14]

struct Frame {
    std::uint64_t tick = 0;
    bool cut = false;
    skate3::replay::ActorPose pose; // the skater's palette (bind space -> world per joint), in the recorded joint order
    std::array<float, 3> deck_at{}; // the deck body (the snapshot's last: the board online play sends)
    std::array<float, 4> deck_q{0.f, 0.f, 0.f, 1.f};
    std::array<float, 3> hips{};
    bool deck = false;
};

struct Track {
    std::filesystem::path file;
    std::int64_t from = -1, to = -1; // the run's first / end history tick in the demo
    std::string map;                 // the demo's map (a file name: "DownTown.skate")
    std::vector<std::string> joints; // the recorded joint table (empty: the ghost skin's own order)
    std::string profile;             // the skater it was recorded with (the header's Create-A-Skater recipe; empty: none kept)
    std::vector<Frame> frames;       // tick order
    std::string error;               // why it cannot be shown (empty: it can)
    bool usable() const { return error.empty() && frames.size() >= 2; }
};

// The demo's track, packed (a worker's job: reading a demo and unpacking its track takes a moment). `from` / `to` < 0: the clip's.
inline Track load(const std::filesystem::path& file, std::int64_t from, std::int64_t to) {
    Track t;
    t.file = file;
    t.from = from;
    t.to = to;
    try {
        auto f = skate3::replay::demo::read(file);
        t.map = f.header.map;
        t.profile = f.header.profile;
        if (f.track.empty()) { t.error = "the demo has no recorded frames"; return t; }
        if (const auto* listed = f.header.setting("skater_joints")) {
            std::istringstream in(*listed);
            for (std::string one; std::getline(in, one, ',');) if (!one.empty()) t.joints.push_back(one);
        }
        if (t.from < 0 && f.header.clip) t.from = static_cast<std::int64_t>(f.header.clip->first);
        if (t.to < 0 && f.header.clip) t.to = static_cast<std::int64_t>(f.header.clip->second);
        auto samples = skate3::replay::decode_track(f.track);
        t.frames.reserve(samples.size());
        for (auto& s : samples) {
            if (s.joints.empty()) continue;
            if (!t.frames.empty() && s.tick <= t.frames.back().tick) continue; // (tick order, for the search below)
            Frame fr;
            fr.tick = s.tick;
            fr.cut = s.cut;
            fr.pose = skate3::replay::math::pack_actor(0, s.joints);
            fr.hips = {s.hips.x, s.hips.y, s.hips.z};
            if (!s.snapshot.bodies.empty()) {
                const auto& b = s.snapshot.bodies.back();
                fr.deck_at = {b.position[0], b.position[1], b.position[2]};
                fr.deck_q = {b.rotation[0], b.rotation[1], b.rotation[2], b.rotation[3]};
                fr.deck = true;
            }
            t.frames.push_back(std::move(fr));
        }
        if (t.frames.size() < 2) t.error = "the demo's track has too few frames";
    } catch (const std::exception& e) {
        t.error = e.what();
    }
    return t;
}

// Per joint of the ghost's skin: the recorded joint that poses it (by name, any case; a joint the recording lacks: its nearest
// ancestor's), -1 when none does. No recorded table: the skin's own order.
inline std::vector<int> joint_map(const std::vector<std::string>& recorded, const std::vector<std::string>& ghost, const std::vector<std::int32_t>& parents) {
    std::vector<int> out(ghost.size(), -1);
    if (recorded.empty()) {
        for (std::size_t j = 0; j < ghost.size(); ++j) out[j] = static_cast<int>(j);
        return out;
    }
    const auto lower = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    std::unordered_map<std::string, int> at;
    for (std::size_t i = 0; i < recorded.size(); ++i) at.emplace(lower(recorded[i]), static_cast<int>(i));
    std::vector<int> direct(ghost.size(), -1);
    for (std::size_t j = 0; j < ghost.size(); ++j)
        if (const auto it = at.find(lower(ghost[j])); it != at.end()) direct[j] = it->second;
    for (std::size_t j = 0; j < ghost.size(); ++j) {
        if (direct[j] >= 0) { out[j] = direct[j]; continue; }
        if (parents.size() != ghost.size()) continue;
        std::int32_t p = parents[j];
        for (std::size_t hop = 0; p >= 0 && static_cast<std::size_t>(p) < ghost.size() && hop < ghost.size() && direct[static_cast<std::size_t>(p)] < 0; ++hop)
            p = parents[static_cast<std::size_t>(p)];
        if (p >= 0 && static_cast<std::size_t>(p) < ghost.size()) out[j] = direct[static_cast<std::size_t>(p)];
    }
    return out;
}

// The ghost's own bundle of a model file: the same file by another spelling ("<folder>/./<name>"). DebugViewer reads each distinct
// path once and the instances of one bundle share one look (its colours and opacity): the ghost's copy of the player's character and
// of the stock board must not make the online puppets or a waiting Party Play player (the same files) see-through too.
inline std::filesystem::path own_bundle(const std::filesystem::path& model) {
    return (model.has_parent_path() ? model.parent_path() : std::filesystem::path(".")) / "." / model.filename();
}

// A rotation (x y z w) and a position as a matrix (online_play::rigid's: the board online play draws from the same deck body).
inline Mat4 rigid(const std::array<float, 4>& q, const std::array<float, 3>& t) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {1.f - 2.f * (y * y + z * z), 2.f * (x * y + z * w), 2.f * (x * z - y * w), 0.f,
            2.f * (x * y - z * w), 1.f - 2.f * (x * x + z * z), 2.f * (y * z + x * w), 0.f,
            2.f * (x * z + y * w), 2.f * (y * z - x * w), 1.f - 2.f * (x * x + y * y), 0.f,
            t[0], t[1], t[2], 1.f};
}

struct Pose {
    std::vector<Mat4> palette;   // the ghost skin's (joint_map's order)
    Mat4 board{};                // the deck in the world (board_wheel_spin::palette's `board`)
    std::array<float, 3> hips{};
};

// The ghost at history tick `tick` (a real number: blended between the recorded frames around it). False before the track's first
// frame or after its last, and when the recorded pose cannot pose the skin.
inline bool pose_at(const Track& t, double tick, const std::vector<int>& map, Pose& out) {
    using namespace skate3::replay::math;
    if (t.frames.size() < 2 || map.empty()) return false;
    if (tick < static_cast<double>(t.frames.front().tick) || tick > static_cast<double>(t.frames.back().tick)) return false;
    const auto it = std::upper_bound(t.frames.begin(), t.frames.end(), tick, [](double v, const Frame& f) { return v < static_cast<double>(f.tick); });
    const Frame& b = it == t.frames.end() ? t.frames.back() : *it;
    const Frame& a = it == t.frames.begin() || it == t.frames.end() ? b : *(it - 1);
    float f = 1.f;
    if (&a != &b && !b.cut && b.tick > a.tick) f = static_cast<float>((tick - static_cast<double>(a.tick)) / static_cast<double>(b.tick - a.tick));
    f = std::clamp(f, 0.f, 1.f);
    const auto recorded = &a == &b || f >= 1.f || a.pose.count() != b.pose.count() ? skate3::replay::math::unpack_actor(b.pose) : blend_actor(a.pose, b.pose, f);
    if (recorded.empty()) return false;
    out.palette.resize(map.size());
    for (std::size_t j = 0; j < map.size(); ++j) {
        const int r = map[j];
        out.palette[j] = r >= 0 && static_cast<std::size_t>(r) < recorded.size() ? recorded[static_cast<std::size_t>(r)] : recorded.front();
    }
    std::array<float, 3> at = b.deck_at;
    std::array<float, 4> q = b.deck_q;
    if (&a != &b && f < 1.f && a.deck && b.deck) {
        for (std::size_t k = 0; k < 3; ++k) at[k] = a.deck_at[k] + (b.deck_at[k] - a.deck_at[k]) * f;
        q = blend(a.deck_q, b.deck_q, f);
    }
    out.board = rigid(q, at);
    for (std::size_t k = 0; k < 3; ++k) out.hips[k] = &a != &b && f < 1.f ? a.hips[k] + (b.hips[k] - a.hips[k]) * f : b.hips[k];
    return b.deck;
}

} // namespace pb_ghost
