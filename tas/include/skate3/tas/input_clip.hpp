// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== TAS saved inputs ==== (user, 2026-12-13: "all a user to save section of inputs as alot skate 3 is kinda the same shi") a stretch
// of a take's inputs kept in a file of its own (<tas-runs>\inputs\<name>.s3tasclip) and put into any TAS run later: inserted as new
// ticks or written over ticks. Text, so it can be read and shared:
//   S3TASCLIP 1
//   channels <S3TAS_CH_* mask> <button mask>      the lanes it holds (the others are neutral in its rows)
//   ticks <n>
//   <buttons> <LT> <RT> <LX> <LY> <RX> <RY> <flags>   n lines, one a tick
//   end
#include "skate3/tas/core_abi.h"

#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::tas {

struct InputClip {
    std::uint32_t channels = S3TAS_CH_ALL;
    std::uint16_t buttons = 0xFFFF;
    std::vector<S3TasPad> rows;
};

inline std::string write_input_clip(const InputClip& c) {
    std::ostringstream o;
    o << "S3TASCLIP 1\nchannels " << (c.channels & S3TAS_CH_ALL) << ' ' << c.buttons << "\nticks " << c.rows.size() << '\n';
    for (const auto& r : c.rows)
        o << r.buttons << ' ' << int(r.left_trigger) << ' ' << int(r.right_trigger) << ' ' << r.lx << ' ' << r.ly << ' ' << r.rx << ' ' << r.ry << ' '
          << int(r.flags) << '\n';
    o << "end\n";
    return o.str();
}

// false and `error` set when the text is not a whole saved-inputs file (a file from disk: every value checked)
inline bool read_input_clip(std::string_view text, InputClip& out, std::string* error) {
    const auto fail = [&](const char* why) { if (error) *error = why; return false; };
    std::istringstream in{std::string(text)};
    std::string word;
    long long channels = 0, buttons = 0, ticks = 0;
    if (!(in >> word) || word != "S3TASCLIP" || !(in >> word) || word != "1") return fail("not a saved-inputs file");
    if (!(in >> word) || word != "channels" || !(in >> channels >> buttons) || channels <= 0 || channels > S3TAS_CH_ALL || buttons < 0 || buttons > 0xFFFF)
        return fail("its channels line is damaged");
    if (!(in >> word) || word != "ticks" || !(in >> ticks) || ticks < 0 || ticks > 60ll * 60 * 60 * 4) return fail("its ticks line is damaged");
    InputClip c;
    c.channels = static_cast<std::uint32_t>(channels);
    c.buttons = static_cast<std::uint16_t>(buttons);
    c.rows.reserve(static_cast<std::size_t>(ticks));
    for (long long i = 0; i < ticks; ++i) {
        long long v[8] = {};
        for (auto& x : v) if (!(in >> x)) return fail("it is cut short");
        if (v[0] < 0 || v[0] > 0xFFFF || v[1] < 0 || v[1] > 255 || v[2] < 0 || v[2] > 255 || v[7] < 0 || v[7] > 255) return fail("a row is damaged");
        for (int k = 3; k < 7; ++k) if (v[k] < -32768 || v[k] > 32767) return fail("a row is damaged");
        S3TasPad r{};
        r.buttons = static_cast<std::uint16_t>(v[0]);
        r.left_trigger = static_cast<std::uint8_t>(v[1]);
        r.right_trigger = static_cast<std::uint8_t>(v[2]);
        r.lx = static_cast<std::int16_t>(v[3]);
        r.ly = static_cast<std::int16_t>(v[4]);
        r.rx = static_cast<std::int16_t>(v[5]);
        r.ry = static_cast<std::int16_t>(v[6]);
        r.flags = static_cast<std::uint8_t>(v[7]);
        c.rows.push_back(r);
    }
    if (!(in >> word) || word != "end") return fail("it is cut short");
    out = std::move(c);
    return true;
}

} // namespace skate3::tas
