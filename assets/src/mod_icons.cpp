// SPDX-License-Identifier: GPL-3.0-only
// ==== mods list ==== the launcher's mod pictures as square icons for Game Settings > Mods (mod_icons.hpp).
#include "skate3/assets/mod_icons.hpp"

#include "skate3/assets/custom_cosmetics.hpp" // decode_image_file
#include "skate3/assets/jpeg.hpp"              // ==== skate.Reel ==== the cards' pictures
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <optional>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace skate3::assets {
namespace {

using Rgb = std::array<float, 3>;
// launcher/gui/mod_cards.py: _shade (a diagonal gradient from the top left), _ACCENT, the installed tile's initials
constexpr Rgb kShadeGameMod{43.f, 33.f, 25.f}, kShadeInstalled{34.f, 42.f, 46.f}, kShadeEnd{20.f, 24.f, 26.f};
constexpr Rgb kInitialsGameMod{255.f, 116.f, 0.f}, kInitialsInstalled{198.f, 205.f, 210.f};
constexpr float kCornerRadius = .07f; // of the side: the game's inset boxes' small rounding

Rgb shade(bool game_mod, std::uint32_t x, std::uint32_t y, std::uint32_t size) {
    // QLinearGradient(0, 0, w, h): t is the pixel's place along the diagonal
    const float s = static_cast<float>(size), t = std::clamp((static_cast<float>(x) + .5f + static_cast<float>(y) + .5f) / (2.f * s), 0.f, 1.f);
    const auto& a = game_mod ? kShadeGameMod : kShadeInstalled;
    return {a[0] + (kShadeEnd[0] - a[0]) * t, a[1] + (kShadeEnd[1] - a[1]) * t, a[2] + (kShadeEnd[2] - a[2]) * t};
}
// the rounded square's coverage of a pixel (1 inside, 0 outside, the edge antialiased)
float corner_cover(std::uint32_t x, std::uint32_t y, std::uint32_t size) {
    const float s = static_cast<float>(size), r = kCornerRadius * s, half = .5f * s;
    const float px = std::abs(static_cast<float>(x) + .5f - half) - (half - r), py = std::abs(static_cast<float>(y) + .5f - half) - (half - r);
    const float d = std::hypot(std::max(px, 0.f), std::max(py, 0.f)) - r;
    return std::clamp(.5f - d, 0.f, 1.f);
}

#if defined(_WIN32)
// What `draw(dc, ss)` writes in white on a black w*ss x h*ss GDI bitmap, as coverage (0..1) averaged down to w x h.
template <class Draw>
std::vector<float> gdi_cover(std::uint32_t w, std::uint32_t h, int ss, Draw&& draw) {
    std::vector<float> cover(static_cast<std::size_t>(w) * h, 0.f);
    const int bw = static_cast<int>(w) * ss, bh = static_cast<int>(h) * ss;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return cover;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = bw;
    info.bmiHeader.biHeight = -bh; // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap || !bits) { if (bitmap) DeleteObject(bitmap); DeleteDC(dc); return cover; }
    const HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
    std::memset(bits, 0, static_cast<std::size_t>(bw) * bh * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    draw(dc, ss);
    GdiFlush();
    const auto* pixels = static_cast<const std::uint8_t*>(bits); // BGRA: white text, so any channel is the coverage
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) {
            int sum = 0;
            for (int j = 0; j < ss; ++j)
                for (int i = 0; i < ss; ++i)
                    sum += pixels[(static_cast<std::size_t>(y * ss + j) * bw + x * ss + i) * 4 + 1];
            cover[static_cast<std::size_t>(y) * w + x] = static_cast<float>(sum) / (255.f * ss * ss);
        }
    SelectObject(dc, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return cover;
}
HFONT make_font(int em, int weight, const wchar_t* face) {
    return CreateFontW(-em, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                       DEFAULT_PITCH | FF_SWISS, face);
}
#endif

// The initials' coverage in a size x size square, centred as Qt's AlignCenter draws them (GDI, Segoe UI Black, drawn 3x and averaged down).
std::vector<float> initials_cover(const std::string& text, std::uint32_t size) {
#if defined(_WIN32)
    return gdi_cover(size, size, 3, [&](HDC dc, int ss) {
        const int big = static_cast<int>(size) * ss;
        std::wstring wide(text.begin(), text.end()); // ASCII initials
        int em = static_cast<int>(std::lround(big * .48)); // two capitals fill about 70 % of the side (the launcher's tile, cut square)
        HFONT font = make_font(em, FW_BLACK, L"Segoe UI Black");
        HGDIOBJ old_font = SelectObject(dc, font);
        SIZE extent{};
        if (GetTextExtentPoint32W(dc, wide.c_str(), static_cast<int>(wide.size()), &extent) && extent.cx > .84 * big) { // a wide pair: fit it
            em = static_cast<int>(std::lround(em * .84 * big / extent.cx));
            SelectObject(dc, old_font);
            DeleteObject(font);
            font = make_font(em, FW_BLACK, L"Segoe UI Black");
            old_font = SelectObject(dc, font);
        }
        RECT area{0, 0, big, big};
        DrawTextW(dc, wide.c_str(), static_cast<int>(wide.size()), &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old_font);
        DeleteObject(font);
    });
#else
    (void)text;
    return std::vector<float>(static_cast<std::size_t>(size) * size, 0.f);
#endif
}

// The picture cut to a centred square and averaged down (or sampled up) to size x size, RGBA8; nullopt when too small to show.
std::optional<std::vector<float>> square_picture(const SkateTexture& picture, std::uint32_t size) {
    if (std::min(picture.width, picture.height) < 16 || picture.rgba.size() < static_cast<std::size_t>(picture.width) * picture.height * 4) return std::nullopt;
    const std::uint32_t side = std::min(picture.width, picture.height), x0 = (picture.width - side) / 2, y0 = (picture.height - side) / 2;
    std::vector<float> out(static_cast<std::size_t>(size) * size * 4, 0.f);
    const float step = static_cast<float>(side) / static_cast<float>(size);
    for (std::uint32_t y = 0; y < size; ++y)
        for (std::uint32_t x = 0; x < size; ++x) {
            const auto from = [&](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.f, static_cast<float>(side - 1))); };
            const std::uint32_t sx0 = from(x * step), sy0 = from(y * step);
            const std::uint32_t sx1 = std::max(sx0 + 1, from((x + 1) * step)), sy1 = std::max(sy0 + 1, from((y + 1) * step));
            std::array<float, 4> sum{};
            float n = 0.f;
            for (std::uint32_t sy = sy0; sy < sy1 && sy < side; ++sy)
                for (std::uint32_t sx = sx0; sx < sx1 && sx < side; ++sx) {
                    const auto* p = &picture.rgba[(static_cast<std::size_t>(y0 + sy) * picture.width + x0 + sx) * 4];
                    const float a = p[3] / 255.f;
                    for (int c = 0; c < 3; ++c) sum[static_cast<std::size_t>(c)] += p[c] * a; // averaged with its alpha
                    sum[3] += a;
                    n += 1.f;
                }
            auto* o = &out[(static_cast<std::size_t>(y) * size + x) * 4];
            for (int c = 0; c < 3; ++c) o[c] = sum[3] > 0.f ? sum[static_cast<std::size_t>(c)] / sum[3] : 0.f;
            o[3] = n > 0.f ? sum[3] / n : 0.f;
        }
    return out;
}

std::filesystem::path utf8_path(const std::string& text) { return std::filesystem::path(std::u8string(text.begin(), text.end())); }

// A texel's grain, -1..1 (two hashed uniforms: most texels near 0), the same every run.
float grain_at(std::uint32_t x, std::uint32_t y) {
    const auto hash = [](std::uint32_t a, std::uint32_t b, std::uint32_t seed) {
        std::uint32_t h = a * 374761393u + b * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        h ^= h >> 16;
        return static_cast<float>(h & 0xFFFFu) / 65535.f;
    };
    return hash(x, y, 1u) + hash(x, y, 2u) - 1.f;
}
// The grain at 720p (user, 2026-12-08: "skate 3s hud is rendered at 720p so render the noise at 720p then bilinear up"): an icon is
// shown about kIcon720 720p pixels across, so its grain has that many cells across, bilinearly filled in between.
constexpr float kIcon720 = 68.f;
float grain_720(std::uint32_t x, std::uint32_t y, std::uint32_t size, float cells = kIcon720) { // cells: 720p pixels across `size`
    const float scale = cells / static_cast<float>(size);
    const float u = (static_cast<float>(x) + .5f) * scale - .5f, v = (static_cast<float>(y) + .5f) * scale - .5f;
    const float fu = std::floor(u), fv = std::floor(v), tu = u - fu, tv = v - fv;
    const auto cell = [](float a) { return static_cast<std::uint32_t>(static_cast<std::int64_t>(a) + 4096); }; // (never negative)
    const std::uint32_t cu = cell(fu), cv = cell(fv);
    const float top = grain_at(cu, cv) * (1.f - tu) + grain_at(cu + 1, cv) * tu;
    const float bottom = grain_at(cu, cv + 1) * (1.f - tu) + grain_at(cu + 1, cv + 1) * tu;
    return top * (1.f - tv) + bottom * tv;
}
// Edit Skater's item cards: the inside darker towards the rounded edge (`inside`: how far in, pixels), most under the top edge.
float inner_shadow(std::uint32_t x, std::uint32_t y, std::uint32_t size) {
    const float s = static_cast<float>(size), r = kCornerRadius * s, half = .5f * s;
    const float px = std::abs(static_cast<float>(x) + .5f - half) - (half - r), py = std::abs(static_cast<float>(y) + .5f - half) - (half - r);
    const float inside = r - std::hypot(std::max(px, 0.f), std::max(py, 0.f)) - std::min(std::max(px, py), 0.f); // minus the signed distance
    const float reach = .09f * s * (static_cast<float>(y) < half ? 1.25f : .8f); // deeper under the top
    const float t = std::clamp(inside / reach, 0.f, 1.f);
    return 1.f - .38f * (1.f - t * t * (3.f - 2.f * t));
}

} // namespace

std::string mod_icon_initials(std::string_view name) {
    std::string out;
    bool word_start = true;
    for (const char c : name) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '+' || c == '-' || std::isspace(u)) { word_start = true; continue; }
        if (word_start) {
            word_start = false;
            if (std::isalnum(u)) { out += static_cast<char>(std::toupper(u)); if (out.size() == 2) break; }
            else { // a word that starts with neither is skipped whole
                word_start = false;
                continue;
            }
        }
    }
    return out.empty() ? std::string("?") : out;
}

SkateTexture mod_icon_texture(const ModListEntry& entry, std::uint32_t size, std::string texture_name) {
    SkateTexture out;
    out.name = std::move(texture_name);
    out.width = out.height = size;
    out.rgba.assign(static_cast<std::size_t>(size) * size * 4, 0);
    std::optional<std::vector<float>> picture;
    if (!entry.icon_file.empty()) {
        try {
            if (const auto decoded = decode_image_file(utf8_path(entry.icon_file))) picture = square_picture(*decoded, size);
        } catch (const std::exception&) {}
    }
    const bool game_mod = picture ? false : entry.game_mod;
    const auto cover = picture ? std::vector<float>{} : initials_cover(mod_icon_initials(entry.name), size);
    const auto& ink = game_mod ? kInitialsGameMod : kInitialsInstalled;
    for (std::uint32_t y = 0; y < size; ++y)
        for (std::uint32_t x = 0; x < size; ++x) {
            const std::size_t i = static_cast<std::size_t>(y) * size + x;
            Rgb c = shade(game_mod, x, y, size);
            if (picture) { // a see-through picture over the shade (picture_for)
                const float* p = &(*picture)[i * 4];
                for (int k = 0; k < 3; ++k) c[static_cast<std::size_t>(k)] += (p[k] - c[static_cast<std::size_t>(k)]) * p[3];
            } else {
                const float a = cover[i];
                for (int k = 0; k < 3; ++k) c[static_cast<std::size_t>(k)] += (ink[static_cast<std::size_t>(k)] - c[static_cast<std::size_t>(k)]) * a;
            }
            // the game's recessed cards, and the UI's grain: 8 levels at full opacity, at the cards' 15 % (user: "reduce the opacity too to
            // like 15%")
            const float shadow = inner_shadow(x, y, size), speck = 8.f * .15f * grain_720(x, y, size);
            for (int k = 0; k < 3; ++k)
                out.rgba[i * 4 + static_cast<std::size_t>(k)] =
                    static_cast<std::uint8_t>(std::lround(std::clamp(c[static_cast<std::size_t>(k)] * shadow + speck, 0.f, 255.f)));
            out.rgba[i * 4 + 3] = static_cast<std::uint8_t>(std::lround(255.f * corner_cover(x, y, size)));
        }
    return out;
}

SkateTexture mod_grain_texture(std::uint32_t size, std::string texture_name) {
    SkateTexture out;
    out.name = std::move(texture_name);
    out.width = out.height = size;
    out.rgba.assign(static_cast<std::size_t>(size) * size * 4, 0);
    for (std::uint32_t y = 0; y < size; ++y)
        for (std::uint32_t x = 0; x < size; ++x) {
            const float g = grain_at(x + 7919u, y + 104729u); // not the icons' pattern
            auto* p = &out.rgba[(static_cast<std::size_t>(y) * size + x) * 4];
            const std::uint8_t v = g >= 0.f ? 255 : 0;
            p[0] = p[1] = p[2] = v;
            p[3] = static_cast<std::uint8_t>(std::lround(255.f * (g >= 0.f ? .09f * g : .45f * -g)));
        }
    return out;
}

SkateTexture reel_card_texture(const std::string& name, const std::string& map, const std::string& length, bool demo, std::uint32_t width,
                               std::uint32_t height, std::string texture_name, std::span<const std::uint8_t> jpeg) {
    std::optional<JpegImage> picture;
    if (!jpeg.empty()) try { picture = resize_bilinear(decode_jpeg(jpeg), width, height); } catch (const std::exception&) {}
    SkateTexture out;
    out.name = std::move(texture_name);
    out.width = width;
    out.height = height;
    out.rgba.assign(static_cast<std::size_t>(width) * height * 4, 255);
    const float u = static_cast<float>(height) / 180.f; // the layout is for 320 x 180
    const int pad = static_cast<int>(std::lround(16 * u));
    const float dot_x = 26.f * u, dot_y = 33.f * u, ring = 11.f * u, dot = 8.f * u;
#if defined(_WIN32)
    const auto wide = [](const std::string& s) {
        std::wstring w(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), static_cast<int>(w.size()));
        return w;
    };
    // one block of text in its own coverage (its own colour): (text, left, top, bottom, em, weight, face, format)
    const auto text = [&](const std::string& s, int left, int top, int bottom, int em, int weight, const wchar_t* face, UINT format) {
        return gdi_cover(width, height, 2, [&](HDC dc, int ss) {
            HFONT font = make_font(em * ss, weight, face);
            const HGDIOBJ old = SelectObject(dc, font);
            RECT area{left * ss, top * ss, (static_cast<int>(width) - pad) * ss, bottom * ss};
            const auto w = wide(s);
            DrawTextW(dc, w.c_str(), static_cast<int>(w.size()), &area, format | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(dc, old);
            DeleteObject(font);
        });
    };
    const int name_left = demo ? static_cast<int>(std::lround(dot_x + ring + 8.f * u)) : pad;
    // the name on up to two lines (a long file name breaks where it must), the map under it, the length at the bottom
    const auto name_cover = text(name, name_left, static_cast<int>(std::lround(14 * u)), static_cast<int>(std::lround(76 * u)),
                                 static_cast<int>(std::lround(22 * u)), FW_SEMIBOLD, L"Segoe UI Semibold", DT_WORDBREAK | DT_EDITCONTROL);
    const auto map_cover = text(map, pad, static_cast<int>(std::lround(84 * u)), static_cast<int>(std::lround(112 * u)),
                                static_cast<int>(std::lround(19 * u)), FW_NORMAL, L"Segoe UI", DT_SINGLELINE | DT_VCENTER);
    const auto length_cover = text(length, pad, static_cast<int>(std::lround(138 * u)), static_cast<int>(std::lround(166 * u)),
                                   static_cast<int>(std::lround(19 * u)), FW_NORMAL, L"Segoe UI", DT_SINGLELINE | DT_VCENTER);
#else
    (void)name; (void)map; (void)length;
    const std::vector<float> name_cover(static_cast<std::size_t>(width) * height, 0.f), map_cover = name_cover, length_cover = name_cover;
#endif
    constexpr Rgb kWhite{255.f, 255.f, 255.f}, kRed{224.f, 48.f, 42.f}; // the recording marker's red dot (a demo is a recording)
    for (std::uint32_t y = 0; y < height; ++y)
        for (std::uint32_t x = 0; x < width; ++x) {
            const std::size_t i = static_cast<std::size_t>(y) * width + x;
            // the launcher's installed tile shade along the card's diagonal (as mod_icon_texture), then the inks
            const float t = std::clamp((static_cast<float>(x) / static_cast<float>(width) + static_cast<float>(y) / static_cast<float>(height)) * .5f, 0.f, 1.f);
            Rgb c{kShadeInstalled[0] + (kShadeEnd[0] - kShadeInstalled[0]) * t, kShadeInstalled[1] + (kShadeEnd[1] - kShadeInstalled[1]) * t,
                  kShadeInstalled[2] + (kShadeEnd[2] - kShadeInstalled[2]) * t};
            const auto ink = [&](const Rgb& colour, float a) { for (int k = 0; k < 3; ++k) c[static_cast<std::size_t>(k)] += (colour[static_cast<std::size_t>(k)] - c[static_cast<std::size_t>(k)]) * a; };
            if (picture) { // the frame, darker under the name and map (the top) and the length (the bottom) so the text reads
                const float v = (static_cast<float>(y) + .5f) / static_cast<float>(height);
                const float top = std::clamp((.7f - v) / .3f, 0.f, 1.f), bottom = std::clamp((v - .72f) / .14f, 0.f, 1.f);
                const float shade_amount = .78f * std::max(top, bottom);
                for (int k = 0; k < 3; ++k) c[static_cast<std::size_t>(k)] = picture->rgba[i * 4 + static_cast<std::size_t>(k)] * (1.f - shade_amount);
                // and a one-pixel shadow under the text (its coverage one pixel up and left)
                if (x > 0 && y > 0) {
                    const std::size_t j = i - width - 1;
                    ink(Rgb{0.f, 0.f, 0.f}, .85f * std::max({name_cover[j], map_cover[j], length_cover[j]}));
                }
            }
            if (demo) { // a white ring round a red dot, before the name
                const float d = std::hypot(static_cast<float>(x) + .5f - dot_x, static_cast<float>(y) + .5f - dot_y);
                ink(kWhite, std::clamp(ring - d + .5f, 0.f, 1.f));
                ink(kRed, std::clamp(dot - d + .5f, 0.f, 1.f));
            }
            ink(kWhite, name_cover[i]);
            ink(kInitialsInstalled, map_cover[i]);
            ink(kInitialsInstalled, length_cover[i] * .85f);
            // the UI's grain at 720p (a thumbnail is about 160 720p pixels across), at the cards' 15 %
            const float speck = 8.f * .15f * grain_720(x, y, width, 160.f);
            for (int k = 0; k < 3; ++k) out.rgba[i * 4 + static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(std::lround(std::clamp(c[static_cast<std::size_t>(k)] + speck, 0.f, 255.f)));
        }
    return out;
}

} // namespace skate3::assets
