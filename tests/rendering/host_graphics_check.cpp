// HOST check: the engine behind the Graphics Overhaul mod (research/modding/MOD_SYSTEM.md). The HDRI decoders (.hdr Radiance RLE / flat,
// .exr NONE / RLE / ZIP / PIZ / DWAA / DWAB, HALF / FLOAT / Y, oversized images), the RGB9E5 packing, the sky lighting SH, the sun and light level, and a sky file decoded and
// published to the renderer. The mod's menus, drop import and storage are skate3_mods_check. Run with the working directory set to the
// drop-in sandbox (it only reads the Graphics Overhaul mod's skies there, for reference numbers); needs no window or GPU.
#include "skate3/assets/host_graphics.hpp"
#include "skate3/render/host_sky.hpp"
#include "skate3/assets/zlib_inflate.hpp"
#include "dwa_samples.hpp"
#include "piz_samples.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
using namespace skate3;
namespace fs = std::filesystem;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << '\n'; }

// ---- synthetic skies: top half blue (0.2, 0.4, 1.0) x 2, bottom half brown (0.3, 0.2, 0.1), a small bright sun at row 4
static constexpr std::uint32_t W = 64, H = 32;
static std::vector<float> sky_pixels() {
    std::vector<float> rgb(std::size_t{W} * H * 3);
    for (std::uint32_t y = 0; y < H; ++y)
        for (std::uint32_t x = 0; x < W; ++x) {
            float* p = &rgb[(std::size_t{y} * W + x) * 3];
            if (y < H / 2) { p[0] = .4f; p[1] = .8f; p[2] = 2.f; } else { p[0] = .3f; p[1] = .2f; p[2] = .1f; }
            p[0] *= 1.f + .01f * static_cast<float>(x); // a gradient so rows are not all runs
            if (y == 4 && x >= 30 && x < 33) { p[0] = 900.f; p[1] = 850.f; p[2] = 700.f; }
        }
    return rgb;
}
static void put(std::vector<std::uint8_t>& out, const void* p, std::size_t n) { const auto* b = static_cast<const std::uint8_t*>(p); out.insert(out.end(), b, b + n); }
static void write(const fs::path& path, const std::vector<std::uint8_t>& bytes) { std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())); }

static std::vector<std::uint8_t> make_hdr(const std::vector<float>& rgb, bool rle, bool flip) {
    std::vector<std::uint8_t> out;
    const std::string header = std::string("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\nEXPOSURE=1.0\n\n") + (flip ? "+Y " : "-Y ") + std::to_string(H) + " +X " + std::to_string(W) + "\n";
    put(out, header.data(), header.size());
    for (std::uint32_t row = 0; row < H; ++row) {
        const std::uint32_t y = flip ? H - 1 - row : row; // +Y stores the bottom row first
        std::vector<std::uint8_t> px(std::size_t{W} * 4);
        for (std::uint32_t x = 0; x < W; ++x) {
            const float* p = &rgb[(std::size_t{y} * W + x) * 3];
            const float v = std::max(p[0], std::max(p[1], p[2]));
            int e = 0;
            const float f = std::frexp(v, &e) * 256.f / v;
            for (int c = 0; c < 3; ++c) px[std::size_t{x} * 4 + static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(p[c] * f);
            px[std::size_t{x} * 4 + 3] = static_cast<std::uint8_t>(e + 128);
        }
        if (!rle) { put(out, px.data(), px.size()); continue; }
        const std::uint8_t head[4] = {2, 2, static_cast<std::uint8_t>(W >> 8), static_cast<std::uint8_t>(W & 255)};
        put(out, head, 4);
        for (std::size_t c = 0; c < 4; ++c) {
            for (std::uint32_t x = 0; x < W;) {
                std::uint32_t run = 1;
                while (x + run < W && run < 127 && px[(x + run) * 4 + c] == px[std::size_t{x} * 4 + c]) ++run;
                if (run >= 3) { out.push_back(static_cast<std::uint8_t>(128 + run)); out.push_back(px[std::size_t{x} * 4 + c]); x += run; continue; }
                std::uint32_t n = 0;
                while (x + n < W && n < 128) {
                    std::uint32_t r = 1;
                    while (x + n + r < W && r < 3 && px[(x + n + r) * 4 + c] == px[(x + n) * 4 + c]) ++r;
                    if (r >= 3) break;
                    ++n;
                }
                out.push_back(static_cast<std::uint8_t>(n));
                for (std::uint32_t k = 0; k < n; ++k) out.push_back(px[(x + k) * 4 + c]);
                x += n;
            }
        }
    }
    return out;
}

static std::uint16_t to_half(float f) {
    std::uint32_t b; std::memcpy(&b, &f, 4);
    const std::uint32_t sign = (b >> 16) & 0x8000u;
    const int e = static_cast<int>((b >> 23) & 0xffu) - 127 + 15;
    std::uint32_t m = b & 0x7fffffu;
    if (e <= 0) return static_cast<std::uint16_t>(sign);
    if (e >= 31) return static_cast<std::uint16_t>(sign | 0x7bffu);
    m += 0x1000u; // round
    if (m & 0x800000u) { m = 0; return static_cast<std::uint16_t>(sign | (static_cast<std::uint32_t>(e + 1) << 10)); }
    return static_cast<std::uint16_t>(sign | (static_cast<std::uint32_t>(e) << 10) | (m >> 13));
}
static float half_to_float(std::uint16_t h) { // normals, zero and subnormals (the samples' values are all finite)
    const int e = (h >> 10) & 31, m = h & 1023;
    const float v = e == 0 ? std::ldexp(static_cast<float>(m), -24) : std::ldexp(1.f + static_cast<float>(m) / 1024.f, e - 15);
    return (h & 0x8000u) ? -v : v;
}
// compression: 0 NONE, 1 RLE, 3 ZIP. type: 1 HALF, 2 FLOAT. grey: one Y channel (luminance of the pixels). The image is W x H unless
// a size is given.
static std::vector<std::uint8_t> make_exr(const std::vector<float>& rgb, int compression, int type, bool grey, std::uint32_t width = W,
                                          std::uint32_t height = H) {
    std::vector<std::uint8_t> out;
    const auto i32 = [&](std::int32_t v) { put(out, &v, 4); };
    const auto str = [&](const char* s) { put(out, s, std::strlen(s) + 1); };
    const std::uint32_t magic = 20000630u, version = 2u;
    put(out, &magic, 4); put(out, &version, 4);
    const std::vector<const char*> names = grey ? std::vector<const char*>{"Y"} : std::vector<const char*>{"B", "G", "R"};
    str("channels"); str("chlist"); i32(static_cast<std::int32_t>(names.size() * 18 + 1));
    for (const char* n : names) { str(n); i32(type); const std::uint8_t z[4]{}; put(out, z, 4); i32(1); i32(1); }
    out.push_back(0);
    str("compression"); str("compression"); i32(1); out.push_back(static_cast<std::uint8_t>(compression));
    for (const char* window : {"dataWindow", "displayWindow"}) { str(window); str("box2i"); i32(16); i32(0); i32(0); i32(width - 1); i32(height - 1); }
    str("lineOrder"); str("lineOrder"); i32(1); out.push_back(0);
    const float one = 1.f, zero2[2]{};
    str("pixelAspectRatio"); str("float"); i32(4); put(out, &one, 4);
    str("screenWindowCenter"); str("v2f"); i32(8); put(out, zero2, 8);
    str("screenWindowWidth"); str("float"); i32(4); put(out, &one, 4);
    out.push_back(0);
    const std::uint32_t lines = compression == 3 ? 16u : 1u, chunks = (height + lines - 1) / lines;
    const std::size_t table_at = out.size();
    out.resize(out.size() + std::size_t{chunks} * 8);
    for (std::uint32_t chunk = 0; chunk < chunks; ++chunk) {
        std::vector<std::uint8_t> raw;
        for (std::uint32_t y = chunk * lines; y < std::min(height, (chunk + 1) * lines); ++y)
            for (std::size_t c = 0; c < names.size(); ++c)
                for (std::uint32_t x = 0; x < width; ++x) {
                    const float* p = &rgb[(std::size_t{y} * width + x) * 3];
                    const float v = grey ? 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2] : p[2 - c];
                    if (type == 1) { const auto h = to_half(v); put(raw, &h, 2); } else put(raw, &v, 4);
                }
        std::vector<std::uint8_t> packed = raw;
        if (compression != 0) {
            std::vector<std::uint8_t> t(raw.size());
            const std::size_t half = (raw.size() + 1) / 2;
            for (std::size_t i = 0; i < raw.size(); ++i) (i & 1 ? t[half + i / 2] : t[i / 2]) = raw[i];
            for (std::size_t i = t.size() - 1; i > 0; --i) t[i] = static_cast<std::uint8_t>(t[i] - t[i - 1] + 128);
            packed.clear();
            if (compression == 1) { // literal runs only
                for (std::size_t i = 0; i < t.size();) {
                    const std::size_t n = std::min<std::size_t>(127, t.size() - i);
                    packed.push_back(static_cast<std::uint8_t>(-static_cast<int>(n)));
                    packed.insert(packed.end(), t.begin() + static_cast<std::ptrdiff_t>(i), t.begin() + static_cast<std::ptrdiff_t>(i + n));
                    i += n;
                }
            } else { // zlib with stored DEFLATE blocks
                packed = {0x78, 0x01};
                for (std::size_t i = 0; i < t.size();) {
                    const std::size_t n = std::min<std::size_t>(65535, t.size() - i);
                    packed.push_back(i + n == t.size() ? 1 : 0);
                    const std::uint16_t len = static_cast<std::uint16_t>(n), nlen = static_cast<std::uint16_t>(~len);
                    put(packed, &len, 2); put(packed, &nlen, 2);
                    packed.insert(packed.end(), t.begin() + static_cast<std::ptrdiff_t>(i), t.begin() + static_cast<std::ptrdiff_t>(i + n));
                    i += n;
                }
                const std::uint32_t a = assets::adler32(t);
                const std::uint8_t be[4] = {static_cast<std::uint8_t>(a >> 24), static_cast<std::uint8_t>(a >> 16), static_cast<std::uint8_t>(a >> 8), static_cast<std::uint8_t>(a)};
                put(packed, be, 4);
            }
        }
        const std::uint64_t at = out.size();
        std::memcpy(&out[table_at + std::size_t{chunk} * 8], &at, 8);
        i32(static_cast<std::int32_t>(chunk * lines));
        i32(static_cast<std::int32_t>(packed.size()));
        put(out, packed.data(), packed.size());
    }
    return out;
}

static float rel_error(const assets::HdrImage& got, const std::vector<float>& want, bool grey) {
    float worst = 0.f;
    for (std::size_t i = 0; i < std::size_t{W} * H; ++i)
        for (std::size_t c = 0; c < 3; ++c) {
            const float* p = &want[i * 3];
            const float w = grey ? 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2] : p[c];
            worst = std::max(worst, std::abs(got.rgb[i * 3 + c] - w) / std::max(w, 1e-3f));
        }
    return worst;
}
// CPU twin of map.frag host_sky_tint (render/host_sky.hpp lighting), squared back to linear.
static std::array<float, 3> tint(const assets::PreparedSky& s, float nx, float ny, float nz) {
    const float Y[9] = {0.282095f, 0.488603f * ny, 0.488603f * nz, 0.488603f * nx, 1.092548f * nx * ny, 1.092548f * ny * nz,
                        0.315392f * (3.f * nz * nz - 1.f), 1.092548f * nx * nz, 0.546274f * (nx * nx - ny * ny)};
    float e[3]{};
    for (std::size_t k = 0; k < 9; ++k) for (std::size_t c = 0; c < 3; ++c) e[c] += s.sh[k][c] * Y[k];
    for (float& v : e) v = std::max(v, 0.f) * s.sh_norm;
    const float lum = 0.2126f * e[0] + 0.7152f * e[1] + 0.0722f * e[2];
    std::array<float, 3> out{};
    const float level = 1.f + (std::clamp(lum, .5f, 1.6f) - 1.f) * .4f;
    for (std::size_t c = 0; c < 3; ++c) out[c] = std::clamp(1.f + (e[c] / std::max(lum, 1e-4f) - 1.f) * .6f, .5f, 1.6f) * level;
    return out;
}

int main() {
    // The sandbox's own skies (the Graphics Overhaul mod's data folder) are only read, for the printed reference numbers.
    const fs::path skies = "local/mod-data/graphics-overhaul/skies";
    const fs::path work = fs::temp_directory_path() / "skate3_host_sky_check";
    const auto cleanup = [&] { std::error_code ec; fs::remove_all(work, ec); assets::set_host_graphics({}); assets::host_graphics_tick(); };
    try {
        fs::create_directories(work);
        const auto pixels = sky_pixels();

        // ---- RGB9E5
        float worst = 0.f;
        for (float v : {1e-4f, .01f, .35f, 1.f, 2.5f, 100.f, 900.f, 60000.f}) {
            float back[3];
            render::unpack_rgb9e5(render::pack_rgb9e5(v, v * .5f, v * .25f), back);
            worst = std::max({worst, std::abs(back[0] - v) / v, std::abs(back[1] - v * .5f) / (v * .5f)});
        }
        check(worst < 0.01f, "RGB9E5 packing round-trips within 1 % (worst " + std::to_string(worst) + ")");

        // ---- decoders
        struct Case { const char* file; std::vector<std::uint8_t> bytes; float tolerance; bool grey; };
        const std::vector<Case> cases{
            {"zz-host-sky-check rle.hdr", make_hdr(pixels, true, false), .02f, false},
            {"zz-host-sky-check flat flipped.hdr", make_hdr(pixels, false, true), .02f, false},
            {"zz-host-sky-check zip half.exr", make_exr(pixels, 3, 1, false), .002f, false},
            {"zz-host-sky-check rle float.exr", make_exr(pixels, 1, 2, false), 1e-6f, false},
            {"zz-host-sky-check none y.exr", make_exr(pixels, 0, 1, true), .002f, true}};
        for (const auto& c : cases) {
            write(work / c.file, c.bytes);
            const auto image = assets::load_hdr_image(work / c.file);
            const float err = image.width == W && image.height == H ? rel_error(image, pixels, c.grey) : 1e9f;
            check(err <= c.tolerance, std::string(c.file) + " decodes " + std::to_string(image.width) + " x " + std::to_string(image.height) +
                                          " (worst relative error " + std::to_string(err) + ")");
        }
        write(work / "zz-host-sky-check broken.hdr", {'#', '?', 'R', 'A', 'D', '\n', '\n', '-', 'Y', ' ', '9', ' ', '+', 'X', ' ', '9', '\n', 1, 2});
        bool threw = false;
        try { (void)assets::load_hdr_image(work / "zz-host-sky-check broken.hdr"); } catch (const std::exception& e) { threw = true; std::cout << "    (" << e.what() << ")\n"; }
        check(threw, "a truncated .hdr is rejected");
        std::vector<std::uint8_t> pxr = make_exr(pixels, 0, 1, false);
        for (std::size_t i = 0; i + 12 < pxr.size(); ++i) if (std::memcmp(&pxr[i], "compression\0compression\0", 24) == 0) { pxr[i + 28] = 5; break; }
        write(work / "zz-host-sky-check pxr24.exr", pxr);
        threw = false;
        try { (void)assets::load_hdr_image(work / "zz-host-sky-check pxr24.exr"); } catch (const std::exception& e) { threw = std::string(e.what()).find("PXR24") != std::string::npos; std::cout << "    (" << e.what() << ")\n"; }
        check(threw, "a PXR24-compressed .exr is refused with a message naming PXR24");

        // ---- PIZ (the compression most HDRI sites use): two files written by OpenEXR's own encoder (piz_samples.hpp), exact values
        {
            const std::vector<std::uint8_t> half_file(std::begin(piz_samples::kPizHalf), std::end(piz_samples::kPizHalf));
            write(work / "zz-host-sky-check piz half.exr", half_file);
            const auto half = assets::load_hdr_image(work / "zz-host-sky-check piz half.exr");
            std::size_t wrong = 0;
            if (half.width == 19 && half.height == 35)
                for (std::uint32_t y = 0; y < 35; ++y)
                    for (std::uint32_t x = 0; x < 19; ++x)
                        for (std::uint32_t c = 0; c < 3; ++c)
                            wrong += half.rgb[(std::size_t{y} * 19 + x) * 3 + c] != static_cast<float>((37 * x + 91 * y + 53 * c) % 251 + 1) / 64.f;
            check(half.width == 19 && half.height == 35 && wrong == 0,
                  "a PIZ HALF .exr (19 x 35, two chunks) decodes exactly (" + std::to_string(wrong) + " of 1995 values differ)");
            const std::vector<std::uint8_t> float_file(std::begin(piz_samples::kPizFloat), std::end(piz_samples::kPizFloat));
            write(work / "zz-host-sky-check piz float.exr", float_file);
            const auto full = assets::load_hdr_image(work / "zz-host-sky-check piz float.exr");
            wrong = 0;
            if (full.width == 9 && full.height == 5)
                for (std::uint32_t y = 0; y < 5; ++y)
                    for (std::uint32_t x = 0; x < 9; ++x)
                        for (std::uint32_t c = 0; c < 3; ++c)
                            wrong += full.rgb[(std::size_t{y} * 9 + x) * 3 + c] != .1f * static_cast<float>(1 + x + 10 * y + 100 * c);
            check(full.width == 9 && full.height == 5 && wrong == 0,
                  "a PIZ FLOAT .exr (9 x 5) decodes exactly (" + std::to_string(wrong) + " of 135 values differ)");
            // damaged data: every outcome but a crash is fine (an error, or a picture with wrong pixels)
            std::size_t refused = 0, tried = 0;
            for (std::size_t at = half_file.size() - 2600; at < half_file.size(); at += 97) {
                std::vector<std::uint8_t> damaged = half_file;
                damaged[at] = static_cast<std::uint8_t>(damaged[at] ^ 0x5a);
                write(work / "zz-host-sky-check piz damaged.exr", damaged);
                ++tried;
                try { (void)assets::load_hdr_image(work / "zz-host-sky-check piz damaged.exr"); } catch (const std::exception&) { ++refused; }
            }
            std::vector<std::uint8_t> cut(half_file.begin(), half_file.end() - 700);
            write(work / "zz-host-sky-check piz cut.exr", cut);
            threw = false;
            try { (void)assets::load_hdr_image(work / "zz-host-sky-check piz cut.exr"); } catch (const std::exception& e) { threw = true; std::cout << "    (" << e.what() << ")\n"; }
            check(threw, "a PIZ .exr cut short is rejected; " + std::to_string(refused) + " of " + std::to_string(tried) + " files with one damaged byte were refused, none crashed");
        }

        // ---- DWAA / DWAB (lossy; some tools save small skies with it): two files written by OpenEXR's own encoder and OpenEXR's own
        // decode of them (dwa_samples.hpp); the values must come out as OpenEXR decodes them
        {
            struct DwaCase { const char* file; const std::uint8_t* bytes; std::size_t size; const std::uint16_t* decoded; std::uint32_t w, h; };
            const DwaCase dwa_cases[] = {
                {"zz-host-sky-check dwaa rgba half.exr", dwa_samples::kDwaaFile, std::size(dwa_samples::kDwaaFile), dwa_samples::kDwaaDecoded, 21, 40},
                {"zz-host-sky-check dwab rgb float.exr", dwa_samples::kDwabFile, std::size(dwa_samples::kDwabFile), dwa_samples::kDwabDecoded, 24, 20}};
            for (const auto& c : dwa_cases) {
                write(work / c.file, std::vector<std::uint8_t>(c.bytes, c.bytes + c.size));
                std::size_t wrong = 0, values = std::size_t{c.w} * c.h * 3;
                std::string what;
                try {
                    const auto image = assets::load_hdr_image(work / c.file);
                    if (image.width != c.w || image.height != c.h) wrong = values;
                    else
                        for (std::size_t i = 0; i < values; ++i) wrong += image.rgb[i] != std::max(0.f, half_to_float(c.decoded[i]));
                } catch (const std::exception& e) { wrong = values; what = std::string(" (") + e.what() + ")"; }
                check(wrong == 0, std::string(c.file) + " decodes as OpenEXR does (" + std::to_string(wrong) + " of " + std::to_string(values) +
                                      " values differ)" + what);
            }
            std::vector<std::uint8_t> damaged_dwa(dwa_samples::kDwaaFile, dwa_samples::kDwaaFile + std::size(dwa_samples::kDwaaFile));
            std::size_t refused = 0, tried = 0;
            for (std::size_t at = 500; at < 4400; at += 61) {
                std::vector<std::uint8_t> d = damaged_dwa;
                d[at] = static_cast<std::uint8_t>(d[at] ^ 0x5a);
                write(work / "zz-host-sky-check dwa damaged.exr", d);
                ++tried;
                try { (void)assets::load_hdr_image(work / "zz-host-sky-check dwa damaged.exr"); } catch (const std::exception&) { ++refused; }
            }
            check(tried > 0, "a DWAA .exr with one damaged byte never crashes (" + std::to_string(refused) + " of " + std::to_string(tried) + " refused)");
        }

        // ---- an image over 8192 wide is averaged down while it is read (a 12k or 16k panorama)
        {
            constexpr std::uint32_t wide = 16384, high = 4;
            std::vector<float> big(std::size_t{wide} * high * 3);
            for (std::uint32_t y = 0; y < high; ++y)
                for (std::uint32_t x = 0; x < wide; ++x)
                    for (std::size_t c = 0; c < 3; ++c) big[(std::size_t{y} * wide + x) * 3 + c] = static_cast<float>((x / 2) % 64 + 1) * (y < 2 ? 1.f : 3.f) * (c == 0 ? 1.f : .5f);
            write(work / "zz-host-sky-check wide.exr", make_exr(big, 3, 1, false, wide, high));
            const auto image = assets::load_hdr_image(work / "zz-host-sky-check wide.exr");
            bool right = image.width == 8192 && image.height == 2;
            for (std::uint32_t y = 0; right && y < 2; ++y)
                for (std::uint32_t x = 0; right && x < 8192; ++x)
                    right = image.rgb[(std::size_t{y} * 8192 + x) * 3] == static_cast<float>(x % 64 + 1) * (y == 0 ? 1.f : 3.f) &&
                            image.rgb[(std::size_t{y} * 8192 + x) * 3 + 2] == static_cast<float>(x % 64 + 1) * (y == 0 ? .5f : 1.5f);
            check(right, "a 16384 x 4 .exr comes out 8192 x 2, each texel the mean of its 2 x 2 block");
        }

        // ---- lighting
        assets::HdrImage uniform; uniform.width = W; uniform.height = H; uniform.rgb.assign(std::size_t{W} * H * 3, 1.f);
        const auto flat = assets::prepare_sky(uniform, "uniform");
        // Below the horizon the ambient sees a ground bounce (the sky's mean x 0.3), not the image: mean irradiance pi x (1 + 0.3) / 2.
        const float mean_e = flat.sh[0][0] * 0.282095f;
        check(std::abs(mean_e - 3.14159f * 0.65f) < .05f, "a uniform sky of radiance 1 over a ground bounce of 0.3 gives a mean irradiance of 0.65 pi (" + std::to_string(mean_e) + ")");
        bool neutral = true;
        for (const auto& n : {std::array<float, 3>{0, 1, 0}, {0, -1, 0}, {1, 0, 0}, {0, 0, -1}}) {
            const auto t = tint(flat, n[0], n[1], n[2]);
            neutral &= std::abs(t[0] - t[1]) < .01f && std::abs(t[1] - t[2]) < .01f;
        }
        const auto flat_up = tint(flat, 0, 1, 0), flat_down = tint(flat, 0, -1, 0);
        check(neutral && flat_up[0] > 1.f && flat_down[0] < 1.f, "a white sky keeps the scene's colour; faces toward the sky get more light than faces toward the ground");
        // Bright lights below the horizon (city lights, a lit floor) do not light the scene from below.
        assets::HdrImage lamps = uniform;
        for (std::size_t i = std::size_t{W} * (H / 2) * 3; i < lamps.rgb.size(); ++i) lamps.rgb[i] = 50.f;
        const auto lit_floor = assets::prepare_sky(lamps, "lamps");
        check(std::abs(lit_floor.sh[0][0] - flat.sh[0][0]) < 1e-3f, "an HDRI's bright floor below the horizon is ignored by the sky light");
        check(std::abs(flat.auto_scale - 0.35f) < 1e-3f, "automatic brightness brings a sky brighter than retail (median 1) down to 0.35");
        // A night sky: dark (0.01) with stars (0.4): kept at its own level (no boost), no sun, and it darkens the scene.
        assets::HdrImage night = uniform;
        for (std::size_t i = 0; i < night.rgb.size(); ++i) night.rgb[i] = (i / 3) % 37 == 0 ? .4f : .01f;
        const auto dark = assets::prepare_sky(night, "night");
        const auto level = [](const assets::PreparedSky& s) { // map.frag host_sky_level at Sky Brightness 5
            return std::clamp(s.median * s.auto_scale / 0.35f, 0.02f, 1.f);
        };
        std::cout << "    night: auto scale " << dark.auto_scale << ", sun " << dark.sun[0] << ", light level " << level(dark) << '\n';
        check(dark.auto_scale == 1.f && dark.sun[0] == 0.f, "a night sky keeps its own (dark) level and has no sun");
        check(level(dark) < 0.1f && level(flat) == 1.f, "a night sky darkens the scene's light (level < 10 %); a sky at day level leaves it");
        { // Dynamic Lighting + Skate 2's fog (San Vanelona) under the night sky: map.frag PS_Fog_Bloom_Tone adds the fog in linear light.
            // Off: the whole fogged result takes the sky tint (t^2). On: the surface light is already the night's, so the fog must take
            // t^2 too, or a daylight fog veils the night walls pale blue-grey (2026-11-30). Tone curve ~ sqrt here; a neutral light tint.
            const auto t = tint(dark, 0.f, 0.f, 1.f); // a wall facing +z
            const float t2 = t[1] * level(dark), fog = 0.133f * 0.38f, wall = 0.25f * 0.25f;
            const float baked = 0.12f, live = 0.16f * level(dark); // open shade: baked lightmap^2 vs Dynamic Lighting's sky light
            const float off = std::sqrt(wall * baked * 0.62f + fog) * std::sqrt(t2);
            const float on_before = std::sqrt(wall * live * 0.62f + fog), on_now = std::sqrt(wall * live * 0.62f + fog * t2);
            std::cout << "    night wall in fog: lighting off " << off << ", on (before the fix) " << on_before << ", on now " << on_now << '\n';
            check(on_before > 3.f * off && on_now < 1.5f * off, "Dynamic Lighting at night: Skate 2's fog takes the night like the off path");
            std::ifstream frag(fs::path(__FILE__).parent_path() / "../../renderer/shaders/map.frag");
            const std::string src((std::istreambuf_iterator<char>(frag)), std::istreambuf_iterator<char>());
            check(src.find("fog_light *= (t * t + sky_fill) / (host_light_tint * host_light_tint);") != std::string::npos &&
                      src.find("(lit * lit * fog.a + fog_light)") != std::string::npos,
                  "map.frag scales Skate 2's fog by the sky light on a Dynamic Lighting pixel");
        }
        { // ==== skate 1 / skate 2 worlds ==== Dynamic Lighting's baked sun shadow (map.frag host_dynamic_light, rule 0) on a Skate 2
            // material (2026-12-03, user: "dynamic lighting on skate 1 and 2 map have weird lighting issues"). A Skate 2 lightmap texel
            // holds four surfaces' greys, one per channel; this material's is R. The road in the sun (R 1.0, saturated as at Old Town)
            // under a texel whose G is another surface's shadow (0.1), and the road in shade (R 0.24) under another surface's sunlit G
            // (1.0). Chroma 0.3 (x 4.5): the decoded light 1.35 / 0.078, the levels measured at Old Town (2026-12-03).
            std::ifstream frag(fs::path(__FILE__).parent_path() / "../../renderer/shaders/map.frag");
            const std::string src((std::istreambuf_iterator<char>(frag)), std::istreambuf_iterator<char>());
            const std::string key = "float host_foreign_baked_scale(bool skate1) { return skate1 ? ";
            const auto at = src.find(key);
            check(at != std::string::npos && src.find("const vec3 host_baked_lightmap = foreign_lightmap ? (native_world ? host_foreign_lightmap(m.y, m3.z, lightmap_uv) : lightmap)") !=
                          std::string::npos &&
                      src.find("1e-4) / baked_scale_live;") != std::string::npos,
                  "map.frag gives Dynamic Lighting a Skate 1 / Skate 2 material's decoded lightmap (its own program's pixel too), scaled, and scales the "
                  "live light back");
            const float skate2_scale = std::stof(src.substr(src.find(':', at + key.size()) + 1));
            const auto luminance2 = [](float r, float g, float b) { return 0.2126f * r * r + 0.7152f * g * g + 0.0722f * b * b; };
            const auto shadow = [](float baked, float ndl) { return std::clamp((baked - 0.12f) / std::max(0.33f * ndl, 0.02f), 0.f, 1.f); };
            const float ndl = 0.77f, chroma = std::sqrt(0.3f * 4.5f); // the ground under Old Town's sun (SKATE2_SUN y 0.774 there)
            const float sun_before = shadow(luminance2(1.f, 0.1f, 0.3f), ndl), shade_before = shadow(luminance2(0.24f, 1.f, 0.3f), ndl);
            const float sunlit = luminance2(chroma, chroma, chroma), shaded = luminance2(0.24f * chroma, 0.24f * chroma, 0.24f * chroma);
            const float sun_now = shadow(sunlit * skate2_scale, ndl), shade_now = shadow(shaded * skate2_scale, ndl);
            std::cout << "    Skate 2 road (scale " << skate2_scale << ", game light " << sunlit << " / " << shaded << "): sunlit texel lit "
                      << sun_before << " before, " << sun_now << " now; shaded texel lit " << shade_before << " before, " << shade_now << " now\n";
            check(sun_before < 0.6f && shade_before > 0.99f && sun_now > 0.99f && shade_now < 0.01f,
                  "Dynamic Lighting on Skate 2: the sun shadow is the material's own lightmap's, not the other channels' surfaces'");
            // the sunlit road's live light (host_dynamic_light without a custom sky: 0.45 N.L + 0.16 x the up-facing ambient ~1), against
            // the game's own light there: Skate 2 draws at world exposure 1, so Dynamic Lighting's Skate 3-scale light alone was a quarter
            const float live = 0.45f * ndl + 0.16f;
            std::cout << "    sunlit road light: game " << sunlit << ", Dynamic Lighting before " << live << ", now " << live / skate2_scale << '\n';
            check(live / sunlit < 0.4f && live / skate2_scale > 0.7f * sunlit && live / skate2_scale < 1.3f * sunlit,
                  "Dynamic Lighting on Skate 2 keeps the game's brightness (within 30 %)");
        }
        std::error_code dir_error;
        for (fs::directory_iterator it(skies, dir_error), end; !dir_error && it != end; it.increment(dir_error)) { // for reference (no pass / fail)
            if (!assets::is_custom_sky_file(it->path())) continue;
            const std::string name = it->path().filename().string();
            const auto s = assets::prepare_sky(assets::load_hdr_image(it->path()), name);
            std::cout << "    your sky " << name << ": median " << s.median << ", auto scale " << s.auto_scale << ", sun " << s.sun[0] << ' ' << s.sun[1]
                      << ' ' << s.sun[2] << " toward " << s.sun_dir[0] << ' ' << s.sun_dir[1] << ' ' << s.sun_dir[2] << ", light level " << level(s) << ", sun ratio " << s.sun_ratio << ", region ratio " << s.region_ratio << " at elevation " << std::asin(s.region_dir[1]) * 57.2958f << ", light from " << (s.has_light_dir ? std::to_string(s.light_dir[0]) + " " + std::to_string(s.light_dir[1]) + " " + std::to_string(s.light_dir[2]) : std::string("none (game sun)")) << std::endl;
        }
        const auto blue = assets::prepare_sky(assets::load_hdr_image(work / "zz-host-sky-check rle.hdr"), "blue");
        const auto up = tint(blue, 0, 1, 0), down = tint(blue, 0, -1, 0);
        std::cout << "    tint up " << up[0] << ' ' << up[1] << ' ' << up[2] << ", down " << down[0] << ' ' << down[1] << ' ' << down[2] << '\n';
        check(up[2] > up[0] && up[0] + up[1] + up[2] > down[0] + down[1] + down[2],
              "blue sky above: upward faces turn blue and get more light than downward faces (SH orientation)");
        check(blue.image && blue.image->width == W && blue.image->texels.size() == std::size_t{W} * H, "the GPU image is the full 64 x 32 RGB9E5 equirect");
        float top[3], bottom[3];
        render::unpack_rgb9e5(blue.image->texels[0], top);
        render::unpack_rgb9e5(blue.image->texels[std::size_t{W} * (H - 1)], bottom);
        check(top[2] > top[0] && bottom[0] > bottom[2], "row 0 of the GPU image is the sky (up), the last row the ground");
        std::cout << "    sun " << blue.sun[0] << ' ' << blue.sun[1] << ' ' << blue.sun[2] << " toward " << blue.sun_dir[0] << ' ' << blue.sun_dir[1] << ' ' << blue.sun_dir[2] << '\n';
        check(blue.sun[0] > 1.f && blue.sun_dir[1] > 0.85f && blue.sun_dir[2] < 0.f, "the bright spot 25 degrees from the zenith is found as the sun, in its direction");
        check(blue.has_light_dir && blue.light_dir[1] > 0.85f && !dark.has_light_dir && !flat.has_light_dir,
              "the sun gives the light's direction; a night sky or a uniform sky has none (the game's sun is kept)");

        // ---- the engine: a sky file decoded on the worker, published to the renderer, cleared again (the menus and the drop
        // import belong to the Graphics Overhaul mod: skate3_mods_check)
        assets::HostGraphics g;
        g.sky = (work / "zz-host-sky-check zip half.exr").string();
        assets::set_host_graphics(g);
        check(assets::host_sky_status() == "loading", "a sky file is decoded on a worker (status loading)");
        for (const auto& m : assets::host_graphics_settle()) std::cout << "    HOST_SKY " << m << '\n';
        check(assets::host_sky_status() == "ready", "the sky is ready after the decode");
        const auto lighting = render::host_lighting();
        const auto image = render::host_sky_image();
        check(lighting.sky && image && image->width == W && lighting.sky_light == 1.f, "the renderer gets the sky image and its lighting (Sky Lighting On)");
        g.sky = (work / "zz-host-sky-check broken.hdr").string();
        assets::set_host_graphics(g);
        assets::host_graphics_settle();
        check(assets::host_sky_status().rfind("error:", 0) == 0 && !render::host_lighting().sky, "a broken file reports an error and shows the retail sky");
        g.sky.clear();
        assets::set_host_graphics(g);
        assets::host_graphics_tick();
        check(!render::host_lighting().sky && !render::host_sky_image() && assets::host_sky_status() == "retail", "no sky file: the retail dome, no tint");
        g.dynamic_shadows = false;
        assets::set_host_graphics(g);
        check(!render::host_lighting().dynamic_shadows, "Dynamic Shadows Off reaches the renderer");
        g.dynamic_lighting = true;
        assets::set_host_graphics(g);
        check(render::host_lighting().dynamic_lighting && !render::host_lighting().sky, "Dynamic Lighting On reaches the renderer");

        cleanup();
        std::cout << "PASS host graphics check\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        cleanup();
        return 1;
    }
}
