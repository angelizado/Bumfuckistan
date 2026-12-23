#include "skate3/gesture.hpp"
#include "skate3/triangle_feature.hpp"
#include <bit>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <stdexcept>

namespace skate3::research {
namespace {
float host_add(float a, float b) { return a + b; }
float host_mul(float a, float b) { return a * b; }
float host_fma(float a, float b, float c) { return std::fmaf(a, b, c); }
float host_div(float a, float b) { return a / b; }
// fsel d = (a >= 0) ? b : c ; NaN selects c.
float fsel(float a, float b, float c) { return a >= 0.f ? b : c; }
constexpr float clamp_mean = 0.15f;        // .rdata 820994B4
constexpr float full_strength = 1.f;       // .rdata 8231A844
constexpr float hard_low = 1.5f, hard_high = 3.f;      // 822249B4 / 82063B08 (difficulty 2)
constexpr float other_low = 1.75f, other_high = 4.4f;  // 821E63E8 / 821E63EC
}

GestureOps reference_gesture_candidate() {
    return {reference_feature_candidate().vector, host_ieee_candidate(), host_div};
}
GestureOps rust_policy_gesture_candidate() { return {{host_add, host_mul, host_fma}, {host_add, host_mul, host_fma}, host_div}; }

std::vector<GesturePattern> parse_gesture_patterns(std::string_view text) {
    std::vector<GesturePattern> patterns;
    std::optional<float> tolerance;
    std::istringstream in{std::string(text)};
    std::string line;
    unsigned number = 0;
    while (std::getline(in, line)) {
        ++number;
        if (const auto c = line.find("//"); c != std::string::npos) line.resize(c);
        std::istringstream words(line);
        std::vector<std::string> w;
        for (std::string x; words >> x;) w.push_back(x);
        if (w.empty()) continue;
        const auto fail = [&] { return std::invalid_argument("Invalid PAT directive at line " + std::to_string(number)); };
        const auto value = [&](std::size_t i) {
            if (i >= w.size()) throw fail();
            char* end = nullptr;
            const float v = static_cast<float>(std::strtod(w[i].c_str(), &end));
            if (*end || !std::isfinite(v)) throw fail();
            return v;
        };
        if (w[0] == "global_tolerance_dist" && w.size() == 2) { const float v = value(1); tolerance = v * v; }
        else if ((w[0] == "global_tolerance_time" || w[0] == "global_tolerance_speed" || w[0] == "global_anticipation_delay" ||
                  w[0] == "tolerance_time") && w.size() == 2) value(1);
        else if (w[0] == "pattern" && w.size() == 2) {
            if (!tolerance) throw std::invalid_argument("PAT lacks global_tolerance_dist");
            patterns.push_back({w[1], {}, *tolerance});
        } else if (w[0] == "tolerance_dist" && w.size() == 2 && !patterns.empty()) { const float v = value(1); patterns.back().tolerance_squared = v * v; }
        else if (w[0] == "coord" && w.size() == 3 && !patterns.empty()) patterns.back().points.push_back({value(1), value(2)});
        else throw fail();
    }
    for (const auto& p : patterns)
        if (p.points.size() < 2 || p.points.size() > 15) throw std::invalid_argument("Pattern point count outside 2..15: " + p.name);
    return patterns;
}

GestureRecognizer::GestureRecognizer(std::vector<GesturePattern> patterns, GestureOps ops)
    : patterns_(std::move(patterns)), nodes_(patterns_.size()), ops_(ops) {
    if (!ops_.vector.add || !ops_.vector.multiply || !ops_.scalar.add || !ops_.scalar.multiply || !ops_.scalar.fused_multiply_add || !ops_.scalar_divide)
        throw std::invalid_argument("Incomplete gesture numerical backend");
    for (const auto& p : patterns_)
        if (p.points.size() < 2 || p.points.size() > 15 || !std::isfinite(p.tolerance_squared) || p.tolerance_squared < 0)
            throw std::invalid_argument("Invalid native gesture pattern " + p.name);
}

// 82699738 pushes each authored point to the front: ring[0] = last authored.
std::array<float, 2> GestureRecognizer::ring_point(std::size_t pattern, unsigned index) const {
    const auto& p = patterns_[pattern].points;
    return p[p.size() - 1 - index];
}
// vsubfp point - sample, vmulfp, then vaddfp(splat x^2, splat y^2).
float GestureRecognizer::distance_squared(std::array<float, 2> point, std::array<float, 2> sample) const {
    const float x = ops_.vector.add(point[0], -sample[0]), y = ops_.vector.add(point[1], -sample[1]);
    return ops_.vector.add(ops_.vector.multiply(x, x), ops_.vector.multiply(y, y));
}

// 826974A8 for one node.
void GestureRecognizer::tick(std::size_t index, std::array<float, 2> s, std::uint8_t maximum_misses) {
    Node& n = nodes_[index];
    const auto& pattern = patterns_[index];
    const auto count = static_cast<unsigned>(pattern.points.size());
    const float tolerance = pattern.tolerance_squared;
    if (!n.active) {
        // 82697650..826976B4: first authored point cached at node+16; fcmpu/bgt,
        // so an unordered (NaN) distance activates.
        const float d = distance_squared(pattern.points[0], s);
        if (!(d > tolerance)) {
            n.distance = d;
            n.active = true; n.complete = false; n.misses = 0;
            n.cursor = (count - 2) & 15u;
            n.elapsed = 1;
        }
        return;
    }
    if (n.complete) return;
    const float d = distance_squared(ring_point(index, n.cursor), s);
    const float previous = distance_squared(ring_point(index, n.cursor + 1), s);
    if (!(d > tolerance)) { // fcmpu/ble 82697604 (unordered is taken): fadds, elapsed+1, advance or complete
        n.distance = ops_.scalar.add(n.distance, d);
        n.elapsed = (n.elapsed + 1) & 0x3FFu;
        if (n.cursor == 0) n.complete = true;
        else { n.cursor = (n.cursor - 1) & 15u; n.misses = 0; }
        return;
    }
    // 82697590..826975D0: holding the first point (count - cursor == 2 and the
    // previous point still in tolerance) does not age the node.
    if (!(count - n.cursor == 2 && !(previous > tolerance))) { // fcmpu/ble: unordered also holds
        n.elapsed = (n.elapsed + 1) & 0x3FFu;
        n.misses = (n.misses + 1) & 0x3Fu;
    }
    if (n.misses > maximum_misses) { // 826975D4..826975FC: reset, cursor kept
        n.distance = 0.f; n.active = n.complete = false; n.elapsed = n.misses = 0;
    }
}

std::optional<std::size_t> GestureRecognizer::held(std::array<float, 2> s) {
    if (held_) {
        const auto& p = patterns_[*held_];
        const float excess = ops_.vector.add(distance_squared(ring_point(*held_, 0), s), -p.tolerance_squared);
        if (excess > 0.f) held_.reset();
    }
    return held_;
}

std::optional<GestureRecognition> GestureRecognizer::sample(std::array<float, 2> s, std::uint8_t maximum_misses, std::uint32_t difficulty) {
    ++history_; // 82699738 history push precedes 82697168
    if (refractory_) { // 82697198..826971D8
        for (auto& n : nodes_) { n.distance = 0.f; n.active = n.complete = false; n.elapsed = n.misses = 0; }
        refractory_ = false;
        return std::nullopt;
    }
    if (history_ <= 1) return std::nullopt; // 826971F8: needs a previous sample
    for (std::size_t i = 0; i < nodes_.size(); ++i) tick(i, s, maximum_misses);
    // 826972B8: best complete node by n^4 / (mean * elapsed), strict '>'.
    const float low = difficulty == 2 ? hard_low : other_low, high = difficulty == 2 ? hard_high : other_high;
    std::optional<std::size_t> best;
    float best_score = 0.f;
    for (std::size_t i = 0; i < nodes_.size(); ++i) {
        const Node& n = nodes_[i];
        if (!n.complete) continue;
        const float count = static_cast<float>(patterns_[i].points.size());
        const float raised = fsel(ops_.scalar.add(clamp_mean, -n.distance), clamp_mean, n.distance);
        const float mean_raw = ops_.scalar_divide(raised, count);
        const float mean = fsel(ops_.scalar.add(clamp_mean, -mean_raw), mean_raw, clamp_mean);
        const float n4 = ops_.scalar.multiply(ops_.scalar.multiply(ops_.scalar.multiply(count, count), count), count);
        const float score = ops_.scalar_divide(n4, ops_.scalar.multiply(mean, static_cast<float>(n.elapsed)));
        if (!best || score > best_score) { best = i; best_score = score; } // fcmpu/ble skips unless GT (unordered keeps old)
    }
    if (!best) return std::nullopt;
    const Node& n = nodes_[*best];
    GestureRecognition r;
    r.pattern = *best;
    r.elapsed = static_cast<float>(n.elapsed);
    r.distance = n.distance;
    const float ratio = ops_.scalar_divide(r.elapsed, static_cast<float>(patterns_[*best].points.size()));
    if (!(ratio > low)) r.strength = full_strength;
    else if (!(ratio < high)) r.strength = 0.f;
    else {
        const float slope = ops_.scalar_divide(full_strength, ops_.scalar.add(low, -high));
        r.strength = ops_.scalar.fused_multiply_add(slope, ratio, -ops_.scalar.multiply(slope, high));
    }
    refractory_ = true;
    held_ = *best;
    return r;
}

GestureInput::GestureInput(std::array<std::vector<std::vector<GesturePattern>>, 2> files, std::array<std::uint8_t, 2> misses,
                           float deadzone, GestureOps ops)
    : deadzone_(deadzone), ops_(ops) {
    for (unsigned s = 0; s < 2; ++s) {
        sticks_[s].maximum_misses = misses[s];
        for (auto& f : files[s]) sticks_[s].recognizers.emplace_back(std::move(f), ops);
    }
}

std::vector<GestureEvent> GestureInput::tick(std::array<std::array<float, 2>, 2> raw, std::uint32_t difficulty) {
    std::vector<GestureEvent> events;
    for (unsigned stick : {1u, 0u}) {
        // 826962F0..8269639C: fabs, vcmpgtfp deadzone > |v| -> 0.0 (NaN kept).
        std::array<float, 2> s{raw[stick][0], -raw[stick][1]};
        for (auto& v : s) if (deadzone_ > std::fabs(v)) v = 0.f;
        auto& st = sticks_[stick];
        for (auto& r : st.recognizers) r.held(s);
        for (auto& r : st.recognizers)
            if (auto hit = r.sample(s, st.maximum_misses, difficulty))
                events.push_back({stick, r.patterns()[hit->pattern].name, hit->strength});
    }
    return events;
}
}
