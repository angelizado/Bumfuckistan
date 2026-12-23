#include "skate3/triangle_feature.hpp"
#include "skate3/bit_cast.hpp"
#include "skate3/rotation_probe.hpp"
#include "feature_vmx.hpp"
#include <cmath>
#include <stdexcept>

// Instruction-order translation notes live beside each block. Operand order
// follows the ReXGlue binutils-derived VMX128 decoder (conventional
// multiply/multiply/addend order), cross-checked against the same image bytes.
namespace skate3::research {
namespace {
using namespace vmx;
constexpr std::uint32_t classify_threshold = 0x3D4CCCCD;   // .rdata 8212BF7C
constexpr std::uint32_t disabled_cosine_high = 0x3F7851EC;  // .rdata 8208F68C
constexpr std::uint32_t cosine_low = 0x3A83126F;            // .rdata 82063A48
constexpr std::uint64_t object_flat_limit = 0x3EE4F8B588E368F1ull; // .rdata 822F90C0 (double)
constexpr std::uint32_t pi_squared = 0x411DE9E7;            // .rdata 822F88D0
constexpr std::uint32_t default_cosine = 0xBF800000;        // .rdata 8216DEE0

void validate(const FeatureOps& o) {
    if (!o.vector.add || !o.vector.multiply || !o.vector.fused_multiply_add || !o.negative_multiply_subtract ||
        !o.dot3 || !o.reciprocal_sqrt_estimate || !o.reciprocal_estimate || !o.greater || !o.greater_equal ||
        !o.equal || !o.scalar.add || !o.scalar.multiply || !o.scalar_divide)
        throw std::invalid_argument("Incomplete triangle-feature numerical backend");
}

// 82AD2BF0. Reverse rewrites B, otherwise A; the normal receives +/-direction.
void bend(const Ops& op, V& normal, std::span<ContactPairWords> pairs, const V& direction, bool reverse) {
    normal = reverse ? negate(direction) : direction;
    for (auto& pair : pairs) {
        if (reverse) pair.b = op.vmadd(direction, splat(op.dot(op.vsub(pair.b, pair.a), direction)), pair.a);
        else pair.a = op.vmadd(direction, splat(op.dot(op.vsub(pair.a, pair.b), direction)), pair.b);
    }
}

// 82AD2860 (two_sided=false) / 82AD2928 (two_sided=true).
bool edge_cos_test(const Ops& op, const V& edge, const V& face, const V& toward, std::uint32_t cosine,
                   bool convex, bool two_sided) {
    if (op.gt(zero, op.dot(toward, op.cross(edge, face)))) return true;
    if (!convex && !two_sided) return false;
    const V projected = op.vsub(toward, op.scaled(edge, op.dot(toward, edge)));
    const V direction = op.scaled(projected, op.rsqrt(op.dot(projected, projected), 2));
    return op.ge(op.dot(direction, convex ? face : negate(face)), cosine);
}

struct Feature { V edge; std::uint32_t cosine; bool convex; };

// 82AD2CB0. Scalar FPU work uses host compares with native unordered polarity.
bool one_sided_edge(const Ops& op, const GpTriangle& t, bool convex, std::uint32_t projection, std::uint32_t cosine,
                    const FixupSettings& s, V& normal, std::span<ContactPairWords> pairs, bool reverse,
                    const V& toward, FixupTrace& trace) {
    const float c = f(cosine);
    const auto epsilon_test = [&] {
        // fadds; fcmpu; bge: unordered results ACCEPT (not Rust's `>=`).
        return !(op.o.scalar.add(f(projection), f(s.convexity_epsilon)) < c);
    };
    if (convex) { trace.path = FixupPath::edge_one_sided_convex; return epsilon_test(); }
    if (s.is_object) {
        const float delta = op.o.scalar.add(c, -1.f); // fsubs f13,f2,1.0
        if (static_cast<double>(std::fabs(delta)) < skate3::bit_cast<double>(object_flat_limit)) {
            trace.path = FixupPath::edge_one_sided_object_flat; return epsilon_test();
        }
    }
    trace.path = FixupPath::edge_one_sided_bend_rejected;
    if (c > f(s.edge_cos_bend_normal_threshold)) return false; // bgt
    if (!(c > f(cosine_low))) return false;                       // ble: unordered REJECTS
    const auto squared_cosine = u(op.o.scalar.multiply(c, c));    // fmuls
    const auto x = op.sub(one, squared_cosine);                   // vsubfp 1 - c*c
    const auto threshold = op.eq(zero, x) ? zero : op.mul(x, op.rsqrt(x, 2));
    if (!op.gt(op.dot(t.normal, toward), threshold)) return false;
    bend(op, normal, pairs, t.normal, reverse);
    trace.path = FixupPath::edge_one_sided_bend; trace.bent = true; trace.bend_direction = t.normal;
    return true;
}

// 82AD2E00. `a` = first native adjacency (edges[2-first]), `b` = second.
bool one_sided_vertex(const Ops& op, const GpTriangle& t, bool disabled, const Feature& a, const Feature& b,
                      V& normal, std::span<ContactPairWords> pairs, bool reverse, FixupTrace& trace) {
    const V toward = reverse ? negate(normal) : normal;
    const auto projection = op.dot(toward, t.normal);
    if (op.gt(projection, zero) && disabled) {
        trace.path = FixupPath::vertex_one_sided_disabled_reject;
        if (a.convex == b.convex) return false;
        const Feature& kept = a.convex ? b : a;      // cosine of the non-convex edge
        const V& along = a.convex ? a.edge : b.edge; // direction of the convex edge
        if (!op.ge(disabled_cosine_high, kept.cosine)) return false;
        if (!op.gt(kept.cosine, cosine_low)) return false;
        const V bent_raw = op.cross(op.cross(along, toward), along);
        const V bent = op.scaled(bent_raw, op.rsqrt(op.dot(bent_raw, bent_raw), 1));
        bend(op, normal, pairs, bent, reverse);
        trace.path = FixupPath::vertex_one_sided_disabled_bend; trace.bent = true; trace.bend_direction = bent;
        return true;
    }
    if (disabled) { trace.path = FixupPath::vertex_one_sided_disabled_reject; return false; }
    trace.path = FixupPath::vertex_one_sided_cosines;
    return edge_cos_test(op, negate(a.edge), t.normal, toward, a.cosine, a.convex, false) &&
           edge_cos_test(op, negate(b.edge), t.normal, toward, b.cosine, b.convex, false);
}

int edge_index(TriangleRegion r) {
    switch (r) { case TriangleRegion::edge0: return 0; case TriangleRegion::edge1: return 1; case TriangleRegion::edge2: return 2; default: return -1; }
}
int vertex_index(TriangleRegion r) {
    switch (r) { case TriangleRegion::vertex0: return 0; case TriangleRegion::vertex1: return 1; case TriangleRegion::vertex2: return 2; default: return -1; }
}

float scalar_add(float a, float b) { return a + b; }
float scalar_multiply(float a, float b) { return a * b; }
float scalar_fused(float a, float b, float c) { return std::fmaf(a, b, c); }
float scalar_divide(float a, float b) { return a / b; }

std::uint32_t flush_word(std::uint32_t w) { return (w & 0x7F800000u) == 0 ? w & 0x80000000u : w; }
float vf(float x) { return f(flush_word(u(x))); }
bool ref_greater(float a, float b) { return vf(a) > vf(b); }
bool ref_greater_equal(float a, float b) { return vf(a) >= vf(b); }
bool ref_equal(float a, float b) { return vf(a) == vf(b); }
std::uint32_t ref_reciprocal(std::uint32_t x) { return flush_word(u(1.f / vf(f(x)))); } // existing VREFP lowering

float rust_nmsub(float a, float b, float c) { return std::fmaf(-a, b, c); }
std::uint32_t rust_dot3(const V& a, const V& b) { return u(f(a[0]) * f(b[0]) + f(a[1]) * f(b[1]) + f(a[2]) * f(b[2])); }
std::uint32_t rust_rsqrt(std::uint32_t x) { return u(1.f / std::sqrt(f(x))); }
std::uint32_t rust_reciprocal(std::uint32_t x) { return u(1.f / f(x)); }
bool host_greater(float a, float b) { return a > b; }
bool host_greater_equal(float a, float b) { return a >= b; }
bool host_equal(float a, float b) { return a == b; }
} // namespace

FeatureOps reference_feature_candidate() {
    const auto r = reference_rotation_candidate();
    return {r.scalar, r.negative_multiply_subtract, r.dot3, r.reciprocal_sqrt_estimate, ref_reciprocal,
            ref_greater, ref_greater_equal, ref_equal, host_ieee_candidate(), scalar_divide};
}
FeatureOps rust_policy_feature_candidate() {
    const Binary32Ops host{scalar_add, scalar_multiply, scalar_fused};
    return {host, rust_nmsub, rust_dot3, rust_rsqrt, rust_reciprocal,
            host_greater, host_greater_equal, host_equal, host, scalar_divide};
}

TriangleVolumeEdges decode_unit_edges(const Triangle& triangle, FeatureOps backend) {
    validate(backend);
    if (!triangle.has_edges) // 82AC7770 defaults; the mesh sidedness is not read
        return {0x1E1u | triangle_flags::normal_dirty, {default_cosine, default_cosine, default_cosine}};
    TriangleVolumeEdges out;
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned exponent = triangle.edges[i] & 31u;
        // slw (32-bit) then extsw, fcfid, frsp: 8<<28 is negative, 29..31 give 0.
        const auto shifted = static_cast<std::int32_t>(std::uint32_t{8} << exponent);
        const float divisor = static_cast<float>(static_cast<double>(shifted));
        const float quotient = backend.scalar_divide(f(pi_squared), divisor); // fdivs
        out.cosines[i] = u(backend.scalar.add(1.f, -quotient));               // fsubs
    }
    std::uint32_t flags = 0x103u | (triangle.one_sided ? triangle_flags::one_sided : 0u);
    for (unsigned i = 0; i < 3; ++i) {
        flags |= (std::uint32_t{triangle.edges[i]} & 0x20u) << i;
        flags |= (std::uint32_t{triangle.edges[i]} & 0x40u) << (i + 3);
    }
    out.flags = flags;
    return out;
}

GpTriangle build_gp_triangle(const std::array<V,3>& p, const TriangleVolumeEdges& volume, std::uint32_t fatness,
                             std::uint32_t normal_threshold, FeatureOps backend, GpBuildTrace* trace) {
    validate(backend);
    if (!(volume.flags & triangle_flags::normal_dirty))
        throw std::invalid_argument("Cached triangle normal path is not modelled; constructor always sets bit 2");
    const Ops op{backend};
    GpBuildTrace local;
    // 82AC75D8..82AC7648: (p1-p0) x (p2-p0), one refinement, select by threshold.
    const V raw = op.cross(op.vsub(p[1], p[0]), op.vsub(p[2], p[0]));
    const auto squared = op.dot(raw, raw);
    const bool normalize = op.gt(squared, normal_threshold);
    const V normal = normalize ? op.scaled(raw, op.rsqrt(squared, 1)) : raw;
    local.raw_normal = raw; local.normal_squared = squared; local.normalized = normalize;

    GpTriangle t;
    t.vertices = p; t.normal = normal; t.fatness = fatness;
    t.flags = volume.flags & ~triangle_flags::normal_dirty; // cleared before +92 is copied
    t.edge_cosines = volume.cosines;
    const std::array<V,3> edges = {op.vsub(p[2], p[0]), op.vsub(p[1], p[2]), op.vsub(p[0], p[1])};
    std::array<std::uint32_t,3> lengths{};
    for (unsigned i = 0; i < 3; ++i) {
        const auto inverse = op.rsqrt(op.dot(edges[i], edges[i]), 1);
        local.inverse_lengths[i] = inverse;
        t.edges[i] = op.scaled(edges[i], inverse);
        lengths[i] = op.mul(op.reciprocal2(inverse), one); // trailing vmulfp by 1.0
    }
    t.lengths = {lengths[0], lengths[1], lengths[2], lengths[0]};
    if (trace) *trace = local;
    return t;
}

GpTriangle build_world_gp_triangle(const Triangle& triangle, std::uint32_t normal_threshold,
                                   FeatureOps backend, GpBuildTrace* trace) {
    std::array<V,3> p{};
    for (unsigned i = 0; i < 3; ++i)
        p[i] = {u(triangle.points[i].x), u(triangle.points[i].y), u(triangle.points[i].z), one};
    return build_gp_triangle(p, decode_unit_edges(triangle, backend), zero, normal_threshold, backend, trace);
}

TriangleRegion classify_triangle_direction(const GpTriangle& t, const V& direction, FeatureOps backend) {
    validate(backend);
    const Ops op{backend};
    const auto a = op.dot(direction, t.edges[0]), b = op.dot(direction, t.edges[1]), c = op.dot(direction, t.edges[2]);
    const auto threshold = classify_threshold, negative = flip(classify_threshold);
    if (op.gt(a, threshold) && op.gt(negative, b)) return TriangleRegion::vertex2;
    if (op.gt(b, threshold) && op.gt(negative, c)) return TriangleRegion::vertex1;
    if (op.gt(c, threshold) && op.gt(negative, a)) return TriangleRegion::vertex0;
    if (op.gt(a, flip(c)) && op.ge(flip(b), a)) return TriangleRegion::edge2;
    if (op.gt(b, flip(a)) && op.ge(flip(c), b)) return TriangleRegion::edge1;
    if (op.gt(c, flip(b)) && op.ge(flip(a), c)) return TriangleRegion::edge0;
    return TriangleRegion::face;
}

FixupResult fix_up_triangle_candidate(const GpTriangle& t, V& normal, std::span<ContactPairWords> pairs, bool reverse,
                                      const FixupSettings& s, FeatureOps backend) {
    validate(backend);
    if (pairs.size() > 16) throw std::invalid_argument("Triangle fixup supports at most 16 contact pairs");
    const Ops op{backend};
    FixupResult result;
    auto& trace = result.trace;
    const V toward = reverse ? negate(normal) : normal;
    const auto projection = op.dot(toward, t.normal);
    trace.toward = toward; trace.projection = projection;
    TriangleRegion region = TriangleRegion::face;
    if (op.gt(s.face_tolerance, projection & 0x7FFFFFFFu)) {
        const V in_plane = op.vsub(toward, op.scaled(t.normal, projection));
        const V direction = op.scaled(in_plane, op.rsqrt(op.dot(in_plane, in_plane), 2));
        region = classify_triangle_direction(t, direction, backend);
        trace.classified = true; trace.classification_direction = direction;
    }
    trace.region = region;
    const auto flags = t.flags;
    const bool one_sided = flags & triangle_flags::one_sided;
    const int edge = edge_index(region), vertex = vertex_index(region);
    const auto finish = [&](std::uint32_t r3) { result.native_return = r3; result.accepted = r3 != 0; return result; };

    if (!(flags & triangle_flags::use_edge_cosines)) { // 82AD394C
        if (region == TriangleRegion::face) {
            trace.path = FixupPath::edgeless_face;
            return finish(one_sided ? (op.gt(projection, zero) ? 1u : 0u) : 1u);
        }
        if (one_sided) {
            if (op.gt(projection, s.edgeless_face_tolerance)) { trace.path = FixupPath::edgeless_projection_accept; return finish(1); }
            if (op.gt(zero, projection)) { trace.path = FixupPath::edgeless_backside_reject; return finish(0); }
        } else if (op.gt(projection & 0x7FFFFFFFu, s.edgeless_face_tolerance)) {
            trace.path = FixupPath::edgeless_projection_accept; return finish(1);
        }
        trace.path = FixupPath::edgeless_feature_flag;
        if (edge >= 0) return finish(flags & (triangle_flags::edge_convex_0 << edge));
        return finish((flags & (triangle_flags::vertex_disabled_0 << vertex)) ? 0u : 1u);
    }

    const auto& c = t.edge_cosines;
    const auto convex = [&](int i) { return (flags & (triangle_flags::edge_convex_0 << i)) != 0; };
    const auto adjacency = [&](int v, int which) { // first = (v+2)%3, second = v
        const int i = which == 0 ? (v + 2) % 3 : v;
        return Feature{t.edges[static_cast<unsigned>(2 - i)], c[static_cast<unsigned>(i)], convex(i)};
    };
    if (one_sided) {
        if (region == TriangleRegion::face) { trace.path = FixupPath::face_one_sided; return finish(op.gt(projection, zero) ? 1u : 0u); }
        if (edge >= 0)
            return finish(one_sided_edge(op, t, convex(edge), projection, c[static_cast<unsigned>(edge)], s,
                                         normal, pairs, reverse, toward, trace) ? 1u : 0u);
        const bool disabled = (flags & (triangle_flags::vertex_disabled_0 << vertex)) && !s.is_object;
        return finish(one_sided_vertex(op, t, disabled, adjacency(vertex, 0), adjacency(vertex, 1),
                                       normal, pairs, reverse, trace) ? 1u : 0u);
    }
    if (region == TriangleRegion::face) { trace.path = FixupPath::face_two_sided; return finish(1); }
    if (edge >= 0) {
        trace.path = FixupPath::edge_two_sided;
        return finish(op.ge(convex(edge) ? projection : flip(projection), c[static_cast<unsigned>(edge)]) ? 1u : 0u);
    }
    if (flags & (triangle_flags::vertex_disabled_0 << vertex)) { trace.path = FixupPath::vertex_two_sided_disabled_reject; return finish(0); }
    trace.path = FixupPath::vertex_two_sided_cosines;
    const auto a = adjacency(vertex, 0), b = adjacency(vertex, 1);
    return finish(edge_cos_test(op, negate(a.edge), t.normal, toward, a.cosine, a.convex, true) &&
                  edge_cos_test(op, negate(b.edge), t.normal, toward, b.cosine, b.convex, true) ? 1u : 0u);
}

std::uint32_t world_separation_limit_candidate(const V& velocity, const V& triangle_normal, std::uint32_t padding,
                                               std::uint32_t maximum, FeatureOps backend) {
    validate(backend);
    const Ops op{backend};
    const auto approach = f(op.dot(negate(triangle_normal), op.scaled(velocity, tu3_words::prediction_step)));
    const auto fsel = [](float test, float when_nonnegative, float otherwise) { return test >= 0.f ? when_nonnegative : otherwise; };
    const float positive = fsel(-approach, 0.f, approach);
    const float difference = backend.scalar.add(f(maximum), -positive); // fsubs
    return u(backend.scalar.add(fsel(difference, positive, f(maximum)), f(padding)));
}

std::vector<GpTriangle> build_world_gp_triangles(std::span<const Triangle> triangles, std::uint32_t normal_threshold,
                                                 FeatureOps backend, WorldFeatureSurvey* survey) {
    std::vector<GpTriangle> out;
    out.reserve(triangles.size());
    WorldFeatureSurvey s;
    for (const auto& triangle : triangles) {
        GpBuildTrace trace;
        out.push_back(build_world_gp_triangle(triangle, normal_threshold, backend, &trace));
        const auto& gp = out.back();
        ++s.triangles;
        if (triangle.one_sided) ++s.one_sided;
        if (triangle.has_edges) {
            ++s.with_edge_bytes;
            for (unsigned i = 0; i < 3; ++i) {
                const auto code = triangle.edges[i] & 31u;
                ++s.exponent_histogram[code];
                if (code >= 28) ++s.exponent_codes_28_to_31;
                if (gp.flags & (triangle_flags::edge_convex_0 << i)) ++s.convex_edges;
                if (gp.flags & (triangle_flags::vertex_disabled_0 << i)) ++s.disabled_vertices;
            }
        } else ++s.edgeless;
        if (!trace.normalized) ++s.unnormalized_normals;
        bool finite = true;
        const auto check = [&](std::uint32_t w) { if ((w & 0x7F800000u) == 0x7F800000u) finite = false; };
        for (unsigned i = 0; i < 3; ++i) { check(gp.normal[i]); check(gp.lengths[i]); check(gp.edge_cosines[i]);
            for (unsigned k = 0; k < 3; ++k) check(gp.edges[i][k]); }
        if (!finite) ++s.nonfinite_words;
    }
    if (survey) *survey = s;
    return out;
}
} // namespace skate3::research
