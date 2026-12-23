// Lookup-table algorithm adapted from ReXGlue include/rex/ppc/intrinsics.h,
// commit 7eb0faf7787f5e01333c228b8e3f03c32f7295ea. BSD-3-Clause.
// Copyright (c) 2026 Tom Clay; portions derived from Xenia,
// Copyright (c) 2022 Ben Vanik and Xenia project contributors.
// Full retained notice: third_party/REXGLUE-LICENSE.txt.
#include "skate3/rotation_probe.hpp"
#include "skate3/bit_cast.hpp"
#include <cmath>

namespace skate3::research {
std::uint32_t rex_reference_rsqrt(std::uint32_t bits) {
    static constexpr std::uint32_t table[32]={
        0x0568B4FD,0x04F3AF97,0x048DAAA5,0x0435A618,0x03E7A1E4,0x03A29DFE,
        0x03659A5C,0x032E96F8,0x02FC93CA,0x02D090CE,0x02A88DFE,0x02838B57,
        0x026188D4,0x02438673,0x02268431,0x020B820B,0x03D27FFA,0x03807C29,
        0x033878AA,0x02F97572,0x02C27279,0x02926FB7,0x02666D26,0x023F6AC0,
        0x021D6881,0x01FD6665,0x01E16468,0x01C76287,0x01AF60C1,0x01995F12,
        0x01855D79,0x01735BF4};
    const auto sign=bits>>31;
    const auto exponent=(bits>>23)&255;
    const auto mantissa=bits&0x7FFFFF;
    if(bits==0xFF800000) return 0x7FC00000;
    if(exponent==0) return sign?0xFF800000:0x7F800000;
    if(exponent==255) return mantissa==0?0:bits|0x00400000;
    if(sign) return 0x7FC00000;
    const auto unbiased=static_cast<std::int32_t>(exponent)-127;
    const auto index=((((static_cast<std::uint32_t>(unbiased)<<4)&16)|(mantissa>>19))^16);
    const auto interpolation=(mantissa>>9)&1023;
    auto result_exponent=(127-static_cast<std::int32_t>(exponent))>>1;
    const auto entry=table[index];
    auto raw=((entry<<10)&0x3FFFC00)-interpolation*(entry>>16);
    if(!(raw&(1u<<25))) {
        const auto leading=std::countl_zero(raw&0x1FFFFFF);
        result_exponent+=6-static_cast<std::int32_t>(leading);
        raw<<=static_cast<unsigned>(leading-6);
    }
    if((raw&5) && (raw&2)) raw+=4;
    // Unlike upstream's negative signed left shift, this uses defined unsigned
    // exponent construction. The reachable exponent range is 63..190 biased.
    auto result=(static_cast<std::uint32_t>(result_exponent+127)<<23)|((raw>>2)&0x7FFFFF);
    if(((result>>23)&255)==0 && (result&0x7FFFFF)) result=0;
    return result;
}

namespace {
float f(std::uint32_t word){return skate3::bit_cast<float>(word);}
std::uint32_t u(float value){return skate3::bit_cast<std::uint32_t>(value);}
std::uint32_t flush(std::uint32_t word){return (word&0x7F800000)==0?word&0x80000000:word;}
float vf(std::uint32_t word){return f(flush(word));}
float add(float a,float b){return f(flush(u(vf(u(a))+vf(u(b)))));}
float multiply(float a,float b){return f(flush(u(vf(u(a))*vf(u(b)))));}
float fused(float a,float b,float c){
    const float result=std::fmaf(vf(u(a)),vf(u(b)),vf(u(c)));
    return f(flush(u(result)));
}
float negative_multiply_subtract(float a,float b,float c){
    // Explicit architectural negate-after-fused-subtract candidate. ReXGlue's
    // fnmadd shortcut differs on exact cancellation; retain that distinction.
    return f(flush(u(-std::fmaf(vf(u(a)),vf(u(b)),-vf(u(c))))));
}
std::uint32_t dot(const VectorWords& a,const VectorWords& b,bool four){
    const float p0=multiply(f(a[0]),f(b[0]));
    const float p1=multiply(f(a[1]),f(b[1]));
    const float p2=multiply(f(a[2]),f(b[2]));
    const float p3=four?multiply(f(a[3]),f(b[3])):0.f;
    // Guest lanes are reversed relative to ReXGlue's SIMD storage. Preserve
    // DPPS pairwise grouping, not Rust's old left-to-right four-term sum.
    const float result=add(add(p0,p1),add(p2,p3));
    return std::isfinite(result)?u(result):0x7FC00000;
}
std::uint32_t dot3(const VectorWords& a,const VectorWords& b){return dot(a,b,false);}
std::uint32_t dot4(const VectorWords& a,const VectorWords& b){return dot(a,b,true);}
bool equal(float a,float b){return vf(u(a))==vf(u(b));}
}
RotationOps reference_rotation_candidate(){
    return {{add,multiply,fused},negative_multiply_subtract,dot3,dot4,rex_reference_rsqrt,equal};
}
}
