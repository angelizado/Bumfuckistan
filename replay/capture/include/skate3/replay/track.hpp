// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== replay ==== THE TRACK (Community Edition, research/DEMO_FILES.md "The track"): a clip's recorded presentation as bytes,
// what the demo file carries beside its inputs so that the Replay Editor plays a demo at once, in the running game, with no
// re-run and no check (the user: "playing back in the replay editor we just playback the non input shi ... state data, no
// validation"). Per recorded frame: its history tick, time and cut flag, the board's bodies, the skater's joint palette (packed
// as the living world's actors are: a rotation of int16s, millimetres from the frame's hips, a scale per axis; a joint that does
// not pack stays a matrix), the game camera, the hips, and the living world's shown actors and looks as recorded. Not kept:
// the living world's own extra records (the editor blends the actors as recorded instead) and anything the recorder does
// not record (particles, sound, the props: the held world's are shown).
// Layout (little endian): "S3TRK4" u32 frames, then per frame: u64 tick f64 time u8 flags (1 cut, 2 camera, 4 actors recorded,
// 8 looks as the frame before, 16 looks as changes), u16 bodies {u32 id u32 flags f32 x7}, the skater: u16 joints f32 x3 origin
// (the hips) u8 mode + joints, [camera f32 x8], f32 x3 hips, [actors: u16 shown {u32 instance f32 x3 origin u16 joints u8 mode,
// joints}, [u16 looks + floats]]. Joint modes: 0 packed (10 int16 a joint: rotation x4, millimetres from the origin x3, scale x3),
// 2 packed as the change from the same skater's / actor's joints of the frame before, 1 matrices (a pose that does not pack: 16
// floats), 3 matrices as the change (the float bits XOR the frame before's). Every run of int16 / floats is written in byte
// planes (all low bytes, then the next byte, ...): the changes between two frames are small numbers, so their high planes are
// almost all 0x00 / 0xFF and pack to nearly nothing (measured in research/DEMO_FILES.md "The track").
#include "skate3/replay/capture.hpp"

#include <bit>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace skate3::replay {

namespace track_detail {
struct Writer {
    std::vector<std::uint8_t> out;
    template <class T> void put(const T& v) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        out.insert(out.end(), p, p + sizeof(T));
    }
};
struct Reader {
    std::span<const std::uint8_t> in;
    std::size_t at = 0;
    template <class T> T get() {
        if (at + sizeof(T) > in.size()) throw std::runtime_error("the track is cut short");
        T v;
        std::memcpy(&v, in.data() + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
};
} // namespace track_detail

namespace track_detail {
using Packed = std::vector<ActorPose::Joint>;
using Matrices = std::vector<render::Mat4>;
// int16 values in two byte planes; float bits (or their XOR with the frame before's) in four
inline void put_planes16(Writer& w, const std::vector<std::uint16_t>& v) {
    for (int plane = 0; plane < 2; ++plane) for (const auto x : v) w.out.push_back(static_cast<std::uint8_t>(x >> (8 * plane)));
}
inline std::vector<std::uint16_t> get_planes16(Reader& r, std::size_t n) {
    if (r.at + 2 * n > r.in.size()) throw std::runtime_error("the track is cut short");
    std::vector<std::uint16_t> v(n);
    for (int plane = 0; plane < 2; ++plane) for (auto& x : v) x = static_cast<std::uint16_t>(x | (static_cast<std::uint16_t>(r.in[r.at++]) << (8 * plane)));
    return v;
}
inline void put_planes32(Writer& w, const std::vector<std::uint32_t>& v) {
    for (int plane = 0; plane < 4; ++plane) for (const auto x : v) w.out.push_back(static_cast<std::uint8_t>(x >> (8 * plane)));
}
inline std::vector<std::uint32_t> get_planes32(Reader& r, std::size_t n) {
    if (r.at + 4 * n > r.in.size()) throw std::runtime_error("the track is cut short");
    std::vector<std::uint32_t> v(n);
    for (int plane = 0; plane < 4; ++plane) for (auto& x : v) x |= static_cast<std::uint32_t>(r.in[r.at++]) << (8 * plane);
    return v;
}
inline void put_packed(Writer& w, const Packed& joints, const Packed* before) {
    std::vector<std::uint16_t> v;
    v.reserve(joints.size() * 10);
    for (std::size_t i = 0; i < joints.size(); ++i) {
        const auto& j = joints[i];
        const ActorPose::Joint zero{{0, 0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
        const auto& p = before ? (*before)[i] : zero;
        for (std::size_t k = 0; k < 4; ++k) v.push_back(static_cast<std::uint16_t>(static_cast<std::uint16_t>(j.q[k]) - static_cast<std::uint16_t>(p.q[k])));
        for (std::size_t k = 0; k < 3; ++k) v.push_back(static_cast<std::uint16_t>(static_cast<std::uint16_t>(j.t[k]) - static_cast<std::uint16_t>(p.t[k])));
        for (std::size_t k = 0; k < 3; ++k) v.push_back(static_cast<std::uint16_t>(j.s[k] - p.s[k]));
    }
    put_planes16(w, v);
}
inline Packed get_packed(Reader& r, std::size_t n, const Packed* before) {
    const auto v = get_planes16(r, n * 10);
    Packed out(n);
    for (std::size_t i = 0; i < n; ++i) {
        auto& j = out[i];
        const ActorPose::Joint zero{{0, 0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
        const auto& p = before ? (*before)[i] : zero;
        const std::uint16_t* x = v.data() + i * 10;
        for (std::size_t k = 0; k < 4; ++k) j.q[k] = static_cast<std::int16_t>(static_cast<std::uint16_t>(static_cast<std::uint16_t>(p.q[k]) + x[k]));
        for (std::size_t k = 0; k < 3; ++k) j.t[k] = static_cast<std::int16_t>(static_cast<std::uint16_t>(static_cast<std::uint16_t>(p.t[k]) + x[4 + k]));
        for (std::size_t k = 0; k < 3; ++k) j.s[k] = static_cast<std::uint16_t>(p.s[k] + x[7 + k]);
    }
    return out;
}
inline void put_floats(Writer& w, const float* now, std::size_t n, const float* before) {
    std::vector<std::uint32_t> v(n);
    for (std::size_t i = 0; i < n; ++i) v[i] = std::bit_cast<std::uint32_t>(now[i]) ^ (before ? std::bit_cast<std::uint32_t>(before[i]) : 0u);
    put_planes32(w, v);
}
inline void get_floats(Reader& r, float* out, std::size_t n, const float* before) {
    const auto v = get_planes32(r, n);
    for (std::size_t i = 0; i < n; ++i) out[i] = std::bit_cast<float>(v[i] ^ (before ? std::bit_cast<std::uint32_t>(before[i]) : 0u));
}
// The joints of the frame before: the skater's and each shown actor's (by instance), and the looks, for the next frame's changes.
struct Memory {
    std::optional<Packed> skater;
    std::map<std::uint32_t, Packed> actors;
    std::map<std::uint32_t, Matrices> actor_matrices;
    std::optional<std::vector<std::array<float, 12>>> looks;
};
inline void encode_frame(Writer& w, const Sample& s, Memory& memory) {
    const bool same_looks = s.actors.recorded && memory.looks && *memory.looks == s.actors.looks;
    const bool looks_change = s.actors.recorded && !same_looks && memory.looks && memory.looks->size() == s.actors.looks.size();
    w.put(static_cast<std::uint64_t>(s.tick));
    w.put(s.time);
    w.put(static_cast<std::uint8_t>((s.cut ? 1 : 0) | (s.camera ? 2 : 0) | (s.actors.recorded ? 4 : 0) | (same_looks ? 8 : 0) | (looks_change ? 16 : 0)));
    w.put(static_cast<std::uint16_t>(s.snapshot.bodies.size()));
    for (const auto& b : s.snapshot.bodies) {
        w.put(b.stable_id);
        w.put(b.flags);
        for (const float v : b.position) w.put(v);
        for (const float v : b.rotation) w.put(v);
    }
    // the skater's joints, packed about the hips (within 32 m)
    const std::array<float, 3> origin{s.hips.x, s.hips.y, s.hips.z};
    w.put(static_cast<std::uint16_t>(s.joints.size()));
    for (const float v : origin) w.put(v);
    Packed packed;
    for (const auto& m : s.joints) {
        const auto j = math::pack_joint(m, origin);
        if (!j) break;
        packed.push_back(*j);
    }
    if (packed.size() == s.joints.size()) {
        const bool delta = memory.skater && memory.skater->size() == packed.size();
        w.put(static_cast<std::uint8_t>(delta ? 2 : 0));
        put_packed(w, packed, delta ? &*memory.skater : nullptr);
        memory.skater = std::move(packed);
    } else {
        w.put(std::uint8_t{1});
        for (const auto& m : s.joints) put_floats(w, m.data(), 16, nullptr);
        memory.skater.reset();
    }
    if (s.camera) {
        const auto& c = *s.camera;
        for (const float v : {c.position.x, c.position.y, c.position.z, c.yaw, c.pitch, c.roll, c.fov_y, c.near_plane}) w.put(v);
    }
    for (const float v : {s.hips.x, s.hips.y, s.hips.z}) w.put(v);
    if (s.actors.recorded) {
        std::map<std::uint32_t, Packed> now;
        std::map<std::uint32_t, Matrices> now_matrices;
        w.put(static_cast<std::uint16_t>(s.actors.shown.size()));
        for (const auto& a : s.actors.shown) {
            w.put(a.instance);
            for (const float v : a.origin) w.put(v);
            const bool raw = !a.raw.empty();
            w.put(static_cast<std::uint16_t>(raw ? a.raw.size() : a.joints.size()));
            if (raw) {
                const auto before = memory.actor_matrices.find(a.instance);
                const bool delta = before != memory.actor_matrices.end() && before->second.size() == a.raw.size();
                w.put(static_cast<std::uint8_t>(delta ? 3 : 1));
                for (std::size_t i = 0; i < a.raw.size(); ++i) put_floats(w, a.raw[i].data(), 16, delta ? before->second[i].data() : nullptr);
                now_matrices[a.instance] = a.raw;
                continue;
            }
            const auto before = memory.actors.find(a.instance);
            const bool delta = before != memory.actors.end() && before->second.size() == a.joints.size();
            w.put(static_cast<std::uint8_t>(delta ? 2 : 0));
            put_packed(w, a.joints, delta ? &before->second : nullptr);
            now[a.instance] = a.joints;
        }
        memory.actors = std::move(now);
        memory.actor_matrices = std::move(now_matrices);
        if (!same_looks) {
            w.put(static_cast<std::uint16_t>(s.actors.looks.size()));
            for (std::size_t i = 0; i < s.actors.looks.size(); ++i)
                put_floats(w, s.actors.looks[i].data(), 12, looks_change ? (*memory.looks)[i].data() : nullptr);
            memory.looks = s.actors.looks;
        }
    } else {
        memory.actors.clear();
        memory.actor_matrices.clear();
        memory.looks.reset();
    }
}
inline Sample decode_frame(Reader& r, Memory& memory) {
    Sample s;
    s.tick = r.get<std::uint64_t>();
    s.time = r.get<double>();
    const auto flags = r.get<std::uint8_t>();
    s.cut = (flags & 1) != 0;
    s.snapshot.bodies.resize(r.get<std::uint16_t>());
    for (auto& b : s.snapshot.bodies) {
        b.stable_id = r.get<std::uint32_t>();
        b.flags = r.get<std::uint32_t>();
        for (auto& v : b.position) v = r.get<float>();
        for (auto& v : b.rotation) v = r.get<float>();
    }
    const auto joints = r.get<std::uint16_t>();
    std::array<float, 3> origin{};
    for (auto& v : origin) v = r.get<float>();
    const auto mode = r.get<std::uint8_t>();
    if (mode == 1) {
        s.joints.resize(joints);
        for (auto& m : s.joints) get_floats(r, m.data(), 16, nullptr);
        memory.skater.reset();
    } else {
        if (mode == 2 && (!memory.skater || memory.skater->size() != joints)) throw std::runtime_error("a track frame refers to a frame it does not follow");
        auto packed = get_packed(r, joints, mode == 2 ? &*memory.skater : nullptr);
        for (const auto& j : packed) s.joints.push_back(math::unpack_joint(j, origin));
        memory.skater = std::move(packed);
    }
    if (flags & 2) {
        render::FreeFlyCamera c;
        c.position.x = r.get<float>(); c.position.y = r.get<float>(); c.position.z = r.get<float>();
        c.yaw = r.get<float>(); c.pitch = r.get<float>(); c.roll = r.get<float>(); c.fov_y = r.get<float>(); c.near_plane = r.get<float>();
        s.camera = c;
    }
    s.hips.x = r.get<float>(); s.hips.y = r.get<float>(); s.hips.z = r.get<float>();
    if (flags & 4) {
        s.actors.recorded = true;
        std::map<std::uint32_t, Packed> now;
        std::map<std::uint32_t, Matrices> now_matrices;
        s.actors.shown.resize(r.get<std::uint16_t>());
        for (auto& a : s.actors.shown) {
            a.instance = r.get<std::uint32_t>();
            for (auto& v : a.origin) v = r.get<float>();
            const auto n = r.get<std::uint16_t>();
            const auto actor_mode = r.get<std::uint8_t>();
            if (actor_mode == 1 || actor_mode == 3) {
                const auto before = memory.actor_matrices.find(a.instance);
                if (actor_mode == 3 && (before == memory.actor_matrices.end() || before->second.size() != n)) throw std::runtime_error("a track actor refers to a frame it does not follow");
                a.raw.resize(n);
                for (std::size_t i = 0; i < n; ++i) get_floats(r, a.raw[i].data(), 16, actor_mode == 3 ? before->second[i].data() : nullptr);
                now_matrices[a.instance] = a.raw;
                continue;
            }
            const auto before = memory.actors.find(a.instance);
            if (actor_mode == 2 && (before == memory.actors.end() || before->second.size() != n)) throw std::runtime_error("a track actor refers to a frame it does not follow");
            a.joints = get_packed(r, n, actor_mode == 2 ? &before->second : nullptr);
            now[a.instance] = a.joints;
        }
        memory.actors = std::move(now);
        memory.actor_matrices = std::move(now_matrices);
        if (flags & 8) {
            if (!memory.looks) throw std::runtime_error("a track frame keeps looks it never had");
            s.actors.looks = *memory.looks;
        } else {
            s.actors.looks.resize(r.get<std::uint16_t>());
            if ((flags & 16) && (!memory.looks || memory.looks->size() != s.actors.looks.size())) throw std::runtime_error("a track frame changes looks it never had");
            for (std::size_t i = 0; i < s.actors.looks.size(); ++i) get_floats(r, s.actors.looks[i].data(), 12, (flags & 16) ? (*memory.looks)[i].data() : nullptr);
            memory.looks = s.actors.looks;
        }
    } else {
        memory.actors.clear();
        memory.actor_matrices.clear();
        memory.looks.reset();
    }
    return s;
}
} // namespace track_detail

// The frames as a track (the Sample's extra records are not kept).
inline std::vector<std::uint8_t> encode_track(std::span<const Sample> samples) {
    using namespace track_detail;
    Writer w;
    for (const char c : std::string_view("S3TRK4")) w.put(c);
    w.put(static_cast<std::uint32_t>(samples.size()));
    Memory memory;
    for (const auto& s : samples) encode_frame(w, s, memory);
    return std::move(w.out);
}

// The track's frames back (presentation only: no extra records). Throws on a damaged or cut track.
inline std::vector<Sample> decode_track(std::span<const std::uint8_t> bytes) {
    using namespace track_detail;
    Reader r{bytes};
    char magic[6];
    for (auto& c : magic) c = r.get<char>();
    if (std::string_view(magic, 6) != "S3TRK4") throw std::runtime_error("not a track this build reads");
    const auto count = r.get<std::uint32_t>();
    std::vector<Sample> out;
    out.reserve(count);
    Memory memory;
    for (std::uint32_t f = 0; f < count; ++f) out.push_back(decode_frame(r, memory));
    if (r.at != bytes.size()) throw std::runtime_error("the track has bytes left over");
    return out;
}

} // namespace skate3::replay
