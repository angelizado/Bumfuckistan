// SPDX-License-Identifier: GPL-3.0-only
// ==== TAS saved inputs ==== input_clip.hpp: a saved stretch of inputs round trips, and damaged files are refused.
#include "skate3/tas/input_clip.hpp"

#include <cstdio>
#include <string>

namespace {
int g_failed = 0;
void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failed;
}
} // namespace

int main() {
    using namespace skate3::tas;
    InputClip c;
    c.channels = S3TAS_CH_LX | S3TAS_CH_BUTTONS;
    c.buttons = 0x1000;
    for (int i = 0; i < 40; ++i) {
        S3TasPad p{};
        p.buttons = i % 3 ? 0x1000 : 0;
        p.lx = static_cast<std::int16_t>(i * 1000 - 32768);
        p.left_trigger = 255;
        p.ry = -32768;
        p.flags = static_cast<std::uint8_t>(i & 1);
        c.rows.push_back(p);
    }
    const auto text = write_input_clip(c);
    InputClip back;
    std::string why;
    check(read_input_clip(text, back, &why) && back.channels == c.channels && back.buttons == 0x1000 && back.rows.size() == 40, "round trip: header");
    bool same = true;
    for (std::size_t i = 0; i < 40; ++i) {
        const auto &a = c.rows[i], &b = back.rows[i];
        same &= a.buttons == b.buttons && a.lx == b.lx && a.ry == b.ry && a.left_trigger == b.left_trigger && a.flags == b.flags;
    }
    check(same, "round trip: every row");
    check(!read_input_clip(text.substr(0, text.size() - 10), back, &why), "cut short: refused");
    check(!read_input_clip("S3TASCLIP 1\nchannels 999 0\nticks 0\nend\n", back, &why), "bad channels: refused");
    check(!read_input_clip("S3TASCLIP 1\nchannels 1 0\nticks 1\n0 0 0 40000 0 0 0 0\nend\n", back, &why), "a stick out of range: refused");
    check(!read_input_clip("S3TAS 1\n", back, &why) && why == "not a saved-inputs file", "another file: says so");
    check(read_input_clip("S3TASCLIP 1\nchannels 127 65535\nticks 0\nend\n", back, &why) && back.rows.empty(), "an empty clip reads");
    std::printf(g_failed ? "FAILED %d\n" : "input_clip_tests: all passed\n", g_failed);
    return g_failed ? 1 : 0;
}
