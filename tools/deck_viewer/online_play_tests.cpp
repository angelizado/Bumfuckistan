// ==== online ==== online_play.hpp's pose conversion on the retail presentation skeleton (research/ONLINE.md):
//   skate3_online_play_tests <SkaterPresentationDB.abin>
// The wire's bone order derived from the skeleton lands on the Skate 2 hierarchy's indices; a posed skater's palette
// goes to the wire and back onto a puppet of the same skin unchanged, directly and through the frame codec (the
// quantized run a server relays).
#include "online_play.hpp"

#include "skate3/anim/animation_banks.hpp"
#include "skate3/anim/animation_frames.hpp"
#include "skate3/online/frames.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace skate3;
namespace op = online_play;

int failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

std::uint64_t seed = 0x243F6A8885A308D3ull;
float random_unit() { // -1..1
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return static_cast<float>(static_cast<double>(seed >> 11) / 9007199254740992.0 * 2.0 - 1.0);
}

op::Quat multiply(const op::Quat& a, const op::Quat& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

float worst_difference(const std::vector<op::Mat4>& a, const std::vector<op::Mat4>& b, std::size_t* where = nullptr) {
    float worst = 0.f;
    for (std::size_t j = 0; j < a.size() && j < b.size(); ++j)
        for (std::size_t k = 0; k < 16; ++k)
            if (const float d = std::fabs(a[j][k] - b[j][k]); d > worst) {
                worst = d;
                if (where) *where = j;
            }
    return worst;
}

// ==== online motion ==== The playout on this game's frame clock (Session::frame_time): a rider at the online speed (61.5
// ticks a second, runs of three) watched at 144 frames a second with uneven frame times. Once the arrivals have settled,
// every frame's step of the moment shown is the frame's own length at the sender's pace (within the gentle closing on the
// target, a hundredth), so the other skater moves exactly as far as this game's clock moved; it never stops or goes back.
// A clock read at another point of the frame (the old steady_clock in Session::update) breaks exactly this.
void playout_tests() {
    op::Playout playout;
    const double pace = 61.5 / 60.0; // the sender's ticks a local tick (local ticks = frame clock x 60)
    double clock = 0.0, sent = 0.0;  // seconds; the sender's ticks so far
    std::uint32_t delivered = 0;
    std::optional<std::pair<double, double>> previous; // (moment, local ticks)
    double worst = 0.0;
    int stalled = 0, back = 0, measured = 0;
    for (int frame = 0; frame < 144 * 20; ++frame) {
        const double length = (1.0 / 144.0) * (1.0 + 0.35 * static_cast<double>(random_unit())); // an uneven frame
        clock += length;
        sent += length * 61.5;
        // the runs that came since the last frame: three ticks each, all on this frame
        while (static_cast<double>(delivered + 3) <= sent - 2.0) { // two ticks of link
            for (int k = 0; k < 3; ++k) playout.arrived(clock * 60.0, ++delivered);
            playout.allowance = 3;
        }
        const auto moment = playout.next(clock * 60.0);
        if (!moment) continue;
        if (previous && clock > 8.0) { // settled: the arrivals' window is full
            const double step = *moment - previous->first, local = clock * 60.0 - previous->second;
            worst = std::max(worst, std::fabs(step / (local * pace) - 1.0));
            if (step <= 0.0) ++(step < 0.0 ? back : stalled);
            ++measured;
        }
        previous = std::pair<double, double>{*moment, clock * 60.0};
    }
    check(measured > 1000, "the playout shows a moment every frame");
    check(stalled == 0 && back == 0, "the moment shown never stops or goes back (" + std::to_string(stalled) + " stopped, " + std::to_string(back) + " back)");
    check(worst < 0.03, "each frame's step is the frame's length at the sender's pace (worst " + std::to_string(worst * 100.0) + "% off)");
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: skate3_online_play_tests <SkaterPresentationDB.abin>\n";
        return 2;
    }
    try {
        playout_tests();
        auto bank = std::make_shared<anim::abin::Bank>(anim::abin::Bank::load(argv[1]));
        bank->validate_positional_parts();
        const auto pres = anim::AnimationFrames::from_banks(anim::AnimationBanks{{bank}, {"SkaterPresentationDB"}});
        std::vector<anim::Sqt> bind;
        for (const auto& words : pres.named_pose("RIG_TPOSE").samples) bind.push_back(anim::sqt_from_words(words));
        op::Rig rig = op::Rig::make(pres.bone_names, pres.parents, bind);
        rig.ratios = {-0.55f, -0.5f, -0.3f, -0.9f}; // animation/twistbones (research/HAND_ANIMATION.md)
        check(rig.usable(), "the presentation skeleton gives the wire's order: " + rig.problem);
        check(rig.slots.has_value(), "the twenty helper slots are in the skeleton");
        if (!rig.usable() || !rig.slots) return 1;
        // The presentation skeleton's bones (what a Skate 3 skin has joints on), then Skate 2's 21 own bones.
        const std::size_t bones = pres.bone_names.size();
        std::size_t on_wire = 0;
        for (const int wire : rig.wire) on_wire += wire >= 0 ? 1 : 0;
        check(bones == 131 && rig.names.size() == bones + op::wire_extras.size() && on_wire == op::wire_bones, "131 bones and Skate 2's 21 own: every wire bone has one");

        // A skin of every bone: its inverse binds are the bind pose's globals inverted.
        std::vector<op::Mat4> bind_world(bones);
        for (std::size_t b = 0; b < bones; ++b) {
            const auto parent = rig.parents[b];
            const op::Mat4 local = op::local_matrix(rig.bind[b]);
            bind_world[b] = parent >= 0 ? op::mul(bind_world[static_cast<std::size_t>(parent)], local) : local;
        }
        std::vector<op::Mat4> inverse_bind;
        for (const op::Mat4& m : bind_world) inverse_bind.push_back(op::inverse_affine(m));
        const op::SkinBinding skin = op::SkinBinding::make(rig, pres.bone_names, pres.parents, inverse_bind);
        check(skin.matched == bones, "every joint of the skin finds its bone");

        // A pose: every bone turned a little from its bind, the hips and the board moved, the twist and helper bones
        // made from their drivers as TU3 makes them.
        std::vector<anim::Sqt> local = rig.bind;
        for (std::size_t b = 0; b < bones; ++b) {
            const op::Quat turn = op::normalized({0.35f * random_unit(), 0.35f * random_unit(), 0.35f * random_unit(), 1.f});
            const op::Quat q = op::normalized(multiply({local[b].rotation[0], local[b].rotation[1], local[b].rotation[2], local[b].rotation[3]}, turn));
            local[b].rotation = {q.x, q.y, q.z, q.w};
        }
        local[static_cast<std::size_t>(rig.hips)].translation = {0.03f, 0.84f, -0.02f, 1.f};
        local[static_cast<std::size_t>(rig.board)].translation = {0.05f, 0.11f, 0.02f, 1.f};
        viewer::helpers::update(rig.bind, local, *rig.slots, rig.ratios);
        const op::Mat4 root = op::rigid(op::normalized({0.f, 0.6f, 0.f, 0.8f}), 169.7f, 66.1f, -199.1f);
        std::vector<op::Mat4> world(bones), palette(bones);
        for (std::size_t b = 0; b < bones; ++b) {
            const auto parent = rig.parents[b];
            world[b] = op::mul(parent >= 0 ? world[static_cast<std::size_t>(parent)] : root, op::local_matrix(local[b]));
            palette[b] = op::mul(world[b], inverse_bind[b]);
        }
        const op::Mat4 board = world[static_cast<std::size_t>(rig.board)];

        const std::vector<online::Bone> wire = op::to_wire(rig, skin, palette, root, board);
        check(wire.size() == op::wire_bones, "148 bones on the wire");
        check(std::fabs(wire[1][8] - 0.03f) < 1e-4f && std::fabs(wire[1][9] - 0.84f) < 1e-4f && std::fabs(wire[1][10] + 0.02f) < 1e-4f, "the hips are in the root's space");
        check(std::fabs(wire[25][9] - 0.11f) < 1e-4f, "the board is in the root's space");
        check(wire[127][8] > 0.16f && wire[147][8] > 0.05f, "the bones Skate 3 lacks go at Skate 2's rest pose");

        std::size_t where = 0;
        const op::PuppetPose direct = op::to_puppet(rig, skin, root, wire);
        check(direct.palette.size() == bones, "a puppet palette of the skin's size");
        const float direct_error = worst_difference(direct.palette, palette, &where);
        check(direct_error < 2e-3f, "the palette survives the wire (worst " + std::to_string(direct_error) + " at " + rig.names[where] + ")");
        check(std::fabs(direct.board[12] - board[12]) < 1e-3f && std::fabs(direct.board[13] - board[13]) < 1e-3f, "the board comes back where it was");

        { // ==== Bhop online ==== a plugin player goes out as a T-pose: the arms level and out to the sides, the rest at bind
            const std::vector<online::Bone> t = op::tpose_wire(rig);
            check(t.size() == op::wire_bones, "the T-pose has every wire bone");
            const op::PuppetPose tp = op::to_puppet(rig, skin, op::identity(), t);
            check(tp.palette.size() == bones, "the T-pose makes a puppet");
            if (tp.palette.size() == bones) {
                const auto at = [&](std::string_view name) {
                    for (std::size_t b = 0; b < bones; ++b) if (rig.names[b] == name) return op::mul(tp.palette[b], bind_world[b]);
                    return op::identity();
                };
                const op::Mat4 la = at("LEFTARM"), lf = at("LEFTFOREARM"), lh = at("LEFTHAND"), ra = at("RIGHTARM"), rf = at("RIGHTFOREARM"), rh = at("RIGHTHAND");
                const float level = std::max({std::fabs(lf[13] - la[13]), std::fabs(lh[13] - la[13]), std::fabs(rf[13] - ra[13]), std::fabs(rh[13] - ra[13])});
                check(level < 0.01f, "the T-pose's elbows and hands are level with its shoulders (worst " + std::to_string(level) + " m)");
                const float span = std::hypot(lh[12] - rh[12], lh[14] - rh[14]), shoulders = std::hypot(la[12] - ra[12], la[14] - ra[14]);
                check(span > shoulders + 0.9f, "the T-pose's arms reach out to the sides (hands " + std::to_string(span) + " m apart, shoulders " + std::to_string(shoulders) + ")");
                check(std::fabs(t[1][9] - bind_world[static_cast<std::size_t>(rig.hips)][13]) < 1e-3f, "the T-pose stands at the bind's hip height");
                check(tp.board_hidden, "the T-pose's board comes as hidden");
                check(!direct.board_hidden, "a skater's own board is drawn");
            }
        }

        // A Skate 2 skater's skin has joints on Skate 2's own bones (its hair): they follow the wire, as a Skate 2 player sends them.
        {
            const std::size_t all = rig.names.size();
            std::vector<op::Mat4> s2_world(all), s2_inverse;
            for (std::size_t b = 0; b < all; ++b) {
                const auto parent = rig.parents[b];
                const op::Mat4 bone = op::local_matrix(rig.bind[b]);
                s2_world[b] = parent >= 0 ? op::mul(s2_world[static_cast<std::size_t>(parent)], bone) : bone;
            }
            for (const op::Mat4& m : s2_world) s2_inverse.push_back(op::inverse_affine(m));
            const op::SkinBinding s2_skin = op::SkinBinding::make(rig, rig.names, rig.parents, s2_inverse);
            check(s2_skin.matched == all, "a Skate 2 skin's hair joints find Skate 2's bones");
            const int hair = rig.find("BACKHAIR1"), tip = rig.find("BACKHAIR4"), head = rig.find("HEAD");
            check(hair >= 0 && tip >= 0 && head >= 0 && rig.wire[static_cast<std::size_t>(hair)] == 144 && rig.parents[static_cast<std::size_t>(hair)] == rig.find("HEADEND"), "the hair chain hangs off the head's end at its wire index");
            if (hair >= 0 && tip >= 0 && head >= 0) {
                std::vector<online::Bone> swung = wire;
                const op::Quat q = op::normalized(multiply({swung[144][4], swung[144][5], swung[144][6], swung[144][7]}, op::normalized({0.3f, 0.f, 0.f, 1.f})));
                swung[144][4] = q.x; swung[144][5] = q.y; swung[144][6] = q.z; swung[144][7] = q.w;
                const op::PuppetPose rest = op::to_puppet(rig, s2_skin, root, wire), posed = op::to_puppet(rig, s2_skin, root, swung);
                const auto differs = [&](int bone) {
                    float worst = 0.f;
                    for (std::size_t k = 0; k < 16; ++k) worst = std::max(worst, std::fabs(rest.palette[static_cast<std::size_t>(bone)][k] - posed.palette[static_cast<std::size_t>(bone)][k]));
                    return worst;
                };
                check(rest.palette.size() == all && differs(tip) > 1e-3f && differs(hair) > 1e-3f && differs(head) < 1e-6f, "a hair bone posed on the wire swings its chain and nothing else");
            }
        }

        // Through the codec: the quantized frame a server relays (rotations in 1/1024, positions in millimetres).
        online::NetFrame frame;
        frame.tick = 30;
        const op::Quat root_q = op::quat_of(root);
        frame.header[online::ROOT_WORD] = op::float_bits(root_q.x);
        frame.header[online::ROOT_WORD + 1] = op::float_bits(root_q.y);
        frame.header[online::ROOT_WORD + 2] = op::float_bits(root_q.z);
        frame.header[online::ROOT_WORD + 3] = op::float_bits(root_q.w);
        frame.header[online::ROOT_WORD + 4] = op::float_bits(root[12]);
        frame.header[online::ROOT_WORD + 5] = op::float_bits(root[13]);
        frame.header[online::ROOT_WORD + 6] = op::float_bits(root[14]);
        frame.pose = wire;
        online::FrameSender sender;
        online::FrameReceiver receiver;
        const auto run = sender.encode({frame});
        check(run.has_value(), "the frame codes");
        if (run) {
            const auto decoded = receiver.decode(*run);
            check(decoded && decoded->size() == 1, "and decodes");
            if (decoded && decoded->size() == 1) {
                const online::NetFrame back = receiver.complete(decoded->front());
                check(back.pose && back.pose->size() == op::wire_bones, "with its pose");
                const op::Quat q = op::normalized({op::bits_float(back.header[online::ROOT_WORD]), op::bits_float(back.header[online::ROOT_WORD + 1]), op::bits_float(back.header[online::ROOT_WORD + 2]),
                                                   op::bits_float(back.header[online::ROOT_WORD + 3])});
                const op::Mat4 back_root = op::rigid(q, op::bits_float(back.header[online::ROOT_WORD + 4]), op::bits_float(back.header[online::ROOT_WORD + 5]), op::bits_float(back.header[online::ROOT_WORD + 6]));
                if (back.pose) {
                    const op::PuppetPose relayed = op::to_puppet(rig, skin, back_root, *back.pose);
                    const float relayed_error = worst_difference(relayed.palette, palette, &where);
                    // A fingertip is some twenty bones from the hips, each rotation a thousandth off at most.
                    check(relayed_error < 0.05f, "the palette survives the codec (worst " + std::to_string(relayed_error) + " at " + rig.names[where] + ")");
                    std::cout << "online_play_tests: wire error " << direct_error << ", through the codec " << relayed_error << " (" << run->payload.size() << " bytes)\n";
                }
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << "\n";
        return 1;
    }
    if (failures == 0) std::cout << "online_play_tests: all passed\n";
    return failures == 0 ? 0 : 1;
}
