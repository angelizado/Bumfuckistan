// SPDX-License-Identifier: GPL-3.0-only
// ==== face hair ==== beards of Skate 1 and Skate 2, new ones cut from Skate 3's, and coloured brows (face_hair.hpp).
#include "skate3/assets/face_hair.hpp"

#include "skate3/assets/foreign_cosmetics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace skate3::assets {
namespace {
constexpr int kSide = 512; // every head's diffuse map, all three games
constexpr std::size_t kTexels = std::size_t(kSide) * kSide;
using Mask = std::vector<float>;
std::size_t at(int x, int y) { return std::size_t(y) * kSide + std::size_t(x); }

constexpr std::array<FaceHairStyle, 25> kStyles{{
    // new, cut from Skate 3's full beard / stubble (cut_style)
    {"new_chin_puff", "Chin Puff Goatee", FaceHairArt::skate3, "full beard"},
    {"new_chin_strip", "Chin Strip Goatee", FaceHairArt::skate3, "full beard"},
    {"new_van_dyke", "Van Dyke Goatee", FaceHairArt::skate3, "full beard"},
    {"new_anchor", "Anchor Goatee", FaceHairArt::skate3, "full beard"},
    {"new_circle", "Circle Goatee", FaceHairArt::skate3, "full beard"},
    {"new_wide", "Wide Goatee", FaceHairArt::skate3, "full beard"},
    {"new_stubble", "Stubble Goatee", FaceHairArt::skate3, "stubble"},
    {"new_chin_strap", "Chin Strap", FaceHairArt::skate3, "full beard"},
    {"new_chops", "Mutton Chops", FaceHairArt::skate3, "full beard"},
    {"new_friendly_chops", "Friendly Chops", FaceHairArt::skate3, "full beard"},
    {"new_pencil_goatee", "Pencil Stache Goatee", FaceHairArt::skate3, "full beard"},
    {"s2_stubble", "Skate 2 Stubble", FaceHairArt::skate2, "stubble"},
    {"s2_soul_patch", "Skate 2 Soul Patch", FaceHairArt::skate2, "soul patch"},
    {"s2_stache", "Skate 2 Stache", FaceHairArt::skate2, "stache"},
    {"s2_handle_bar", "Skate 2 Handle Bar", FaceHairArt::skate2, "handle bar"},
    {"s2_goatee", "Skate 2 Goatee", FaceHairArt::skate2, "goatee"},
    {"s2_full_beard", "Skate 2 Full Beard", FaceHairArt::skate2, "full beard"},
    {"s2_billy_goat", "Skate 2 Billy Goat", FaceHairArt::skate2, "billy goat"},
    {"s1_stubble", "Skate 1 Stubble", FaceHairArt::skate1, "stubble"},
    {"s1_soul_patch", "Skate 1 Soul Patch", FaceHairArt::skate1, "soul patch"},
    {"s1_stache", "Skate 1 Stache", FaceHairArt::skate1, "stache"},
    {"s1_handle_bar", "Skate 1 Handle Bar", FaceHairArt::skate1, "handle bar"},
    {"s1_goatee", "Skate 1 Goatee", FaceHairArt::skate1, "goatee"},
    {"s1_full_beard", "Skate 1 Full Beard", FaceHairArt::skate1, "full beard"},
    {"s1_billy_goat", "Skate 1 Billy Goat", FaceHairArt::skate1, "billy goat"},
}};

// ---------------------------------------------------------------- outlines (texels of Skate 3's head map)
struct Dot { float x, y, r; };
float soft(float distance, float feather) { return std::clamp(.5f - distance / feather, 0.f, 1.f); }
float stroke(int x, int y, std::span<const Dot> line, float feather = 5.f) { // round brush along the line, its radius from dot to dot
    float best = 1e9f;
    for (std::size_t i = 0; i + 1 < line.size(); ++i) {
        const auto &a = line[i], &b = line[i + 1];
        const float dx = b.x - a.x, dy = b.y - a.y, px = float(x) - a.x, py = float(y) - a.y;
        const float t = std::clamp((px * dx + py * dy) / std::max(dx * dx + dy * dy, 1.f), 0.f, 1.f);
        best = std::min(best, std::hypot(px - t * dx, py - t * dy) - (a.r + t * (b.r - a.r)));
    }
    return soft(best, feather);
}
float oval(int x, int y, float cx, float cy, float rx, float ry, float feather = 5.f) {
    return soft((std::hypot((float(x) - cx) / rx, (float(y) - cy) / ry) - 1.f) * std::min(rx, ry), feather);
}
float cut_style(std::string_view id, int x, int y) {
    static constexpr std::array<Dot, 7> moustache{{{196, 272, 6}, {214, 250, 10}, {240, 238, 12}, {257, 238, 11}, {274, 238, 12}, {300, 250, 10}, {318, 272, 6}}};
    static constexpr std::array<Dot, 5> pencil{{{204, 262, 4}, {222, 245, 6}, {257, 239, 6}, {292, 245, 6}, {310, 262, 4}}};
    static constexpr std::array<Dot, 9> jaw{{{122, 165, 9}, {130, 240, 11}, {142, 290, 12}, {185, 325, 12}, {257, 342, 12}, {330, 325, 12}, {376, 290, 12}, {386, 240, 11}, {390, 165, 9}}};
    static constexpr std::array<Dot, 5> anchor{{{196, 312, 6}, {222, 335, 10}, {257, 344, 11}, {292, 335, 10}, {318, 312, 6}}};
    static constexpr std::array<Dot, 2> strip{{{257, 298, 11}, {257, 350, 8}}}, point{{{257, 304, 30}, {257, 345, 11}}}, stem{{{257, 298, 9}, {257, 340, 9}}},
        chin{{{257, 290, 44}, {257, 370, 52}}};
    if (id == "new_chin_puff") return oval(x, y, 257, 328, 40, 30);
    if (id == "new_chin_strip") return stroke(x, y, strip);
    if (id == "new_van_dyke") return std::max(stroke(x, y, moustache), stroke(x, y, point));
    if (id == "new_anchor") return std::max({stroke(x, y, pencil), stroke(x, y, stem), stroke(x, y, anchor)});
    if (id == "new_circle") return std::max(0.f, oval(x, y, 257, 284, 82, 56) - oval(x, y, 257, 284, 64, 38));
    if (id == "new_wide") return oval(x, y, 257, 290, 104, 72);
    if (id == "new_stubble") return oval(x, y, 257, 290, 84, 68, 12);
    if (id == "new_chin_strap") return stroke(x, y, jaw);
    if (id == "new_chops") return 1.f - oval(x, y, 257, 290, 82, 110, 8);
    if (id == "new_friendly_chops") return 1.f - stroke(x, y, chin, 8);
    // (user 2026-12-10, a reference photo: "make this beard") a thin moustache along the top lip, thinning and dipping at the corners and
    // apart from the beard; a small soul patch under the lower lip; a short dense chin beard over the chin and a little under it
    if (id == "new_pencil_goatee") {
        static constexpr std::array<Dot, 7> lip{{{203, 270, 2.5f}, {216, 253, 5}, {236, 243, 6.5f}, {257, 241, 6}, {278, 243, 6.5f}, {298, 253, 5}, {311, 270, 2.5f}}};
        // (the chin's front is rows ~295..335 of the map; below ~345 is under the chin; user 2026-12-11: the block was "way too square")
        static constexpr std::array<Dot, 2> patch{{{257, 288, 5.5f}, {257, 299, 7}}}, under{{{240, 347, 13}, {274, 347, 13}}};
        // the chin beard: a rounded band along the chin's lower curve, thickest in the middle, rising a little at the sides (not a block)
        static constexpr std::array<Dot, 5> band{{{207, 311, 7}, {228, 325, 12}, {257, 332, 16}, {286, 325, 12}, {307, 311, 7}}};
        return std::max({stroke(x, y, lip, 4.f), 1.2f * stroke(x, y, patch, 4.f), stroke(x, y, band, 8.f), stroke(x, y, under, 6.f)});
    }
    return 0.f;
}

// ---------------------------------------------------------------- Skate 1's face layout -> Skate 3's
// The same spot of the face on both maps (x, y: Skate 3's; u, v: Skate 1's): mouth, lips, nose, chin, jaw, cheeks, sideburns. A thin plate
// spline through them gives every texel's place on Skate 1's map. Skate 2's head map is laid out as Skate 3's.
struct Landmark { double x, y, u, v; };
constexpr std::array<Landmark, 19> kSkate1Face{{
    {257, 268, 163, 386}, {207, 268, 133, 386}, {308, 268, 193, 386}, {257, 248, 163, 362}, {257, 292, 163, 399}, {257, 227, 163, 328}, {222, 226, 138, 325},
    {288, 226, 189, 325}, {257, 354, 163, 480}, {130, 303, 78, 395}, {386, 303, 256, 395}, {185, 337, 105, 440}, {330, 337, 225, 440}, {122, 195, 65, 290},
    {388, 195, 266, 290}, {116, 165, 65, 245}, {396, 162, 265, 245}, {178, 262, 100, 368}, {338, 262, 232, 368},
}};
double plate(double dx, double dy) { const double r2 = dx * dx + dy * dy; return r2 > 0. ? r2 * std::log(r2) : 0.; }
constexpr int kX0 = 101, kX1 = 412, kY0 = 141, kY1 = 400; // the beard's part of the map
Mask skate1_to_skate3(const Mask& in) {
    constexpr std::size_t n = kSkate1Face.size(), m = n + 3;
    std::array<std::array<double, m + 2>, m> a{}; // the spline's equations, two right-hand sides (u, v)
    for (std::size_t i = 0; i < n; ++i) {
        const auto& p = kSkate1Face[i];
        for (std::size_t j = 0; j < n; ++j) a[i][j] = plate(p.x - kSkate1Face[j].x, p.y - kSkate1Face[j].y);
        a[i][i] += 50.; // (a little slack: the marks are by eye)
        a[i][n] = a[n][i] = 1.;
        a[i][n + 1] = a[n + 1][i] = p.x;
        a[i][n + 2] = a[n + 2][i] = p.y;
        a[i][m] = p.u;
        a[i][m + 1] = p.v;
    }
    for (std::size_t c = 0; c < m; ++c) { // Gauss-Jordan
        std::size_t pivot = c;
        for (std::size_t r = c + 1; r < m; ++r) if (std::abs(a[r][c]) > std::abs(a[pivot][c])) pivot = r;
        std::swap(a[c], a[pivot]);
        for (std::size_t r = 0; r < m; ++r) {
            if (r == c) continue;
            const double f = a[r][c] / a[c][c];
            if (f != 0.) for (std::size_t k = c; k < m + 2; ++k) a[r][k] -= f * a[c][k];
        }
    }
    const auto weight = [&](std::size_t row, std::size_t side) { return a[row][m + side] / a[row][row]; };
    std::array<std::array<double, 2>, m> w{};
    for (std::size_t r = 0; r < m; ++r) w[r] = {weight(r, 0), weight(r, 1)};
    Mask out(kTexels, 0.f);
    for (int y = kY0; y < kY1; ++y)
        for (int x = kX0; x < kX1; ++x) {
            double u = w[n][0] + w[n + 1][0] * x + w[n + 2][0] * y, v = w[n][1] + w[n + 1][1] * x + w[n + 2][1] * y;
            for (std::size_t i = 0; i < n; ++i) {
                const double k = plate(x - kSkate1Face[i].x, y - kSkate1Face[i].y);
                u += k * w[i][0];
                v += k * w[i][1];
            }
            u = std::clamp(u, 0., kSide - 1.001);
            v = std::clamp(v, 0., kSide - 1.001);
            const int i = int(u), j = int(v);
            const float fu = float(u - i), fv = float(v - j);
            out[at(x, y)] = (in[at(i, j)] * (1 - fu) + in[at(i + 1, j)] * fu) * (1 - fv) + (in[at(i, j + 1)] * (1 - fu) + in[at(i + 1, j + 1)] * fu) * fv;
        }
    return out;
}

// ---------------------------------------------------------------- hair out of the painted heads
bool face_map(const SkateTexture& t) { return t.width == std::uint32_t(kSide) && t.height == std::uint32_t(kSide) && t.rgba.size() == kTexels * 4; }
float luma(const std::uint8_t* p) { return .299f * p[0] + .587f * p[1] + .114f * p[2]; }
// How much black hair (luma 24) over `bare` makes `haired`
float coverage(const std::uint8_t* bare, const std::uint8_t* haired) {
    const float b = luma(bare), a = std::clamp((b - luma(haired)) / std::max(b - 24.f, 20.f), 0.f, 1.f);
    return std::clamp((a - .05f) / .85f, 0.f, 1.f); // (under 5 %: the maps' block compression)
}
std::uint64_t diffuse_of(const CasDbMaterial& m) {
    for (const auto& [channel, id] : m.textures) if (channel == "diffuse") return id;
    return 0;
}
using Want = std::vector<std::pair<const char*, std::string>>;
const CasDbMaterial* find_head(const CasDb& db, const CasDbModel& model, const Want& want) {
    for (const auto& loop : model.material_loops)
        for (const auto id : loop) {
            const auto m = db.materials.find(id);
            if (m == db.materials.end() || !diffuse_of(m->second)) continue;
            if (std::all_of(want.begin(), want.end(), [&](const auto& w) { return m->second.attribute(w.first) == w.second; })) return &m->second;
        }
    return nullptr;
}
const CasDbModel* male_head(const CasDb& db, FaceHairArt art) {
    const auto source = art == FaceHairArt::skate1 ? CosmeticSource::skate1 : art == FaceHairArt::skate2 ? CosmeticSource::skate2 : CosmeticSource::skate3;
    for (const auto id : db.model_order) {
        const auto m = db.models.find(id);
        if (m != db.models.end() && m->second.slot == "Rostral" && foreign_model_source(id) == source && (art == FaceHairArt::skate1 || m->second.name == "head_mesh")) return &m->second;
    }
    return nullptr;
}

constexpr int kBrowX0 = 150, kBrowX1 = 362, kBrowY0 = 108, kBrowY1 = 170; // the brows' part of the map (the hairline shadow stays outside)
// A woman's head without its brows: the brightest of the styles `heads` (the same head in six brow styles) leaves only what they share, a
// thin line; each column of what differs is then filled from the skin above to the skin below.
// `out`: the head to take them out of (one of the styles), unchanged outside those columns.
SkateTexture without_brows(const std::vector<SkateTexture>& heads, SkateTexture out, float threshold) {
    SkateTexture bright = heads.front();
    for (const auto& h : heads) for (std::size_t i = 0; i < bright.rgba.size(); ++i) bright.rgba[i] = std::max(bright.rgba[i], h.rgba[i]);
    for (int x = kBrowX0; x < kBrowX1; ++x) {
        const auto differs = [&](int y) {
            for (const auto& h : heads)
                for (int dx = -2; dx <= 2; ++dx)
                    for (std::size_t k = 0; k < 3; ++k)
                        if (float(bright.rgba[at(x + dx, y) * 4 + k]) - float(h.rgba[at(x + dx, y) * 4 + k]) > threshold) return true;
            return false;
        };
        int best0 = 0, best1 = -1; // the longest run: the brow (shorter ones are the lashes' compression noise)
        for (int y = kBrowY0; y < kBrowY1 - 10;) {
            if (!differs(y)) { ++y; continue; }
            const int from = y;
            while (y < kBrowY1 - 10 && differs(y)) ++y;
            if (y - from > best1 - best0 + 1) { best0 = from; best1 = y - 1; }
        }
        if (best1 - best0 < 2) continue;
        const int top = best0 - 3, bottom = best1 + 2;
        for (std::size_t k = 0; k < 3; ++k) {
            float above = 0.f, below = 0.f;
            for (int dx = -3; dx <= 3; ++dx) {
                above += float(bright.rgba[at(x + dx, top) * 4 + k] + bright.rgba[at(x + dx, top - 1) * 4 + k]) / 14.f;
                below += float(bright.rgba[at(x + dx, bottom) * 4 + k] + bright.rgba[at(x + dx, bottom - 1) * 4 + k]) / 14.f;
            }
            for (int y = top; y <= bottom; ++y) {
                const float t = float(y - top) / float(bottom - top);
                out.rgba[at(x, y) * 4 + k] = std::uint8_t(std::lround(std::clamp(above + (below - above) * t, 0.f, 255.f)));
            }
        }
    }
    return out;
}
// `base`, a head map of that tone, hair and brow colour, without its brows
std::optional<SkateTexture> bare_head(const CasDb& db, const CasDbModel& model, const CasDbMaterial& worn, const std::string& tone, const std::string& hair, const std::string& brow,
                                      const SkateTexture& base, const FaceHairBuilder::Read& read) {
    if (const auto* none = find_head(db, model, {{"SkinTone", tone}, {"FacialHairStyle", "clean shaven"}, {"EyebrowStyle", ""}})) return read(diffuse_of(*none));
    std::vector<SkateTexture> heads;
    for (int s = 1; s <= 6; ++s)
        if (const auto* h = find_head(db, model, {{"SkinTone", tone}, {"EyebrowStyle", "style" + std::to_string(s)}, {"EyebrowColour", brow}, {"HairlineShadowColour", hair},
                                                  {"HairlineShadowStyle", worn.attribute("HairlineShadowStyle")}, {"FacialHairStyle", worn.attribute("FacialHairStyle")}})) {
            heads.push_back(read(diffuse_of(*h)));
            if (!face_map(heads.back())) return std::nullopt;
        }
    if (heads.size() < 2) return std::nullopt;
    return without_brows(heads, base, tone == "light" ? 22.f : 14.f);
}
} // namespace

std::span<const FaceHairStyle> face_hair_styles() { return kStyles; }
const FaceHairStyle* find_face_hair_style(std::string_view id) {
    for (const auto& s : kStyles) if (id == s.id) return &s;
    return nullptr;
}

const FaceHairBuilder::Mask* FaceHairBuilder::art(const CasDb& db, FaceHairArt game, const std::string& from, const Read& read) {
    const auto key = std::to_string(int(game)) + from;
    if (const auto i = masks_.find(key); i != masks_.end()) return &i->second;
    const auto* model = male_head(db, game);
    if (!model) return nullptr;
    // the palest head with black hair and brows; every other field equal, so only the beard differs
    const std::string tone = game == FaceHairArt::skate1 ? "s1:tone0" : "light";
    const std::string brow = game == FaceHairArt::skate1 ? "style1" : "style2", line = game == FaceHairArt::skate1 ? "on" : "";
    const auto* bearded = find_head(db, *model, {{"SkinTone", tone}, {"FacialHairStyle", from}, {"FacialHairColour", "black"}, {"EyebrowStyle", brow}, {"EyebrowColour", "black"}, {"HairlineShadowStyle", line}});
    const auto* clean = find_head(db, *model, {{"SkinTone", tone}, {"FacialHairStyle", "clean shaven"}, {"EyebrowStyle", brow}, {"EyebrowColour", "black"}, {"HairlineShadowStyle", line}});
    if (!bearded || !clean) return nullptr;
    const auto a = read(diffuse_of(*clean)), b = read(diffuse_of(*bearded));
    if (!face_map(a) || !face_map(b)) return nullptr;
    Mask m(kTexels, 0.f);
    const bool skate1 = game == FaceHairArt::skate1;
    for (int y = skate1 ? 0 : kY0; y < (skate1 ? kSide : kY1); ++y)
        for (int x = skate1 ? 0 : kX0; x < (skate1 ? kSide : kX1); ++x) m[at(x, y)] = coverage(&a.rgba[at(x, y) * 4], &b.rgba[at(x, y) * 4]);
    return &masks_.emplace(key, skate1 ? skate1_to_skate3(m) : std::move(m)).first->second;
}
const FaceHairBuilder::Mask* FaceHairBuilder::style(const CasDb& db, const FaceHairStyle& s, const Read& read) {
    const auto* m = art(db, s.art, s.from, read);
    if (!m || s.art != FaceHairArt::skate3) return m;
    if (const auto i = masks_.find(s.id); i != masks_.end()) return &i->second;
    Mask cut(kTexels, 0.f);
    for (int y = kY0; y < kY1; ++y)
        for (int x = kX0; x < kX1; ++x) cut[at(x, y)] = (*m)[at(x, y)] * cut_style(s.id, x, y);
    return &masks_.emplace(s.id, std::move(cut)).first->second;
}

std::optional<SkateTexture> FaceHairBuilder::apply(const CasDb& db, std::uint64_t model, std::uint64_t material, const FaceHairLook& look, const Read& read,
                                                   std::vector<std::pair<std::string, SkateTexture>>& textures) {
    const auto head = db.models.find(model);
    const auto worn = db.materials.find(material);
    if (look.empty() || head == db.models.end() || worn == db.materials.end()) return std::nullopt;
    const auto channel = [&](std::string_view name) -> SkateTexture* {
        for (auto& [c, t] : textures) if (c == name) return &t;
        return nullptr;
    };
    auto* diffuse = channel("diffuse");
    if (!diffuse || !face_map(*diffuse)) return std::nullopt;
    std::lock_guard lock(mutex_);
    SkateTexture out;
    out.name = diffuse->name + "_hair";
    out.width = out.height = std::uint32_t(kSide);
    out.rgba.assign(kTexels * 4, 0);
    // i_decal is added in the program's linear space. The presets are multipliers of a grey hair map; PROVISIONAL share of it: kShine.
    // Thick hair is a little darker than its thin edges, so a pale beard keeps its strands.
    constexpr float kShine = 1.1f, kCover = 1.3f; // (the painted black hair is not quite opaque)
    const auto paint = [&](std::size_t i, float a, const std::array<float, 3>& colour) {
        a = std::min(1.f, a * kCover);
        for (std::size_t k = 0; k < 3; ++k) out.rgba[i * 4 + k] = std::uint8_t(std::lround(std::clamp(colour[k] * kShine * (1.25f - .5f * a), 0.f, 1.f) * 255.f));
        out.rgba[i * 4 + 3] = std::uint8_t(std::lround(a * 255.f));
    };
    bool any = false;
    if (const auto* s = find_face_hair_style(look.style))
        if (const auto* mask = style(db, *s, read)) {
            any = true;
            for (int y = kSide / 4; y < kSide; ++y) for (int x = 0; x < kSide; ++x) paint(at(x, y), (*mask)[at(x, y)], look.style_colour);
            // the beard's own bumps and shine under it: Skate 3's full beard's maps where there is hair
            if (const auto* model3 = male_head(db, FaceHairArt::skate3))
                if (const auto* beard = find_head(db, *model3, {{"FacialHairStyle", "full beard"}, {"EyebrowStyle", "style2"}, {"SkinTone", "light"}}))
                    for (const auto& [name, id] : beard->textures) {
                        auto* to = name == "normal" || name == "specular" ? channel(name) : nullptr;
                        if (!to) continue;
                        const auto from = read(id);
                        if (from.width != to->width || from.height != to->height || from.rgba.size() != to->rgba.size()) continue;
                        for (std::uint32_t y = 0; y < to->height; ++y)
                            for (std::uint32_t x = 0; x < to->width; ++x) {
                                const float a = std::min(1.f, 1.5f * (*mask)[at(int(x * std::uint32_t(kSide) / to->width), int(y * std::uint32_t(kSide) / to->height))]);
                                const auto i = (std::size_t(y) * to->width + x) * 4;
                                for (std::size_t k = 0; k < 4; ++k) to->rgba[i + k] = std::uint8_t(std::lround(float(to->rgba[i + k]) + (float(from.rgba[i + k]) - float(to->rgba[i + k])) * a));
                            }
                    }
        }
    // ==== face hair ==== (HOST, user 2026-12-10: "the eyebrow and beard thing are meant to be seperate from the hair in color") the game's
    // own beard in a colour of its own: the same head clean shaven under it (the maps agree texel for texel outside the hair), the style's
    // hair (art: Skate 3's black beard against the clean shaven head, every style of the eight) drawn again in the colour. The head keeps its
    // own bumps and shine: they are this beard's.
    if (look.beard && !find_face_hair_style(look.style)) {
        const auto& m = worn->second;
        const auto from = m.attribute("FacialHairStyle");
        const auto* mask = from.empty() || from == "clean shaven" ? nullptr : art(db, FaceHairArt::skate3, from, read);
        Want same{{"SkinTone", m.attribute("SkinTone")}, {"FacialHairStyle", "clean shaven"}, {"EyebrowStyle", m.attribute("EyebrowStyle")},
                  {"EyebrowColour", m.attribute("EyebrowColour")}};
        Want exact = same;
        exact.emplace_back("HairlineShadowStyle", m.attribute("HairlineShadowStyle"));
        exact.emplace_back("HairlineShadowColour", m.attribute("HairlineShadowColour"));
        const CasDbMaterial* clean = mask ? find_head(db, head->second, exact) : nullptr;
        const bool whole = clean != nullptr; // every other field the worn head's: its whole beard area is the worn head's without the beard
        if (mask && !clean) clean = find_head(db, head->second, same);
        const auto bare = clean ? read(diffuse_of(*clean)) : SkateTexture{};
        if (mask && face_map(bare)) {
            any = true;
            const auto near_hair = [&](int x, int y) { // (another hairline: only around the beard)
                for (int dy = -4; dy <= 4; ++dy)
                    for (int dx = -4; dx <= 4; ++dx) {
                        const int u = std::clamp(x + dx, 0, kSide - 1), v = std::clamp(y + dy, 0, kSide - 1);
                        if ((*mask)[at(u, v)] > 0.f) return true;
                    }
                return false;
            };
            for (int y = kY0; y < kY1; ++y)
                for (int x = kX0; x < kX1; ++x) {
                    const auto i = at(x, y);
                    paint(i, (*mask)[i], *look.beard);
                    if (whole || near_hair(x, y)) for (std::size_t k = 0; k < 3; ++k) diffuse->rgba[i * 4 + k] = bare.rgba[i * 4 + k];
                }
            diffuse->original.reset();
        }
    }
    if (look.brow) {
        const auto& m = worn->second;
        const auto tone = m.attribute("SkinTone");
        const auto* black = find_head(db, head->second, {{"SkinTone", "light"}, {"EyebrowStyle", m.attribute("EyebrowStyle")}, {"EyebrowColour", "black"}, {"HairlineShadowColour", "black"},
                                                         {"HairlineShadowStyle", m.attribute("HairlineShadowStyle")}, {"FacialHairStyle", m.attribute("FacialHairStyle")}});
        const auto haired = black ? read(diffuse_of(*black)) : SkateTexture{};
        if (face_map(haired)) {
            const auto bare = bare_head(db, head->second, m, tone, m.attribute("HairlineShadowColour"), m.attribute("EyebrowColour"), *diffuse, read);
            const auto pale = bare_head(db, head->second, m, "light", "black", "black", haired, read);
            if (bare && pale && face_map(*bare) && face_map(*pale)) {
                any = true;
                for (int y = kBrowY0; y < kBrowY1; ++y)
                    for (int x = kBrowX0; x < kBrowX1; ++x) {
                        const auto i = at(x, y);
                        const float c = coverage(&pale->rgba[i * 4], &haired.rgba[i * 4]);
                        if (std::min(1.f, c * kCover) * 255.f + .5f >= float(out.rgba[i * 4 + 3])) paint(i, c, *look.brow); // (not over a coloured beard)
                        for (std::size_t k = 0; k < 3; ++k) diffuse->rgba[i * 4 + k] = bare->rgba[i * 4 + k];
                    }
                diffuse->original.reset();
            }
        }
    }
    if (!any) return std::nullopt;
    return out;
}

} // namespace skate3::assets
