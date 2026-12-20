// SPDX-License-Identifier: GPL-3.0-only
// HOST mod (local drop-in build, not retail): Video Settings' Dynamic Shadows and custom HDRI sky (host_graphics.hpp).
#include "skate3/assets/host_graphics.hpp"
#include "skate3/assets/exr_dwa.hpp"
#include "skate3/assets/exr_piz.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/assets/zlib_inflate.hpp"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <fstream>
#include <future>
#include <limits>
#include <map>
#include <iostream>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <thread>

#include <utility>

namespace skate3::assets {
namespace {

constexpr std::uint64_t kMaxSkyFileBytes = 768ull << 20;
constexpr std::uint32_t kMaxSkyWidth = 8192, kMaxSkyHeight = 8192;
constexpr std::uint64_t kMaxSkyPixels = 8192ull * 4096ull;
constexpr std::uint32_t kGpuWidth = 4096, kLightWidth = 256;
// HDRI light direction (prepare_sky): a compact sun with >= half its sky's irradiance, else a bright region >= 30 x the median at
// >= 15 degrees. Measured on four Poly Haven skies: kloofendal (day) sun 4.1, region 233 at 48 degrees; belfast sunset region 11,
// qwantani night (exposed like a day sky) sun 0.1 (its moon), region 19, satara night region 125 (city glow): the three regions all
// on the horizon row (8 degrees). Only kloofendal gets a direction; the others keep the game's sun.
constexpr float kSunRatio = 0.5f, kRegionRatio = 30.f, kRegionMinY = 0.26f, kRayRegionRatio = 2.5f;
constexpr float kSkyLevel = 0.35f; // the linear level tone_out shows like the retail sky's brightness (display ~0.76)

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
float luminance(const float* c) { return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2]; }

// Approximate blackbody sRGB from Tanner Helland's fit to Mitchell Charity's data.
// https://tannerhelland.com/2012/09/18/convert-temperature-rgb-algorithm-code.html
std::array<float, 4> light_temperature(int kelvin) {
    if (kelvin == 0) return {};
    const float t = static_cast<float>(kelvin) / 100.f;
    std::array<float, 4> rgb;
    if (t <= 66.f) {
        rgb = {255.f, 99.4708026f * std::log(t) - 161.1195682f,
               t <= 19.f ? 0.f : 138.5177312f * std::log(t - 10.f) - 305.0447927f, 1.f};
    } else {
        rgb = {329.6987274f * std::pow(t - 60.f, -0.13320476f),
               288.1221695f * std::pow(t - 60.f, -0.07551485f), 255.f, 1.f};
    }
    for (std::size_t i = 0; i < 3; ++i) {
        const float srgb = std::clamp(rgb[i] / 255.f, 0.f, 1.f);
        rgb[i] = srgb <= 0.04045f ? srgb / 12.92f : std::pow((srgb + 0.055f) / 1.055f, 2.4f);
    }
    const float level = luminance(rgb.data());
    for (std::size_t i = 0; i < 3; ++i) rgb[i] /= level;
    return rgb;
}

// ------------------------------------------------------------------ state (set by mods: research/modding/MOD_SYSTEM.md)
HostGraphics clamp_graphics(HostGraphics g) {
    g.sky_rotation = (g.sky_rotation % 360 + 360) % 360;
    g.sky_brightness = std::clamp(g.sky_brightness, -10, 4);
    if (g.sun_temperature_kelvin != 0)
        g.sun_temperature_kelvin = std::clamp(g.sun_temperature_kelvin, kMinLightTemperature, kMaxLightTemperature);
    if (g.lamp_temperature_kelvin != 0)
        g.lamp_temperature_kelvin = std::clamp(g.lamp_temperature_kelvin, kMinLightTemperature, kMaxLightTemperature);
    g.weather = std::clamp(g.weather, 0, 6); // render::weather_kind_clear .. weather_kind_after_rain
    g.weather_intensity = std::isfinite(g.weather_intensity) ? std::clamp(g.weather_intensity, 0.1f, 1.f) : 0.5f;
    g.weather_wetness = std::isfinite(g.weather_wetness) ? std::clamp(g.weather_wetness, 0.1f, 1.f) : 0.3f;
    return g;
}
HostGraphics& graphics_state() { static HostGraphics g; return g; } // retail until a mod changes it
std::optional<std::pair<int, float>>& weather_override() { static std::optional<std::pair<int, float>> w; return w; } // --weather (main.cpp)
bool& debug_toggle_requested() { static bool b = false; return b; }

// ------------------------------------------------------------------ decode helpers
std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::error_code ec;
    const auto size = skate3::io::file_size(path, ec);
    if (ec) throw std::runtime_error("cannot read " + path.filename().string());
    if (size > kMaxSkyFileBytes) throw std::runtime_error(path.filename().string() + " is larger than 768 MiB");
    skate3::io::ifstream f(path, std::ios::binary);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!f || !f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("cannot read " + path.filename().string());
    return bytes;
}
void check_size(std::uint64_t w, std::uint64_t h) {
    if (w == 0 || h == 0) throw std::runtime_error("the image is empty");
    if (w > kMaxSkyWidth || h > kMaxSkyHeight || w * h > kMaxSkyPixels)
        throw std::runtime_error("the image is " + std::to_string(w) + " x " + std::to_string(h) + " (at most 8192 x 4096)");
}

// Radiance RGBE (.hdr): "#?RADIANCE" / "#?RGBE", FORMAT=32-bit_rle_rgbe, "-Y h +X w" (or "+Y h +X w"), flat, old-RLE or new-RLE scanlines.
HdrImage decode_radiance(std::span<const std::uint8_t> data) {
    std::size_t at = 0;
    const auto line = [&] {
        std::string s;
        while (at < data.size() && data[at] != '\n') s += static_cast<char>(data[at++]);
        if (at >= data.size()) throw std::runtime_error("the Radiance header is truncated");
        ++at;
        if (!s.empty() && s.back() == '\r') s.pop_back();
        return s;
    };
    if (line().rfind("#?", 0) != 0) throw std::runtime_error("not a Radiance .hdr file (no #? signature)");
    for (std::string s = line(); !s.empty(); s = line()) {
        if (s.rfind("FORMAT=", 0) == 0 && s != "FORMAT=32-bit_rle_rgbe")
            throw std::runtime_error("unsupported Radiance format " + s.substr(7) + " (only 32-bit_rle_rgbe)");
    }
    std::istringstream res(line());
    std::string ya, xa;
    long long h = 0, w = 0;
    if (!(res >> ya >> h >> xa >> w) || (ya != "-Y" && ya != "+Y") || xa != "+X")
        throw std::runtime_error("unsupported Radiance resolution line (expected -Y height +X width)");
    if (w <= 0 || h <= 0 || w > 65536 || h > 65536) check_size(static_cast<std::uint64_t>(std::max(0ll, w)), static_cast<std::uint64_t>(std::max(0ll, h)));
    const auto width = static_cast<std::uint32_t>(w), height = static_cast<std::uint32_t>(h);
    // An image over 8192 x 4096 (a 16k or 32k panorama) is averaged down by 2, 4, ... while it is read, so it fits (the sky is shrunk
    // to 4096 wide for the GPU anyway; a 16k one at full size would need about 1.6 GB). Each output texel is the mean of its block.
    std::uint32_t step = 1;
    while (width / step > kMaxSkyWidth || std::uint64_t{width / step} * (height / step) > kMaxSkyPixels) step *= 2;
    const std::uint32_t out_w = width / step, out_h = height / step;
    check_size(out_w, out_h);
    HdrImage out;
    out.width = out_w;
    out.height = out_h;
    out.rgb.assign(std::size_t{out_w} * out_h * 3, 0.f);
    const float block = 1.f / static_cast<float>(step * step);
    std::vector<std::uint8_t> row(std::size_t{width} * 4);
    const auto byte = [&]() -> std::uint8_t {
        if (at >= data.size()) throw std::runtime_error("the Radiance pixel data is truncated");
        return data[at++];
    };
    for (std::uint32_t y = 0; y < height; ++y) {
        const bool new_rle = width >= 8 && width < 0x8000 && at + 4 <= data.size() && data[at] == 2 && data[at + 1] == 2 &&
                             (data[at + 2] & 0x80) == 0;
        if (new_rle) {
            if ((static_cast<std::uint32_t>(data[at + 2]) << 8 | data[at + 3]) != width) throw std::runtime_error("bad Radiance scanline width");
            at += 4;
            for (std::uint32_t c = 0; c < 4; ++c) {
                for (std::uint32_t x = 0; x < width;) {
                    std::uint32_t count = byte();
                    if (count > 128) {
                        count -= 128;
                        if (x + count > width) throw std::runtime_error("bad Radiance run length");
                        const std::uint8_t v = byte();
                        for (std::uint32_t k = 0; k < count; ++k) row[std::size_t{x++} * 4 + c] = v;
                    } else {
                        if (count == 0 || x + count > width) throw std::runtime_error("bad Radiance literal length");
                        for (std::uint32_t k = 0; k < count; ++k) row[std::size_t{x++} * 4 + c] = byte();
                    }
                }
            }
        } else { // flat pixels, with the old run-length form (1, 1, 1, n): repeat the previous pixel n << shift times
            int shift = 0;
            for (std::uint32_t x = 0; x < width;) {
                std::uint8_t p[4] = {byte(), byte(), byte(), byte()};
                if (p[0] == 1 && p[1] == 1 && p[2] == 1) {
                    if (x == 0) throw std::runtime_error("bad Radiance run at the start of a scanline");
                    const std::uint32_t count = static_cast<std::uint32_t>(p[3]) << shift;
                    if (x + count > width) throw std::runtime_error("bad Radiance run length");
                    for (std::uint32_t k = 0; k < count; ++k, ++x) std::memcpy(&row[std::size_t{x} * 4], &row[std::size_t{x - 1} * 4], 4);
                    shift += 8;
                } else {
                    std::memcpy(&row[std::size_t{x++} * 4], p, 4);
                    shift = 0;
                }
            }
        }
        const std::uint32_t target = (ya == "-Y" ? y : height - 1 - y) / step;
        if (target >= out_h) continue; // the last rows of an odd-sized image past the last full block
        float* dst = &out.rgb[std::size_t{target} * out_w * 3];
        for (std::uint32_t x = 0; x < width; ++x) {
            const std::uint8_t* p = &row[std::size_t{x} * 4];
            if (p[3] == 0 || x / step >= out_w) continue;
            const float f = std::ldexp(1.f, static_cast<int>(p[3]) - (128 + 8)) * block;
            for (int c = 0; c < 3; ++c) dst[(x / step) * 3 + static_cast<std::uint32_t>(c)] += (static_cast<float>(p[c]) + .5f) * f;
        }
    }
    return out;
}

float half_to_float(std::uint16_t h) {
    const std::uint32_t sign = (h >> 15) & 1u, exponent = (h >> 10) & 31u, mantissa = h & 1023u;
    float v;
    if (exponent == 0) v = std::ldexp(static_cast<float>(mantissa), -24);
    else if (exponent == 31) v = mantissa ? std::numeric_limits<float>::quiet_NaN() : std::numeric_limits<float>::infinity();
    else v = std::ldexp(static_cast<float>(mantissa | 1024u), static_cast<int>(exponent) - 25);
    return sign ? -v : v;
}

// OpenEXR, single-part scanline files: NONE / RLE / ZIPS / ZIP / PIZ / DWAA / DWAB, HALF / FLOAT / UINT channels R G B (or Y), no
// subsampling.
// An image over 8192 x 4096 (a 12k or 16k panorama) is averaged down by 2, 4, ... while it is read, as the Radiance reader does.
HdrImage decode_exr(std::span<const std::uint8_t> data) {
    std::size_t at = 0;
    const auto need = [&](std::size_t n) { if (at + n > data.size() || at + n < at) throw std::runtime_error("the EXR file is truncated"); };
    const auto u32 = [&] { need(4); std::uint32_t v; std::memcpy(&v, &data[at], 4); at += 4; return v; };
    const auto i32 = [&] { return static_cast<std::int32_t>(u32()); };
    const auto cstring = [&] {
        std::string s;
        for (;;) { need(1); const char c = static_cast<char>(data[at++]); if (!c) break; s += c; if (s.size() > 255) throw std::runtime_error("bad EXR header"); }
        return s;
    };
    if (u32() != 20000630u) throw std::runtime_error("not an OpenEXR file");
    const std::uint32_t version = u32();
    if ((version & 0xffu) != 2u) throw std::runtime_error("unsupported OpenEXR version");
    if (version & 0x200u) throw std::runtime_error("tiled EXR files are not supported (save it as scanline)");
    if (version & 0x1800u) throw std::runtime_error("multi-part or deep EXR files are not supported");
    struct Channel { std::string name; std::int32_t type = 1; };
    std::vector<Channel> channels;
    int compression = -1;
    std::int32_t box[4]{};
    bool have_box = false;
    for (;;) {
        const std::string name = cstring();
        if (name.empty()) break;
        const std::string type = cstring();
        const std::int32_t size = i32();
        if (size < 0) throw std::runtime_error("bad EXR header");
        need(static_cast<std::size_t>(size));
        const std::size_t end = at + static_cast<std::size_t>(size);
        if (name == "channels" && type == "chlist") {
            while (at < end && data[at] != 0) {
                Channel c;
                c.name = cstring();
                c.type = i32();
                at += 4; // pLinear + reserved
                const std::int32_t xs = i32(), ys = i32();
                if (xs != 1 || ys != 1) throw std::runtime_error("subsampled EXR channels are not supported");
                if (c.type < 0 || c.type > 2) throw std::runtime_error("bad EXR channel type");
                channels.push_back(std::move(c));
            }
        } else if (name == "compression" && size == 1) compression = data[at];
        else if (name == "dataWindow" && type == "box2i" && size == 16) {
            for (int k = 0; k < 4; ++k) std::memcpy(&box[k], &data[at + 4 * static_cast<std::size_t>(k)], 4);
            have_box = true;
        }
        at = end;
    }
    if (channels.empty() || !have_box || compression < 0) throw std::runtime_error("the EXR header has no channels, data window or compression");
    if (compression > 4 && compression != 8 && compression != 9)
        throw std::runtime_error("unsupported EXR compression (" +
                                 (compression == 5 ? std::string("PXR24") : compression == 6 || compression == 7 ? std::string("B44")
                                                                          : compression == 10 ? std::string("HTJ2K")
                                                                                              : "type " + std::to_string(compression)) +
                                 "); save it uncompressed, RLE, ZIP, ZIPS, PIZ, DWAA or DWAB");
    const std::int64_t w64 = std::int64_t{box[2]} - box[0] + 1, h64 = std::int64_t{box[3]} - box[1] + 1;
    if (w64 <= 0 || h64 <= 0 || w64 > 65536 || h64 > 65536)
        check_size(static_cast<std::uint64_t>(std::max<std::int64_t>(0, w64)), static_cast<std::uint64_t>(std::max<std::int64_t>(0, h64)));
    const auto width = static_cast<std::uint32_t>(w64), height = static_cast<std::uint32_t>(h64);
    std::uint32_t step = 1; // each output texel is the mean of a step x step block
    while (width / step > kMaxSkyWidth || std::uint64_t{width / step} * (height / step) > kMaxSkyPixels) step *= 2;
    const std::uint32_t out_w = width / step, out_h = height / step;
    check_size(out_w, out_h);
    const auto find = [&](char letter) -> int {
        for (std::size_t k = 0; k < channels.size(); ++k) {
            const auto& n = channels[k].name;
            if (n.size() == 1 ? n[0] == letter : (n.size() >= 2 && n[n.size() - 2] == '.' && n.back() == letter)) return static_cast<int>(k);
        }
        return -1;
    };
    int source[3] = {find('R'), find('G'), find('B')};
    if (source[0] < 0 || source[1] < 0 || source[2] < 0) {
        const int y = find('Y');
        if (y < 0) throw std::runtime_error("the EXR file has no R, G, B (or Y) channels");
        source[0] = source[1] = source[2] = y;
    }
    std::vector<std::size_t> offset(channels.size());
    std::size_t pixel_bytes = 0;
    for (std::size_t k = 0; k < channels.size(); ++k) { offset[k] = pixel_bytes; pixel_bytes += channels[k].type == 1 ? 2u : 4u; }
    const std::size_t line_bytes = pixel_bytes * width; // channel-planar within a line: offset[k] * width
    const std::uint32_t lines_per_chunk = compression == 3 ? 16u : compression == 4 || compression == 8 ? 32u : compression == 9 ? 256u : 1u;
    std::vector<int> words; // PIZ: 16-bit words per sample of each channel
    std::vector<ExrDwaChannel> dwa_channels; // DWAA / DWAB: each channel's name and type
    for (const auto& c : channels) { words.push_back(c.type == 1 ? 1 : 2); dwa_channels.push_back({c.name, c.type}); }
    const std::uint32_t chunks = (height + lines_per_chunk - 1) / lines_per_chunk;
    need(std::size_t{chunks} * 8);
    std::vector<std::uint64_t> table(chunks);
    std::memcpy(table.data(), &data[at], std::size_t{chunks} * 8);
    HdrImage out;
    out.width = out_w;
    out.height = out_h;
    out.rgb.assign(std::size_t{out_w} * out_h * 3, 0.f);
    const float block = 1.f / static_cast<float>(step * step);
    std::vector<std::uint8_t> raw, tmp;
    for (std::uint32_t chunk = 0; chunk < chunks; ++chunk) {
        if (table[chunk] + 8 > data.size()) throw std::runtime_error("bad EXR chunk offset");
        at = static_cast<std::size_t>(table[chunk]);
        const std::int32_t y0 = i32();
        const std::int32_t packed = i32();
        if (packed < 0) throw std::runtime_error("bad EXR chunk size");
        need(static_cast<std::size_t>(packed));
        const std::int64_t first = std::int64_t{y0} - box[1];
        if (first < 0 || first >= height) throw std::runtime_error("bad EXR chunk line");
        const auto lines = std::min<std::uint32_t>(lines_per_chunk, height - static_cast<std::uint32_t>(first));
        const std::size_t expected = line_bytes * lines;
        const std::span<const std::uint8_t> in(&data[at], static_cast<std::size_t>(packed));
        if (compression == 0 || in.size() == expected) raw.assign(in.begin(), in.end()); // stored as is (also when packing did not help)
        else if (compression == 4) raw = exr_piz_decompress(in, words, width, lines);
        else if (compression == 8 || compression == 9) raw = exr_dwa_decompress(in, dwa_channels, width, lines);
        else {
            if (compression == 1) { // RLE: signed counts, then the shared predictor / interleave below
                tmp.clear();
                for (std::size_t i = 0; i < in.size();) {
                    const int count = static_cast<std::int8_t>(in[i++]);
                    if (count < 0) {
                        if (i + static_cast<std::size_t>(-count) > in.size()) throw std::runtime_error("bad EXR RLE data");
                        tmp.insert(tmp.end(), in.begin() + static_cast<std::ptrdiff_t>(i), in.begin() + static_cast<std::ptrdiff_t>(i) - count);
                        i += static_cast<std::size_t>(-count);
                    } else {
                        if (i >= in.size()) throw std::runtime_error("bad EXR RLE data");
                        tmp.insert(tmp.end(), static_cast<std::size_t>(count) + 1, in[i++]);
                    }
                    if (tmp.size() > expected) throw std::runtime_error("bad EXR RLE data");
                }
                if (tmp.size() != expected) throw std::runtime_error("bad EXR RLE data");
            } else tmp = zlib_decompress(in, expected);
            for (std::size_t i = 1; i < tmp.size(); ++i) tmp[i] = static_cast<std::uint8_t>(tmp[i - 1] + tmp[i] - 128);
            raw.resize(expected);
            const std::size_t half = (expected + 1) / 2;
            for (std::size_t i = 0; i < expected; ++i) raw[i] = (i & 1) ? tmp[half + i / 2] : tmp[i / 2];
        }
        if (raw.size() != expected) throw std::runtime_error("bad EXR chunk data");
        for (std::uint32_t l = 0; l < lines; ++l) {
            const std::uint32_t target = (static_cast<std::uint32_t>(first) + l) / step;
            if (target >= out_h) continue; // the last rows of an odd-sized image past the last full block
            const std::uint8_t* src = raw.data() + line_bytes * l;
            float* dst = &out.rgb[std::size_t{target} * out_w * 3];
            for (int c = 0; c < 3; ++c) {
                const auto k = static_cast<std::size_t>(source[c]);
                const std::uint8_t* plane = src + offset[k] * width;
                for (std::uint32_t x = 0; x < out_w * step; ++x) {
                    float v;
                    if (channels[k].type == 1) { std::uint16_t hv; std::memcpy(&hv, plane + 2 * std::size_t{x}, 2); v = half_to_float(hv); }
                    else if (channels[k].type == 2) std::memcpy(&v, plane + 4 * std::size_t{x}, 4);
                    else { std::uint32_t uv; std::memcpy(&uv, plane + 4 * std::size_t{x}, 4); v = static_cast<float>(uv); }
                    if (std::isfinite(v) && v > 0.f) dst[std::size_t{x / step} * 3 + static_cast<std::size_t>(c)] += v * block;
                }
            }
        }
    }
    return out;
}

// Box reduction by an integer factor (the last partial blocks are dropped).
HdrImage reduce(const HdrImage& in, std::uint32_t factor) {
    if (factor <= 1) return in;
    HdrImage out;
    out.width = std::max(1u, in.width / factor);
    out.height = std::max(1u, in.height / factor);
    out.rgb.assign(std::size_t{out.width} * out.height * 3, 0.f);
    const std::uint32_t fx = std::min(factor, in.width), fy = std::min(factor, in.height);
    const float weight = 1.f / static_cast<float>(fx * fy);
    for (std::uint32_t y = 0; y < out.height; ++y)
        for (std::uint32_t x = 0; x < out.width; ++x) {
            float sum[3]{};
            for (std::uint32_t j = 0; j < fy; ++j) {
                const float* row = &in.rgb[(std::size_t{y} * fy + j) * in.width * 3];
                for (std::uint32_t i = 0; i < fx; ++i)
                    for (int c = 0; c < 3; ++c) sum[c] += row[(std::size_t{x} * fx + i) * 3 + static_cast<std::size_t>(c)];
            }
            for (int c = 0; c < 3; ++c) out.rgb[(std::size_t{y} * out.width + x) * 3 + static_cast<std::size_t>(c)] = sum[c] * weight;
        }
    return out;
}

// ------------------------------------------------------------------ worker jobs
std::atomic<std::uint64_t> g_image_ids{0};
std::shared_ptr<const PreparedSky> load_job(std::string path) {
    const HdrImage image = load_hdr_image(std::filesystem::path(std::u8string(path.begin(), path.end())));
    return std::make_shared<const PreparedSky>(prepare_sky(image, std::move(path)));
}

struct SkyJobs {
    std::map<std::string, std::shared_ptr<const PreparedSky>> cache; // up to three decoded skies
    std::deque<std::string> cache_order;
    std::string failed; // the selected name whose decode failed (not retried until the selection changes)
    std::future<std::shared_ptr<const PreparedSky>> loading;
    std::string loading_name;
    std::string error; // the last decode error (sky_status)
};
SkyJobs& jobs() { static SkyJobs j; return j; }
void remember(const std::shared_ptr<const PreparedSky>& sky) {
    auto& j = jobs();
    if (!j.cache.contains(sky->name)) j.cache_order.push_back(sky->name);
    j.cache[sky->name] = sky;
    while (j.cache_order.size() > 3) { j.cache.erase(j.cache_order.front()); j.cache_order.pop_front(); }
}
bool ready(const auto& future) { return future.valid() && future.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }

void publish() {
    const HostGraphics& g = graphics_state();
    render::HostLighting l;
    l.dynamic_lighting = g.dynamic_lighting;
    l.dynamic_shadows = g.dynamic_shadows;
    l.street_lamps = std::clamp(g.street_lamps, 0, 2);
    l.lamp_brightness = std::clamp(g.lamp_brightness, 0.f, 4.f);
    l.sun_temperature = light_temperature(g.sun_temperature_kelvin);
    l.lamp_temperature = light_temperature(g.lamp_temperature_kelvin);
    if (g.lamp_hue >= 0.f) { // a picked colour: linear (squared, as a Lamp Editor light's), unit luminance at full brightness
        auto rgb = lamp_editor_rgb(g.lamp_hue, std::clamp(g.lamp_saturation, 0.f, 1.f), 1.f);
        for (auto& c : rgb) c *= c;
        const float level = std::clamp(g.lamp_value, 0.f, 1.f);
        const float scale = level * level / luminance(rgb.data());
        l.lamp_temperature = {rgb[0] * scale, rgb[1] * scale, rgb[2] * scale, 1.f};
    }
    l.live_reflections = g.live_reflections;
    l.baked_reflections = g.baked_reflections && !g.live_reflections; // ==== reflection source ====
    l.fog = std::clamp(g.fog, 0, 3);
    l.light_bloom = std::clamp(g.light_bloom, 0.f, 2.f);
    l.fog_look.density = std::clamp(g.fog_look.density, 0.1f, 5.f);
    l.fog_look.start = std::clamp(g.fog_look.start, 0.f, 500.f);
    l.fog_look.brightness = std::clamp(g.fog_look.brightness, 0.f, 2.f);
    l.fog_look.tint = std::clamp(g.fog_look.tint, 0, render::host_fog_tint_count - 1);
    l.dof = g.dof;
    l.dof.focus = std::clamp(g.dof.focus, 0, 1);
    l.dof.distance = std::clamp(g.dof.distance, 0.5f, 500.f);
    l.dof.strength = std::clamp(g.dof.strength, 0.f, 2.f);
    l.dof.range = std::clamp(g.dof.range, 0.f, 100.f);
    l.sun_rays = std::clamp(g.sun_rays, 0.f, 2.f);
    l.god_rays = std::clamp(g.god_rays, 0.f, 2.f);
    l.skin_scatter = g.subsurface_skin ? 1.f : 0.f;
    l.surface_detail = g.surface_detail;
    l.ambient_occlusion = g.ambient_occlusion;
    l.neon_indicators = g.neon_indicators;
    l.scene_refinements = g.scene_refinements;
    l.foliage_season = std::clamp(g.foliage_season, 0, 5);
    l.water.shader = g.water_shader;
    l.water.ocean = g.water_ocean;
    l.water.reflection_detail = std::clamp(g.water_reflection_detail, 0, 3);
    l.water.fine_waves = g.water_fine_waves;
    l.water.shore_foam = g.water_shore_foam;
    l.water.caustics = g.water_caustics;
    l.water.glitter = g.water_glitter;
    l.water.whitecaps = g.water_whitecaps;
    l.water.crest_light = g.water_crest_light;
    l.weather.kind = g.weather;
    l.weather.intensity = g.weather_intensity;
    l.weather.wetness = g.weather_wetness;
    l.weather.fade = g.weather_fade;
    l.weather.off = g.weather_off || g.weather_mod_off;
    if (const auto& forced = weather_override()) { // (After Rain: its level is the Wetness)
        l.weather.kind = forced->first;
        (forced->first == render::weather_kind_after_rain ? l.weather.wetness : l.weather.intensity) = forced->second;
        l.weather.off = false;
    }
    const auto& cache = jobs().cache;
    const auto found = g.sky.empty() ? cache.end() : cache.find(g.sky);
    if (found != cache.end()) {
        const PreparedSky& s = *found->second;
        l.sky = true;
        l.sky_rotation = static_cast<float>(g.sky_rotation) * std::numbers::pi_v<float> / 180.f;
        l.sky_scale = s.auto_scale * std::exp2(static_cast<float>(g.sky_brightness)); // 1 EV a step, 0 = automatic
        l.sky_sun = s.sun;
        l.sky_median = s.median;
        // Sun Rays: the clear sun, else (a cloudy day) the brightest break in the clouds, where the shafts of such a sky come from.
        if (s.has_light_dir || s.region_ratio >= kRayRegionRatio) { // image -> world, as below, at the elevation the picture shows
            const float c = std::cos(l.sky_rotation), si = std::sin(l.sky_rotation);
            const auto& d = s.has_light_dir ? s.light_dir : s.region_dir;
            l.sky_sun_seen = {c * d[0] - si * d[2], d[1], si * d[0] + c * d[2]};
        }
        if (g.dynamic_lighting && g.sky_lighting && s.has_light_dir) {
            // image -> world: the inverse of map.frag host_sky_rotate (world -> image); the elevation is kept at >= 15 degrees so a
            // low sun still gives usable shadows.
            const float c = std::cos(l.sky_rotation), si = std::sin(l.sky_rotation);
            const auto& d = s.light_dir;
            float w[3] = {c * d[0] - si * d[2], std::max(d[1], 0.26f), si * d[0] + c * d[2]};
            const float len = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
            l.sun_from_sky = true;
            for (std::size_t k = 0; k < 3; ++k) l.sky_sun_dir[k] = w[k] / len;
        }
        l.sky_light = g.sky_lighting ? 1.f : 0.f;
        l.sh = s.sh;
        l.sh_norm = s.sh_norm;
        render::set_host_sky_image(s.image);
    } else render::set_host_sky_image(nullptr);
    render::set_host_lighting(l);
}

} // namespace

HostGraphics host_graphics() { return graphics_state(); }
void set_host_graphics(const HostGraphics& graphics) {
    graphics_state() = clamp_graphics(graphics);
    publish();
}
void set_weather_override(std::optional<std::pair<int, float>> weather) {
    if (weather) weather = std::pair{std::clamp(weather->first, 0, 6), std::clamp(weather->second, 0.1f, 1.f)};
    weather_override() = weather;
    publish();
}
namespace {
LampEditorPanel& light_panel() { static LampEditorPanel panel; return panel; }
std::optional<bool>& camera_state_request() { static std::optional<bool> request; return request; }
}

std::array<float, 3> lamp_editor_rgb(float hue, float saturation, float value) {
    hue -= std::floor(hue);
    std::array<float, 3> rgb{};
    constexpr float shifts[] = {5.f, 3.f, 1.f};
    for (std::size_t i = 0; i < rgb.size(); ++i) {
        const float k = std::fmod(hue * 6.f + shifts[i], 6.f);
        rgb[i] = value * (1.f - saturation * std::clamp(std::min(k, 4.f - k), 0.f, 1.f));
    }
    return rgb;
}
const LampEditorPanel& lamp_editor_panel() { return light_panel(); }
void set_lamp_editor_panel(LampEditorPanel panel) { light_panel() = std::move(panel); }
void request_debug_camera_state(bool open) { camera_state_request() = open; }
std::optional<bool> take_debug_camera_state() { return std::exchange(camera_state_request(), std::nullopt); }
namespace { bool& debug_flying() { static bool b = false; return b; } }
void set_debug_camera_active(bool on) { debug_flying() = on; }
bool debug_camera_active() { return debug_flying(); }
bool take_debug_camera_toggle() { const bool b = debug_toggle_requested(); debug_toggle_requested() = false; return b; }
namespace { bool& debug_setting_carried() { static bool b = false; return b; } }
void carry_debug_camera_setting() { debug_setting_carried() = true; }
bool take_carried_debug_camera_setting() { return std::exchange(debug_setting_carried(), false); }
std::string host_sky_status() {
    const auto& j = jobs();
    const std::string& wanted = graphics_state().sky;
    if (wanted.empty()) return "retail";
    if (j.cache.contains(wanted)) return "ready";
    if (j.failed == wanted) return "error: " + j.error;
    return "loading";
}

bool is_custom_sky_file(const std::filesystem::path& p) {
    const auto ext = lower(p.extension().string());
    return ext == ".hdr" || ext == ".exr";
}

HdrImage load_hdr_image(const std::filesystem::path& path) {
    const auto ext = lower(path.extension().string());
    const auto bytes = read_file(path);
    if (ext == ".exr") return decode_exr(bytes);
    if (ext == ".hdr") return decode_radiance(bytes);
    throw std::runtime_error("not an .hdr or .exr file");
}

PreparedSky prepare_sky(const HdrImage& source, std::string name) {
    if (!source.width || !source.height || source.rgb.size() != std::size_t{source.width} * source.height * 3)
        throw std::runtime_error("the image has no pixels");
    PreparedSky out;
    out.name = std::move(name);
    const HdrImage gpu = reduce(source, (source.width + kGpuWidth - 1) / kGpuWidth);
    auto image = std::make_shared<render::HostSkyImage>();
    image->width = gpu.width;
    image->height = gpu.height;
    image->texels.resize(std::size_t{gpu.width} * gpu.height);
    for (std::size_t i = 0; i < image->texels.size(); ++i) image->texels[i] = render::pack_rgb9e5(gpu.rgb[3 * i], gpu.rgb[3 * i + 1], gpu.rgb[3 * i + 2]);
    image->id = ++g_image_ids;
    out.image = std::move(image);

    // Lighting from a small copy, with the same direction mapping as map.frag's sky lookup: u = 0.5 + atan2(x, -z) / 2pi,
    // v = acos(y) / pi (row 0 straight up). First the sky level: the upper hemisphere's median luminance.
    const HdrImage small = reduce(gpu, (gpu.width + kLightWidth - 1) / kLightWidth);
    constexpr float pi = std::numbers::pi_v<float>;
    std::vector<float> upper;
    for (std::uint32_t y = 0; y < small.height / 2; ++y)
        for (std::uint32_t x = 0; x < small.width; ++x) upper.push_back(luminance(&small.rgb[(std::size_t{y} * small.width + x) * 3]));
    float median = 0.f;
    if (!upper.empty()) {
        std::nth_element(upper.begin(), upper.begin() + static_cast<std::ptrdiff_t>(upper.size() / 2), upper.end());
        median = upper[upper.size() / 2];
    }
    // The sun: texels above the horizon (lights on or below it are not a sun) over 30 x the sky level. Its irradiance (at normal incidence) and direction are kept apart; the SH
    // (Ramamoorthi & Hanrahan irradiance) sees those texels clamped to the threshold, so the ambient does not count the sun twice.
    const float sun_threshold = std::max(30.f * median, 1e-3f);
    // Below the horizon the ambient sees a ground bounce instead of the image: the upper hemisphere's mean colour x 0.3 (a grey
    // ground's albedo). City lights, glowing water or a lit floor in the HDRI would otherwise light walls and undersides from below.
    double sky_mean[3]{}, sky_weight = 0.0;
    for (std::uint32_t y = 0; y < small.height / 2; ++y) {
        const float st = std::sin((static_cast<float>(y) + .5f) / static_cast<float>(small.height) * pi);
        for (std::uint32_t x = 0; x < small.width; ++x) {
            const float* t = &small.rgb[(std::size_t{y} * small.width + x) * 3];
            const float l = luminance(t), clamp_to = l > sun_threshold ? sun_threshold / l : 1.f; // the sun is not bounced
            for (std::size_t ch = 0; ch < 3; ++ch) sky_mean[ch] += static_cast<double>(t[ch] * clamp_to * st);
            sky_weight += static_cast<double>(st);
        }
    }
    float ground[3]{};
    for (std::size_t ch = 0; ch < 3; ++ch) ground[ch] = sky_weight > 0.0 ? static_cast<float>(sky_mean[ch] / sky_weight) * 0.3f : 0.f;
    std::array<std::array<double, 3>, 9> L{};
    double sun[3]{}, sun_dir[3]{}, sun_weight = 0.0;
    for (std::uint32_t y = 0; y < small.height; ++y) {
        const float theta = (static_cast<float>(y) + .5f) / static_cast<float>(small.height) * pi;
        const float st = std::sin(theta), ct = std::cos(theta);
        const float d_omega = (2.f * pi / static_cast<float>(small.width)) * (pi / static_cast<float>(small.height)) * st;
        for (std::uint32_t x = 0; x < small.width; ++x) {
            const float phi = ((static_cast<float>(x) + .5f) / static_cast<float>(small.width) - .5f) * 2.f * pi;
            const float dx = st * std::sin(phi), dy = ct, dz = -st * std::cos(phi);
            const float* texel = &small.rgb[(std::size_t{y} * small.width + x) * 3];
            float c[3] = {texel[0], texel[1], texel[2]};
            if (dy < 0.f) for (std::size_t ch = 0; ch < 3; ++ch) c[ch] = ground[ch];
            const float lum = luminance(c);
            if (lum > sun_threshold && dy > 0.02f) {
                for (std::size_t ch = 0; ch < 3; ++ch) sun[ch] += static_cast<double>(c[ch] * d_omega);
                const double w = static_cast<double>(lum * d_omega);
                sun_dir[0] += w * dx; sun_dir[1] += w * dy; sun_dir[2] += w * dz;
                sun_weight += w;
                for (float& v : c) v *= sun_threshold / lum;
            }
            const float Y[9] = {0.282095f, 0.488603f * dy, 0.488603f * dz, 0.488603f * dx, 1.092548f * dx * dy, 1.092548f * dy * dz,
                                0.315392f * (3.f * dz * dz - 1.f), 1.092548f * dx * dz, 0.546274f * (dx * dx - dy * dy)};
            for (int k = 0; k < 9; ++k)
                for (int ch = 0; ch < 3; ++ch) L[static_cast<std::size_t>(k)][static_cast<std::size_t>(ch)] += static_cast<double>(c[ch] * Y[k] * d_omega);
        }
    }
    const float band[9] = {pi, 2.f * pi / 3.f, 2.f * pi / 3.f, 2.f * pi / 3.f, pi / 4.f, pi / 4.f, pi / 4.f, pi / 4.f, pi / 4.f};
    for (std::size_t k = 0; k < 9; ++k) {
        for (std::size_t ch = 0; ch < 3; ++ch) out.sh[k][ch] = static_cast<float>(L[k][ch]) * band[k];
        out.sh[k][3] = 0.f;
    }
    const float mean[3] = {out.sh[0][0] * 0.282095f, out.sh[0][1] * 0.282095f, out.sh[0][2] * 0.282095f};
    out.sh_norm = 1.f / std::max(luminance(mean), 1e-6f);
    // A sun is one compact spot: its texels' directions must agree (|sum of weighted directions| / sum of weights >= 0.95). Bright
    // texels scattered over the sky (stars, clouds' edges) are not a sun; they stay in the SH as they are clamped.
    const double sun_len = std::sqrt(sun_dir[0] * sun_dir[0] + sun_dir[1] * sun_dir[1] + sun_dir[2] * sun_dir[2]);
    if (sun_weight > 0.0 && sun_len >= 0.95 * sun_weight) {
        for (std::size_t ch = 0; ch < 3; ++ch) out.sun[ch] = static_cast<float>(sun[ch]);
        for (std::size_t k = 0; k < 3; ++k) out.sun_dir[k] = static_cast<float>(sun_dir[k] / sun_len);
    }
    // The light's direction. Candidates: the compact sun (its irradiance against the sky's, sun_ratio = sun / (pi x median)), and the
    // brightest 3 x 3 region above the horizon of a 64-wide copy (region_ratio = its mean / median). A sky whose light really has a
    // direction (a day sun, a sunset) has a strong one; a moon, stars or horizon glow are weak against their sky, so a night sky
    // keeps the game's sun (moonlight) however its file is exposed.
    {
        const HdrImage tiny = reduce(small, (small.width + 63) / 64);
        float best = 0.f;
        for (std::uint32_t y = 1; y + 1 < tiny.height / 2; ++y)
            for (std::uint32_t x = 0; x < tiny.width; ++x) {
                float sum = 0.f;
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i) {
                        const std::uint32_t xx = (x + tiny.width + static_cast<std::uint32_t>(i + 1) - 1) % tiny.width;
                        sum += luminance(&tiny.rgb[(std::size_t{y + static_cast<std::uint32_t>(j + 1) - 1} * tiny.width + xx) * 3]);
                    }
                if (sum / 9.f > best) {
                    best = sum / 9.f;
                    const float theta = (static_cast<float>(y) + .5f) / static_cast<float>(tiny.height) * pi;
                    const float phi = ((static_cast<float>(x) + .5f) / static_cast<float>(tiny.width) - .5f) * 2.f * pi;
                    out.region_dir = {std::sin(theta) * std::sin(phi), std::cos(theta), -std::sin(theta) * std::cos(phi)};
                }
            }
        out.region_ratio = best / std::max(median, 1e-6f);
        out.sun_ratio = luminance(out.sun.data()) / std::max(pi * median, 1e-6f);
        if (out.sun_ratio >= kSunRatio) { out.has_light_dir = true; out.light_dir = out.sun_dir; }
        else if (out.region_ratio >= kRegionRatio && out.region_dir[1] >= kRegionMinY) { out.has_light_dir = true; out.light_dir = out.region_dir; }
    }
    // Automatic brightness only ever darkens: a sky brighter than the retail level is brought down to it; a darker one (a night
    // sky) keeps its own level. Sky Brightness then moves it in 1 EV steps.
    out.median = median;
    out.auto_scale = std::clamp(kSkyLevel / std::max(median, 1e-6f), 1e-4f, 1.f);
    return out;
}

std::vector<std::string> host_graphics_tick() {
    std::vector<std::string> messages;
    auto& j = jobs();
    if (ready(j.loading)) {
        try {
            remember(j.loading.get());
            messages.push_back("loaded sky " + j.loading_name);
        } catch (const std::exception& e) {
            j.failed = j.loading_name;
            j.error = e.what();
            messages.push_back("sky " + j.loading_name + " could not be read: " + e.what() + " (showing the retail sky)");
        }
        j.loading_name.clear();
    }
    const std::string& wanted = graphics_state().sky;
    if (wanted != j.failed) j.failed.clear();
    if (!wanted.empty() && !j.cache.contains(wanted) && !j.loading.valid() && j.failed != wanted)
        j.loading = std::async(std::launch::async, load_job, j.loading_name = wanted);
    render::set_host_sky_pending(j.loading.valid());
    publish();
    return messages;
}

std::vector<std::string> host_graphics_settle() {
    std::vector<std::string> all;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(2);
    for (;;) {
        for (auto& m : host_graphics_tick()) all.push_back(std::move(m));
        const auto& j = jobs();
        const std::string& wanted = graphics_state().sky;
        const bool idle = !j.loading.valid() && (wanted.empty() || j.cache.contains(wanted) || j.failed == wanted);
        if (idle || std::chrono::steady_clock::now() > deadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return all;
}

} // namespace skate3::assets
