#pragma once
// ==== online ==== HOST: online play as a client of the Skate 2 Rust port's dedicated servers (research/ONLINE.md; the wire
// layer is online/, a C++ port of that project's skate2-net client). Not TU3's own online (EA's servers are gone and its
// lockstep needs every console to simulate every skater): each game simulates only its own skater and sends it as replay
// frames; the others show it as a puppet.
//
// What this does: signs in under the player's nickname, joins (or makes) the public online free skate of the district the
// player is in, sends the local skater every tick and shows the other players of the game on the puppet slots the viewer
// reserved (the default skater), each under its name. With a challenge chosen (Settings::challenge) it joins or makes
// that challenge's game instead and plays its rounds: the server's round flow is here, the round itself (the challenge
// script on every player's facts) in online_challenge.hpp, and main.cpp carries the facts between the two. Freeskate
// activities are not played: a proposed activity is accepted and left as it loads, so the others can still play it.
//
// The session is one per process (Session::instance()): run_viewer is entered again for every map load and the connection
// has to outlive it. Off unless config.ini says `online = on` (or --online); never in a --hidden run without --online.
#include "skate3/online/audio_record.hpp"
#include "skate3/online/skate2_scorables.hpp"
#include "skate3/online/client.hpp"
#include "skate3/online/release.hpp"
#include "skate3/io/long_path.hpp"
#include "skate1_free_skate.hpp" // ==== Skate 1 free skates ==== location_available
#include "custom_free_skate.hpp" // ==== custom map free skates ==== each_location's custom maps
#include "skate3/assets/skate2_world.hpp" // ==== skate 2 world ==== location_available
#include "skate3/assets/skate_it_world.hpp" // ==== skate it world ==== world_of
#include "online_hud_record.hpp"
#include "online_items.hpp" // ==== online ==== custom items between players
#include "skate3/render/camera.hpp"
#include "presentation_helpers.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace online_play {

namespace net = skate3::online;
using Mat4 = skate3::render::Mat4;

inline constexpr std::size_t max_remotes = net::MAX_PLAYERS - 1; // the other players of a full game

struct Settings {
    // Every game can go online (user, 2026-11-27: "make it so the online checkbox is gone now just make every client work on
    // online"): main.cpp turns it on for every interactive game; config.ini's old `online` key is ignored. A --hidden run is
    // offline unless --online.
    bool enabled = false;
    std::string name;      // 1 to 16 letters, digits, spaces, - _ '
    std::string server;    // "host:port"; empty = the build's default server
    // The game starts OFFLINE and SIGNED OUT: the player signs in by picking something online (Session::sign_in) and goes
    // online from the pause menu's Online Challenge Map (TU3's flow).
    // Test aids, what the game does by itself once signed in: `challenge` = play this challenge (its collection's name,
    // e.g. 1up_univ_02), `auto_join` = join (or make) the district's public online free skate.
    std::string challenge;
    bool auto_join = false;
    // Test aid (--online-start): the game's host starts the challenge this many seconds after enough skaters are in, and
    // again after every round. 0 (the default) = never: the host starts it with Start Challenge, as in TU3 and the Skate 2
    // Rust port (GoToStartChallenge's GameRequest(1); neither game starts a round by itself). The user, 2026-11-17: "weirdly
    // challeneges are starting and it keeps flashing challenge starts in 15 seconds".
    double start_seconds = 0.0;
    bool start_alone = false; // test aid: start with one player where the challenge's type allows it
    bool operator==(const Settings&) const = default;
};

// A challenge this game can play online (online_challenge.hpp runs it), listed from the retail challenge bank.
struct ChallengeInfo {
    std::string name;           // its `challenges` collection
    std::uint64_t key = 0;      // what the server knows it by (challenge_wire_key)
    std::uint8_t net_type = 0;  // Sk8::Net::ChallengeType
    std::string map;            // the map it is on (lower-case stem)
    std::string title_id;       // its Title (a localisation id)
    // A game shared with the Skate 2 port's players over SKATE 2's own script (missions/skate2_challenge.hpp: S.K.A.T.E.,
    // Spot Battle, Hall of Meat): the retail key, and the round host runs the grafted Skate 2 graph instead of TU3's.
    bool skate2 = false;
    int game_type = 0;          // Skate 3 eChallengeTypes (4, 53, 31) of a skate2 game
    // ==== skate 2 world ==== one of Skate 2's OWN online challenges at a San Vanelona spot (map "sanvanelona", the retail key, the
    // Skate 2 game_type): skate2_online_places.hpp; its round runs Skate 2's own graph and records (research/SKATE2_WORLD.md).
    bool skate2_own = false;
    int rounds = 0; // ==== online 0.3.6 ==== a 1-Up's round starts (StartLocationRotation): the host's Round Lock picks one
    // ==== custom maps ==== a custom map's challenge box (custom_party_play.hpp; research/CUSTOM_MAPS.md "Party Play and online"):
    // `name` the box's id (cm_<map>_<object>), `map` the map's lower-case .blend stem, `game_type` its Skate 3 type (4, 53, 33,
    // 32), `title_id` its title as "#" text. Its key is this port's own ("skate3-native/" + id): only Community Edition players
    // with the same map (file and box names) are offered its games. The round host runs the retail game of its type with the
    // box in place (online_challenge.hpp load_custom).
    bool custom = false;
    std::string map_title;     // a custom map's title (the scene's s3_title, else its file name): the Custom Maps tab's header
    bool session_spot = false; // a Spot Battle (retail or a custom box) that is a Session Spot (CumulativeScoring): its own heading in the list
    // ==== Skate 1 Spot Battles ==== one of Skate 1's own Spot Battles in San Van (skate1_party_play.hpp; `name` "skate1_<id>", map
    // Skate 1's world stem in lower case, key this port's own): the round host runs the retail Spot Battle graph with the battle's own
    // data and volumes (online_challenge.hpp load_skate1), as Party Play does.
    bool skate1 = false;
    // ==== custom challenges ==== a challenge pack's game (challenge_packs.hpp, "cc_<id>"; user 2026-12-10: "the smokey challenges, make
    // em work online"): `map` its world's map stem (lower case), `game_type` its Skate 3 type, `title_id` its title as "#" text, `group`
    // its pack group's header ("Smokey's Challenges: Skate 2 Custom Spots"), `game` the Game filter's game of its world (1 Skate 1, 2
    // Skate 2, 3 Skate 3, 7 Skate It). Its key is this port's own and holds the pack (id, version) and the challenge's data: only Community Edition
    // players with the same pack meet. The round host runs it as a custom map's box (online_challenge.hpp load_custom).
    bool pack = false;
    std::string group;
    int game = 3;
};

// The challenge types the port runs (TU3's own graphs, as Party Play runs them) and their type on the wire; nullopt for
// any other. eChallengeTypes: 32 1-Up, 4 S.K.A.T.E., 53 Spot Battle, 33 Hall of Meat (battle), 19 Death Race (race_shared: its
// online branch, research/ONLINE_HOM_DEATHRACE.md; this port's own key, as the Rust port races on Skate 2's graph).
inline std::optional<std::uint8_t> challenge_net_type(int game_type) {
    switch (game_type) {
    case 32: return net::challenge::ONE_UP;
    case 4: return net::challenge::SKATE;
    case 53: return net::challenge::OWN_THE_SPOT;
    case 33: return net::challenge::HALL_OF_MEAT;
    case 19: return net::challenge::DEATH_RACE;
    default: return std::nullopt;
    }
}

// The key a challenge's games are made under. Two games share a round only when they run the same script the same
// way, tick for tick. A Skate 2 Rust port game on a Skate 3 map runs Skate 3's own graph for 1-Up, and the round host
// here follows that port's rules for it (online_challenge.hpp; run against the real game 2026-11-15: every state change
// on the same tick, research/ONLINE.md "Against a Rust-port game"), so 1-Up games keep the retail key (the collection's
// StringHash64) and both ports' players meet in them. Its S.K.A.T.E., Spot Battle and Hall of Meat run Skate 2's
// scripts over the Skate 3 spot, which this port does not have: those games are made under a key of this port's own.
// The server only offers a player the games whose key its build lists (its Content message), so this port's players
// find each other there and the Rust port's players are never offered a game they would run differently.
// `shared_one_up` false (--online-1up-own) keeps 1-Up to this port's players too.
inline std::uint64_t challenge_wire_key(std::string_view name, std::uint8_t net_type, std::uint64_t (*hash)(std::string_view), bool shared_one_up = true) {
    if (shared_one_up && net_type == net::challenge::ONE_UP) return hash(name);
    return hash("skate3-native/" + std::string(name));
}

inline std::size_t challenge_min_players(std::uint8_t net_type) { // the server's min_participants
    return net_type == net::challenge::OWN_THE_SPOT || net_type == net::challenge::HALL_OF_MEAT || net_type == net::challenge::DEATH_RACE ? 1 : 2;
}

// ---- maths (HOST presentation maths, column-major matrices like the viewer's) ----

struct Quat {
    float x = 0.f, y = 0.f, z = 0.f, w = 1.f;
};

inline Mat4 identity() {
    Mat4 m{};
    m[0] = m[5] = m[10] = m[15] = 1.f;
    return m;
}

// The engine's quaternion to matrix (anim::sqt_to_matrix 828D3800 without scale): column c = the image of axis c.
inline Mat4 rigid(const Quat& q, float tx, float ty, float tz) {
    const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, wz = q.w * q.z, xz = q.x * q.z, wy = q.w * q.y, yz = q.y * q.z, wx = q.w * q.x;
    Mat4 m{};
    m[0] = 1.f - 2.f * (yy + zz);
    m[1] = 2.f * (xy + wz);
    m[2] = 2.f * (xz - wy);
    m[4] = 2.f * (xy - wz);
    m[5] = 1.f - 2.f * (xx + zz);
    m[6] = 2.f * (yz + wx);
    m[8] = 2.f * (xz + wy);
    m[9] = 2.f * (yz - wx);
    m[10] = 1.f - 2.f * (xx + yy);
    m[12] = tx;
    m[13] = ty;
    m[14] = tz;
    m[15] = 1.f;
    return m;
}

inline Quat normalized(Quat q) {
    const float length = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (!(length > 1e-12f) || !std::isfinite(length)) return {};
    return {q.x / length, q.y / length, q.z / length, q.w / length};
}

// The rotation of an affine matrix as a unit quaternion (columns normalised first, Shepperd's method).
inline Quat quat_of(const Mat4& m) {
    float r[3][3]; // r[row][column]
    for (int c = 0; c < 3; ++c) {
        const float length = std::sqrt(m[c * 4] * m[c * 4] + m[c * 4 + 1] * m[c * 4 + 1] + m[c * 4 + 2] * m[c * 4 + 2]);
        for (int k = 0; k < 3; ++k) r[k][c] = length > 1e-12f ? m[c * 4 + k] / length : (k == c ? 1.f : 0.f);
    }
    Quat q;
    const float trace = r[0][0] + r[1][1] + r[2][2];
    if (trace > 0.f) {
        const float s = std::sqrt(trace + 1.f) * 2.f;
        q = {(r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s, .25f * s};
    } else if (r[0][0] > r[1][1] && r[0][0] > r[2][2]) {
        const float s = std::sqrt(1.f + r[0][0] - r[1][1] - r[2][2]) * 2.f;
        q = {.25f * s, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s, (r[2][1] - r[1][2]) / s};
    } else if (r[1][1] > r[2][2]) {
        const float s = std::sqrt(1.f + r[1][1] - r[0][0] - r[2][2]) * 2.f;
        q = {(r[0][1] + r[1][0]) / s, .25f * s, (r[1][2] + r[2][1]) / s, (r[0][2] - r[2][0]) / s};
    } else {
        const float s = std::sqrt(1.f + r[2][2] - r[0][0] - r[1][1]) * 2.f;
        q = {(r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, .25f * s, (r[1][0] - r[0][1]) / s};
    }
    return normalized(q);
}

// The inverse of an affine matrix (general 3x3 plus translation); the identity for a singular one.
inline Mat4 inverse_affine(const Mat4& m) {
    const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], k = m[10];
    const float A = e * k - f * h, B = -(d * k - f * g), C = d * h - e * g, det = a * A + b * B + c * C;
    if (!(std::fabs(det) > 1e-12f)) return identity();
    const float r = 1.f / det;
    Mat4 o{};
    o[0] = A * r;
    o[4] = -(b * k - c * h) * r;
    o[8] = (b * f - c * e) * r;
    o[1] = B * r;
    o[5] = (a * k - c * g) * r;
    o[9] = -(a * f - c * d) * r;
    o[2] = C * r;
    o[6] = -(a * h - b * g) * r;
    o[10] = (a * e - b * d) * r;
    for (int i = 0; i < 3; ++i) o[12 + i] = -(o[i] * m[12] + o[4 + i] * m[13] + o[8 + i] * m[14]);
    o[15] = 1.f;
    return o;
}

inline Mat4 mul(const Mat4& a, const Mat4& b) { return skate3::render::multiply(a, b); }

// A matrix's rotation and translation without its scale.
inline Mat4 unscaled(const Mat4& m) { return rigid(quat_of(m), m[12], m[13], m[14]); }

inline Quat slerp(const Quat& a, Quat b, float t) {
    float cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (cosine < 0.f) {
        b = {-b.x, -b.y, -b.z, -b.w};
        cosine = -cosine;
    }
    float wa = 1.f - t, wb = t;
    if (cosine < 0.9995f) {
        const float angle = std::acos(std::clamp(cosine, -1.f, 1.f)), sine = std::sin(angle);
        wa = std::sin((1.f - t) * angle) / sine;
        wb = std::sin(t * angle) / sine;
    }
    return normalized({a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb});
}

inline float bits_float(std::uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

inline std::uint32_t float_bits(float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

inline std::string upper(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

// ---- the rig ----
// A pose on the wire is one local (parent-relative) scale / rotation / translation per bone of the Skate 2 skater's
// presentation hierarchy (RIG_TPOSE of its SkaterPresentationDB: 148 bones, the board among them), in that order; the hips
// and the board (SKATEBOARD_ROOT) are in the space of the frame's root instead (header words 32..38).
//
// That hierarchy is Skate 3's own presentation skeleton (data/anim/SkaterPresentationDB.abin, 131 bones, read from the
// retail file) without its four helper bones (the shoulder and up-leg HLP bones, which Skate 2 lacks) and with 21 more at
// its end (HEADEND and twenty hair bones, which Skate 3 lacks); the 127 bones both have are in the same order, with the
// same parents and bit-identical bind poses (compared 2026-11-15, research/ONLINE.md). So the wire's order is derived
// here from the retail Skate 3 skeleton, and only the 21 bones it lacks are written out (their Skate 2 rest pose, which
// is what this game sends for them).
inline constexpr std::size_t wire_bones = 148;
inline constexpr std::size_t wire_shared = 127; // wire indices 0..126: the bones both rigs have

struct WireExtra {
    std::string_view name;
    int parent; // wire index
    std::array<float, 4> rotation;
    std::array<float, 3> translation;
};

// Wire bones 127..147 (Skate 2's RIG_TPOSE locals).
inline constexpr std::array<WireExtra, wire_bones - wire_shared> wire_extras{{
    {"HEADEND", 8, {0.f, 0.f, 0.f, 1.f}, {0.162840247f, 0.f, 0.f}},
    {"LEFTSIDEHAIR1", 127, {-0.0967541933f, -0.699956894f, -0.7055282f, 0.0541199595f}, {-0.0833969116f, -0.058715716f, 0.0821873546f}},
    {"LEFTSIDEHAIR2", 128, {0.f, 0.f, -0.0679042488f, 0.99769181f}, {0.0742390156f, 0.f, 0.f}},
    {"LEFTSIDEHAIR3", 129, {0.f, 0.f, -0.021494871f, 0.999768972f}, {0.0618915558f, 0.f, 0.f}},
    {"LEFTSIDEHAIR4", 130, {0.f, 0.f, 0.f, 1.f}, {0.0590298176f, 0.f, 0.f}},
    {"RIGHTSIDEHAIR1", 127, {0.700412095f, -0.0962694585f, 0.0511110723f, 0.705367088f}, {-0.0833930969f, -0.058716014f, -0.0821872428f}},
    {"RIGHTSIDEHAIR2", 132, {0.f, 0.f, -0.0679042488f, 0.99769181f}, {-0.0742412806f, 0.f, 0.f}},
    {"RIGHTSIDEHAIR3", 133, {0.f, 0.f, -0.021494871f, 0.999768972f}, {-0.0618966818f, 0.f, 0.f}},
    {"RIGHTSIDEHAIR4", 134, {0.f, 0.f, 0.f, 1.f}, {-0.0590280294f, 0.f, 0.f}},
    {"LEFTFRONTHAIR1", 127, {-0.0740332529f, -0.899627805f, -0.422328413f, 0.0826291814f}, {-0.0769853592f, 0.0618549213f, 0.0763930678f}},
    {"LEFTFRONTHAIR2", 136, {0.f, 0.f, -0.0679042488f, 0.99769181f}, {0.0742390156f, 0.f, 0.f}},
    {"LEFTFRONTHAIR3", 137, {0.f, 0.f, -0.021494871f, 0.999768972f}, {0.0618915558f, 0.f, 0.f}},
    {"LEFTFRONTHAIR4", 138, {0.f, 0.f, 0.f, 1.f}, {0.0590296984f, 0.f, 0.f}},
    {"RIGHTFRONTHAIR1", 127, {0.899504125f, -0.073328115f, 0.0819838718f, 0.422840297f}, {-0.076982975f, 0.0618547872f, -0.0763930529f}},
    {"RIGHTFRONTHAIR2", 140, {0.f, 0.f, -0.0679042488f, 0.99769181f}, {-0.074241519f, 0.f, 0.f}},
    {"RIGHTFRONTHAIR3", 141, {0.f, 0.f, -0.021494871f, 0.999768972f}, {-0.0618942976f, 0.f, 0.f}},
    {"RIGHTFRONTHAIR4", 142, {0.f, 0.f, 0.f, 1.f}, {-0.0590276718f, 0.f, 0.f}},
    {"BACKHAIR1", 127, {0.00884074811f, -0.0261400789f, -0.998153031f, 0.0541199595f}, {-0.0866507292f, -0.109846607f, -0.000219754511f}},
    {"BACKHAIR2", 144, {0.0146104982f, -0.0136242779f, -0.00144421146f, 0.999799371f}, {0.0726732016f, 0.f, 0.f}},
    {"BACKHAIR3", 145, {-0.00875496585f, -0.000403380138f, -0.000714817259f, 0.999961317f}, {0.061742425f, 0.f, 0.f}},
    {"BACKHAIR4", 146, {0.f, 0.f, 0.f, 1.f}, {0.0590114594f, 0.f, 0.f}},
}};

// A bone's local matrix: anim::sqt_to_matrix (828D3800) as the host's column-major matrix.
inline Mat4 local_matrix(const skate3::anim::Sqt& sqt) {
    Mat4 m = rigid(normalized({sqt.rotation[0], sqt.rotation[1], sqt.rotation[2], sqt.rotation[3]}), sqt.translation[0], sqt.translation[1], sqt.translation[2]);
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) m[static_cast<std::size_t>(c * 4 + r)] *= sqt.scale[static_cast<std::size_t>(c)];
    return m;
}

// Skate 3's presentation skeleton and where each of its bones is on the wire.
struct Rig {
    std::vector<std::string> names; // upper case
    std::vector<std::int32_t> parents;
    std::vector<skate3::anim::Sqt> bind; // RIG_TPOSE locals
    std::vector<int> wire;               // per bone: its wire index, or -1 (a helper bone)
    std::array<int, wire_shared> bone{}; // per shared wire index: its bone
    int hips = -1, board = -1;
    // TU3's twist / helper joints (82474A80): a remote pose's are made here, as its own game makes them.
    std::optional<std::array<std::size_t, skate3::viewer::helpers::SlotCount>> slots;
    skate3::viewer::helpers::TwistRatios ratios{};
    std::string problem; // why the skeleton is not the one the wire's order comes from

    bool usable() const { return problem.empty() && !names.empty(); }
    int find(std::string_view upper_name) const {
        for (std::size_t b = 0; b < names.size(); ++b)
            if (names[b] == upper_name) return static_cast<int>(b);
        return -1;
    }

    static Rig make(const std::vector<std::string>& bone_names, const std::vector<std::int32_t>& bone_parents, std::span<const skate3::anim::Sqt> bind_pose) {
        Rig rig;
        if (bone_names.size() != bone_parents.size() || bone_names.size() != bind_pose.size() || bone_names.empty()) {
            rig.problem = "the presentation skeleton is incomplete";
            return rig;
        }
        rig.parents = bone_parents;
        rig.bind.assign(bind_pose.begin(), bind_pose.end());
        rig.bone.fill(-1);
        std::size_t next = 0;
        for (std::size_t b = 0; b < bone_names.size(); ++b) {
            rig.names.push_back(upper(bone_names[b]));
            const std::string& name = rig.names.back();
            const bool helper = name == "LEFTSHOULDERHLP" || name == "RIGHTSHOULDERHLP" || name == "LEFTUPLEGHLP" || name == "RIGHTUPLEGHLP";
            rig.wire.push_back(helper ? -1 : static_cast<int>(next));
            if (!helper) {
                if (next < wire_shared) rig.bone[next] = static_cast<int>(b);
                ++next;
            }
            if (bone_parents[b] >= static_cast<std::int32_t>(b)) rig.problem = "a bone comes before its parent";
        }
        rig.hips = rig.find("HIPS");
        rig.board = rig.find("SKATEBOARD_ROOT");
        const auto at = [&](std::string_view name) {
            const int b = rig.find(name);
            return b < 0 ? -1 : rig.wire[static_cast<std::size_t>(b)];
        };
        // The Skate 2 hierarchy's own indices (its RIG_TPOSE): the order derived here has to land on them.
        if (rig.problem.empty() && (next != wire_shared || at("TRAJECTORY") != 0 || at("HIPS") != 1 || at("HEAD") != 8 || at("SKATEBOARD_ROOT") != 25 || at("RIGHTARMTWIST") != 70 || at("LEFTUPLEGTWIST") != 77))
            rig.problem = "the presentation skeleton is not the one the wire's bone order comes from (" + std::to_string(next) + " shared bones)";
        std::array<std::size_t, skate3::viewer::helpers::SlotCount> slots{};
        bool complete = true;
        for (std::size_t k = 0; k < slots.size(); ++k) {
            const int b = rig.find(skate3::viewer::helpers::kSlotNames[k]);
            if (b < 0) complete = false;
            else slots[k] = static_cast<std::size_t>(b);
        }
        if (complete) rig.slots = slots;
        // Skate 2's own bones (the head's end and the hair chains, wire 127..147), after the presentation skeleton's: a
        // Skate 2 player sends them posed and its skater's hair is skinned to them, so a puppet with such joints follows
        // the wire. This game's skins have no joint on them (HEADEND aside) and send their rest pose (to_wire).
        if (rig.problem.empty())
            for (std::size_t k = 0; k < wire_extras.size(); ++k) {
                const WireExtra& extra = wire_extras[k];
                const int parent = extra.parent < static_cast<int>(wire_shared) ? rig.bone[static_cast<std::size_t>(extra.parent)]
                                                                                 : static_cast<int>(bone_names.size()) + (extra.parent - static_cast<int>(wire_shared));
                skate3::anim::Sqt sqt{};
                sqt.scale = {1.f, 1.f, 1.f, 1.f};
                sqt.rotation = {extra.rotation[0], extra.rotation[1], extra.rotation[2], extra.rotation[3]};
                sqt.translation = {extra.translation[0], extra.translation[1], extra.translation[2], 1.f};
                rig.names.emplace_back(extra.name);
                rig.parents.push_back(parent);
                rig.bind.push_back(sqt);
                rig.wire.push_back(static_cast<int>(wire_shared + k));
            }
        return rig;
    }
};

// A skin (the player's character bundle, or a puppet's) against the rig: which bone each joint is, by name.
struct SkinBinding {
    std::vector<int> joint_bone;     // per skin joint: its bone, or -1
    std::vector<int> bone_joint;     // per bone: its skin joint, or -1
    std::vector<int> rigid_ancestor; // per joint without a bone: the nearest ancestor joint with one
    std::vector<Mat4> inverse_bind;  // the skin's
    std::vector<Mat4> bind_world;    // their inverses: each joint in the skin's bind pose
    std::size_t matched = 0;

    bool fits(std::size_t joints) const { return !joint_bone.empty() && joint_bone.size() == joints; }

    static SkinBinding make(const Rig& rig, const std::vector<std::string>& names, const std::vector<std::int32_t>& parents, const std::vector<Mat4>& inverse_bind) {
        SkinBinding b;
        const std::size_t joints = names.size();
        if (inverse_bind.size() != joints || joints == 0) return b;
        b.joint_bone.assign(joints, -1);
        b.bone_joint.assign(rig.names.size(), -1);
        b.rigid_ancestor.assign(joints, -1);
        b.inverse_bind = inverse_bind;
        b.bind_world.reserve(joints);
        for (const Mat4& m : inverse_bind) b.bind_world.push_back(inverse_affine(m));
        for (std::size_t j = 0; j < joints; ++j) {
            const int bone = rig.find(upper(names[j]));
            if (bone < 0 || b.bone_joint[static_cast<std::size_t>(bone)] >= 0) continue;
            b.joint_bone[j] = bone;
            b.bone_joint[static_cast<std::size_t>(bone)] = static_cast<int>(j);
            ++b.matched;
        }
        if (parents.size() == joints)
            for (std::size_t j = 0; j < joints; ++j) {
                if (b.joint_bone[j] >= 0) continue;
                std::int32_t p = parents[j];
                for (std::size_t hop = 0; p >= 0 && hop < joints && b.joint_bone[static_cast<std::size_t>(p)] < 0; ++hop) p = parents[static_cast<std::size_t>(p)];
                if (p >= 0 && b.joint_bone[static_cast<std::size_t>(p)] >= 0) b.rigid_ancestor[j] = p;
            }
        return b;
    }
};

// The local skater's pose for the wire: `palette` is the skin's bind-space to world matrix per joint, `root` the frame's
// root (rigid), `board` the deck in the world. A bone the skin has no joint for stays at its bind under its parent.
inline std::vector<net::Bone> to_wire(const Rig& rig, const SkinBinding& skin, const std::vector<Mat4>& palette, const Mat4& root, const Mat4& board) {
    const std::size_t count = rig.names.size();
    std::vector<Mat4> world(count);
    std::vector<net::Bone> pose(wire_bones, net::Bone{1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f});
    const Mat4 root_inverse = inverse_affine(root);
    for (std::size_t b = 0; b < count; ++b) {
        const std::int32_t parent_bone = rig.parents[b];
        const Mat4& parent = parent_bone >= 0 ? world[static_cast<std::size_t>(parent_bone)] : root;
        const int joint = skin.bone_joint[b];
        const bool posed = joint >= 0 && static_cast<std::size_t>(joint) < palette.size();
        const bool rooted = static_cast<int>(b) == rig.hips || static_cast<int>(b) == rig.board;
        const auto& bind = rig.bind[b];
        if (static_cast<int>(b) == rig.board) world[b] = unscaled(board);
        else if (posed) world[b] = unscaled(mul(palette[static_cast<std::size_t>(joint)], skin.bind_world[static_cast<std::size_t>(joint)]));
        else world[b] = mul(parent, rigid(normalized({bind.rotation[0], bind.rotation[1], bind.rotation[2], bind.rotation[3]}), bind.translation[0], bind.translation[1], bind.translation[2]));
        const int wire = rig.wire[b];
        if (wire < 0) continue;
        net::Bone& out = pose[static_cast<std::size_t>(wire)];
        out = {1.f, 1.f, 1.f, 1.f, bind.rotation[0], bind.rotation[1], bind.rotation[2], bind.rotation[3], bind.translation[0], bind.translation[1], bind.translation[2], 1.f};
        if (!rooted && !posed) continue;
        const Mat4 local = mul(rooted ? root_inverse : inverse_affine(parent), world[b]);
        const Quat q = quat_of(local);
        out[4] = q.x;
        out[5] = q.y;
        out[6] = q.z;
        out[7] = q.w;
        out[8] = local[12];
        out[9] = local[13];
        out[10] = local[14];
    }
    for (std::size_t k = 0; k < wire_extras.size(); ++k) {
        const WireExtra& extra = wire_extras[k];
        pose[wire_shared + k] = {1.f, 1.f, 1.f, 1.f, extra.rotation[0], extra.rotation[1], extra.rotation[2], extra.rotation[3], extra.translation[0], extra.translation[1], extra.translation[2], 1.f};
    }
    return pose;
}

// ==== Bhop online ==== (user, 2026-12-11: "make the bhop mod work online just render the player like tposing while bhopping") A
// T-pose for the wire, in the root's space: every bone at its RIG_TPOSE bind under its parent (that rest pose stands with the arms
// down and out, on the board), then each upper arm and forearm turned straight out to the side, level (the bind's own direction with
// its height taken out), the hands and everything under them following at bind. The hips and board are in the root's space as
// to_wire sends them, the board at scale 0 (hidden); the caller sends it with the plugin player's root.
inline std::vector<net::Bone> tpose_wire(const Rig& rig) {
    const std::size_t count = rig.names.size();
    std::vector<Mat4> world(count);
    const auto local_of = [&](std::size_t b) {
        const auto& bind = rig.bind[b];
        return rigid(normalized({bind.rotation[0], bind.rotation[1], bind.rotation[2], bind.rotation[3]}), bind.translation[0], bind.translation[1], bind.translation[2]);
    };
    const auto parent_world = [&](std::size_t b) { const std::int32_t parent = rig.parents[b]; return parent >= 0 ? world[static_cast<std::size_t>(parent)] : identity(); };
    std::vector<Mat4> local(count);
    for (std::size_t b = 0; b < count; ++b) { local[b] = local_of(b); world[b] = mul(parent_world(b), local[b]); }
    const auto find = [&](std::string_view name) { for (std::size_t b = 0; b < count; ++b) if (rig.names[b] == name) return static_cast<int>(b); return -1; };
    const auto straighten = [&](int bone, int toward) { // turn `bone` so the way to `toward` is level, about its own joint
        if (bone < 0 || toward < 0) return;
        const auto& from = world[static_cast<std::size_t>(bone)];
        const auto& to = world[static_cast<std::size_t>(toward)];
        float d[3] = {to[12] - from[12], to[13] - from[13], to[14] - from[14]};
        const float dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), hl = std::hypot(d[0], d[2]);
        if (dl < 1e-5f || hl < 1e-5f) return;
        for (float& v : d) v /= dl;
        const float t[3] = {d[0] * dl / hl, 0.f, d[2] * dl / hl}; // (d is a unit vector now: its level part, made unit)
        const float c[3] = {d[1] * t[2] - d[2] * t[1], d[2] * t[0] - d[0] * t[2], d[0] * t[1] - d[1] * t[0]};
        const Quat q = normalized({c[0], c[1], c[2], 1.f + d[0] * t[0] + d[1] * t[1] + d[2] * t[2]});
        Mat4 turned = mul(rigid(q, 0.f, 0.f, 0.f), from);
        turned[12] = from[12]; turned[13] = from[13]; turned[14] = from[14];
        local[static_cast<std::size_t>(bone)] = mul(inverse_affine(parent_world(static_cast<std::size_t>(bone))), turned);
        for (std::size_t b = 0; b < count; ++b) world[b] = mul(parent_world(b), local[b]); // (parents come first)
    };
    for (const char* side : {"LEFT", "RIGHT"}) {
        const std::string s(side);
        straighten(find(s + "ARM"), find(s + "FOREARM"));
        straighten(find(s + "FOREARM"), find(s + "HAND"));
    }
    std::vector<net::Bone> pose(wire_bones, net::Bone{1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f});
    for (std::size_t b = 0; b < count; ++b) {
        const int wire = rig.wire[b];
        if (wire < 0) continue;
        const bool rooted = static_cast<int>(b) == rig.hips || static_cast<int>(b) == rig.board;
        const Mat4& m = rooted ? world[b] : local[b]; // (the root is the identity here)
        const Quat q = quat_of(m);
        pose[static_cast<std::size_t>(wire)] = {1.f, 1.f, 1.f, 1.f, q.x, q.y, q.z, q.w, m[12], m[13], m[14], 1.f};
    }
    // (user, 2026-12-11: "make the tpose hide the board") the board at its bind under the feet, its scale 0 (the wire carries a bone's
    // scale): a game with this port's to_puppet hides a board sent so (PuppetPose::board_hidden); an older one draws it there. (Sent a
    // kilometre down instead, the watcher's game lost the whole skater: his parts are culled round the board too.)
    if (rig.board >= 0 && rig.wire[static_cast<std::size_t>(rig.board)] >= 0) {
        net::Bone& board = pose[static_cast<std::size_t>(rig.wire[static_cast<std::size_t>(rig.board)])];
        board[0] = board[1] = board[2] = 0.f;
    }
    for (std::size_t k = 0; k < wire_extras.size(); ++k) {
        const WireExtra& extra = wire_extras[k];
        pose[wire_shared + k] = {1.f, 1.f, 1.f, 1.f, extra.rotation[0], extra.rotation[1], extra.rotation[2], extra.rotation[3], extra.translation[0], extra.translation[1], extra.translation[2], 1.f};
    }
    return pose;
}

// A remote skater's pose on a puppet: the skin's palette, and its hips and board in the world. An empty palette when
// the pose is not the wire rig's.
struct PuppetPose {
    std::vector<Mat4> palette;
    Mat4 board = identity();
    Mat4 hips = identity();
    bool board_hidden = false; // ==== Bhop online ==== the board came at scale 0 (a T-posing plugin player's): not drawn
};

inline PuppetPose to_puppet(const Rig& rig, const SkinBinding& skin, const Mat4& root, const std::vector<net::Bone>& pose) {
    PuppetPose out;
    const std::size_t count = rig.names.size();
    if (pose.size() != wire_bones || !rig.usable() || rig.hips < 0 || skin.joint_bone.empty()) return out;
    std::vector<skate3::anim::Sqt> local = rig.bind;
    for (std::size_t b = 0; b < count; ++b) {
        const int wire = rig.wire[b];
        if (wire < 0) continue;
        const net::Bone& in = pose[static_cast<std::size_t>(wire)];
        const Quat q = normalized({in[4], in[5], in[6], in[7]});
        local[b].rotation = {q.x, q.y, q.z, q.w};
        if (std::isfinite(in[8]) && std::isfinite(in[9]) && std::isfinite(in[10])) local[b].translation = {in[8], in[9], in[10], 1.f};
        local[b].scale = {1.f, 1.f, 1.f, 1.f};
    }
    // The twist and helper bones from their drivers, as every game makes its own (the wire's are not the posed ones).
    if (rig.slots) skate3::viewer::helpers::update(rig.bind, local, *rig.slots, rig.ratios);
    std::vector<Mat4> world(count);
    for (std::size_t b = 0; b < count; ++b) {
        const std::int32_t parent = rig.parents[b];
        world[b] = mul(parent >= 0 ? world[static_cast<std::size_t>(parent)] : root, local_matrix(local[b]));
    }
    out.hips = world[static_cast<std::size_t>(rig.hips)];
    if (rig.board >= 0) out.board = world[static_cast<std::size_t>(rig.board)];
    if (rig.board >= 0 && rig.wire[static_cast<std::size_t>(rig.board)] >= 0) { // ==== Bhop online ==== (tpose_wire)
        const net::Bone& board = pose[static_cast<std::size_t>(rig.wire[static_cast<std::size_t>(rig.board)])];
        out.board_hidden = std::fabs(board[0]) < 0.25f && std::fabs(board[1]) < 0.25f && std::fabs(board[2]) < 0.25f;
    }
    const std::size_t joints = skin.joint_bone.size();
    out.palette.assign(joints, identity());
    for (std::size_t j = 0; j < joints; ++j)
        if (const int bone = skin.joint_bone[j]; bone >= 0) out.palette[j] = mul(world[static_cast<std::size_t>(bone)], skin.inverse_bind[j]);
    const int hips_joint = skin.bone_joint[static_cast<std::size_t>(rig.hips)];
    for (std::size_t j = 0; j < joints; ++j) {
        if (skin.joint_bone[j] >= 0) continue;
        // A joint the rig lacks rides rigidly on its nearest posed ancestor (else on the hips).
        const int carrier = skin.rigid_ancestor[j] >= 0 ? skin.rigid_ancestor[j] : hips_joint;
        if (carrier >= 0) out.palette[j] = out.palette[static_cast<std::size_t>(carrier)];
    }
    return out;
}

// ---- free skate locations ----
// An online game's location is the key of its `challenges` collection in the retail challenge bank (StringHash64 of the
// collection's name). The districts' online free skate collections by name: CHECKED 2026-11-15 against the bank's type
// 22 collections (skate3_challenge_lab db.big --challenges), all sixteen exist with these keys.
struct District {
    std::string_view map_stem; // the world's map (lower case)
    std::array<std::string_view, 22> locations; // the first is where a new game is made
    bool own_key = false; // the Skate 2 port has no such place: its games are Community Edition only (free_skate_key)
    std::string_view key_suffix{}; // ==== custom map free skates ==== the map's gameplay hash ("/map=..."), part of an own key
    // ==== whole-map free skates ==== (user 2026-12-09: "allow full maps/districts eg like skate 2 is a full map you can skate around
    // all of it online same with like industrial district") the place that is all of this map: no play area (miscload.big has no
    // boundary of its name), players put at the map's first location (whole_anchor), a key of this port's own (free_skate_key)
    std::string_view whole{};
};

inline constexpr std::array<District, 6> districts{{
    {"university", {"freeskate_university_central", "freeskate_university_east", "freeskate_university_south", "freeskate_university_west", "freeskate_university_megapark", ""}, false, {}, "whole_university"},
    {"downtown", {"freeskate_downtown_central", "freeskate_downtown_commercial", "freeskate_downtown_memorial", "freeskate_downtown_north", "freeskate_downtown_south", "freeskate_downtown_west"}, false, {}, "whole_downtown"},
    {"industrial", {"freeskate_industrial_docks", "freeskate_industrial_east", "freeskate_industrial_north", "freeskate_industrial_south", "freeskate_industrial_spillway", ""}, false, {}, "whole_industrial"},
    // ==== skate 2 world ==== Skate 2's own online free skates in San Vanelona (research/SKATE2_WORLD.md "Online"): its challenge bank's
    // type 22 online challenges (the Rust port's FreeskateMatch locations, net type 8, key = StringHash64 of the name), CHECKED
    // 2026-11-17 against Skate 2's db.big; their locations are in the world's BAM_Sim.loc. freeskate_training is left out (its
    // location is only in the training facility world's locators). Offered only with the user's Skate 2 world (location_available).
    {"sanvanelona", {"freeskate_waterfront", "freeskate_downtown_east", "freeskate_downtown_west", "freeskate_lighthousepark", "freeskate_lower_svm",
                     "freeskate_megapark", "freeskate_oldspillway", "freeskate_oldtown", "freeskate_projects", "freeskate_projects_skatepark",
                     "freeskate_slappys", "freeskate_soho", "freeskate_soho_west", "freeskate_stadium", "freeskate_upper_svm", "freeskate_urbanres",
                     "freeskate_urbanres_upper"}, false, {}, "whole_sanvanelona"},
    // ==== Skate School ==== TU3's own free skate there (type 22, title "skate.School"). The Skate 2 port offers the three districts
    // only, so it is a place of this port's own.
    {"skateschool", {"freeskate_sksc_hub"}, true},
    // ==== Skate 1 free skates ==== San Van (skate1_free_skate.hpp); the stem is assets::kSkate1WorldStem in lower case. Offered only
    // with the player's Skate 1, and only the places that copy has.
    {"sanvanelonaskate1", {"skate1_free_z_community", "skate1_free_z_artgallery", "skate1_free_z_cathedral", "skate1_free_z_cityhall", "skate1_free_z_diypark", "skate1_free_z_dyrdek",
                           "skate1_free_z_joel", "skate1_free_z_library", "skate1_free_z_matrix", "skate1_free_z_megapark", "skate1_free_z_monument", "skate1_free_z_parkade",
                           "skate1_free_z_pjmansion", "skate1_free_z_planb", "skate1_free_z_regs", "skate1_free_z_school", "skate1_free_z_skateplaza", "skate1_free_z_slappys",
                           "skate1_free_z_urbanrestop", "skate1_free_z_warehouse", "skate1_free_z_xgames", "skate1_free_z_zen"}, true, {}, "whole_sanvanelonaskate1"},
}};
// Whether this install has the place: San Vanelona needs the user's Skate 2 world (assets/skate2_world.hpp), San Van the user's Skate 1;
// the server offers, and this game lists, only the places it can go to.
inline bool location_available(const District& district, std::string_view name) {
    if (name.empty()) return false;
    if (district.map_stem == "sanvanelonaskate1") return skate1_free_skate(name) != nullptr;
    if (district.map_stem != "sanvanelona") return true;
    static const bool available = skate3::assets::skate2_world_available();
    return available;
}
// A place of the three Skate 3 districts whose collection has the name of one of San Vanelona's: freeskate_downtown_west is
// Downtown NorthWest in Skate 3 and a San Vanelona place in Skate 2. Under the retail key both maps' players were put in one
// game (user 2026-12-11: "fix it"), so the Skate 3 place has a key of this port's own; San Vanelona keeps the Skate 2 port's.
inline bool shares_san_vanelona_name(const District& district, std::string_view name) {
    if (name.empty() || (district.map_stem != "university" && district.map_stem != "downtown" && district.map_stem != "industrial")) return false;
    for (const District& other : districts)
        if (other.map_stem == "sanvanelona")
            for (const std::string_view location : other.locations)
                if (location == name) return true;
    return false;
}
// The key a free skate location's games are made under: the collection's own (shared with the Skate 2 port's players), or this port's
// own where that port has no such place (or San Vanelona has one of the name). The server offers a player only the keys its build
// listed (Content), so neither Skate 2 port players nor older Community Edition builds are offered those games.
inline std::uint64_t free_skate_key(const District& district, std::string_view name, std::uint64_t (*hash)(std::string_view)) {
    const bool own = district.own_key || (!district.whole.empty() && name == district.whole) // ==== whole-map free skates ====
                     || shares_san_vanelona_name(district, name);
    return own ? hash("skate3-native/" + std::string(name) + std::string(district.key_suffix)) : hash(name);
}
// ==== custom map free skates ==== (custom_free_skate.hpp) each custom map's whole-map free skate as a district of one location, its
// views into custom_free_skate_list(); both replaced together by set_custom_free_skates (nothing keeps a District past a call).
inline std::vector<District>& custom_free_districts() {
    static std::vector<District> list;
    return list;
}
inline void set_custom_free_skates(std::vector<CustomFreeSkate> places) {
    custom_free_districts().clear();
    custom_free_skate_list() = std::move(places);
    for (const auto& place : custom_free_skate_list()) {
        District district{};
        district.map_stem = place.stem;
        district.locations[0] = place.name;
        district.own_key = true;
        district.key_suffix = place.key_suffix;
        custom_free_districts().push_back(district);
    }
}
// ==== skate it world ==== (user 2026-12-19: Skate It's levels in the online Freeskate tab, "only have 1 spawn per map it dont need
// more") each Skate It level the player's data has: a district of one free skate place, "skateit_free_<map stem>", at the level's own
// free-skate start (its freeskate_spawn_locator; the other slots on free ground round it, skate1_free_spawn), a key of this port's own
inline constexpr std::string_view skate_it_free_prefix = "skateit_free_";
struct SkateItFreeSkate {
    std::string name, title, stem;    // "skateit_free_sk8it_paris", "Paris", "sk8it_paris" (the level's map stem, lower case)
    std::array<float, 16> transform{}; // the locator's row-major matrix
};
inline std::vector<SkateItFreeSkate>& skate_it_free_list() {
    static std::vector<SkateItFreeSkate> list;
    return list;
}
inline std::vector<District>& skate_it_free_districts() {
    static std::vector<District> list;
    return list;
}
inline void set_skate_it_free_skates(std::vector<SkateItFreeSkate> places) {
    skate_it_free_districts().clear();
    skate_it_free_list() = std::move(places);
    for (const auto& place : skate_it_free_list()) {
        District district{};
        district.map_stem = place.stem;
        district.locations[0] = place.name;
        district.own_key = true;
        skate_it_free_districts().push_back(district);
    }
}
inline const SkateItFreeSkate* skate_it_free_skate(std::string_view name) {
    for (const auto& place : skate_it_free_list())
        if (place.name == name) return &place;
    return nullptr;
}
// ==== skate 2 dlc ==== each Skate 2 DLC world's online free skate places (net type 8 collections of its pack's vault: the
// collection key, as the Rust port's, so its players meet in them) as a district of the world, with its whole-map place
// ("whole_<map stem>", this port's own key). main.cpp sets them from the Skate 2 places catalog (skate2_online_places.hpp).
struct Skate2DlcFreeSkates {
    std::string stem;               // the map stem: the world's stream in lower case (dlc_community_center)
    std::string title;              // the world's title (Community Center)
    std::vector<std::string> names; // its free skate places (at most 22)
    std::string whole;              // whole_<stem>
};
inline std::vector<Skate2DlcFreeSkates>& skate2_dlc_free_list() {
    static std::vector<Skate2DlcFreeSkates> list;
    return list;
}
inline std::vector<District>& skate2_dlc_districts() {
    static std::vector<District> list;
    return list;
}
inline void set_skate2_dlc_free_skates(std::vector<Skate2DlcFreeSkates> worlds) {
    skate2_dlc_districts().clear();
    skate2_dlc_free_list() = std::move(worlds);
    for (const auto& world : skate2_dlc_free_list()) {
        District district{};
        district.map_stem = world.stem;
        for (std::size_t i = 0; i < world.names.size() && i < district.locations.size(); ++i) district.locations[i] = world.names[i];
        district.whole = world.whole;
        skate2_dlc_districts().push_back(district);
    }
}
// ==== skate 3 dlc free skates ==== (user 2026-12-12: "freeskate locations for skate 3 dlc location dont show up in online freeskate")
// TU3's own online free skate places in its DLC worlds: the type 22 collections `freeskate_dlc_*` / `freeskate_afterdark_*` of db.big and
// the DLC packs' vaults (Maloof Money Cup, Black Box, Danny Way's parks, the Sanitarium, Art Gallery, Zen Plaza, Back Lot ...), each in
// its own world. main.cpp sets the ones whose world this install has a map of. A district of the world each, keys of this port's own
// (the Skate 2 port offers the three districts only): only Community Edition players meet in them.
struct Skate3DlcFreeSkate {
    std::string name;  // the collection (freeskate_dlc_maloof)
    std::string stem;  // the world's map stem in lower case (maloofmoneycup)
    std::string world; // the world's stream as WorldDirectory finds it (DIST_MaloofMoneyCup): travel
    std::string title; // the world's English title (Maloof Money Cup)
    // the world record (dist_zenplazapark_empty): the variant the map is entered as (--world). A park's Full and Empty places are two
    // worlds of one stream, so one map stem: travel says which.
    std::string variant;
};
inline std::vector<Skate3DlcFreeSkate>& skate3_dlc_free_list() {
    static std::vector<Skate3DlcFreeSkate> list;
    return list;
}
inline std::vector<District>& skate3_dlc_districts() {
    static std::vector<District> list;
    return list;
}
inline void set_skate3_dlc_free_skates(std::vector<Skate3DlcFreeSkate> places) {
    skate3_dlc_districts().clear();
    skate3_dlc_free_list() = std::move(places);
    for (const auto& place : skate3_dlc_free_list()) {
        auto at = std::find_if(skate3_dlc_districts().begin(), skate3_dlc_districts().end(), [&](const District& d) { return d.map_stem == place.stem; });
        if (at == skate3_dlc_districts().end()) {
            District district{};
            district.map_stem = place.stem;
            district.own_key = true;
            skate3_dlc_districts().push_back(district);
            at = std::prev(skate3_dlc_districts().end());
        }
        for (auto& slot : at->locations)
            if (slot.empty()) { slot = place.name; break; }
    }
}
inline const Skate3DlcFreeSkate* skate3_dlc_free_skate(std::string_view name) {
    for (const auto& place : skate3_dlc_free_list())
        if (place.name == name) return &place;
    return nullptr;
}
inline const Skate3DlcFreeSkate* skate3_dlc_world(std::string_view map_stem) { // the first place of the world on that map
    for (const auto& place : skate3_dlc_free_list())
        if (place.stem == map_stem) return &place;
    return nullptr;
}
// visit(district, name) for every free skate location this install has.
template <class Visit>
void each_location(Visit&& visit) {
    const auto one = [&](const District& district) {
        bool any = false;
        for (const std::string_view name : district.locations)
            if (location_available(district, name)) any = true, visit(district, name);
        if (any && !district.whole.empty()) visit(district, district.whole); // ==== whole-map free skates ==== with a place of the map
    };
    for (const District& district : districts) one(district);
    for (const District& district : skate2_dlc_districts()) one(district); // ==== skate 2 dlc ====
    for (const District& district : skate3_dlc_districts()) one(district); // ==== skate 3 dlc free skates ====
    for (const District& district : custom_free_districts()) visit(district, district.locations[0]); // ==== custom map free skates ====
    for (const District& district : skate_it_free_districts()) visit(district, district.locations[0]); // ==== skate it world ====
}
// ==== whole-map free skates ==== the district a whole-map place covers; nullptr when the name is not one
inline const District* whole_district(std::string_view name) {
    for (const District& district : districts)
        if (!district.whole.empty() && district.whole == name) return &district;
    for (const District& district : skate2_dlc_districts()) // ==== skate 2 dlc ====
        if (!district.whole.empty() && district.whole == name) return &district;
    return nullptr;
}
// where a whole-map place's game puts its players: the map's first location this install has (its slots as that place lays them out);
// the name itself when it is no whole-map place
inline std::string whole_anchor(std::string_view name) {
    if (const District* district = whole_district(name))
        for (const std::string_view location : district->locations)
            if (location_available(*district, location)) return std::string(location);
    return std::string(name);
}
// A location's title where TU3's strings have none, or one that is only drawn right in its own font (Skate School's logo letter).
inline std::string free_skate_title(std::string_view name) {
    if (name == "freeskate_sksc_hub") return "Skate School";
    if (const auto* place = skate1_free_skate(name)) return place->title;
    if (const auto* place = custom_free_skate(name)) return place->title; // ==== custom map free skates ==== the map's title
    if (const auto* place = skate_it_free_skate(name)) return place->title; // ==== skate it world ==== the level's title
    if (const auto* place = skate3_dlc_free_skate(name)) return place->title; // ==== skate 3 dlc free skates ==== the world's title
    if (name == "whole_university") return "All of University"; // ==== whole-map free skates ====
    if (name == "whole_downtown") return "All of Downtown";
    if (name == "whole_industrial") return "All of Industrial";
    if (name == "whole_sanvanelona") return "All of New San Van";
    if (name == "whole_sanvanelonaskate1") return "All of San Van";
    for (const auto& world : skate2_dlc_free_list()) { // ==== skate 2 dlc ==== a DLC world's places: the world's title
        if (name == world.whole) return "All of " + world.title;
        for (const auto& place : world.names) if (name == place) return world.title;
    }
    return {};
}
// ==== custom challenges ==== the worlds of the challenge packs' games that are no other online place's (a Skate 3 DLC park: Danny
// Way's Mega Park, the Sanitarium ...): the map stem (lower case), the world (record name or stream, as WorldDirectory finds it) and
// its title for the Sessions tab. main.cpp sets them where it lists the packs' games.
struct PackWorld {
    std::string stem, world, title;
};
inline std::vector<PackWorld>& pack_worlds() {
    static std::vector<PackWorld> list;
    return list;
}
inline const PackWorld* pack_world(std::string_view map_stem) {
    for (const auto& w : pack_worlds())
        if (w.stem == map_stem) return &w;
    return nullptr;
}
// The world (db.big WorldStream) of a map this port knows online; empty for a custom map.
inline std::string world_of(std::string_view map_stem) {
    if (map_stem == "university") return "DIST_University";
    if (map_stem == "downtown") return "DIST_DownTown";
    if (map_stem == "industrial") return "DIST_Industrial";
    if (map_stem == "skateschool") return "DIST_SkateSchool";
    if (map_stem == "sanvanelona") return std::string(skate3::assets::kSkate2WorldStem);
    if (map_stem == "sanvanelonaskate1") return std::string(skate3::assets::kSkate1WorldStem);
    if (const auto* dlc = skate3::assets::find_skate2_dlc_world(map_stem)) return dlc->stream; // ==== skate 2 dlc ====
    if (const auto* place = skate3_dlc_world(map_stem)) return place->world; // ==== skate 3 dlc free skates ====
    if (const auto* level = skate3::assets::find_skate_it_world(map_stem)) return std::string(level->stream); // ==== skate it world ====
    if (const auto* pack = pack_world(map_stem)) return pack->world; // ==== custom challenges ====
    return {};
}

// ---- a remote player ----

// ==== online ==== When a remote player's received frames are shown: the Skate 2 Rust port's Playout (its
// session/online/remote_skater.rs), constant for constant. The line through the recent arrivals (local arrival time against
// the frame's tick) gives the sender's pace; each moment shows the remote tick that arrives as late behind that line as the
// late arrivals did (their 95th percentile, or the median and a remembered reserve), plus a margin and the sender's run
// spacing, and the moment shown moves on at the sender's pace, closing on that target gently. A fixed delay behind the newest
// frame (what this port had: 7 ticks) stops whenever a run comes later than the delay and then hurries after it, which is
// what the user saw as other players moving in steps.
// HOST: the Rust port steps it once a local tick; here local time is this game's clock in ticks as a real number, one step
// a drawn frame, so the moment shown is not quantized to the simulation's ticks.
struct Playout {
    static constexpr std::size_t ARRIVALS = 180;   // arrivals followed: three seconds of a sender's frames
    static constexpr double DELAY_MARGIN = 3.0;    // ticks added to the late arrivals' delay
    static constexpr double MAX_DELAY = 45.0;      // the most the late arrivals delay the moment shown
    static constexpr double SNAP_TICKS = 30.0;     // a target further than this is reached at once
    static constexpr double MIN_PACE = 0.75, MAX_PACE = 1.25; // the sender's pace bounds, its ticks a local tick
    static constexpr double RECENCY_TICKS = 90.0;  // an arrival's weight in the line falls by e over this many local ticks
    static constexpr double OUTLIER_TICKS = 2.0;   // arrivals further from the line weigh less, by their distance
    static constexpr int REFITS = 3;
    static constexpr double NEAR_GAIN = 0.03, NEAR_RATE = 0.01, FAR_TICKS = 3.0, FAR_GAIN = 0.1, FAR_RATE = 0.1;
    static constexpr double HEADROOM_TICKS = 1.0;  // this close to the newest frame the moment shown slows down
    static constexpr std::size_t SHIFT_FRAMES = 12;
    static constexpr double SHIFT_TICKS = 10.0;
    static constexpr double RESERVE_DECAY = 8.0 / 3600.0;

    std::deque<std::pair<double, std::uint32_t>> arrivals; // (local ticks, remote tick), oldest first
    std::optional<std::uint32_t> newest;                   // the newest remote tick arrived
    std::optional<std::pair<double, double>> shown;        // the remote moment shown last and the local time it was shown at
    double pace = 1.0;                                     // the sender's ticks a local tick
    double reserve = 0.0;                                  // how far the late arrivals lay behind the median lately, decaying
    std::optional<double> reserve_at;
    bool forget = false;                                   // frames came while this game's time was held
    std::uint32_t allowance = 0;                           // the sender's run spacing, added to the delay
    double delay = 0.0;                                    // how far behind the newest frame the last moment shown aimed

    using Points = std::vector<std::pair<double, double>>; // (remote, local), counted from the oldest arrival's
    static bool tick_before(std::uint32_t a, std::uint32_t b) { return static_cast<std::int32_t>(b - a) > 0; }
    static double ticks_from(std::uint32_t tick, std::uint32_t base) { return static_cast<double>(static_cast<std::int32_t>(tick - base)); }
    Points relative() const {
        Points points;
        if (arrivals.empty()) return points;
        const auto [base_local, base_remote] = arrivals.front();
        points.reserve(arrivals.size());
        for (const auto& [local, remote] : arrivals) points.emplace_back(ticks_from(remote, base_remote), local - base_local);
        return points;
    }
    // The arrival line local = remote * slope + intercept by least squares, each point weighted by how recent it is (with
    // `recency`) and, fitted again, by how close it lies to the line before; its slope within the pace bounds.
    static std::optional<std::pair<double, double>> arrival_line(std::span<const std::pair<double, double>> points, bool recency) {
        double latest = std::numeric_limits<double>::lowest();
        for (const auto& point : points) latest = std::max(latest, point.second);
        std::optional<std::pair<double, double>> line;
        std::vector<double> weights(points.size());
        for (int fit = 0; fit <= REFITS; ++fit) {
            double total = 0.0;
            for (std::size_t k = 0; k < points.size(); ++k) {
                const auto [remote, local] = points[k];
                const double recent = recency ? std::exp((local - latest) / RECENCY_TICKS) : 1.0;
                const double close_by = line ? OUTLIER_TICKS / std::max(std::fabs(local - (remote * line->first + line->second)), OUTLIER_TICKS) : 1.0;
                weights[k] = recent * close_by;
                total += weights[k];
            }
            if (total <= 0.0) break;
            double mean_remote = 0.0, mean_local = 0.0;
            for (std::size_t k = 0; k < points.size(); ++k) { mean_remote += weights[k] * points[k].first; mean_local += weights[k] * points[k].second; }
            mean_remote /= total;
            mean_local /= total;
            double spread = 0.0, covariance = 0.0;
            for (std::size_t k = 0; k < points.size(); ++k) {
                const double along = weights[k] * (points[k].first - mean_remote);
                spread += along * (points[k].first - mean_remote);
                covariance += along * (points[k].second - mean_local);
            }
            if (spread <= 0.0) break;
            const double slope = std::clamp(covariance / spread, 1.0 / MAX_PACE, 1.0 / MIN_PACE);
            line = std::pair<double, double>{slope, mean_local - slope * mean_remote};
        }
        return line;
    }
    // How far each point lies behind the line, in local ticks, ascending.
    static std::vector<double> lateness(std::span<const std::pair<double, double>> points, std::pair<double, double> line) {
        std::vector<double> late;
        late.reserve(points.size());
        for (const auto& [remote, local] : points) late.push_back(local - (remote * line.first + line.second));
        std::sort(late.begin(), late.end());
        return late;
    }
    static double percentile(const std::vector<double>& sorted, std::size_t percent) { return sorted[std::min(sorted.size() * percent / 100, sorted.size() - 1)]; }

    void newer(std::uint32_t remote) { if (!newest || tick_before(*newest, remote)) newest = remote; }
    // A frame of tick `remote` arrived at local time `local` (ticks).
    void arrived(double local, std::uint32_t remote) {
        if (std::exchange(forget, false)) arrivals.clear();
        if (arrivals.size() == ARRIVALS) arrivals.pop_front();
        arrivals.emplace_back(local, remote);
        newer(remote);
        rebase();
    }
    // A frame that came while this game's time was held: the arrivals before no longer say when frames come.
    void held(std::uint32_t remote) { forget = true; newer(remote); }
    // The arrivals' line: fitted once there are enough of them, else at the pace of real time through their mean.
    static std::optional<std::pair<double, double>> line_of(const Points& points) {
        if (points.size() >= SHIFT_FRAMES * 2) return arrival_line(points, true);
        if (points.empty()) return std::nullopt;
        double sum = 0.0;
        for (const auto& [remote, local] : points) sum += local - remote;
        return std::pair<double, double>{1.0, sum / static_cast<double>(points.size())};
    }
    void measure_reserve(double local, const Points& points, std::pair<double, double> line) {
        if (reserve_at && *reserve_at == local) return;
        const double elapsed = reserve_at ? local - *reserve_at : 0.0;
        reserve_at = local;
        const std::size_t settled = points.size() > SHIFT_FRAMES ? points.size() - SHIFT_FRAMES : 0;
        double measured = 0.0;
        if (settled >= SHIFT_FRAMES * 2) {
            const auto older = lateness(std::span(points).first(settled), line);
            measured = percentile(older, 95) - percentile(older, 50);
        }
        reserve = std::max(std::max(reserve - elapsed * RESERVE_DECAY, measured), 0.0);
    }
    // Keeps only the newest frames when they all arrived later, or all earlier, than the older arrivals' line lets them: the
    // two games' clocks moved apart (a travel, a load), which jitter does not do.
    void rebase() {
        if (arrivals.size() < SHIFT_FRAMES * 3) return;
        const Points points = relative();
        const std::size_t split = points.size() - SHIFT_FRAMES;
        const auto line = arrival_line(std::span(points).first(split), false);
        if (!line) return;
        const auto older = lateness(std::span(points).first(split), *line);
        const auto late = lateness(std::span(points).subspan(split), *line);
        if (late.front() > percentile(older, 95) + SHIFT_TICKS || late.back() < older.front() - SHIFT_TICKS)
            arrivals.erase(arrivals.begin(), arrivals.begin() + static_cast<std::ptrdiff_t>(split));
    }
    // The remote moment to show at local time `local`: never earlier than the last one nor past the newest frame.
    std::optional<double> next(double local) {
        if (!newest || arrivals.empty()) return std::nullopt;
        const double latest = static_cast<double>(*newest);
        const auto [base_local, base_remote] = arrivals.front();
        const Points points = relative();
        const auto line = line_of(points);
        if (!line) return std::nullopt;
        const auto [slope, intercept] = *line;
        pace = 1.0 / slope;
        measure_reserve(local, points, *line);
        const auto spread = lateness(points, *line);
        const double run = static_cast<double>(allowance);
        const double late = std::min(std::max(percentile(spread, 95), percentile(spread, 50) + reserve), spread.front() + MAX_DELAY - DELAY_MARGIN - run);
        const double target = static_cast<double>(base_remote) + ((local - base_local) - intercept - late - DELAY_MARGIN) / slope - run;
        delay = latest - target;
        double moment = 0.0;
        if (!shown) {
            moment = std::min(target, latest);
        } else if (shown->second == local) {
            moment = shown->first;
        } else {
            const double previous = shown->first, ticks = local - shown->second;
            const double expected = previous + ticks * pace;
            const double distance = target - expected;
            if (std::fabs(distance) > SNAP_TICKS) {
                moment = target;
            } else {
                const bool settling = arrivals.size() < ARRIVALS;
                const bool far_off = settling || std::fabs(distance) > FAR_TICKS;
                const double most = (far_off ? FAR_RATE : NEAR_RATE) * pace;
                double change = std::clamp(distance * (far_off ? FAR_GAIN : NEAR_GAIN), -most, most);
                const double headroom = latest - expected - run;
                if (headroom < HEADROOM_TICKS) change = std::min(change, -std::min(FAR_GAIN * (HEADROOM_TICKS - headroom), FAR_RATE) * pace);
                moment = expected + change * ticks;
            }
            // Past the newest frame there is nothing to show: a stream that stops resumes where it stopped.
            moment = std::min(std::max(moment, previous), std::max(latest, previous));
        }
        shown = std::pair<double, double>{moment, local};
        return moment;
    }
};

struct Remote {
    std::uint64_t user_id = 0;
    std::uint8_t slot = 0;
    std::string name;
    std::map<std::uint32_t, net::NetFrame> frames; // by tick (ticks of one stream never wrap in a session's lifetime here)
    std::optional<std::uint32_t> newest;
    Playout playout;           // when its frames are shown
    std::optional<std::uint32_t> last_run_end; // the last tick of its newest run (the spacing of two is the playout's allowance)
    double last_arrival = 0.0; // local seconds
    int puppet = -1;           // which reserved slot draws it
    // The trick HUD records passed so far (online_hud_record.hpp): the tick they are followed to and the last valid one.
    bool hud_following = false;
    std::uint32_t hud_tick = 0;
    std::optional<online_hud::Record> hud_last;
    // The audio records passed so far (Session::sample): the tick they are followed to.
    bool audio_following = false;
    std::uint32_t audio_tick = 0;
};

// What the game draws for one remote this frame.
struct RemoteView {
    int puppet = -1;
    std::uint64_t user_id = 0;
    std::uint64_t look_serial = 0; // which Recipe of this player is current (0: none yet); Session::look has its bytes
    double playout_delay = 0.0; // how far behind its newest frame this remote is shown, in ticks (Playout::delay; for the trace)
    double moment = 0.0;        // the remote tick on show, as a real number (Playout::next; for the trace)
    // 0.3.6 (the Rust port's Skate During Turn Wait): the frame shown carries TURN_WAIT_FLAG, its player skating freely through
    // another player's turn; the other games leave such a skater undrawn and unheard (remote_skater.rs turn_wait).
    bool turn_wait = false;
    std::string name;
    std::uint8_t slot = 0;
    Mat4 root = identity();
    std::vector<net::Bone> pose; // empty: nothing to show yet
    int round_index = -1;        // the player's index in the round under way (-1: not in it)
    // The player's own game camera at the moment on show (the frames carry it on sample ticks: the Rust port's
    // remote_skater.rs camera_at): the camera matrix (rows X = up x at, up, at; then the position) and the camera
    // frame's vertical field of view in degrees. A round shows it while the view is on that player (spectating).
    std::optional<Mat4> camera;
    float camera_fov = 0.f;
    // The player's trick HUD records since the last frame drawn, oldest first (only the ticks where something happened),
    // and the newest one: what a watching game's trick display shows.
    std::vector<online_hud::Step> hud_steps;
    std::optional<online_hud::Record> hud_latest;
    // The player's audio record at the moment on show (world positions), with the wheels that landed on the ticks passed
    // since the last frame drawn; none before one arrived or from a game that sends none. The game's remote board plays it.
    std::optional<net::SkaterAudioRecord> audio;
};

class Session {
public:
    static Session& instance() {
        static Session session;
        return session;
    }

    using Hash64 = std::uint64_t (*)(std::string_view);

    // ---- a challenge round (online_challenge.hpp runs it; main.cpp carries these between the two) ----
    struct RoundStart { // GameReset(Challenge): the round starts
        std::string challenge;          // its collection's name
        std::vector<std::string> names; // the players by challenge index
        int local = 0;                  // this game's index
        std::uint32_t seed = 0;         // the script's random seed
    };
    struct RoundFacts { // another player's facts of one tick, in arrival order
        int index = 0;
        std::uint32_t tick = 0, stint = 0;
        net::FactsNotes notes;
        net::Bytes data;
    };
    struct ResultRow {
        std::string name;
        int ranking = 0, score = 0;
        float time = 0.f;
    };
    struct RoundEvent {
        enum class Kind { Left, SyncReleased, Results, Ended, Vote } kind = Kind::Ended;
        int index = -1;          // Left / Vote: the player's challenge index
        int score = 0;           // Vote: 0 BAD, 1 OK, 2 GOOD, 3 SICK
        std::uint32_t round = 0; // SyncReleased
        std::vector<ResultRow> rows; // Results, in challenge index order
    };

    // ---- the other games (the lobby browser) ----
    // A game on the server this build can join: an online free skate at one of the `districts` locations, or a
    // game of a challenge it plays. On another district's map the game has to travel there first.
    struct Listing {
        std::uint32_t game = 0;
        std::uint8_t net_type = 0;
        std::string name;     // the location's or the challenge's collection
        std::string title_id; // a challenge's Title
        std::string map;      // the map it is on (lower-case stem)
        int players = 0, max_players = 0;
        bool in_progress = false; // a challenge under way: a player who joins now watches until the next round (a Spot Battle or 1-Up takes them in)
        std::vector<std::string> names; // its players' nicknames, in slot order (0.3.7)
    };
    // Asks the server for its games; take_listings() has the answer once (the games other than this game's own).
    void request_listings(bool asked_by_player) {
        if (!client_ || !signed_in_) return;
        browse_requested_ = true;
        browse_by_player_ = asked_by_player;
        client_->send(net::client_message::list_lobbies());
    }
    struct Listings {
        std::vector<Listing> games;
        bool asked_by_player = false;
    };
    std::optional<Listings> take_listings() { return std::exchange(listings_, std::nullopt); }
    // The Online Challenge Map's session list: the games the server listed last (the ones this build can join, the
    // fullest first). refresh_sessions() asks again, at most every three seconds (the server answers one a second).
    void refresh_sessions() {
        if (!client_ || !signed_in_ || now_ - sessions_asked_ < 3.0) return;
        sessions_asked_ = now_;
        client_->send(net::client_message::list_lobbies());
    }
    const std::vector<Listing>& sessions() const { return sessions_; }
    std::uint32_t sessions_heard() const { return sessions_heard_; } // counts the server's answers: an open map fills its Sessions tab again
    // Joins a listed game: at once when it is on this map, else as soon as its map has loaded (the caller travels).
    void join_listing(const Listing& listing) {
        if (!client_ || !signed_in_) return;
        pending_join_ = listing;
        wish_ = Wish(); // this game and no other: when it is gone the player is offline again
        if (listing.map != map_) return;
        if (in_game_) leave_game();
        matchmake_at_ = 0.0;
        list_requested_ = joined_requested_ = false;
    }
    const std::string& map() const { return map_; }

    // The challenges this build can play online, once per process (from the retail challenge bank).
    bool has_challenges() const { return !challenges_.empty(); }
    void set_challenges(std::vector<ChallengeInfo> challenges) { challenges_ = std::move(challenges); }

    // Each run_viewer: the settings in force and the map being loaded. Starts (or restarts) the connection when the
    // settings changed, and picks the district's free skate; a map with none leaves the game it was in.
    // `scene`: the character-creator set (Edit Skater, the Free Play picker, the Trick Guide's stage), which is not a
    // place of the game. The map, its locations and the game the session is in stay as they are: nothing is sent from
    // the set (update() says Busy), and the district the player comes back to is the one the game is on.
    // ==== custom map free skates ==== the free skate places of the map this game is on again: main.cpp reads the custom maps (and so
    // their free skates, set_custom_free_skates) after configure.
    void refresh_locations() {
        if (in_scene_ || !hash_) return;
        location_keys_.clear();
        location_names_.clear();
        each_location([&](const District& district, std::string_view name) {
            if (district.map_stem != location_stem_) return;
            location_keys_.push_back(free_skate_key(district, name, hash_));
            location_names_.emplace_back(name);
        });
    }
    // Edit Skaters' Change Name (main.cpp): the name the next sign-in uses; a session signed in now keeps the old one until then
    void rename(std::string name) { settings_.name = std::move(name); }
    void configure(const Settings& config, std::string_view map_stem, Hash64 hash, bool scene = false) {
        // ==== EA Nation sign-in ==== an online row the player picked in a --no-online run went online for this run (sign_in):
        // it stays on across map loads.
        Settings settings = config;
        if (asked_online_) settings.enabled = true;
        hash_ = hash;
        std::string stem(map_stem);
        for (char& c : stem) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const bool back_from_scene = in_scene_ && !scene;
        // ==== online ==== back from Edit Skater's set, which a move of the session or a round's load pulled the player out of
        // (main.cpp; user 2026-12-15): the move and the loading round were left pending for this map, so they are kept
        const bool keep_round = back_from_scene && round_loading_ && round_load_;
        in_scene_ = scene;
        if (scene) stem = map_;
        else {
            location_keys_.clear();
            location_names_.clear();
            each_location([&](const District& district, std::string_view name) {
                if (district.map_stem != stem) return;
                location_keys_.push_back(free_skate_key(district, name, hash));
                location_names_.emplace_back(name);
            });
        }
        if (settings != settings_ || (settings.enabled && !client_)) {
            const bool fresh = settings != settings_;
            settings_ = settings;
            stop();
            if (settings_.enabled && !offline_until_asked_) sign_in();
            if (fresh) { // what the game was started to do (a test aid); the player's own choice replaces it
                wish_ = Wish();
                if (!settings_.challenge.empty()) {
                    wish_.kind = Wish::Kind::Challenge;
                    wish_.name = settings_.challenge;
                } else if (settings_.auto_join) {
                    wish_.kind = Wish::Kind::FreeSkate;
                }
            }
        }
        if (!scene) location_stem_ = stem;
        if (map_ != stem) {
            map_ = stem;
            // The game is kept when it is (or is moving to) a place of the new map: the session moved here, or the
            // player joined a game of this district. Any other game is left behind with the old map.
            if (in_game_) {
                const auto [type, key] = moving_ ? *moving_ : std::make_pair(game_type_, location_);
                if (!place_known(type, key)) {
                    leave_game();
                    if (wish_.kind != Wish::Kind::None && wish_map() != map_) wish_ = Wish(); // the player went elsewhere
                } else if (!moving_) {
                    arrive();
                }
            }
            list_requested_ = joined_requested_ = false;
        } else if (back_from_scene && in_game_ && !moving_ && place_known(game_type_, location_)) {
            arrive(); // back from the character-creator set: at the game's place again, as on joining it
        }
        if (!scene && !back_from_scene) travel_.reset();
        if (!scene && pending_join_ && pending_join_->map != stem) pending_join_.reset(); // the player went somewhere else instead
        // The frame loop that ran a round is gone: this game is out of it (the others go on).
        if (!keep_round) {
            if (in_game_ && (round_running_ || round_loading_)) leave_challenge();
            round_loading_ = false;
            end_round();
            round_events_.clear();
        }
        wanted_warned_ = false;
    }

    bool in_round() const { return round_running_; }
    // GameReset(LoadChallenge): the challenge to load (its collection's name). The game answers round_loaded().
    // The challenge to load. ==== online 0.3.6 ==== a Spot Battle loaded again for a joiner (no lobby in between) leaves the
    // replaced round's events queued (its Ended above all): they are that round's, which the caller ends itself before it
    // makes the new round's host, so they go with it (else its Ended would end the new host).
    bool round_load_pending() const { return round_load_.has_value(); } // ==== online ==== Edit Skater is left before it is taken
    std::optional<std::string> take_round_load() {
        if (round_load_) round_events_.clear();
        return std::exchange(round_load_, std::nullopt);
    }
    void round_loaded(bool ok) {
        if (!client_ || !round_loading_) return;
        if (ok) client_->send(net::client_message::challenge_loaded());
        else leave_challenge();
    }
    std::optional<RoundStart> take_round_start() { return std::exchange(round_start_, std::nullopt); }
    std::vector<RoundFacts> take_round_facts() { return std::exchange(round_facts_, {}); }
    std::vector<RoundEvent> take_round_events() { return std::exchange(round_events_, {}); }
    // The local player's facts of one challenge tick.
    void send_facts(std::uint32_t tick, std::uint32_t stint, const net::FactsNotes& notes, net::ByteSpan data) {
        if (client_ && round_running_) client_->send(net::client_message::facts(tick, stint, notes, data));
    }
    void send_sync_point(std::uint32_t round) {
        if (client_ && round_running_) client_->send(net::client_message::sync_point(round));
    }
    // The local script finished (Online.OnlineChallengeComplete): the server hears Complete now and this game's own row
    // of the results once every game completed.
    void round_result(int ranking, int score, float time, int finish_reason = 1, bool players_choice = false) {
        if (!client_ || !round_running_) return;
        net::GameResult result;
        result.players_choice = players_choice;
        result.event_time = time;
        result.score = score;
        result.finish_reason = static_cast<std::uint32_t>(std::max(0, finish_reason)); // 1 = a normal completion
        result.ranking = static_cast<std::uint16_t>(std::clamp(ranking, 0, 0xffff));
        round_result_ = result;
        if (!round_complete_sent_) {
            round_complete_sent_ = true;
            client_->send(net::client_message::complete());
        }
        send_results();
    }
    // The local player's vote on the run just shown (a Skate 2 graph's Spot Battle / Hall of Meat with three or more players):
    // the server passes it to the other games (ServerMessage::Vote), which carry it in their facts' notes.
    void send_vote(int score) {
        if (client_ && round_running_) client_->send(net::client_message::vote(score));
    }
    // Leave Challenge is offered (the Rust port's can_leave_challenge): the local player plays the round and its script has
    // not finished.
    bool can_leave_challenge() const { return in_game_ && round_running_ && !round_complete_sent_; }
    // This game leaves the round (the pause menu's Leave Challenge, or the challenge did not load): the server takes it out
    // of the round, which goes on for the others as without a player who left the game; this game is back in the lobby.
    void leave_challenge() {
        if (client_ && (round_running_ || round_loading_)) client_->send(net::client_message::leave_challenge());
        round_loading_ = false;
        end_round();
    }

    // The frame loop ended (another map loads, the same one loads again, or the game is closing): the game's thread is
    // busy for seconds, so the connection's thread says Busy for it until the next frame loop's first update. A game
    // on another map is left by configure(), which knows the map.
    void loading() {
        loading_ = true;
        if (client_) client_->set_loading(true);
    }

    bool enabled() const { return settings_.enabled; }
    bool in_game() const { return in_game_; }
    bool connected() const { return signed_in_; }

    // ==== EA Nation sign-in ==== (user, 2026-11-24: "make the sign in thing actually be like the connected to ea nation thing
    // too instead of some random text on the screen"). As the Skate 2 Rust port's online hub (0.3.6 ui/online_hub.rs
    // Popup::SigningIn and its notices; TU3's StateOnlineSignIn popup 0x26, research/park_editor/remaining.md): while a
    // sign-in the player sees is under way the game shows the EA Nation popup ID_EANATION / ID_ONLINE_SIGNING_IN (B
    // cancels: ID_ONLINE_SIGNIN_CANCELLED), it closes once signed in (nothing else is said), and a failure or a lost
    // connection says so in an EA Nation popup with OK (take_sign_in_notice). main.cpp draws them; a scripted run reconnects
    // silently after a lost connection (a player's game waits for the player, below).
    // (user, 2026-11-27: "its right after startup cause its auto connecting me to ea dont do that just connecting to ea nation
    // when i click anything to do with online"): an interactive game starts signed out (wait_for_player) and signs in when
    // the player picks something online (sign_in: the Options tab's Sign in to EA Nation row, the Online Challenge Map), as
    // TU3 signs in when an online feature is picked (82700940 -> StateOnlineSignIn::DoSignIn). Before, it signed in as soon
    // as it was in play, and the sign-in popup opened the pause menu at every start. A sign-in that fails is offline again
    // until the player picks something online. HOST: the profile's Auto Sign-In to EA Nation setting is stored only.
    void wait_for_player() { offline_until_asked_ = player_signs_in_ = true; }
    // ==== default name ==== (user, 2026-12-21: "add a thing that says when u go to first play online that if there name is skater it
    // prompts them to change it") every way online comes through here; a player who would be "Skater" is asked for a name first:
    // name_wanted() until main.cpp has one (rename, then sign_in again), the player backs out (cancel_sign_in: offline, as B on the
    // EA Nation popup) or nothing can ask (ask_name false: a scripted run, no popup movie).
    void sign_in(bool ask_name = true) { // the player asked (an online row while offline): sign in now, with the popup
        if (!settings_.enabled) { // a --no-online run: picking an online row is the player asking to go online (this run)
            asked_online_ = settings_.enabled = true;
            std::cout << "ONLINE the player picked an online row with online off: signing in for this run\n";
        }
        name_wanted_ = ask_name && !client_ && net::own_nickname(settings_.name) != settings_.name;
        offline_until_asked_ = name_wanted_;
        if (name_wanted_) return;
        if (!client_) start(true);
        else if (!signed_in_) sign_in_seen_ = true;
    }
    bool name_wanted() const { return name_wanted_; }
    void cancel_sign_in() { // B on the popup: offline until the player asks again
        name_wanted_ = false; // (asked for a name: offline already)
        if (!client_ || signed_in_) return;
        std::cout << "ONLINE sign-in cancelled: offline until the player picks an online row\n";
        stop();
        offline_until_asked_ = true;
        sign_in_seen_ = false;
    }
    // ==== EA Nation sign-out ==== (user, 2026-11-27: "make the sign out of ea nation actually do summit"): the Options tab's
    // row, "Sign out of EA Nation" (ID_GAMESETTINGS_SIGNOUT) while signed in, asks first (main.cpp) and then lands here: out
    // of the session (the others see this player leave), the connection closed, offline until the player picks something
    // online again, and TU3's "You have signed out of EA Nation." (ID_ONLINE_DISCONNECT_BY_USER) in the EA Nation popup.
    void sign_out() {
        if (!client_) { offline_until_asked_ = true; return; }
        std::cout << "ONLINE the player signed out of EA Nation" << (in_game_ ? " (leaving the session)" : "") << '\n';
        wish_ = Wish();
        pending_join_.reset();
        if (in_game_) leave_game();
        stop();
        offline_until_asked_ = true;
        sign_in_seen_ = false;
        sign_in_notice_ = "ID_ONLINE_DISCONNECT_BY_USER";
    }
    bool signing_in() const { return client_ && !signed_in_ && sign_in_seen_; }
    // The EA Nation popup's text after a failed sign-in or a lost connection: a string id, or "#" and literal text.
    std::optional<std::string> take_sign_in_notice() { return std::exchange(sign_in_notice_, std::nullopt); }
    // ==== 0.3.6 challenge options ==== (the host's Challenge Options; ServerMessage ChallengeOption, sent again to a joiner)
    bool infinite_rounds() const { return infinite_rounds_; }
    std::uint32_t round_lock() const { return round_lock_; }
    // ==== custom physics ==== the host's Host Actions > Allow Custom Physics (user 2026-12-21: "add a host option where people can allow custom physics ... so people that want to play with realistic mod on online can but host has to allow it"): each player's
    // own physics settings (Realistic Mod) in this game, else stock. A server with the option tells every joiner its state, off
    // too (offered); one without it never does: off, and Host Actions has no such line (user: "make it so this still works with
    // the current server version and will just show up when the server updates and allows it").
    bool custom_physics() const { return in_game_ && custom_physics_; }
    bool custom_physics_offered() const { return in_game_ && custom_physics_known_; }
    bool challenge_ended() const { return challenge_ended_; }
    // For the round host (main.cpp): a player waits to join the Spot Battle in play, the host ended the challenge, the
    // state the battle about to load starts from, the round's user ids by player index.
    bool take_joining() { return std::exchange(joining_wanted_, false); }
    bool take_challenge_end() { return std::exchange(challenge_end_event_, false); }
    std::vector<std::uint8_t> take_round_carry() { return std::exchange(carry_, {}); }
    const std::vector<std::uint64_t>& round_users() const { return round_users_; }
    // The held battle's state (ClientMessage::Carry) under the session it was played in.
    void send_carry(const std::vector<std::uint8_t>& data) {
        if (!client_ || !round_running_) return;
        client_->send(net::client_message::carry(round_session_, data));
        std::cout << "ONLINE sent the challenge's state for a joining player (session " << round_session_ << ", " << data.size() << " bytes)\n";
    }
    // ==== the host's Challenge Options and End Challenge (0.3.6 ui/online_hub.rs) ==== the option this game's challenge has:
    // Infinite Rounds for every Spot Battle (one shared over Skate 2's script, Skate 2's own, and since 2026-12-04 the ones on
    // TU3's own graph: a Skate 3 spot without the Skate 2 script, a custom map's box, Skate 1's San Van; user: "custom maps need
    // the infinite rounds thing too", "add infinite rounds to skate 3 maps too"; online_challenge.hpp begin), Round Lock for a
    // 1-Up with round starts; offered to the host in the lobby only (the server takes it there), not while the game moves.
    std::uint8_t challenge_option_kind() const {
        if (!is_host() || !challenge_game() || round_busy() || moving_) return 0;
        const ChallengeInfo* c = challenge_of(game_type_, location_);
        if (!c) return 0;
        if (game_type_ == net::challenge::OWN_THE_SPOT) return net::option::INFINITE_ROUNDS;
        if (game_type_ == net::challenge::ONE_UP && c->rounds > 0) return net::option::ROUND_LOCK;
        return 0;
    }
    int one_up_rounds() const {
        const ChallengeInfo* c = in_game_ ? challenge_of(game_type_, location_) : nullptr;
        return c ? std::min<int>(c->rounds, static_cast<int>(net::option::MAX_ROUND_LOCK)) : 0;
    }
    // End Challenge: the host's, while an Infinite Rounds Spot Battle plays and has not been ended (endless_in_play).
    bool end_challenge_offered() const { return is_host() && infinite_rounds_ && game_type_ == net::challenge::OWN_THE_SPOT && round_running_ && !challenge_ended_; }
    // ==== lobby codes ==== (0.3.7) The game's lobby code while this player hosts it (0: none).
    std::uint32_t lobby_code() const { return is_host() ? lobby_code_ : 0; }
    // Join By Code: the game with that lobby code, private or not; PlayNowResult says why not.
    bool join_by_code(std::uint32_t code) {
        if (!client_ || !signed_in_ || in_game_) return false;
        if (!net::lobby_code::valid(code)) {
            say("A lobby code is six digits and does not start with 0");
            return false;
        }
        wish_ = Wish(); // this game and no other
        pending_join_.reset();
        code_join_ = true;
        std::cout << "ONLINE joining by lobby code\n";
        client_->send(net::client_message::join_by_code(code));
        return true;
    }
    bool set_challenge_option(std::uint8_t option, std::uint32_t value) {
        if (!client_ || !is_host()) return false;
        client_->send(net::client_message::game_request(net::request::SET_CHALLENGE_OPTION, option | static_cast<std::uint64_t>(value) << 8));
        std::cout << "ONLINE challenge option " << int(option) << " asked: " << value << '\n';
        return true;
    }
    bool end_challenge() {
        if (!client_ || !end_challenge_offered()) return false;
        client_->send(net::client_message::game_request(net::request::END_CHALLENGE, 0));
        std::cout << "ONLINE End Challenge asked\n";
        return true;
    }
    std::size_t players() const { return remotes_.size() + (in_game_ ? 1 : 0); }
    const std::string& nickname() const { return nickname_; }

    // ---- the pause menu's online rows (TU3's ONLINE_FREESKATE / ONLINE_CHALLENGE crossbar modes) ----
    bool is_host() const { return in_game_ && host_ == user_id_; }
    bool challenge_game() const { return in_game_ && game_type_ != net::challenge::ONLINE_FREE_SKATE; }
    bool round_busy() const { return round_running_ || round_loading_; }
    const std::vector<ChallengeInfo>& challenges() const { return challenges_; }
    const ChallengeInfo* challenge_info(std::string_view name) const {
        for (const ChallengeInfo& c : challenges_)
            if (c.name == name) return &c;
        return nullptr;
    }
    // The game's challenge (its collection's name), empty in a free skate.
    std::string game_challenge() const {
        const ChallengeInfo* challenge = in_game_ ? challenge_of(game_type_, location_) : nullptr;
        return challenge ? challenge->name : std::string();
    }
    // The game's place: its challenge's collection, or the free skate location's (empty when this map does not have it).
    std::string game_place() const {
        if (!in_game_) return {};
        if (const ChallengeInfo* challenge = challenge_of(game_type_, location_)) return challenge->name;
        for (std::size_t k = 0; k < location_keys_.size(); ++k)
            if (location_keys_[k] == location_) return location_names_[k];
        return {};
    }
    // Enough skaters are in for the host's Start Challenge.
    bool enough_players() const { return in_game_ && players() >= challenge_min_players(game_type_); }
    // Once each: Coach Frank hints of the session's own events, as HAL ids (TU3: the session went public 826E8878, this
    // player became the host 8270D8C0).
    std::vector<std::string> take_hints() { return std::exchange(hints_, {}); }
    // The game's players for the lobby panel, by slot.
    struct LobbyPlayer {
        std::string name;
        std::uint8_t slot = 0;
        bool local = false, host = false;
        std::uint64_t user_id = 0;
    };
    std::vector<LobbyPlayer> lobby_players() const {
        std::vector<LobbyPlayer> players;
        if (!in_game_) return players;
        players.push_back({nickname_, slot_, true, host_ == user_id_, user_id_});
        for (const auto& [id, remote] : remotes_) players.push_back({remote.name, remote.slot, false, remote.user_id == host_, remote.user_id});
        std::sort(players.begin(), players.end(), [](const LobbyPlayer& a, const LobbyPlayer& b) { return a.slot < b.slot; });
        return players;
    }
    // Everyone in the game, this player first, then by slot.
    std::vector<std::string> player_names() const {
        std::vector<std::string> names;
        if (!in_game_) return names;
        names.push_back(nickname_ + (host_ == user_id_ ? " (host)" : ""));
        std::vector<const Remote*> others;
        for (const auto& [id, remote] : remotes_) others.push_back(&remote);
        std::sort(others.begin(), others.end(), [](const Remote* a, const Remote* b) { return a->slot < b->slot; });
        for (const Remote* remote : others) names.push_back(remote->name + (remote->user_id == host_ ? " (host)" : ""));
        return names;
    }
    // ---- the Online Challenge Map (TU3: Join Public Game / Create Private Game / Move to Challenge) ----
    // An online free skate: at `location` (a district's freeskate_* collection), or with none the fullest public one of
    // this district (Solo Freeskate Here), a new one when there is none. `is_private`: a new game matchmaking never
    // offers (the host opens it with Make Session Public). The game it is in is left. The choice outlives map travel.
    void play_free_skate(std::string location, bool is_private) {
        std::cout << "ONLINE the player chose an online free skate" << (location.empty() ? std::string(" here") : " at " + location) << (is_private ? " (private)" : "") << '\n';
        wish_.kind = Wish::Kind::FreeSkate;
        wish_.name = std::move(location);
        wish_.is_private = is_private;
        rematch();
    }
    // A game of this challenge: a public one that has room, else a new one (`is_private`: always a new, private one).
    void play_challenge(std::string name, bool is_private) {
        std::cout << "ONLINE the player chose " << name << (is_private ? " (private)" : "") << '\n';
        wish_.kind = Wish::Kind::Challenge;
        wish_.name = std::move(name);
        wish_.is_private = is_private;
        rematch();
    }
    // Move to Challenge: the host takes the whole game to this challenge, or to a district's free skate location (the
    // server's RequestChange; in the lobby only). Everyone follows, travelling to its district where they have to.
    bool move_game(const std::string& name) {
        if (!client_ || !in_game_ || host_ != user_id_ || round_loading_ || round_running_ || moving_) return false;
        std::uint8_t type = net::challenge::ONLINE_FREE_SKATE;
        std::uint64_t key = 0;
        if (const ChallengeInfo* challenge = challenge_info(name)) {
            type = challenge->net_type;
            key = challenge->key;
        } else {
            if (hash_)
                each_location([&](const District& district, std::string_view location) {
                    if (location == name) key = free_skate_key(district, location, hash_);
                });
            if (!key) return false;
        }
        if (type == game_type_ && key == location_) return false;
        std::cout << "ONLINE the host moves the game to " << name << '\n';
        client_->send(net::client_message::request_change(type, key));
        return true;
    }
    // A line in the game's text chat (the server relays it to everyone in the game): 1 to 200 printable ASCII characters,
    // none at either end a space (the server drops a connection that sends any other). The server takes it once this
    // player's skater is in the game's world (its frames have started).
    bool send_chat(std::string_view text) {
        if (!client_ || !in_game_ || !chat_enabled_ || !net::valid_chat(text)) return false;
        client_->send(net::client_message::chat(text));
        return true;
    }
    // The server's ChatEnabled: this player's skater is in the game's world (the server holds its recipe and a frame of it), so
    // its lines are relayed from now on; one sent earlier is dropped unseen. The Rust port opens its prompt on the same word.
    bool chat_enabled() const { return in_game_ && chat_enabled_; }
    // The lines for the game's online event log since the last call, oldest first (the HUD's five lines at the top left,
    // FE::OnlineEventLog): a retail event (key = its string id, name = its {0:s}) or a chat line (name = who said it, text = the
    // line, slot = their player slot; this player's own too: the server sends a line back to its sender). text is the line
    // without the game's strings.
    struct Event { std::string key, name, text; bool chat = false; int slot = -1; };
    std::vector<Event> take_events() { return std::exchange(events_, {}); }
    double seconds_in_game() const { return in_game_ ? now_ - joined_at_ : 0.0; }
    // The Player List's host actions (the server's KICK_PLAYER / MAKE_HOST requests, by user id).
    bool kick(std::uint64_t user_id) {
        if (!client_ || !in_game_ || host_ != user_id_ || user_id == user_id_ || !remotes_.contains(user_id)) return false;
        std::cout << "ONLINE the host kicks " << name_of(user_id) << '\n';
        client_->send(net::client_message::game_request(net::request::KICK_PLAYER, user_id));
        return true;
    }
    bool make_host(std::uint64_t user_id) {
        if (!client_ || !in_game_ || host_ != user_id_ || user_id == user_id_ || !remotes_.contains(user_id)) return false;
        std::cout << "ONLINE the host hands the session to " << name_of(user_id) << '\n';
        client_->send(net::client_message::game_request(net::request::MAKE_HOST, user_id));
        return true;
    }
    // Host Actions: Make Session Private / Public.
    bool game_private() const { return in_game_ && attributes_.is_private; }
    bool set_private(bool is_private) {
        if (!client_ || !in_game_ || host_ != user_id_) return false;
        client_->send(net::client_message::game_request(net::request::CHANGE_PRIVATE_STATUS, is_private ? 1 : 0));
        return true;
    }
    // The map (lower-case stem) of what the player asked for; this map's when it is nothing or "here".
    std::string wish_map() const {
        if (wish_.kind == Wish::Kind::Challenge) {
            const ChallengeInfo* challenge = challenge_info(wish_.name);
            return challenge ? challenge->map : map_;
        }
        if (wish_.kind == Wish::Kind::FreeSkate && !wish_.name.empty()) {
            const std::string stem = free_skate_map(wish_.name);
            return stem.empty() ? map_ : stem;
        }
        return map_;
    }
    // ==== skate 3 dlc free skates ==== the place this game is heading to: the game being joined, the host's move, the player's pick,
    // else the game's own place. Travel enters that place's world variant (a park's Full or Empty, online_play Skate3DlcFreeSkate).
    std::string heading_place() const {
        if (pending_join_) return pending_join_->name;
        if (moving_) {
            if (const ChallengeInfo* challenge = challenge_anywhere(moving_->first, moving_->second)) return challenge->name;
            std::string found;
            if (hash_)
                each_location([&](const District& district, std::string_view name) {
                    if (found.empty() && free_skate_key(district, name, hash_) == moving_->second) found = std::string(name);
                });
            if (!found.empty()) return found;
        }
        if (wish_.kind != Wish::Kind::None && !wish_.name.empty()) return wish_.name;
        return game_place();
    }
    // Once: the map the game went to (the host moved it to another district, or the game joined is in one). The caller
    // travels there; the game is kept (configure) and the skater put at its place once that map is up.
    std::optional<std::string> take_travel() { return std::exchange(travel_, std::nullopt); }
    bool travel_pending() const { return travel_.has_value(); } // ==== online ==== Edit Skater is left before it is taken
    // Once per move the host announced: where the game is going (TU3: "Moving to <type>: <challenge>").
    struct Move {
        std::uint8_t net_type = 0;
        std::string name, title_id;
        bool other_district = false;
    };
    std::optional<Move> take_move() { return std::exchange(move_, std::nullopt); }
    // Start Challenge: the host starts the round now. False (with a line for the player) when it cannot start yet.
    bool start_now() {
        if (!client_ || !in_game_ || host_ != user_id_ || game_type_ == net::challenge::ONLINE_FREE_SKATE || round_loading_ || round_running_) return false;
        std::size_t ready = local_started_ ? 1 : 0;
        for (const auto& [id, remote] : remotes_) ready += remote.newest ? 1 : 0;
        if (ready < challenge_min_players(game_type_)) {
            say("Waiting for more skaters: this challenge needs " + std::to_string(challenge_min_players(game_type_)));
            return false;
        }
        std::cout << "ONLINE the host starts the challenge (" << ready << " skaters)\n";
        client_->send(net::client_message::game_request(net::request::START_GAME, 0));
        start_at_ = now_ + 5.0;
        return true;
    }
    // Quit Session: out of the game, still signed in (TU3: back to the offline game, the Online Challenge Map goes on).
    void quit() {
        std::cout << "ONLINE the player quit the session\n";
        wish_ = Wish();
        pending_join_.reset();
        if (in_game_) leave_game();
    }

    // Once after a game was joined (or moved): the name of its location's challenge collection and the player's slot,
    // for the game to put the skater at that location's spawn.
    std::optional<std::pair<std::string, std::uint8_t>> take_arrival() { return std::exchange(arrival_, std::nullopt); }

    // Lines for the player (joins, leaves, chat, connection notices), oldest first.
    std::vector<std::string> take_messages() { return std::exchange(messages_, {}); }

    // ==== online motion ==== The clock the other players' frames are played out on (Playout's local time): this game's FRAME
    // clock, the sum of the frame times its own simulation is fed with (main.cpp `frame_seconds`, the accumulator's), so every
    // skater of a drawn frame is shown at one moment. The Rust port has one clock too: it steps its remotes once a local tick.
    // Before 2026-12-05 the playout read `steady_clock::now()` inside update(), after the frame's own ticks, sound and pose:
    // a frame that ran a tick reached it a millisecond or more later than one that ran none, so above the tick rate (144 or
    // 300 frames a second, where only some frames run a tick) the other players' moment ran ahead and fell back against this
    // game's skater and camera every few frames (user, 2026-12-05: "the player character still looks unsmooth"). Unseen in
    // 30 fps hidden runs, where every frame runs two ticks. SKATE3_ONLINE_WALL_CLOCK=1 gives the old clock back (A/B).
    void frame_time(double seconds) { frame_clock_ += seconds; }
    static bool wall_playout() {
        static const bool on = [] {
            char* text = nullptr;
            std::size_t size = 0;
            const bool set = _dupenv_s(&text, &size, "SKATE3_ONLINE_WALL_CLOCK") == 0 && text && *text == '1';
            std::free(text);
            return set;
        }();
        return on;
    }
    double playout_ticks() const { return (wall_playout() ? now_ : frame_clock_) * 60.0; }
    double frame_clock() const { return frame_clock_; }
    double wall_clock() const { return now_; }
    static bool motion_log() { return frame_log(); } // SKATE3_ONLINE_FRAME_LOG (the game's ONLINE_DRAW lines)

    // Once a displayed frame: what the server said, the lobby choice, keep-alives.
    void update() {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - epoch_).count();
        // This game's own frame took long (a load, a travel, a hitch): the frames that queued up meanwhile all arrive "now" and
        // say nothing of when frames come. The Rust port does not count arrivals while its ticks are held (`paced`); counted,
        // one load left every remote shown two thirds of a second late for minutes (the playout's reserve remembers it).
        held_update_ = now_ > 0.0 && now - now_ > 0.1;
        now_ = now;
        if (!settings_.enabled) return;
        if (loading_ && client_) {
            loading_ = false;
            client_->set_loading(false);
        }
        if (!client_) {
            if (now >= retry_at_ && !offline_until_asked_) start(false);
            return;
        }
        release_test_burst();
        for (net::ClientEvent& event : client_->poll()) {
            if (!client_) return; // a disconnect earlier in the batch ended the connection
            handle(event);
        }
        if (!client_) return;
        // ==== online ==== custom items: what this game asks for, and its own manifest once its look is out (again when what it wears
        // changes, never within two seconds of the last: the server drops one that comes sooner)
        if (items_granted_) {
            items_.tick(now);
            for (auto& request : items_.take_requests()) client_->send(std::move(request));
            if (in_game_ && recipe_once_ && now - items_manifest_at_ >= 2.1)
                if (auto manifest = items_.manifest_due()) {
                    client_->send(std::move(*manifest));
                    items_.manifest_sent();
                    items_manifest_at_ = now;
                    std::cout << "ONLINE custom items: sent this game's manifest (" << items_.local_refs().size() << " items)\n";
                }
        }
        test_extended_rounds();
        // No wish: signed in and offline (the player picks a game in the Online Challenge Map).
        if (signed_in_ && !in_game_ && (wish_.kind != Wish::Kind::None || pending_join_)) matchmake();
        host_start();
        // A changed look (back from Edit Skater with the pause menu still up, so no frame carries it): on its own. The
        // first one of a game goes with the first frames (send_local).
        if (in_game_ && recipe_once_ && !recipe_sent_ && now - recipe_sent_at_ >= 2.0) {
            recipe_sent_ = true;
            recipe_sent_at_ = now;
            client_->send(net::client_message::recipe(local_look_));
            std::cout << "ONLINE sent this game's changed look (" << local_look_.size() << " bytes)" << std::endl;
        }
        // In the character-creator set (Edit Skater, the Free Play picker) the skater has no frames of its own. The others
        // keep seeing it where it stood, as the Rust port's skater idles in the lobby under its editor: the last sample
        // again, standing still, a run of three ticks every twentieth of a second. HOST: the pose is the last one sent,
        // not an idle animation.
        // ==== replay editor online ==== (user, 2026-12-11: the Replay Editor in online free roam) the same while the game is
        // held under the editor (set_held_still): the skater stays where it stood for the others, not a Busy-only blink-out.
        if (in_game_ && (in_scene_ || held_still_) && still_frame_ && recipe_once_ && now - still_sent_ >= 0.05) {
            still_sent_ = now;
            for (std::uint32_t k = 0; k < net::INTERVAL; ++k) {
                net::NetFrame frame = *still_frame_;
                frame.tick = ++wire_tick_;
                run_tick_ = wire_tick_;
                frame.header[net::SPEED_WORD] = float_bits(0.f);
                frame.header[48] = 0xC000u; // local, collidable, not teleported
                const bool ends = wire_tick_ % net::INTERVAL == 0 || run_.size() + 1 >= net::MAX_RUN;
                if (!ends) {
                    frame.pose.reset();
                    frame.camera.clear();
                }
                run_.push_back(std::move(frame));
                if (ends) {
                    client_->send_tick({}, std::exchange(run_, {}));
                    alive_sent_ = now;
                }
            }
        }
        if (in_game_ && now - alive_sent_ >= 0.25) { // no frame went out (paused, a menu up): still here
            client_->send(net::client_message::busy());
            alive_sent_ = now;
        }
    }

    // The local skater at simulation tick count `ticks` (the simulation's own counter; a lower one than before is a
    // respawn): its root, pose on the wire rig, twist ratios (arm, forearm, forearm1, up-leg), board speed, and whether
    // it was just teleported.
    // This game's own camera for the frames (TU3 / the Rust port: CameraMan's frame, CameraPresentation::DoSimSubmit): the
    // camera matrix (rows X = up x at, up, at; then the position) and the frame's vertical field of view in degrees. The
    // other games show it when their view is on this player. Set before send_local; never the camera of a player this
    // game is itself watching.
    // This game's own trick HUD record of the tick (online_hud_record.hpp encode): every frame carries the latest one.
    void set_local_hud(std::vector<std::uint32_t> words) { local_hud_ = std::move(words); }
    // This game's audio record of the tick (online/audio_record.hpp): every frame carries the latest one, and the other
    // games play this skater's board from it.
    void set_local_audio(const net::SkaterAudioRecord& record) { local_audio_ = record; }
    // ==== replay editor online ==== the game is held under the Replay Editor (no ticks, so no frames of its own): update()
    // sends the last sample again, as from the character-creator set.
    void set_held_still(bool held) {
        if (held != held_still_) std::cout << "ONLINE held still " << (held ? "on (Replay Editor: the last sample again)" : "off") << '\n';
        held_still_ = held;
    }
    // ==== online pose rate ==== (Wispp, SKATE3_ONLINE_POSE_RATE_FIX.md; the Rust port's online_tick_frame) the round's state for the
    // frames: while this game's skater plays a round a run spans PLAYING_INTERVAL ticks, and while the others watch it (a turn game's
    // turn) every tick carries the pose and camera, not every third: 60 a second instead of 20. Set before send_local.
    void set_local_round(bool plays, bool followed) { local_plays_ = plays; local_watched_ = plays && followed; }
    void set_local_camera(const Mat4& camera, float fov_degrees) {
        const Quat q = quat_of(camera);
        local_camera_ = {camera[12], camera[13], camera[14], q.x, q.y, q.z, q.w, fov_degrees};
    }
    // send_local would send a frame for this tick (the first frame drawn past a tick, or a teleport): the caller builds the
    // tick's own pose only then.
    bool wants_local(std::uint64_t ticks, bool teleported) const {
        return client_ && in_game_ && (!local_started_ || ticks != local_ticks_ || teleported);
    }
    void send_local(std::uint64_t ticks, const Mat4& root, std::vector<net::Bone> pose, const std::array<float, 4>& twist, float speed, bool teleported) {
        if (!client_ || !in_game_) return;
        if (!local_started_) {
            local_started_ = true;
            local_ticks_ = ticks;
            ++wire_tick_;
        } else if (ticks == local_ticks_ && !teleported) {
            return; // the same tick drawn again
        } else {
            const std::uint64_t advanced = ticks > local_ticks_ ? ticks - local_ticks_ : 1;
            wire_tick_ += static_cast<std::uint32_t>(std::min<std::uint64_t>(advanced, 600));
            local_ticks_ = ticks;
        }
        net::NetFrame frame;
        frame.tick = wire_tick_;
        Quat q = quat_of(root);
        // Rotations stay on the side of the sphere their last ones were on: a receiver that blends two frames' quaternions
        // lane by lane must not meet q and then -q (the same rotation).
        if (last_root_ && last_root_->x * q.x + last_root_->y * q.y + last_root_->z * q.z + last_root_->w * q.w < 0.f) q = {-q.x, -q.y, -q.z, -q.w};
        last_root_ = q;
        frame.header[net::ROOT_WORD + 0] = float_bits(q.x);
        frame.header[net::ROOT_WORD + 1] = float_bits(q.y);
        frame.header[net::ROOT_WORD + 2] = float_bits(q.z);
        frame.header[net::ROOT_WORD + 3] = float_bits(q.w);
        frame.header[net::ROOT_WORD + 4] = float_bits(root[12]);
        frame.header[net::ROOT_WORD + 5] = float_bits(root[13]);
        frame.header[net::ROOT_WORD + 6] = float_bits(root[14]);
        frame.header[net::SPEED_WORD] = float_bits(speed);
        frame.hud = local_hud_;                                         // the trick HUD record (empty before the first scoring tick)
        if (local_audio_) { // the tick's audio record, its positions about the root (the Rust port's relative_to_root)
            auto [floats, words] = net::flatten(net::relative_to_root(*local_audio_, {root[12], root[13], root[14]}));
            frame.audio_floats = std::move(floats);
            frame.audio_words = std::move(words);
        }
        frame.header[47] = 0x0000FF00u;                                // player 0, opaque
        frame.header[48] = 0xC000u | (teleported ? 0x1000u : 0u);      // local, collidable, teleported
        // A run ends in a sample (the tick that carries the pose): every third tick (every second while this skater plays a round),
        // and a teleport and the tick after. While the others watch it, every tick is a sample.
        const std::uint32_t interval = local_plays_ ? net::PLAYING_INTERVAL : net::INTERVAL;
        const bool ends = wire_tick_ % interval == 0 || wire_tick_ / interval != run_tick_ / interval || teleported || last_teleport_ || run_.size() + 1 >= net::MAX_RUN;
        const bool sample = local_watched_ || ends;
        last_teleport_ = teleported;
        run_tick_ = wire_tick_;
        if (frame_log()) { // diagnostic SKATE3_ONLINE_FRAME_LOG: every tick sent, its hips and board in the world (the tick's own, sample or not)
            std::cout << std::setprecision(9) << "ONLINE_SENT tick " << wire_tick_ << " lab " << ticks << " root " << root[12] << ' ' << root[13] << ' ' << root[14];
            if (pose.size() > 25)
                for (const std::size_t bone : {std::size_t(1), std::size_t(25)}) { // the wire's HIPS and SKATEBOARD_ROOT, both on the root
                    const net::Bone& b = pose[bone];
                    const Mat4 world = mul(root, rigid(normalized({b[4], b[5], b[6], b[7]}), b[8], b[9], b[10]));
                    std::cout << (bone == 1 ? " hips " : " board ") << world[12] << ' ' << world[13] << ' ' << world[14];
                }
            if (local_camera_) std::cout << " cam " << (*local_camera_)[0] << ' ' << (*local_camera_)[1] << ' ' << (*local_camera_)[2];
            std::cout << (sample ? " sample" : "") << (teleported ? " teleported" : "") << std::setprecision(6) << '\n';
        }
        if (sample) {
            if (last_pose_.size() == pose.size())
                for (std::size_t k = 0; k < pose.size(); ++k) {
                    const net::Bone& before = last_pose_[k];
                    net::Bone& bone = pose[k];
                    if (before[4] * bone[4] + before[5] * bone[5] + before[6] * bone[6] + before[7] * bone[7] < 0.f)
                        for (std::size_t lane = 4; lane < 8; ++lane) bone[lane] = -bone[lane];
                }
            last_pose_ = pose;
            frame.pose = std::move(pose);
            frame.twist = twist;
            if (local_camera_) { // the rotation on the side of the one last sent, so a receiver blends it the short way
                std::array<float, 8> camera = *local_camera_;
                if (last_camera_ && (*last_camera_)[3] * camera[3] + (*last_camera_)[4] * camera[4] + (*last_camera_)[5] * camera[5] + (*last_camera_)[6] * camera[6] < 0.f)
                    for (std::size_t lane = 3; lane < 7; ++lane) camera[lane] = -camera[lane];
                last_camera_ = camera;
                frame.camera.assign(camera.begin(), camera.end());
            }
        }
        if (sample) still_frame_ = frame; // the last sample: what the others keep seeing while this game is in the set (update)
        if (local_watched_ && !run_.empty()) frame.audio_floats = run_.front().audio_floats; // (the port's rule: a run's later samples carry its first tick's audio floats, no restore blends them: they cost next to nothing)
        run_.push_back(std::move(frame));
        if (!ends) return;
        std::vector<net::Bytes> messages;
        // This game's look (remote_look.hpp: the port's own format, which a Skate 2 game answers with its default skater).
        // Once a game, and again when it changed (Edit Skater, another character); the server drops a recipe that comes
        // less than two seconds after the last, so a changed one waits that long.
        if (!recipe_sent_ && now_ - recipe_sent_at_ >= 2.0) {
            recipe_sent_ = recipe_once_ = true;
            recipe_sent_at_ = now_;
            messages.push_back(net::client_message::recipe(local_look_));
            std::cout << "ONLINE sent this game's look (" << local_look_.size() << " bytes)" << std::endl;
        }
        client_->send_tick(std::move(messages), std::exchange(run_, {}));
        alive_sent_ = now_;
    }

    // ==== online ==== custom items between players (online_items.hpp): the game sets its own items and what it has, and takes what came.
    online_items::Exchange& items() { return items_; }
    bool items_granted() const { return items_granted_; }
    // SKATE3_ONLINE_NO_ITEMS=1 does not ask the server for them (a connection as every build's before them).
    static bool ask_items() {
        static const bool no = [] { char* e = nullptr; std::size_t n = 0; const bool v = _dupenv_s(&e, &n, "SKATE3_ONLINE_NO_ITEMS") == 0 && e && *e == '1'; std::free(e); return v; }();
        return !no;
    }
    // Rebuild a player's skater: an item it wears has come (online_items.hpp). Its look's serial moves on.
    void refresh_look(std::uint64_t user_id) {
        if (const auto look = looks_.find(user_id); look != looks_.end()) look->second.serial = ++look_serial_;
    }

    // This game's own look, as the Recipe message carries it (net::encode_skate3_look). A changed one goes out again.
    void set_local_look(net::Bytes bytes) {
        if (bytes == local_look_) return;
        local_look_ = std::move(bytes);
        recipe_sent_ = false;
    }
    // The Recipe another player sent last (nullptr: none yet). RemoteView::look_serial changes with it.
    const net::Bytes* look(std::uint64_t user_id) const {
        const auto found = looks_.find(user_id);
        return found == looks_.end() ? nullptr : &found->second.bytes;
    }

    // The remote skaters at this moment: each one's frames around the tick on show, blended.
    std::vector<RemoteView> remote_views(double /*frame_seconds: the playout runs on this session's clock*/) {
        std::vector<RemoteView> views;
        for (auto& [user_id, remote] : remotes_) {
            RemoteView view;
            view.puppet = remote.puppet;
            view.user_id = user_id;
            if (const auto look = looks_.find(user_id); look != looks_.end()) view.look_serial = look->second.serial;
            view.name = remote.name;
            view.slot = remote.slot;
            if (round_running_)
                for (std::size_t k = 0; k < round_users_.size(); ++k)
                    if (round_users_[k] == user_id) view.round_index = static_cast<int>(k);
            if (remote.puppet >= 0 && remote.newest && now_ - remote.last_arrival <= 3.0) sample(remote, view);
            else remote.hud_following = false; // frames stopped for three seconds: gone until they come again
            views.push_back(std::move(view));
        }
        return views;
    }

    // Diagnostics for the log.
    std::string status() const {
        if (!settings_.enabled) return "off";
        if (!client_) return "not connected";
        if (!signed_in_) return "connecting to " + server_;
        if (!in_game_) return "signed in as " + nickname_;
        return "in game " + std::to_string(game_) + " with " + std::to_string(remotes_.size()) + " other(s)" + (round_running_ ? ", in a round" : "");
    }

private:
    void say(std::string line) {
        std::cout << "ONLINE " << line << '\n';
        messages_.push_back(std::move(line));
    }

    // Test aids (HOST) for the 0.3.6 extended rounds, as the game's host does them from the menu: SKATE3_ONLINE_TEST_OPTION=
    // <option>:<value> sets a challenge option once, hosting a challenge game in the lobby (1:1 Infinite Rounds on, 2:N Round
    // Lock at round N); SKATE3_ONLINE_TEST_END=<seconds> asks End Challenge that long after the round (re)started.
    void test_extended_rounds() {
        static const std::string option = [] { char* e = nullptr; std::size_t n = 0; std::string v; if (_dupenv_s(&e, &n, "SKATE3_ONLINE_TEST_OPTION") == 0 && e) v = e; std::free(e); return v; }();
        static const double end_after = [] { char* e = nullptr; std::size_t n = 0; double v = -1.0; if (_dupenv_s(&e, &n, "SKATE3_ONLINE_TEST_END") == 0 && e && *e) v = std::atof(e); std::free(e); return v; }();
        if (!option.empty() && !test_option_sent_ && challenge_option_kind() != 0) {
            const auto colon = option.find(':');
            const int kind = std::atoi(option.c_str());
            const int value = colon == std::string::npos ? 1 : std::atoi(option.c_str() + colon + 1);
            if (kind == challenge_option_kind()) test_option_sent_ = set_challenge_option(static_cast<std::uint8_t>(kind), static_cast<std::uint32_t>(std::max(0, value)));
        }
        if (end_after >= 0.0 && end_challenge_offered() && now_ - round_started_at_ >= end_after && !test_end_sent_) test_end_sent_ = end_challenge();
        if (!round_running_) test_end_sent_ = false;
    }

    void start(bool seen) {
        sign_in_seen_ = seen;
        nickname_ = settings_.name;
        if (!net::valid_nickname(nickname_)) {
            std::cout << "ONLINE the name \"" << nickname_ << "\" is not one the server takes (1 to 16 letters, digits, spaces, - _ '): playing as Skater\n";
            nickname_ = net::DEFAULT_NICKNAME;
        }
        server_ = settings_.server.empty() ? std::string(net::default_server()) : settings_.server;
        const net::Build build = net::release_build();
        std::cout << "ONLINE connecting to " << server_ << " as " << nickname_ << " (build " << build.id() << (build.is_development() ? ", no release key: a release server will refuse it" : "") << ")\n";
        client_ = std::make_unique<net::Client>(server_, nickname_, std::string(net::game_version()), build, ask_items());
        items_granted_ = false;
        signed_in_ = in_game_ = false;
        list_requested_ = joined_requested_ = false;
    }

    void stop() {
        client_.reset(); // tells the server and joins the thread
        items_granted_ = false;
        items_.new_game();
        signed_in_ = in_game_ = false;
        remotes_.clear();
        looks_.clear();
        reset_local();
        round_loading_ = false;
        end_round();
    }

    void reset_local() {
        run_.clear();
        last_pose_.clear();
        last_root_.reset();
        recipe_sent_ = recipe_once_ = false;
        still_frame_.reset();
        local_started_ = false;
        last_teleport_ = false;
    }

    void leave_game() {
        if (client_) client_->send(net::client_message::leave_game());
        if (client_) client_->cancel_uploads(); // ==== online ==== custom items: the server ends them with the game
        items_.new_game();
        in_game_ = false;
        remotes_.clear();
        looks_.clear();
        reset_local();
        list_requested_ = joined_requested_ = false;
        round_loading_ = false;
        end_round();
    }

    // ---- challenges ----
    const ChallengeInfo* challenge_of(std::uint8_t net_type, std::uint64_t key) const {
        for (const ChallengeInfo& c : challenges_)
            if (c.net_type == net_type && c.key == key && c.map == map_) return &c;
        return nullptr;
    }
    // The same on any district's map (a game that is moving, or one to travel to).
    const ChallengeInfo* challenge_anywhere(std::uint8_t net_type, std::uint64_t key) const {
        for (const ChallengeInfo& c : challenges_)
            if (c.net_type == net_type && c.key == key) return &c;
        return nullptr;
    }
    // The challenge the player asked for, when this map has it (another district's: the caller travels there first).
    const ChallengeInfo* wanted() {
        if (wish_.kind != Wish::Kind::Challenge) return nullptr;
        bool known = false;
        for (const ChallengeInfo& c : challenges_)
            if (c.name == wish_.name) {
                if (c.map == map_) return &c;
                known = true;
            }
        if (!known && !wanted_warned_) {
            wanted_warned_ = true;
            std::cout << "ONLINE the challenge \"" << wish_.name << "\" is not one this build plays online: staying offline\n";
            say("That challenge is not one this game plays online");
            wish_ = Wish();
        }
        return nullptr;
    }
    // Whether a game of this type at this key is somewhere this map has.
    bool place_known(std::uint8_t net_type, std::uint64_t key) const {
        if (net_type == net::challenge::ONLINE_FREE_SKATE) return std::find(location_keys_.begin(), location_keys_.end(), key) != location_keys_.end();
        return challenge_of(net_type, key) != nullptr;
    }
    void end_round() {
        if (round_running_) {
            RoundEvent event;
            event.kind = RoundEvent::Kind::Ended;
            round_events_.push_back(std::move(event));
        }
        round_running_ = round_complete_sent_ = round_all_complete_ = round_results_sent_ = false;
        round_users_.clear();
        round_names_.clear();
        round_result_.reset();
        round_start_.reset();
        round_load_.reset();
        round_facts_.clear();
        start_at_ = 0.0;
    }
    void send_results() {
        if (!client_ || !round_running_ || !round_all_complete_ || round_results_sent_) return;
        round_results_sent_ = true;
        client_->send(net::client_message::results(round_result_.value_or(net::GameResult{})));
    }
    // HOST: as the game's host, start the challenge once enough skaters are in the world (their frames arrive) and
    // nobody is still arriving. TU3's host starts it from the lobby screen, which the port does not have yet.
    void host_start() {
        if (!client_ || !in_game_ || round_loading_ || round_running_ || host_ != user_id_ || settings_.start_seconds <= 0.0 || game_type_ == net::challenge::ONLINE_FREE_SKATE) {
            start_at_ = 0.0;
            return;
        }
        std::size_t ready = local_started_ ? 1 : 0;
        for (const auto& [id, remote] : remotes_) ready += remote.newest ? 1 : 0;
        const std::size_t needed = settings_.start_alone ? challenge_min_players(game_type_) : std::max<std::size_t>(2, challenge_min_players(game_type_));
        // A countdown once announced runs on while someone's frames lapse (a skater loading, a moment's loss): it used to
        // start over and announce itself again each time, which flashed "The challenge starts in 15 seconds" over and over.
        if (ready < needed || ready != remotes_.size() + 1) return;
        if (start_at_ == 0.0) {
            start_at_ = now_ + settings_.start_seconds;
            say("The challenge starts in " + std::to_string(static_cast<int>(settings_.start_seconds + 0.5)) + " seconds");
        } else if (now_ >= start_at_) {
            std::cout << "ONLINE asking the server to start the challenge (" << ready << " skaters)\n";
            client_->send(net::client_message::game_request(net::request::START_GAME, 0));
            start_at_ = now_ + 5.0; // asked again if the server did not take it (someone was not in the world yet)
        }
    }

    // The player chose something else: out of the game, and matchmaking starts over.
    void rematch() {
        wanted_warned_ = false;
        pending_join_.reset();
        if (in_game_) leave_game();
        lobbies_.reset();
        matchmake_at_ = 0.0;
        list_requested_ = joined_requested_ = false;
    }
    // The map of a district's free skate location (its collection's name); empty when it is not one.
    static std::string free_skate_map(std::string_view location) {
        std::string map;
        each_location([&](const District& district, std::string_view name) {
            if (name == location) map = std::string(district.map_stem);
        });
        return map;
    }
    // The map a game of this type at this key is on; empty when this build has no such place.
    std::string map_of(std::uint8_t net_type, std::uint64_t key) const {
        if (net_type == net::challenge::ONLINE_FREE_SKATE) {
            std::string map;
            if (hash_)
                each_location([&](const District& district, std::string_view name) {
                    if (free_skate_key(district, name, hash_) == key) map = std::string(district.map_stem);
                });
            return map;
        }
        const ChallengeInfo* challenge = challenge_anywhere(net_type, key);
        return challenge ? challenge->map : std::string();
    }

    // Finds the game the player asked for: the one picked in the session list; a game of the chosen challenge; an online
    // free skate at the chosen location, or the fullest public one in this district (a new one at the district's first
    // location when there is none).
    void matchmake() {
        if (now_ < matchmake_at_) return;
        if (pending_join_ && pending_join_->map == map_) { // the game the player picked in the browser
            if (joined_requested_) {
                if (now_ - join_at_ > 10.0) { // no answer: back to the usual choice
                    joined_requested_ = false;
                    pending_join_.reset();
                }
                return;
            }
            joined_requested_ = true;
            join_at_ = now_;
            std::cout << "ONLINE joining game " << pending_join_->game << " (picked: " << pending_join_->name << ")\n";
            client_->send(net::client_message::join_lobby(pending_join_->game));
            return;
        }
        if (pending_join_) return; // its map is loading
        if (wish_.kind == Wish::Kind::Challenge) { // a game of that challenge, or a new one
            const ChallengeInfo* challenge = wanted();
            if (!challenge) return; // its district's map is loading (or it is not a challenge this build plays)
            if (joined_requested_) {
                if (now_ - join_at_ > 10.0) joined_requested_ = false; // no answer: ask again
                return;
            }
            joined_requested_ = true;
            join_at_ = now_;
            net::PlayNow play;
            play.mode = net::PlayNowMode::Custom;
            play.challenge_type = challenge->net_type;
            play.challenge_key = challenge->key;
            play.fallback_key = challenge->key;
            play.is_private = wish_.is_private;
            play.game_version = std::string(net::game_version());
            std::cout << "ONLINE " << (wish_.is_private ? "making a private game of " : "looking for a game of ") << challenge->name << " (type " << int(challenge->net_type) << ")\n";
            client_->send(net::client_message::play_now_request(play));
            return;
        }
        if (wish_.kind != Wish::Kind::FreeSkate) return;
        if (!wish_.name.empty() || wish_.is_private) { // the location the player picked (private: a new game there)
            std::uint64_t key = 0;
            if (wish_.name.empty()) {
                if (location_keys_.empty()) return;
                key = location_keys_.front();
            } else {
                for (std::size_t k = 0; k < location_names_.size(); ++k)
                    if (location_names_[k] == wish_.name) key = location_keys_[k];
                if (!key) return; // its district's map is loading
            }
            if (joined_requested_) {
                if (now_ - join_at_ > 10.0) joined_requested_ = false; // no answer: ask again
                return;
            }
            joined_requested_ = true;
            join_at_ = now_;
            net::PlayNow play;
            play.mode = net::PlayNowMode::Freeskate;
            play.challenge_type = net::challenge::ONLINE_FREE_SKATE;
            play.challenge_key = key;
            play.fallback_key = key;
            play.is_private = wish_.is_private;
            play.game_version = std::string(net::game_version());
            std::cout << "ONLINE " << (wish_.is_private ? "making a private free skate" : "looking for a free skate") << (wish_.name.empty() ? std::string(" here") : " at " + wish_.name) << '\n';
            client_->send(net::client_message::play_now_request(play));
            return;
        }
        if (location_keys_.empty()) return;
        if (!list_requested_) {
            list_requested_ = true;
            list_at_ = now_;
            client_->send(net::client_message::list_lobbies());
            return;
        }
        if (joined_requested_) {
            if (now_ - join_at_ > 10.0) list_requested_ = joined_requested_ = false; // no answer: ask again
            return;
        }
        if (!lobbies_ && now_ - list_at_ < 5.0) return; // the list is on its way
        std::optional<net::LobbyInfo> best;
        if (lobbies_)
            for (const net::LobbyInfo& lobby : *lobbies_) {
                if (lobby.challenge_type != net::challenge::ONLINE_FREE_SKATE || lobby.players >= lobby.max_players) continue;
                if (std::find(location_keys_.begin(), location_keys_.end(), lobby.challenge_key) == location_keys_.end()) continue;
                if (!best || lobby.players > best->players) best = lobby;
            }
        lobbies_.reset();
        joined_requested_ = true;
        join_at_ = now_;
        if (best) {
            std::cout << "ONLINE joining game " << best->game << " (" << int(best->players) << " player(s))\n";
            client_->send(net::client_message::join_lobby(best->game));
        } else {
            net::PlayNow play;
            play.mode = net::PlayNowMode::Freeskate;
            play.challenge_type = net::challenge::ONLINE_FREE_SKATE;
            play.challenge_key = location_keys_.front();
            play.fallback_key = location_keys_.front();
            play.game_version = std::string(net::game_version());
            std::cout << "ONLINE no free skate here yet: matchmaking at the district's first location\n";
            client_->send(net::client_message::play_now_request(play));
        }
    }

    void arrive() {
        if (const ChallengeInfo* challenge = challenge_of(game_type_, location_)) {
            arrival_ = std::make_pair(challenge->name, slot_);
            return;
        }
        for (std::size_t k = 0; k < location_keys_.size(); ++k)
            if (location_keys_[k] == location_) arrival_ = std::make_pair(location_names_[k], slot_);
    }

    Remote* remote(std::uint64_t user_id) {
        const auto found = remotes_.find(user_id);
        return found == remotes_.end() ? nullptr : &found->second;
    }

    void add_remote(const net::PlayerInfo& player) {
        if (player.user_id == user_id_) return;
        Remote& remote = remotes_[player.user_id];
        remote = Remote();
        remote.user_id = player.user_id;
        remote.slot = player.slot;
        remote.name = player.name;
        std::array<bool, max_remotes> taken{};
        for (const auto& [id, other] : remotes_)
            if (other.puppet >= 0) taken[static_cast<std::size_t>(other.puppet)] = true;
        for (std::size_t k = 0; k < max_remotes; ++k)
            if (!taken[k]) {
                remote.puppet = static_cast<int>(k);
                break;
            }
    }

    int slot_of(std::uint64_t user_id) const { // ==== chat box ==== the name's colour
        if (user_id == user_id_) return slot_;
        const auto found = remotes_.find(user_id);
        return found == remotes_.end() ? -1 : found->second.slot;
    }
    std::string name_of(std::uint64_t user_id) const {
        if (user_id == user_id_) return nickname_;
        const auto found = remotes_.find(user_id);
        return found == remotes_.end() ? std::string("A skater") : found->second.name;
    }

    // Test aid (HOST): env SKATE3_ONLINE_TEST_BURST=<milliseconds> hands the remote players' frames over in bursts that far
    // apart, as a link with that much jitter delivers them, so the playout can be watched under late runs on a local server.
    // Diagnostic: SKATE3_ONLINE_FRAME_LOG set logs every remote frame received and every moment shown (ONLINE_FRAME lines).
    static bool frame_log() {
        static const bool on = [] {
            char* text = nullptr;
            std::size_t size = 0;
            const bool set = _dupenv_s(&text, &size, "SKATE3_ONLINE_FRAME_LOG") == 0 && text && *text;
            std::free(text);
            return set;
        }();
        return on;
    }
    static double test_burst_seconds() {
        static const double seconds = [] {
            char* text = nullptr;
            std::size_t size = 0;
            double value = 0.0;
            if (_dupenv_s(&text, &size, "SKATE3_ONLINE_TEST_BURST") == 0 && text && *text) value = std::max(0.0, std::atof(text)) / 1000.0;
            std::free(text);
            return value;
        }();
        return seconds;
    }
    void release_test_burst() {
        if (test_held_.empty() || now_ < test_release_) return;
        test_release_ = now_ + test_burst_seconds();
        test_releasing_ = true;
        for (auto& held : std::exchange(test_held_, {})) handle(held);
        test_releasing_ = false;
    }
    void handle(net::ClientEvent& event) {
        using Kind = net::ClientEvent::Kind;
        switch (event.kind) {
        case Kind::SignedIn:
            signed_in_ = true;
            user_id_ = event.user_id;
            items_granted_ = event.grant && event.grant->items(); // ==== online ==== custom items
            std::cout << "ONLINE custom items: " << (!ask_items() ? "not asked for (SKATE3_ONLINE_NO_ITEMS)" : items_granted_ ? "this server carries them" : "this server does not carry them") << '\n';
            std::cout << "ONLINE signed in as " << nickname_ << '\n'; // no line on the screen: the EA Nation popup closes
            sign_in_seen_ = false;
            // What this game reports of its physics. The protocol has no field for a player's physics (the Rust port's
            // skate3_physics flag never leaves its own game, and the frames' audio record leaves it out), so Skate 3's
            // physics show where the wire carries them: the skater's frames are this simulation's, and the tricks in a
            // challenge's facts are named by Skate 3's trick keys (online_challenge.hpp).
            std::cout << "ONLINE physics: Skate 3, always (this game has no other; no protocol field names a player's physics, a challenge's facts carry Skate 3 trick keys)\n";
            { // what this build can play: the server offers it no other game (and nobody a game it cannot play)
                std::vector<std::uint64_t> keys;
                if (hash_) each_location([&](const District& district, std::string_view name) { keys.push_back(free_skate_key(district, name, hash_)); });
                for (const ChallengeInfo& c : challenges_) keys.push_back(c.key);
                client_->send(net::client_message::content(keys));
            }
            break;
        case Kind::Disconnected: {
            const net::Disconnect& why = event.disconnect;
            std::string line = "Disconnected from the server";
            double retry = 20.0;
            switch (why.kind) {
            case net::Disconnect::Kind::Unreachable: line = "The online server did not answer"; break;
            case net::Disconnect::Kind::Refused:
                line = why.code == net::refuse::BUILD || why.code == net::refuse::VERSION ? "This build does not match the server's version" : "The online server is full";
                retry = 120.0;
                break;
            case net::Disconnect::Kind::Closed:
                if (why.code == net::leave::KICKED_FOR_NICKNAME) {
                    line = "Nickname not permitted";
                    retry = 1e12;
                } else if (why.code == net::leave::KICKED_BY_HOST) {
                    line = "You were kicked from the game";
                } else if (why.code == net::leave::KICKED_FOR_INACTIVITY) {
                    line = "Removed from the game for inactivity";
                }
                break;
            case net::Disconnect::Kind::TimedOut: line = "Lost the connection to the server"; break;
            case net::Disconnect::Kind::Network: line = "No connection: " + why.text; break;
            }
            std::cout << "ONLINE disconnected (kind " << int(why.kind) << ", code " << int(why.code) << "): " << line << '\n';
            if (signed_in_) { // the connection was lost: TU3's popup 0x4A
                sign_in_notice_ = "ID_ONLINE_DISCONNECT_FROM_EA_SERVER";
            } else if (sign_in_seen_) { // the sign-in failed: the Rust port's notices (online_menu.rs notice_text)
                if (why.kind == net::Disconnect::Kind::Refused && (why.code == net::refuse::BUILD || why.code == net::refuse::VERSION))
                    sign_in_notice_ = "#Your game doesn't match the server's version. Update the game to play online.";
                else if (why.kind == net::Disconnect::Kind::Closed && why.code == net::leave::KICKED_FOR_NICKNAME)
                    sign_in_notice_ = "#Nickname not permitted.";
                else // (user, 2026-11-27: "if it fails give the popup as saying like failed to connect to ea nation")
                    sign_in_notice_ = "ID_ONLINE_SIGN_IN_FAILED_XBOX2"; // "Failed to sign in to EA Nation, please try again later."
            }
            stop();
            retry_at_ = now_ + retry;
            // ==== EA Nation sign-in ==== a game the player signs in (wait_for_player) does not sign in again by itself after a
            // failed sign-in or a lost connection: the popup said so, and the player picks something online to sign in again
            // (TU3's ID_ONLINE_DISCONNECT_NO_NETWORK_CABLE: "sign back into EA Nation in the pause menu"). Scripted runs retry.
            if (player_signs_in_) offline_until_asked_ = true;
            break;
        }
        case Kind::Frame:
            if (test_burst_seconds() > 0.0 && !test_releasing_) { // test aid: the frame waits for the next burst
                test_held_.push_back(std::move(event));
                break;
            }
            if (Remote* from = remote(event.user_id)) {
                from->last_arrival = now_;
                const std::uint32_t tick = event.frame.tick;
                if (from->newest && tick + 600 < *from->newest) { // its count began again
                    from->frames.clear();
                    from->newest.reset();
                    from->playout = {};
                    from->last_run_end.reset();
                    from->hud_following = false;
                    from->audio_following = false;
                }
                if (!from->newest || *from->newest < tick) from->newest = tick;
                if (frame_log()) // diagnostic SKATE3_ONLINE_FRAME_LOG: every frame received, as it came
                    std::cout << "ONLINE_FRAME in " << from->name << " tick " << tick << " at " << playout_ticks() << " root "
                              << bits_float(event.frame.header[net::ROOT_WORD + 4]) << ' ' << bits_float(event.frame.header[net::ROOT_WORD + 5]) << ' '
                              << bits_float(event.frame.header[net::ROOT_WORD + 6]) << " flags " << std::hex << event.frame.header[48] << std::dec
                              << (event.frame.pose ? " pose" : "") << (event.run_end ? " run_end" : "") << (held_update_ || loading_ ? " held" : "") << '\n';
                if (held_update_ || loading_) from->playout.held(tick);
                else from->playout.arrived(playout_ticks(), tick);
                if (event.run_end && (!from->last_run_end || Playout::tick_before(*from->last_run_end, tick))) {
                    // The spacing of the sender's runs (2 or 3 ticks); a wider one is a loss, a tick's a teleport's.
                    if (from->last_run_end)
                        if (const std::uint32_t spacing = tick - *from->last_run_end; spacing >= 2 && spacing <= 3) from->playout.allowance = spacing;
                    from->last_run_end = tick;
                }
                from->frames[tick] = std::move(event.frame);
                while (from->frames.size() > 600) from->frames.erase(from->frames.begin());
            }
            break;
        case Kind::Facts:
            if (round_running_) {
                const auto found = std::find(round_users_.begin(), round_users_.end(), event.user_id);
                if (found == round_users_.end()) break;
                RoundFacts facts;
                facts.index = static_cast<int>(found - round_users_.begin());
                facts.tick = event.message.tick;
                facts.stint = event.message.stint;
                facts.notes = std::move(event.message.notes);
                facts.data = std::move(event.message.data);
                round_facts_.push_back(std::move(facts));
            }
            break;
        case Kind::Message: message(event.message); break;
        case Kind::Item: item_message(event.item); break;
        }
    }

    // ==== online ==== custom items (online_items.hpp): another player's manifest, the server asking for one of this game's items, the
    // chunks of an item this game asked for, or the end of such a request without it.
    void item_message(const net::items::ServerItemMessage& m) {
        using K = net::items::ServerItemMessage::Kind;
        switch (m.kind) {
        case K::Manifest:
            if (m.user_id != user_id_) {
                std::cout << "ONLINE custom items of " << name_of(m.user_id) << ": " << m.items.size() << '\n';
                items_.manifest(m.user_id, m.items);
            }
            break;
        case K::Upload:
            if (const auto bytes = items_.upload(m.hash)) {
                client_->upload_item(m.hash, bytes);
                std::cout << "ONLINE custom item " << online_items::hash_text(m.hash).substr(0, 8) << ": the server asked for it (" << bytes->size() << " bytes)\n";
            }
            break;
        case K::Chunk: items_.chunk(m); break;
        case K::Unavailable: items_.unavailable(m.hash); break;
        }
    }

    void message(const net::ServerMessage& m) {
        using Kind = net::ServerMessage::Kind;
        switch (m.kind) {
        case Kind::Lobbies:
            lobbies_ = m.lobbies;
            {
                Listings out;
                out.asked_by_player = browse_by_player_;
                for (const net::LobbyInfo& lobby : m.lobbies) {
                    if ((in_game_ && lobby.game == game_) || lobby.players >= lobby.max_players) continue;
                    Listing listing;
                    listing.game = lobby.game;
                    listing.net_type = lobby.challenge_type;
                    listing.players = lobby.players;
                    listing.max_players = lobby.max_players;
                    listing.in_progress = lobby.phase != net::Phase::LobbySkate;
                    listing.names = lobby.names;
                    if (lobby.challenge_type == net::challenge::ONLINE_FREE_SKATE) {
                        if (!hash_) continue;
                        each_location([&](const District& district, std::string_view name) {
                            if (free_skate_key(district, name, hash_) != lobby.challenge_key) return;
                            listing.name = std::string(name);
                            listing.map = std::string(district.map_stem);
                            if (const std::string title = free_skate_title(name); !title.empty()) listing.title_id = "#" + title;
                        });
                    } else {
                        for (const ChallengeInfo& c : challenges_)
                            if (c.net_type == lobby.challenge_type && c.key == lobby.challenge_key) {
                                listing.name = c.name;
                                listing.title_id = c.title_id;
                                listing.map = c.map;
                            }
                    }
                    if (!listing.map.empty()) out.games.push_back(std::move(listing)); // else: somewhere this build does not have
                }
                std::stable_sort(out.games.begin(), out.games.end(), [](const Listing& a, const Listing& b) { return a.players > b.players; });
                if (out.games.size() != sessions_.size() || browse_requested_) std::cout << "ONLINE " << out.games.size() << " other game(s) to join of " << m.lobbies.size() << " listed\n";
                sessions_ = out.games;
                ++sessions_heard_;
                if (std::exchange(browse_requested_, false)) listings_ = std::move(out);
            }
            break;
        case Kind::PlayNowResult:
            if (m.code != net::play_now::JOINED) {
                std::cout << "ONLINE matchmaking result " << int(m.code) << '\n';
                if (std::exchange(code_join_, false)) // ==== lobby codes ==== the Rust port's texts (online_menu.rs code_join_text)
                    say(m.code == net::play_now::NO_MATCH         ? "No lobby has that code. Check the code and try again."
                        : m.code == net::play_now::FULL           ? "That lobby is full."
                        : m.code == net::play_now::REFUSED        ? "That lobby plays another version of the game, or content your game doesn't have."
                        : m.code == net::play_now::TOO_MANY_TRIES ? "Too many codes tried. Wait a few seconds, then try again."
                        : m.code == net::play_now::BUSY           ? "That lobby is in a freeskate activity. Try again once it ends."
                                                                  : "Unable to join that lobby.");
                else if (pending_join_) say(m.code == net::play_now::FULL ? "ID_SIDEKICK_ONLINE_SESSION_FULL_ERROR" : "That game is gone");
                pending_join_.reset();
                list_requested_ = joined_requested_ = false; // the game went: look again, not at once
                matchmake_at_ = now_ + 3.0;
            }
            break;
        case Kind::GameJoined: {
            in_game_ = true;
            items_.new_game(); // ==== online ==== custom items: the new game's manifests come after it
            items_manifest_at_ = -10.0;
            infinite_rounds_ = false; // ==== online 0.3.6 ==== the server says the game's options after GameJoined
            custom_physics_ = custom_physics_known_ = false;
            lobby_code_ = 0; // ==== lobby codes ==== the host hears it after this
            code_join_ = false;
            round_lock_ = 0;
            chat_enabled_ = false; // the server says ChatEnabled once this player's skater is in the new game's world
            pending_join_.reset();
            joined_at_ = now_;
            game_ = m.game;
            slot_ = m.slot;
            host_ = m.host;
            location_ = m.attributes.challenge_key;
            game_type_ = m.attributes.challenge_type;
            attributes_ = m.attributes;
            remotes_.clear();
            looks_.clear();
            reset_local();
            round_loading_ = false;
            end_round();
            for (const net::PlayerInfo& player : m.players) add_remote(player);
            std::cout << "ONLINE joined game " << m.game << " (type " << int(game_type_) << ", phase " << int(m.phase) << ") in slot " << int(m.slot) << " with " << remotes_.size() << " other player(s)" << (host_ == user_id_ ? ", as its host" : "") << '\n';
            {
                // No line for the player: the lobby panel (TU3's "Challenge Lobby" / "Freeskate" leaderboard HUD) shows the game and
                // who is in it.
                const ChallengeInfo* challenge = challenge_anywhere(game_type_, location_);
                std::cout << "ONLINE " << (challenge ? "online challenge " + challenge->name : std::string("online free skate")) << ": " << remotes_.size() + 1 << " skater(s)\n";
            }
            moving_.reset();
            if (place_known(game_type_, location_)) {
                arrive();
            } else if (const std::string to = map_of(game_type_, location_); !to.empty()) {
                travel_ = to; // another district: the game is kept, the caller travels there (configure puts the skater at it)
            } else {
                say("That game is somewhere this game does not have");
                leave_game();
            }
            break;
        }
        case Kind::PlayerJoin:
            if (!m.players.empty()) {
                add_remote(m.players[0]);
                std::cout << "ONLINE " << m.players[0].name << " has joined\n";
                // The Rust port's log: one who joins during the local player's round waits in the pre-game lobby (its own line).
                if (round_running_) events_.push_back({"", m.players[0].name, m.players[0].name + " has joined pre-game lobby."});
                else events_.push_back({"ID_ONLINE_EVENT_JOIN_SKATER", m.players[0].name, m.players[0].name + " joined."}); // "{0:s} joined."
            }
            break;
        case Kind::PlayerLeave: {
            // The Rust port's log: a round's players never hear of a member who waited in the pre-game lobby.
            const bool apart = round_running_ && std::find(round_users_.begin(), round_users_.end(), m.user_id) == round_users_.end();
            player_left_round(m.user_id);
            if (remote(m.user_id)) {
                const std::string who = name_of(m.user_id);
                std::cout << "ONLINE " << who << (m.code == net::leave::QUIT ? " has left" : m.code == net::leave::KICKED_BY_HOST ? " was kicked" : " lost connection") << '\n';
                if (apart) {}
                else if (m.code == net::leave::QUIT) events_.push_back({"ID_ONLINE_EVENT_LEAVE", who, who + " left."}); // "{0:s} left."
                else events_.push_back({"", who, who + (m.code == net::leave::KICKED_BY_HOST ? " was kicked." : " lost connection.")});
                remotes_.erase(m.user_id);
                looks_.erase(m.user_id);
            }
            items_.leave(m.user_id);
            break;
        }
        case Kind::Kicked:
            say(m.code == net::leave::KICKED_FOR_INACTIVITY ? "Removed from the game: 5 second challenge timeout"
                : m.code == net::leave::KICKED_FOR_IDLE   ? "Removed from the game: 60 second inactivity timeout"
                : m.code == net::leave::KICKED_FOR_ITEMS  ? "Removed from the game: custom item data the server refused"
                                                          : "You were kicked from the game");
            in_game_ = false;
            remotes_.clear();
            looks_.clear();
            reset_local();
            round_loading_ = false;
            end_round();
            wish_ = Wish(); // not straight back in: offline until the player picks a game again
            pending_join_.reset();
            break;
        case Kind::ChatEnabled: chat_enabled_ = true; break;
        case Kind::ChallengeOption: // 0.3.6: the host's Challenge Options (SSO online_challenge_option; the log lines OC:104-114)
            if (m.code == net::option::INFINITE_ROUNDS) {
                if (infinite_rounds_ != (m.value != 0) && in_game_)
                    events_.push_back({"", "", m.value != 0 ? "The host has enabled infinite rounds." : "The host has disabled infinite rounds."});
                infinite_rounds_ = m.value != 0;
            } else if (m.code == net::option::ROUND_LOCK) {
                if (round_lock_ != m.value && in_game_)
                    events_.push_back({"", "", m.value ? "The host has locked every round to round " + std::to_string(m.value) + "." : "The host has turned the round lock off."});
                round_lock_ = static_cast<std::uint32_t>(m.value);
            } else if (m.code == net::option::CUSTOM_PHYSICS) { // ==== custom physics ====
                if (custom_physics_ != (m.value != 0) && in_game_)
                    events_.push_back({"", "", m.value != 0 ? "The host has allowed custom physics." : "The host has turned custom physics off."});
                custom_physics_ = m.value != 0;
                custom_physics_known_ = true;
            }
            std::cout << "ONLINE challenge option " << int(m.code) << " = " << m.value << '\n';
            break;
        case Kind::ChallengeEnded:
            challenge_ended_ = challenge_end_event_ = true;
            if (in_game_) events_.push_back({"", "", "The host has ended the challenge."});
            std::cout << "ONLINE the host ended the challenge\n";
            break;
        case Kind::ChallengeJoining:
            joining_wanted_ = true;
            std::cout << "ONLINE a player waits to join the challenge in play\n"; // (a Spot Battle; since 0.3.7 a 1-Up too)
            break;
        case Kind::LobbyCode: // 0.3.7: the game's six-digit code, told to its host (shown under Host Actions alone: a line on screen would give a private game away on a stream)
            lobby_code_ = m.lobby_code;
            std::cout << "ONLINE this game's lobby code: " << m.lobby_code << '\n';
            break;
        case Kind::ChallengeCarry:
            carry_ = m.data;
            std::cout << "ONLINE the next challenge starts from a carried state (" << m.data.size() << " bytes)\n";
            break;
        case Kind::Chat: // into the event log (take_events), as the Rust port's: a line the game's prompt cannot make is not shown
            if (net::valid_chat(m.text)) {
                std::cout << "ONLINE chat [" << name_of(m.user_id) << "]: " << m.text << '\n';
                events_.push_back({"", name_of(m.user_id), m.text, true, slot_of(m.user_id)});
            }
            break;
        case Kind::HostChanged:
            if (m.user_id == user_id_ && host_ != user_id_) hints_.push_back("ID_ONLINE_CHALLENGE_YOU_ARE_HOST");
            // The log names a new host (the Rust port's ID_ONLINE_EVENT_HOST_CHANGE; TU3's string: "{0:s} is now the host").
            if (in_game_ && host_ != m.user_id) events_.push_back({"ID_ONLINE_EVENT_ADMIN_TRANSFER", name_of(m.user_id), name_of(m.user_id) + " is now the host"});
            host_ = m.user_id;
            break;
        case Kind::GameChange: {
            // ==== online 0.3.6 ==== the challenge changes: the round lock goes with the old one. A change to the challenge the game
            // is at keeps it, as the server (RequestChange) and the Rust port's online_game_change do: until 2026-12-07 this game
            // dropped it at every change, and then loaded its 1-Up unlocked under a server and other games that had it locked.
            if (m.challenge_type != game_type_ || m.challenge_key != location_) round_lock_ = 0;
            // The host moves the game (TU3: "Session is moving to a new location"). A place of this map is fine; one of
            // another district is travelled to, the game kept (take_travel); anything else this build does not have.
            const std::string to = map_of(m.challenge_type, m.challenge_key);
            if (to.empty()) {
                say("The host moved the game to a challenge this game does not have (a challenge pack, custom map or DLC it lacks)");
                std::cout << "ONLINE (the move was to type " << int(m.challenge_type) << " key " << m.challenge_key << ")\n";
                leave_game();
                wish_ = Wish();
                break;
            }
            moving_ = std::make_pair(m.challenge_type, m.challenge_key);
            Move move;
            move.net_type = m.challenge_type;
            move.other_district = to != map_;
            if (const ChallengeInfo* challenge = challenge_anywhere(m.challenge_type, m.challenge_key)) {
                move.name = challenge->name;
                move.title_id = challenge->title_id;
            }
            move_ = std::move(move);
            std::cout << "ONLINE the game is moving (type " << int(m.challenge_type) << ", map " << to << ")\n";
            if (to != map_) travel_ = to;
            break;
        }
        case Kind::GameAttributes: {
            const bool moved = m.attributes.challenge_key != location_ || m.attributes.challenge_type != game_type_;
            if (moved) round_lock_ = 0; // ==== online 0.3.6 ==== another 1-Up has other starts (the server does the same)
            location_ = m.attributes.challenge_key;
            game_type_ = m.attributes.challenge_type;
            attributes_ = m.attributes;
            moving_.reset();
            if (wish_.kind != Wish::Kind::None && moved) { // the wish follows the game (a lost connection comes back to it)
                if (const ChallengeInfo* challenge = challenge_anywhere(game_type_, location_)) {
                    wish_.kind = Wish::Kind::Challenge;
                    wish_.name = challenge->name;
                } else {
                    wish_.kind = Wish::Kind::FreeSkate;
                    wish_.name.clear();
                    if (hash_)
                        each_location([&](const District& district, std::string_view name) {
                            if (free_skate_key(district, name, hash_) == location_) wish_.name = std::string(name);
                        });
                }
            }
            if (place_known(game_type_, location_)) {
                if (moved) arrive(); // the host moved the game within this district
            } else if (const std::string to = map_of(game_type_, location_); !to.empty()) {
                travel_ = to; // not on its way there yet (the announcement was missed)
            } else {
                leave_game();
                wish_ = Wish();
            }
            break;
        }
        case Kind::PrivacyChanged:
            attributes_.is_private = m.is_private;
            // TU3's lines here are ID_ONLINE_HELPER_MESSAGE_SESSION_PUBLIC / _PRIVATE in the Coach Frank box. The private one
            // tells the player to invite through the contacts menu, which this port's servers do not have: a plain line.
            // The log, as the Rust port's: "{0:s} has made the session private." / "... public." with the host's name.
            if (in_game_) events_.push_back({m.is_private ? "ID_ONLINE_EVENT_PRIVATE_SESSION" : "ID_ONLINE_EVENT_PUBLIC_SESSION", name_of(host_),
                                             name_of(host_) + (m.is_private ? " has made the session private." : " has made the session public.")});
            if (!m.is_private) hints_.push_back("ID_ONLINE_HELPER_MESSAGE_SESSION_PUBLIC");
            std::cout << "ONLINE the session is " << (m.is_private ? "private (only its lobby code joins it)" : "public") << '\n';
            break;
        case Kind::GameProposal:
            // A freeskate activity: this game cannot play one, and a proposal waits for every skater in the world, so it
            // is accepted here and left as it loads (GameReset below) for the others to play.
            if (m.code == net::proposal::BROADCAST && m.user_id != user_id_) {
                client_->send(net::client_message::game_proposal(net::proposal::ACCEPT, m.activity));
                say(name_of(m.user_id) + " proposed an activity");
            }
            break;
        case Kind::Recipe: // another player's look; it can come before that player's join line, so it is kept by user id
            if (m.user_id != user_id_) {
                looks_[m.user_id] = Look{m.data, ++look_serial_};
                std::cout << "ONLINE look of " << name_of(m.user_id) << ": " << m.data.size() << " bytes" << std::endl;
                // test aid (HOST): SKATE3_ONLINE_RECIPE_DUMP=<folder> keeps every received Recipe as <serial>-<name>.bin (a
                // Skate 2 game's real character for the decoder's and the builder's tests)
#pragma warning(suppress : 4996)
                if (const char* dump = std::getenv("SKATE3_ONLINE_RECIPE_DUMP"); dump && *dump) {
                    std::string who = name_of(m.user_id);
                    for (char& c : who)
                        if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
                    skate3::io::ofstream out(std::filesystem::path(dump) / (std::to_string(look_serial_) + "-" + who + ".bin"), std::ios::binary);
                    out.write(reinterpret_cast<const char*>(m.data.data()), static_cast<std::streamsize>(m.data.size()));
                }
            }
            break;
        case Kind::GameReset: game_reset(m); break;
        case Kind::AllPlayersComplete:
            if (!round_running_) break;
            round_all_complete_ = true;
            if (!round_complete_sent_) { // the others finished first: this game's script has not
                round_complete_sent_ = true;
                client_->send(net::client_message::complete());
            }
            send_results();
            break;
        case Kind::FinalResults: {
            if (!round_running_) break;
            RoundEvent event;
            event.kind = RoundEvent::Kind::Results;
            for (std::size_t index = 0; index < round_users_.size(); ++index) {
                const std::uint64_t user = round_users_[index];
                ResultRow row;
                row.name = index < round_names_.size() ? round_names_[index] : name_of(user); // a player who left since keeps its name
                for (const net::PlayerStats& stats : m.results)
                    if (stats.user_id == user) {
                        row.ranking = stats.result.ranking;
                        row.score = stats.result.score;
                        row.time = stats.result.event_time;
                    }
                event.rows.push_back(std::move(row));
            }
            round_events_.push_back(std::move(event));
            break;
        }
        case Kind::ExitPostChallenge:
            // The host says what is played next (within five seconds): the same challenge again.
            if (host_ == user_id_) client_->send(net::client_message::reset_attributes(attributes_));
            break;
        case Kind::SyncPoint:
            if (round_running_) {
                RoundEvent event;
                event.kind = RoundEvent::Kind::SyncReleased;
                event.round = m.round;
                round_events_.push_back(std::move(event));
            }
            break;
        case Kind::ChallengeLeave:
            if (m.user_id == user_id_) {
                if (round_running_ || round_loading_) { // the server took this game out of the round (the Rust port's line)
                    std::cout << "ONLINE removed from the challenge\n";
                    events_.push_back({"", nickname_, "You were removed from the challenge (out of sync)."});
                }
                round_loading_ = false;
                end_round();
            } else if (round_running_ && std::find(round_users_.begin(), round_users_.end(), m.user_id) != round_users_.end()) {
                std::cout << "ONLINE " << name_of(m.user_id) << " has left the challenge\n";
                events_.push_back({"", name_of(m.user_id), name_of(m.user_id) + " has left the challenge."}); // the event log names them, in the Rust port's words
                player_left_round(m.user_id);
            }
            break;
        case Kind::Vote: // another player's vote: the round host carries it (online_challenge.hpp Host::vote)
            if (round_running_)
                if (const auto found = std::find(round_users_.begin(), round_users_.end(), m.user_id); found != round_users_.end()) {
                    RoundEvent vote_event;
                    vote_event.kind = RoundEvent::Kind::Vote;
                    vote_event.index = static_cast<int>(found - round_users_.begin());
                    vote_event.score = static_cast<int>(m.score);
                    round_events_.push_back(std::move(vote_event));
                }
            break;
        default: break; // timers: not played
        }
    }

    void player_left_round(std::uint64_t user) {
        if (!round_running_) return;
        const auto found = std::find(round_users_.begin(), round_users_.end(), user);
        if (found == round_users_.end()) return;
        RoundEvent event;
        event.kind = RoundEvent::Kind::Left;
        event.index = static_cast<int>(found - round_users_.begin());
        round_events_.push_back(std::move(event));
    }

    // GameReset: the server's round flow (LoadChallenge -> Challenge -> ... -> LobbySkate).
    void game_reset(const net::ServerMessage& m) {
        const bool listed = std::find(m.reset_participants.begin(), m.reset_participants.end(), user_id_) != m.reset_participants.end();
        if (m.code != net::reset::CHALLENGE) challenge_ended_ = false; // ==== online 0.3.6 ==== the host's end was the last challenge's
        if (m.code == net::reset::LOBBY_SKATE) carry_.clear();          // a carried state is the next load's alone
        switch (m.code) {
        case net::reset::LOAD_CHALLENGE: {
            end_round();
            round_loading_ = false;
            round_session_ = m.session;
            joining_wanted_ = false;
            if (!listed) {
                say("A challenge started without you: watching");
                break;
            }
            const ChallengeInfo* challenge = m.activity == 0 ? challenge_of(game_type_, location_) : nullptr;
            if (!challenge) { // a freeskate activity, or a challenge this build does not run: the others play it
                client_->send(net::client_message::leave_challenge());
                say(m.activity ? "An activity started: watching from the lobby" : "That challenge cannot be played here: watching");
                break;
            }
            // The game loads the challenge's data and answers (round_loaded): the server waits for every player.
            round_loading_ = true;
            round_load_ = challenge->name;
            std::cout << "ONLINE challenge " << challenge->name << " loading (session " << m.session << ")\n";
            break;
        }
        case net::reset::CHALLENGE: {
            const ChallengeInfo* challenge = challenge_of(game_type_, location_);
            if (!round_loading_ || !listed || !challenge) { // dropped during the load, or never in it
                round_loading_ = false;
                break;
            }
            round_loading_ = false;
            end_round();
            RoundStart start;
            start.challenge = challenge->name;
            start.seed = m.seed;
            for (const std::uint64_t user : m.reset_participants) { // packed from index 0: the players by challenge index
                if (user == 0) break;
                if (user == user_id_) start.local = static_cast<int>(round_users_.size());
                round_users_.push_back(user);
                start.names.push_back(name_of(user));
            }
            round_names_ = start.names;
            round_running_ = true;
            round_session_ = m.session;
            round_started_at_ = now_;
            std::cout << "ONLINE challenge " << challenge->name << " starts: " << round_users_.size() << " players, this game is player " << start.local + 1 << ", seed " << m.seed << '\n';
            round_start_ = std::move(start);
            break;
        }
        default: // LobbySkate: the round is over (or was called off)
            if (round_running_ || round_loading_) std::cout << "ONLINE back to the lobby skate\n";
            round_loading_ = false;
            end_round();
            break;
        }
    }

    // The frames around the moment on show, blended into `view`. The moment on show is the playout's (Playout: it trails the
    // arrivals by as much as they have been late, and moves at the sender's pace).
    void sample(Remote& remote, RemoteView& view) {
        const auto moment = remote.playout.next(playout_ticks());
        if (!moment) return;
        const double shown = *moment;
        view.playout_delay = remote.playout.delay;
        view.moment = shown;
        const auto key = static_cast<std::uint32_t>(std::max(0.0, std::floor(shown)));
        // The trick HUD records up to the tick on show, in order (the Rust port's HudFollower::pass): a malformed or
        // missing one is a lost tick; the events are what moved between two valid records. Following starts at the
        // record on show, without the history before it.
        {
            auto from = remote.hud_following ? remote.frames.upper_bound(remote.hud_tick) : remote.frames.upper_bound(key);
            if (!remote.hud_following) {
                remote.hud_last.reset();
                if (from != remote.frames.begin()) from = std::prev(from); // the frame on show
            }
            for (auto it = from; it != remote.frames.end() && it->first <= key; ++it) {
                const auto record = online_hud::decode(it->second.hud);
                if (!record) continue;
                if (remote.hud_last) {
                    const online_hud::Events events = online_hud::between(*remote.hud_last, *record);
                    if (events.any() && view.hud_steps.size() < 600) view.hud_steps.push_back({*record, events});
                }
                remote.hud_last = record;
            }
            remote.hud_following = true;
            remote.hud_tick = key;
            view.hud_latest = remote.hud_last;
        }
        // Root: the frames at and after the tick on show.
        auto after = remote.frames.upper_bound(key);
        if (after == remote.frames.begin()) return; // nothing as old as that yet
        const auto before = std::prev(after);
        const auto root_of = [](const net::NetFrame& f, Quat& q, std::array<float, 3>& p) {
            q = normalized({bits_float(f.header[net::ROOT_WORD]), bits_float(f.header[net::ROOT_WORD + 1]), bits_float(f.header[net::ROOT_WORD + 2]), bits_float(f.header[net::ROOT_WORD + 3])});
            p = {bits_float(f.header[net::ROOT_WORD + 4]), bits_float(f.header[net::ROOT_WORD + 5]), bits_float(f.header[net::ROOT_WORD + 6])};
        };
        const auto teleported = [&](std::uint32_t first, std::uint32_t last) { // a teleport after `first`, up to `last`
            for (auto it = remote.frames.upper_bound(first); it != remote.frames.end() && it->first <= last; ++it)
                if (it->second.header[48] & 0x1000u) return true;
            return false;
        };
        Quat q;
        std::array<float, 3> p{};
        root_of(before->second, q, p);
        if (after != remote.frames.end() && !teleported(before->first, after->first)) {
            const float t = static_cast<float>(std::clamp((shown - before->first) / std::max(1.0, static_cast<double>(after->first - before->first)), 0.0, 1.0));
            Quat q2;
            std::array<float, 3> p2{};
            root_of(after->second, q2, p2);
            q = slerp(q, q2, t);
            for (int k = 0; k < 3; ++k) p[static_cast<std::size_t>(k)] += (p2[static_cast<std::size_t>(k)] - p[static_cast<std::size_t>(k)]) * t;
        }
        view.root = rigid(q, p[0], p[1], p[2]);
        if (frame_log())
            std::cout << "ONLINE_FRAME shown " << remote.name << " moment " << shown << " at " << playout_ticks() << " before " << before->first
                      << (after != remote.frames.end() ? " after " + std::to_string(after->first) : std::string(" after none")) << " root " << p[0] << ' '
                      << p[1] << ' ' << p[2] << " newest " << (remote.newest ? static_cast<long long>(*remote.newest) : -1LL) << '\n';
        view.turn_wait = (before->second.header[48] & 0x0800u) != 0; // TURN_WAIT_FLAG (header word 48), the Rust port's 0.3.6
        // The audio record of the frame on show, its positions about the root shown (the Rust port's remote_skater.rs:
        // `before`'s record, at_root); none from a game that sends none. Wheels that touched down on the ticks passed since
        // the last frame drawn are gathered, so a landing between two drawn frames is not lost.
        if (auto record = net::unflatten(before->second.audio_floats, before->second.audio_words)) {
            // ==== online sound ==== (user, 2026-12-05: another player's flips "sound like almost compressed") The record's floats
            // travel on sample ticks only (every third tick, the frame that carries the pose; the frames between carry the last
            // sample's), so every speed, velocity, spin and offset a remote skater's sound follows stood still for three ticks and
            // then jumped: twenty steps a second in the rolling's pitch and level, the wind, the flip whoosh's spin. The moment on
            // show lies between two samples (the playout trails the newest frame), so the floats are blended between them as the
            // pose is; the tick's own integers and flags stay `before`'s. The one-tick values (a wheel's landing strength, the
            // body and deck impacts, a grind's impact) are not blended: a blend would only weaken them. SKATE3_ONLINE_STEPPED_AUDIO=1:
            // the held sample, as before (A/B).
            static const bool stepped = [] {
                char* text = nullptr;
                std::size_t size = 0;
                const bool set = _dupenv_s(&text, &size, "SKATE3_ONLINE_STEPPED_AUDIO") == 0 && text && *text == '1';
                std::free(text);
                return set;
            }();
            const net::NetFrame* sample_before = nullptr;
            const net::NetFrame* sample_after = nullptr;
            if (!stepped) {
                for (auto it = after; it != remote.frames.begin();) {
                    --it;
                    if (it->second.pose) {
                        sample_before = &it->second;
                        break;
                    }
                }
                for (auto it = after; it != remote.frames.end(); ++it)
                    if (it->second.pose) {
                        sample_after = &it->second;
                        break;
                    }
            }
            if (sample_before && sample_after && sample_after->tick > sample_before->tick && sample_after->tick - sample_before->tick <= net::MAX_RUN &&
                sample_before->audio_floats.size() == sample_after->audio_floats.size() && sample_before->audio_floats.size() == before->second.audio_floats.size() &&
                !teleported(sample_before->tick, sample_after->tick)) {
                const float t = static_cast<float>(std::clamp((shown - sample_before->tick) / static_cast<double>(sample_after->tick - sample_before->tick), 0.0, 1.0));
                std::vector<float> blended(sample_before->audio_floats.size());
                for (std::size_t k = 0; k < blended.size(); ++k) {
                    const float a = sample_before->audio_floats[k], b = sample_after->audio_floats[k];
                    blended[k] = std::isfinite(a) && std::isfinite(b) ? a + (b - a) * t : sample_before->audio_floats[k];
                }
                if (auto smooth = net::unflatten(blended, before->second.audio_words)) {
                    smooth->wheel_impact_strength = record->wheel_impact_strength;
                    smooth->averaged_skeleton_collision_info.contact_force = record->averaged_skeleton_collision_info.contact_force;
                    smooth->averaged_skeleton_collision_info.vehicle_impact = record->averaged_skeleton_collision_info.vehicle_impact;
                    smooth->averaged_skeleton_collision_info.skater_impact = record->averaged_skeleton_collision_info.skater_impact;
                    smooth->averaged_skeleton_collision_info.pedestrian_impact = record->averaged_skeleton_collision_info.pedestrian_impact;
                    smooth->averaged_deck_contact_force = record->averaged_deck_contact_force;
                    smooth->grind_impact_speed = record->grind_impact_speed;
                    const auto unit = [](net::Lanes& v) { // a blended direction, its length made 1 again
                        const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                        if (length > 1e-6f)
                            for (std::size_t lane = 0; lane < 3; ++lane) v[lane] /= length;
                    };
                    unit(smooth->effective_transform_y);
                    unit(smooth->deck_nose_dir);
                    unit(smooth->hips_mat_y);
                    unit(smooth->ground_up_vector);
                    record = std::move(smooth);
                }
            }
            for (auto it = remote.frames.upper_bound(remote.audio_tick); it != after && remote.audio_following; ++it)
                if (auto passed = net::unflatten(it->second.audio_floats, it->second.audio_words))
                    for (std::size_t w = 0; w < 4; ++w)
                        if (passed->wheel_landed[w] && !record->wheel_landed[w]) {
                            record->wheel_landed[w] = true;
                            record->wheel_impact_strength[w] = passed->wheel_impact_strength[w];
                        }
            view.audio = net::at_root(*record, p);
        }
        remote.audio_following = true;
        remote.audio_tick = key;
        // Pose: the samples at and after the tick on show.
        const net::NetFrame* pose_before = nullptr;
        const net::NetFrame* pose_after = nullptr;
        for (auto it = after; it != remote.frames.begin();) {
            --it;
            if (it->second.pose) {
                pose_before = &it->second;
                break;
            }
        }
        for (auto it = after; it != remote.frames.end(); ++it)
            if (it->second.pose) {
                pose_after = &it->second;
                break;
            }
        if (!pose_before) pose_before = std::exchange(pose_after, nullptr); // only later samples: the first of them
        if (!pose_before) return;
        view.pose = *pose_before->pose;
        if (pose_after && pose_after->pose->size() == view.pose.size() && !teleported(pose_before->tick, pose_after->tick)) {
            const float t = static_cast<float>(std::clamp((shown - pose_before->tick) / std::max(1.0, static_cast<double>(pose_after->tick - pose_before->tick)), 0.0, 1.0));
            for (std::size_t k = 0; k < view.pose.size(); ++k) {
                net::Bone& a = view.pose[k];
                const net::Bone& b = (*pose_after->pose)[k];
                const Quat r = slerp(normalized({a[4], a[5], a[6], a[7]}), normalized({b[4], b[5], b[6], b[7]}), t);
                a[4] = r.x;
                a[5] = r.y;
                a[6] = r.z;
                a[7] = r.w;
                for (std::size_t lane = 8; lane < 11; ++lane) a[lane] += (b[lane] - a[lane]) * t;
            }
        }
        // The owner's camera: the samples around the tick on show, blended as a replay's recorded camera is
        // (CameraFrame::Lerp: the rotation slerped, the position and field of view lerped); the newest one at or before
        // it where no later one has come or a teleport separates them.
        const net::NetFrame* camera_before = nullptr;
        const net::NetFrame* camera_after = nullptr;
        for (auto it = after; it != remote.frames.begin();) {
            --it;
            if (it->second.camera.size() == net::CAMERA_VALUES) {
                camera_before = &it->second;
                break;
            }
        }
        if (!camera_before) return;
        for (auto it = after; it != remote.frames.end(); ++it)
            if (it->second.camera.size() == net::CAMERA_VALUES) {
                camera_after = &it->second;
                break;
            }
        std::array<float, net::CAMERA_VALUES> c{};
        std::copy(camera_before->camera.begin(), camera_before->camera.end(), c.begin());
        Quat cq = normalized({c[3], c[4], c[5], c[6]});
        if (camera_after && !teleported(camera_before->tick, camera_after->tick)) {
            const float t = static_cast<float>(std::clamp((shown - camera_before->tick) / std::max(1.0, static_cast<double>(camera_after->tick - camera_before->tick)), 0.0, 1.0));
            const auto& b = camera_after->camera;
            cq = slerp(cq, normalized({b[3], b[4], b[5], b[6]}), t);
            for (const std::size_t lane : {std::size_t(0), std::size_t(1), std::size_t(2), std::size_t(7)}) c[lane] += (b[lane] - c[lane]) * t;
        }
        view.camera = rigid(cq, c[0], c[1], c[2]);
        view.camera_fov = c[7];
    }


    std::chrono::steady_clock::time_point epoch_ = std::chrono::steady_clock::now();
    Settings settings_;
    Hash64 hash_ = nullptr;
    std::string map_;
    std::string location_stem_; // ==== custom map free skates ==== the map whose places location_keys_ holds (refresh_locations)
    std::vector<std::uint64_t> location_keys_;
    std::vector<std::string> location_names_;
    std::optional<std::pair<std::string, std::uint8_t>> arrival_;
    std::unique_ptr<net::Client> client_;
    std::string nickname_, server_;
    std::vector<net::ClientEvent> test_held_; // SKATE3_ONLINE_TEST_BURST: frames waiting for their burst
    double test_release_ = 0.0;
    bool test_releasing_ = false;
    bool held_update_ = false; // this update came after a long frame of this game's own (update)
    double now_ = 0.0, retry_at_ = 0.0, alive_sent_ = 0.0, list_at_ = 0.0, join_at_ = 0.0, matchmake_at_ = 0.0;
    double frame_clock_ = 0.0; // the sum of this game's frame times (frame_time): the playout's clock
    bool signed_in_ = false, in_game_ = false, list_requested_ = false, joined_requested_ = false, loading_ = false;
    std::optional<std::vector<net::LobbyInfo>> lobbies_;
    std::uint32_t lobby_code_ = 0; // 0.3.7: this game's lobby code while this console hosts it (ServerMessage LobbyCode)
    // The lobby browser.
    bool browse_requested_ = false, browse_by_player_ = false;
    std::optional<Listings> listings_;
    std::vector<Listing> sessions_; // the Online Challenge Map's session list
    std::uint32_t sessions_heard_ = 0;
    bool code_join_ = false; // ==== lobby codes ==== a Join By Code is on its way
    double sessions_asked_ = -10.0;
    std::optional<Listing> pending_join_;
    double joined_at_ = 0.0;
    std::uint64_t user_id_ = 0, host_ = 0, location_ = 0;
    std::uint8_t game_type_ = net::challenge::ONLINE_FREE_SKATE;
    net::GameAttributes attributes_;
    // Challenges.
    std::vector<ChallengeInfo> challenges_;
    // What the player asked for in the Online Challenge Map. None: signed in and in no game (the offline game).
    struct Wish {
        enum class Kind { None, FreeSkate, Challenge } kind = Kind::None;
        std::string name;        // FreeSkate: a location's collection (empty: this district's fullest); Challenge: its collection
        bool is_private = false; // Create Private Game
    };
    Wish wish_;
    std::optional<std::pair<std::uint8_t, std::uint64_t>> moving_; // GameChange: where the host is taking the game
    std::optional<std::string> travel_;                            // take_travel
    std::optional<Move> move_;                                     // take_move
    std::vector<std::string> hints_;                               // take_hints
    bool wanted_warned_ = false;
    bool round_loading_ = false, round_running_ = false, round_complete_sent_ = false, round_all_complete_ = false, round_results_sent_ = false;
    std::vector<std::uint64_t> round_users_; // by challenge index
    std::vector<std::string> round_names_;
    std::optional<net::GameResult> round_result_;
    std::optional<RoundStart> round_start_;
    std::optional<std::string> round_load_;
    std::vector<RoundFacts> round_facts_;
    std::vector<RoundEvent> round_events_;
    double start_at_ = 0.0;
    std::uint32_t game_ = 0;
    std::uint8_t slot_ = 0;
    std::map<std::uint64_t, Remote> remotes_;
    struct Look {
        net::Bytes bytes;
        std::uint64_t serial = 0;
    };
    std::map<std::uint64_t, Look> looks_; // the Recipe each other player of the game sent last
    std::uint64_t look_serial_ = 0;
    net::Bytes local_look_;       // this game's own Recipe (empty until the game sets it)
    online_items::Exchange items_; // ==== online ==== custom items between players
    bool items_granted_ = false;   // the server carries them (its grant at sign-in)
    double items_manifest_at_ = -10.0;
    double recipe_sent_at_ = -10.0;
    bool recipe_once_ = false;    // this game has had a recipe from here (a changed one may go without a frame)
    bool in_scene_ = false;       // the last configure() was for the character-creator set
    bool held_still_ = false;     // ==== replay editor online ==== the game is held under the editor: the last sample again, as from the set
    std::optional<net::NetFrame> still_frame_; // the last sample sent: repeated from the set
    double still_sent_ = 0.0;
    std::vector<std::string> messages_;
    std::vector<Event> events_;
    bool chat_enabled_ = false;
    bool sign_in_seen_ = false, offline_until_asked_ = false; // EA Nation sign-in (wait_for_player / sign_in / sign_out)
    bool player_signs_in_ = false; // an interactive game: signs in only when the player picks something online (wait_for_player)
    bool asked_online_ = false; // the player picked an online row in a --no-online run (sign_in)
    bool name_wanted_ = false;  // ==== default name ==== sign_in waits for the player's name
    std::optional<std::string> sign_in_notice_;
    bool infinite_rounds_ = false, challenge_ended_ = false, joining_wanted_ = false; // 0.3.6 (ChallengeOption / Ended / Joining)
    std::uint32_t round_lock_ = 0;
    bool custom_physics_ = false, custom_physics_known_ = false; // ==== custom physics ==== ChallengeOption CUSTOM_PHYSICS (known: the server has the option)
    std::vector<std::uint8_t> carry_; // ChallengeCarry: the state the next Spot Battle loads with
    bool challenge_end_event_ = false;
    bool test_option_sent_ = false, test_end_sent_ = false; // test aids (test_extended_rounds)
    double round_started_at_ = 0.0;
    std::uint32_t round_session_ = 0; // the GameReset session of the round (Carry names it)
    // The local skater's stream.
    std::vector<net::NetFrame> run_;
    std::vector<net::Bone> last_pose_;
    std::optional<Quat> last_root_;
    std::optional<std::array<float, 8>> local_camera_, last_camera_; // set_local_camera; the one last sent
    std::vector<std::uint32_t> local_hud_;                           // set_local_hud
    std::optional<net::SkaterAudioRecord> local_audio_;              // set_local_audio
    std::uint32_t wire_tick_ = 0, run_tick_ = 0;
    bool local_plays_ = false, local_watched_ = false; // ==== online pose rate ==== set_local_round
    std::uint64_t local_ticks_ = 0;
    bool local_started_ = false, last_teleport_ = false, recipe_sent_ = false;
};

} // namespace online_play
