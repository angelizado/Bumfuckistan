// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== pictures.hpp. HOST (Community Edition). Pictures through Windows Imaging Component (WIC), as the controller
// cam and Custom Logos read theirs.
#include "skate3/replay/studio/pictures.hpp"

#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#endif

namespace skate3::replay::studio {

namespace {

constexpr std::uint32_t kLut = 32; // the renderer's cube: 32 x 32 x 32

// Builds the renderer's 1024 x 32 LUT from any n x n x n cube given by its sampler (r, g, b in 0..n-1 -> rgb 0..1), trilinear.
template <class At>
assets::SkateTexture resample_cube(int n, At at) {
    assets::SkateTexture out;
    out.name = "replay_fx_lut";
    out.width = kLut * kLut;
    out.height = kLut;
    out.rgba.resize(std::size_t{out.width} * out.height * 4);
    for (std::uint32_t b = 0; b < kLut; ++b)
        for (std::uint32_t g = 0; g < kLut; ++g)
            for (std::uint32_t r = 0; r < kLut; ++r) {
                const float fr = r * (n - 1) / 31.f, fg = g * (n - 1) / 31.f, fb = b * (n - 1) / 31.f;
                const int r0 = static_cast<int>(fr), g0 = static_cast<int>(fg), b0 = static_cast<int>(fb);
                const int r1 = std::min(r0 + 1, n - 1), g1 = std::min(g0 + 1, n - 1), b1 = std::min(b0 + 1, n - 1);
                const float tr = fr - r0, tg = fg - g0, tb = fb - b0;
                std::array<float, 3> c{};
                for (int k = 0; k < 3; ++k) {
                    const auto v = [&](int x, int y, int z) { return at(x, y, z)[static_cast<std::size_t>(k)]; };
                    const float c00 = v(r0, g0, b0) + (v(r1, g0, b0) - v(r0, g0, b0)) * tr, c10 = v(r0, g1, b0) + (v(r1, g1, b0) - v(r0, g1, b0)) * tr;
                    const float c01 = v(r0, g0, b1) + (v(r1, g0, b1) - v(r0, g0, b1)) * tr, c11 = v(r0, g1, b1) + (v(r1, g1, b1) - v(r0, g1, b1)) * tr;
                    const float c0 = c00 + (c10 - c00) * tg, c1 = c01 + (c11 - c01) * tg;
                    c[static_cast<std::size_t>(k)] = c0 + (c1 - c0) * tb;
                }
                const std::size_t i = (std::size_t{g} * out.width + std::size_t{b} * kLut + r) * 4;
                for (int k = 0; k < 3; ++k) out.rgba[i + static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(std::lround(std::clamp(c[static_cast<std::size_t>(k)], 0.f, 1.f) * 255.f));
                out.rgba[i + 3] = 255;
            }
    return out;
}

} // namespace

assets::SkateTexture lut_from_cube(std::string_view text) {
    std::istringstream in{std::string(text)};
    std::string line;
    int n = 0;
    std::array<float, 3> lo{0.f, 0.f, 0.f}, hi{1.f, 1.f, 1.f};
    std::vector<std::array<float, 3>> values;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto first = line.find_first_not_of(" \t");
        if (first == std::string::npos || line[first] == '#') continue;
        std::istringstream row(line.substr(first));
        std::string word;
        row >> word;
        if (word == "TITLE") continue;
        if (word == "LUT_1D_SIZE") throw std::runtime_error(".cube: a 1D LUT (only 3D LUTs are taken)");
        if (word == "LUT_3D_SIZE") { row >> n; if (n < 2 || n > 128) throw std::runtime_error(".cube: LUT_3D_SIZE must be 2..128"); continue; }
        if (word == "DOMAIN_MIN") { row >> lo[0] >> lo[1] >> lo[2]; continue; }
        if (word == "DOMAIN_MAX") { row >> hi[0] >> hi[1] >> hi[2]; continue; }
        std::array<float, 3> v{};
        std::istringstream numbers(line.substr(first));
        if (!(numbers >> v[0] >> v[1] >> v[2])) throw std::runtime_error(".cube: cannot read the line \"" + line.substr(first, 40) + "\"");
        for (int k = 0; k < 3; ++k) v[static_cast<std::size_t>(k)] = (v[static_cast<std::size_t>(k)] - lo[static_cast<std::size_t>(k)]) / std::max(hi[static_cast<std::size_t>(k)] - lo[static_cast<std::size_t>(k)], 1e-6f);
        values.push_back(v);
    }
    if (n == 0) throw std::runtime_error(".cube: no LUT_3D_SIZE");
    if (values.size() != static_cast<std::size_t>(n) * n * n)
        throw std::runtime_error(".cube: " + std::to_string(values.size()) + " colours for a size of " + std::to_string(n));
    // .cube order: red changes fastest, then green, then blue
    return resample_cube(n, [&](int r, int g, int b) { return values[(static_cast<std::size_t>(b) * n + g) * n + r]; });
}

assets::SkateTexture lut_from_picture(const assets::SkateTexture& p) {
    if (p.rgba.size() != std::size_t{p.width} * p.height * 4) throw std::runtime_error("LUT picture has no pixels");
    const auto px = [&](std::uint32_t x, std::uint32_t y) {
        const std::size_t i = (std::size_t{y} * p.width + x) * 4;
        return std::array<float, 3>{p.rgba[i] / 255.f, p.rgba[i + 1] / 255.f, p.rgba[i + 2] / 255.f};
    };
    if (p.width == p.height * p.height && p.height >= 2 && p.height <= 64) { // a strip: n slices of n x n side by side (1024 x 32, 256 x 16)
        const int n = static_cast<int>(p.height);
        return resample_cube(n, [&](int r, int g, int b) { return px(static_cast<std::uint32_t>(b * n + r), static_cast<std::uint32_t>(g)); });
    }
    if (p.width == 512 && p.height == 512) { // 64 slices of 64 x 64 in an 8 x 8 grid
        return resample_cube(64, [&](int r, int g, int b) { return px(static_cast<std::uint32_t>((b % 8) * 64 + r), static_cast<std::uint32_t>((b / 8) * 64 + g)); });
    }
    throw std::runtime_error("a LUT picture must be 1024 x 32, 256 x 16 or 512 x 512 (this one is " + std::to_string(p.width) + " x " +
                             std::to_string(p.height) + ")");
}

assets::SkateTexture load_picture(const std::filesystem::path& file, std::uint32_t max_side) {
#if defined(_WIN32)
    struct Com {
        HRESULT hr;
        Com() : hr(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
        ~Com() { if (SUCCEEDED(hr)) CoUninitialize(); }
    } com;
    if (FAILED(com.hr) && com.hr != RPC_E_CHANGED_MODE) throw std::runtime_error("Windows Imaging is not available");
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    ComPtr<IWICBitmapScaler> scaler;
    UINT w = 0, h = 0;
    const auto path = skate3::io::long_path(file);
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h)
        throw std::runtime_error("cannot read the picture " + file.filename().string());
    const double fit = std::min(1.0, static_cast<double>(max_side) / std::max(w, h));
    const UINT fw = std::max<UINT>(1, static_cast<UINT>(w * fit + .5)), fh = std::max<UINT>(1, static_cast<UINT>(h * fit + .5));
    if (FAILED(factory->CreateBitmapScaler(&scaler)) || FAILED(scaler->Initialize(frame.Get(), fw, fh, WICBitmapInterpolationModeFant)) ||
        FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        throw std::runtime_error("cannot convert the picture " + file.filename().string());
    assets::SkateTexture out;
    out.name = file.filename().string();
    out.width = fw;
    out.height = fh;
    out.rgba.resize(std::size_t{fw} * fh * 4);
    if (FAILED(converter->CopyPixels(nullptr, fw * 4, static_cast<UINT>(out.rgba.size()), out.rgba.data())))
        throw std::runtime_error("cannot decode the picture " + file.filename().string());
    return out;
#else
    (void)max_side;
    throw std::runtime_error("pictures are read through Windows Imaging: " + file.filename().string());
#endif
}

assets::SkateTexture load_lut(const std::filesystem::path& file) {
    auto ext = file.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".cube") {
        skate3::io::ifstream in(file, std::ios::binary);
        if (!in) throw std::runtime_error("cannot open " + file.filename().string());
        std::ostringstream text;
        text << in.rdbuf();
        return lut_from_cube(text.str());
    }
    return lut_from_picture(load_picture(file, 1024));
}

} // namespace skate3::replay::studio
