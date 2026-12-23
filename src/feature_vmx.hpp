#pragma once
// Internal VMX helper sequences shared by the triangle-feature and world-query
// candidates. Not a public header: every sequence keeps native instruction
// order and routes arithmetic through the injected FeatureOps backend.
#include "skate3/triangle_feature.hpp"
#include "skate3/bit_cast.hpp"

namespace skate3::research::vmx {
using V = VectorWords;
inline float f(std::uint32_t w) { return skate3::bit_cast<float>(w); }
inline std::uint32_t u(float x) { return skate3::bit_cast<std::uint32_t>(x); }
inline std::uint32_t flip(std::uint32_t w) { return w ^ 0x80000000u; }
inline V negate(const V& v) { return {flip(v[0]), flip(v[1]), flip(v[2]), flip(v[3])}; } // vxor with vslw(-1,-1)
inline V splat(std::uint32_t w) { return {w, w, w, w}; }
inline constexpr std::uint32_t one = 0x3F800000, half = 0x3F000000, zero = 0;

struct Ops {
    FeatureOps o;
    std::uint32_t add(std::uint32_t a, std::uint32_t b) const { return u(o.vector.add(f(a), f(b))); }
    std::uint32_t sub(std::uint32_t a, std::uint32_t b) const { return add(a, flip(b)); } // vsubfp
    std::uint32_t mul(std::uint32_t a, std::uint32_t b) const { return u(o.vector.multiply(f(a), f(b))); }
    std::uint32_t madd(std::uint32_t a, std::uint32_t b, std::uint32_t c) const { return u(o.vector.fused_multiply_add(f(a), f(b), f(c))); }
    std::uint32_t nmsub(std::uint32_t a, std::uint32_t b, std::uint32_t c) const { return u(o.negative_multiply_subtract(f(a), f(b), f(c))); }
    bool gt(std::uint32_t a, std::uint32_t b) const { return o.greater(f(a), f(b)); }
    bool ge(std::uint32_t a, std::uint32_t b) const { return o.greater_equal(f(a), f(b)); }
    bool eq(std::uint32_t a, std::uint32_t b) const { return o.equal(f(a), f(b)); }
    std::uint32_t dot(const V& a, const V& b) const { return o.dot3(a, b); }
    V vadd(const V& a, const V& b) const { return {add(a[0],b[0]), add(a[1],b[1]), add(a[2],b[2]), add(a[3],b[3])}; }
    V vsub(const V& a, const V& b) const { return {sub(a[0],b[0]), sub(a[1],b[1]), sub(a[2],b[2]), sub(a[3],b[3])}; }
    V vmul(const V& a, const V& b) const { return {mul(a[0],b[0]), mul(a[1],b[1]), mul(a[2],b[2]), mul(a[3],b[3])}; }
    V vmadd(const V& a, const V& b, const V& c) const {
        return {madd(a[0],b[0],c[0]), madd(a[1],b[1],c[1]), madd(a[2],b[2],c[2]), madd(a[3],b[3],c[3])};
    }
    static V yzx(const V& v) { return {v[1], v[2], v[0], v[3]}; } // vpermwi128 99
    // t = a*b.yzx; r = vnmsub(a.yzx, b, t); result = r.yzx  ==  a x b
    V cross(const V& a, const V& b) const {
        const V t = vmul(a, yzx(b)), ay = yzx(a);
        const V r = {nmsub(ay[0],b[0],t[0]), nmsub(ay[1],b[1],t[1]), nmsub(ay[2],b[2],t[2]), nmsub(ay[3],b[3],t[3])};
        return yzx(r);
    }
    // e' = vmadd(e*0.5, vnmsub(x, e*e, 1), e), repeated `steps` times.
    std::uint32_t rsqrt(std::uint32_t x, unsigned steps) const {
        std::uint32_t e = o.reciprocal_sqrt_estimate(x);
        for (unsigned i = 0; i < steps; ++i) {
            const auto squared = mul(e, e), halved = mul(e, half);
            e = madd(halved, nmsub(x, squared, one), e);
        }
        return e;
    }
    // r' = vmadd(r, vnmsub(r, x, 1), r), twice (82ADE680..82ADE6E4).
    std::uint32_t reciprocal2(std::uint32_t x) const {
        std::uint32_t r = o.reciprocal_estimate(x);
        for (unsigned i = 0; i < 2; ++i) r = madd(r, nmsub(r, x, one), r);
        return r;
    }
    V scaled(const V& v, std::uint32_t s) const { return vmul(v, splat(s)); }
    // vcmp*fp128. + mfocrf/rlwinm 25: CR6 "all lanes true".
    bool all_gt(const V& a, const V& b) const { return gt(a[0],b[0]) && gt(a[1],b[1]) && gt(a[2],b[2]) && gt(a[3],b[3]); }
    bool all_ge(const V& a, const V& b) const { return ge(a[0],b[0]) && ge(a[1],b[1]) && ge(a[2],b[2]) && ge(a[3],b[3]); }
    bool all_eq(const V& a, const V& b) const { return eq(a[0],b[0]) && eq(a[1],b[1]) && eq(a[2],b[2]) && eq(a[3],b[3]); }
};
} // namespace skate3::research::vmx
