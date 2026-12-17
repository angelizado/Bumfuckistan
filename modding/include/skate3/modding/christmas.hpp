// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== christmas ==== The Christmas decorations (docs/MODDING.md "Christmas", research/modding/CHRISTMAS.md): Christmas trees and
// strings of hanging lights placed in the world. This header is the placements file (read and written by the Decoration Editor, packed
// into Christmas.sce as mod/placements.txt) and the shape of a hanging wire. Header-only: the Christmas mod (modding/src) and the game's
// decoration drawing (tools/deck_viewer/christmas_pack.hpp) both use it.
//
// The placements file is plain text, one thing per line ('#' starts a comment):
//
//   format 1
//   world University                      the district (map) the lines below are in, as the Lamp Editor names it
//   tree X Y Z [YAW [SCALE]]              a tree standing at (X, Y, Z) (world metres, y up), turned YAW degrees, SCALE x its model size
//   lights [COLOURS]                      starts a string of lights (COLOURS: multi, warm, cool, red, green, blue, gold; default multi)
//   pin X Y Z [SLACK]                     a pin of the string; from its second pin on, a wire hangs from the pin before to this one,
//                                         SLACK x as long as the straight line between them (1.02 = 2 % longer: a natural dip)
//
// A wire is a catenary through its two pins with its length, worked out once when it is read: it never moves (no physics).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::modding::christmas {

using Point = std::array<float, 3>;

enum class Colours { multi, warm, cool, red, green, blue, gold };
inline constexpr std::array<std::string_view, 7> kColourNames{"multi", "warm", "cool", "red", "green", "blue", "gold"};
inline constexpr std::array<std::string_view, 7> kColourTitles{"Multicolour", "Warm White", "Cool White", "Red", "Green", "Blue", "Gold"};

inline constexpr float kDefaultSlack = 1.02f; // the wire 2 % longer than the straight line: about 9 % of the span's sag when level
inline constexpr float kMinSlack = 1.0005f, kMaxSlack = 1.5f;

struct Tree {
    Point at{};
    float yaw = 0.f;   // degrees about +Y
    float scale = 1.f; // x the model's own size
};

struct Pin {
    Point at{};
    float slack = kDefaultSlack; // the wire from the pin before (unused on a string's first pin)
};

struct LightString {
    Colours colours = Colours::multi;
    std::vector<Pin> pins;
};

struct World {
    std::vector<Tree> trees;
    std::vector<LightString> strings;
    bool empty() const { return trees.empty() && strings.empty(); }
};

struct Placements {
    std::map<std::string, World> worlds; // by district name
    const World* find(const std::string& world) const {
        const auto it = worlds.find(world);
        return it == worlds.end() ? nullptr : &it->second;
    }
};

inline std::optional<Colours> colours_named(std::string_view name) {
    for (std::size_t i = 0; i < kColourNames.size(); ++i)
        if (kColourNames[i] == name) return static_cast<Colours>(i);
    return std::nullopt;
}

// Reads a placements file. Lines it cannot read are skipped and listed in `problems` ("line N: why"); nullopt only for a file that is not
// a placements file at all (a `format` other than 1).
inline std::optional<Placements> parse(std::string_view text, std::vector<std::string>* problems = nullptr) {
    Placements out;
    World* world = nullptr;
    LightString* string = nullptr;
    std::size_t line_number = 0;
    const auto problem = [&](const std::string& why) {
        if (problems) problems->push_back("line " + std::to_string(line_number) + ": " + why);
    };
    std::size_t at = 0;
    while (at <= text.size()) {
        const auto end = std::min(text.find('\n', at), text.size());
        std::string line(text.substr(at, end - at));
        at = end + 1;
        ++line_number;
        if (const auto hash = line.find('#'); hash != std::string::npos) line.erase(hash);
        std::istringstream in(line);
        std::string word;
        if (!(in >> word)) { if (end == text.size()) break; continue; }
        const auto numbers = [&](std::size_t need, std::size_t most) {
            std::vector<float> v;
            for (std::string token; v.size() < most && in >> token;) {
                char* stop = nullptr;
                const float f = std::strtof(token.c_str(), &stop);
                if (!stop || *stop || !std::isfinite(f)) return std::vector<float>{};
                v.push_back(f);
            }
            return v.size() >= need ? v : std::vector<float>{};
        };
        if (word == "format") {
            int version = 0;
            if (!(in >> version) || version != 1) return std::nullopt;
        } else if (word == "world") {
            std::string name;
            std::getline(in >> std::ws, name);
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t' || name.back() == '\r')) name.pop_back();
            if (name.empty()) { problem("a world needs a name"); world = nullptr; continue; }
            world = &out.worlds[name];
            string = nullptr;
        } else if (!world) {
            problem("'" + word + "' before any 'world' line");
        } else if (word == "tree") {
            const auto v = numbers(3, 5);
            if (v.empty()) { problem("a tree needs X Y Z [YAW [SCALE]]"); continue; }
            Tree t{{v[0], v[1], v[2]}};
            if (v.size() > 3) t.yaw = v[3];
            if (v.size() > 4) t.scale = std::clamp(v[4], .05f, 20.f);
            world->trees.push_back(t);
        } else if (word == "lights") {
            std::string name = "multi";
            in >> name;
            const auto c = colours_named(name);
            if (!c) problem("unknown colours '" + name + "' (multi used)");
            world->strings.push_back({c.value_or(Colours::multi), {}});
            string = &world->strings.back();
        } else if (word == "pin") {
            const auto v = numbers(3, 4);
            if (v.empty()) { problem("a pin needs X Y Z [SLACK]"); continue; }
            if (!string) { world->strings.push_back({}); string = &world->strings.back(); }
            Pin p{{v[0], v[1], v[2]}};
            if (v.size() > 3) p.slack = std::clamp(v[3], kMinSlack, kMaxSlack);
            string->pins.push_back(p);
        } else {
            problem("unknown line '" + word + "'");
        }
        if (end == text.size()) break;
    }
    return out;
}

inline std::string number(float v) {
    char text[32];
    std::snprintf(text, sizeof text, "%.3f", static_cast<double>(v));
    std::string s(text);
    while (s.size() > 1 && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    if (s == "-0") s = "0";
    return s;
}

inline std::string write(const Placements& placements) {
    std::string out = "# Skate 3 Community Edition - Christmas decorations (written by the Decoration Editor)\n"
                      "# tree X Y Z YAW SCALE / lights COLOURS / pin X Y Z SLACK (docs/MODDING.md \"Christmas\")\n"
                      "format 1\n";
    const auto point = [](const Point& p) { return number(p[0]) + ' ' + number(p[1]) + ' ' + number(p[2]); };
    for (const auto& [name, world] : placements.worlds) {
        if (world.empty()) continue;
        out += "\nworld " + name + '\n';
        for (const auto& t : world.trees) out += "tree " + point(t.at) + ' ' + number(t.yaw) + ' ' + number(t.scale) + '\n';
        for (const auto& s : world.strings) {
            if (s.pins.empty()) continue;
            out += "lights " + std::string(kColourNames[static_cast<std::size_t>(s.colours)]) + '\n';
            for (std::size_t i = 0; i < s.pins.size(); ++i)
                out += "pin " + point(s.pins[i].at) + (i ? ' ' + number(s.pins[i].slack) : std::string()) + '\n';
        }
    }
    return out;
}

// ---- the hanging wire ----
// The catenary y(s) = a cosh((s - s0) / a) + c in the vertical plane through the two pins (s the horizontal distance from `from`), of
// length `slack` x the straight line, sampled at `samples` + 1 points from `from` to `to`. A wire too short to hang, or hanging
// (nearly) straight down, is the straight line.
inline std::vector<Point> catenary(const Point& from, const Point& to, float slack, int samples) {
    samples = std::max(samples, 1);
    std::vector<Point> out;
    out.reserve(static_cast<std::size_t>(samples) + 1);
    const double dx = double(to[0]) - from[0], dy = double(to[1]) - from[1], dz = double(to[2]) - from[2];
    const double h = std::sqrt(dx * dx + dz * dz), chord = std::sqrt(h * h + dy * dy);
    const double length = chord * std::clamp(double(slack), 1.0, double(kMaxSlack));
    const auto straight = [&] {
        for (int i = 0; i <= samples; ++i) {
            const double t = double(i) / samples;
            out.push_back({float(from[0] + dx * t), float(from[1] + dy * t), float(from[2] + dz * t)});
        }
        return out;
    };
    if (h < 1e-3 || length <= chord * (1.0 + 1e-6)) return straight();
    // sinh(xi) / xi = sqrt(L^2 - v^2) / h, xi = h / (2a): Newton from a start above the root (sinh x / x is convex and rising)
    const double r = std::sqrt(length * length - dy * dy) / h;
    double xi = r < 3.0 ? std::sqrt(6.0 * (r - 1.0)) : std::log(2.0 * r) + std::log(std::log(2.0 * r) + 1.0);
    xi = std::max(xi, 1e-4);
    for (int k = 0; k < 60; ++k) {
        const double f = std::sinh(xi) / xi - r;
        const double df = (std::cosh(xi) * xi - std::sinh(xi)) / (xi * xi);
        if (!(df > 0.0)) break;
        const double next = std::max(xi - f / df, xi * .5);
        if (std::abs(next - xi) < 1e-12) { xi = next; break; }
        xi = next;
    }
    const double a = h / (2.0 * xi);
    if (!std::isfinite(a) || a <= 0.0) return straight();
    const double s0 = h / 2.0 - a * std::atanh(std::clamp(dy / length, -0.999999, 0.999999));
    const double c = from[1] - a * std::cosh(s0 / a);
    for (int i = 0; i <= samples; ++i) {
        const double t = double(i) / samples, s = h * t;
        double y = a * std::cosh((s - s0) / a) + c;
        if (i == 0) y = from[1];
        if (i == samples) y = to[1];
        out.push_back({float(from[0] + dx * t), float(y), float(from[2] + dz * t)});
    }
    return out;
}

// Points every `spacing` metres along a polyline (by arc length), starting `spacing / 2` in: where the bulbs hang.
inline std::vector<Point> along(const std::vector<Point>& line, float spacing) {
    std::vector<Point> out;
    if (line.size() < 2 || !(spacing > 0.f)) return out;
    float next = spacing * .5f, walked = 0.f;
    for (std::size_t i = 1; i < line.size(); ++i) {
        const auto& a = line[i - 1];
        const auto& b = line[i];
        const float seg = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
        while (seg > 0.f && next <= walked + seg) {
            const float t = (next - walked) / seg;
            out.push_back({a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t});
            next += spacing;
        }
        walked += seg;
    }
    return out;
}

// The bulb colours of a string, cycled bulb by bulb (linear RGB, 0..1).
inline std::vector<std::array<float, 3>> palette(Colours colours) {
    switch (colours) {
    case Colours::warm: return {{1.f, .72f, .38f}};
    case Colours::cool: return {{.78f, .88f, 1.f}};
    case Colours::red: return {{1.f, .06f, .04f}};
    case Colours::green: return {{.08f, 1.f, .12f}};
    case Colours::blue: return {{.08f, .22f, 1.f}};
    case Colours::gold: return {{1.f, .62f, .1f}};
    case Colours::multi: break;
    }
    return {{1.f, .06f, .04f}, {.08f, 1.f, .12f}, {.08f, .22f, 1.f}, {1.f, .62f, .1f}, {.85f, .1f, 1.f}};
}

} // namespace skate3::modding::christmas
