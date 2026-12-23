#include "skate3/rotation_probe.hpp"
#include "skate3/bit_cast.hpp"
#include <stdexcept>

namespace skate3::research {
namespace {
using V=VectorWords;
float f(std::uint32_t value){return skate3::bit_cast<float>(value);}
std::uint32_t u(float value){return skate3::bit_cast<std::uint32_t>(value);}
V splat(std::uint32_t word){return {word,word,word,word};}
V perm(const V& v,unsigned immediate){
    V out{};for(unsigned i=0;i<4;++i)out[i]=v[(immediate>>(6-2*i))&3];return out;
}
V merge(V dst,const V& source,unsigned mask,unsigned rotation){
    for(unsigned i=0;i<4;++i)if(mask&(8u>>i))dst[i]=source[(i+rotation)&3];return dst;
}
V load(const BodyWords& body,std::size_t at){return {body[at],body[at+1],body[at+2],body[at+3]};}
void store_xyz(BodyWords& body,std::size_t at,const V& v){for(unsigned i=0;i<3;++i)body[at+i]=v[i];}
struct Ops {
    RotationOps ops;
    V add(const V& a,const V& b)const{V out{};for(unsigned i=0;i<4;++i)out[i]=u(ops.scalar.add(f(a[i]),f(b[i])));return out;}
    V sub(const V& a,V b)const{for(auto& word:b)word^=0x80000000;return add(a,b);}
    V mul(const V& a,const V& b)const{V out{};for(unsigned i=0;i<4;++i)out[i]=u(ops.scalar.multiply(f(a[i]),f(b[i])));return out;}
    V madd(const V& a,const V& b,const V& c)const{V out{};for(unsigned i=0;i<4;++i)out[i]=u(ops.scalar.fused_multiply_add(f(a[i]),f(b[i]),f(c[i])));return out;}
    V nmsub(const V& a,const V& b,const V& c)const{V out{};for(unsigned i=0;i<4;++i)out[i]=u(ops.negative_multiply_subtract(f(a[i]),f(b[i]),f(c[i])));return out;}
};
}
RotationTrace rotation_inertia(BodyWords& body,const InertiaWords& inertia,
                               const VectorWords& displacement,RotationOps backend){
    if(!backend.scalar.add || !backend.scalar.multiply || !backend.scalar.fused_multiply_add ||
       !backend.negative_multiply_subtract || !backend.dot3 || !backend.dot4 || !backend.reciprocal_sqrt_estimate || !backend.equal)
        throw std::invalid_argument("Incomplete rotation numerical backend");
    const Ops op{backend};const V half=splat(0x3F000000),one=splat(0x3F800000);
    const V q=load(body,0);
    const V cross=perm(op.nmsub(perm(displacement,0x63),q,op.mul(displacement,perm(q,0x63))),0x63);
    V increment=op.mul(op.madd(displacement,splat(q[3]),cross),half);
    const V real=op.mul(splat(backend.dot3(displacement,q)),splat(0xBF000000));
    increment=merge(increment,real,1,0);
    RotationTrace trace;
    trace.candidate=op.add(q,increment);
    trace.norm_squared=backend.dot4(trace.candidate,trace.candidate);
    trace.initial_estimate=backend.reciprocal_sqrt_estimate(trace.norm_squared);
    V estimate=splat(trace.initial_estimate);
    for(unsigned i=0;i<2;++i){
        const V square=op.mul(estimate,estimate);
        const V half_estimate=op.mul(estimate,half);
        const V residual=op.nmsub(splat(trace.norm_squared),square,one);
        estimate=op.madd(half_estimate,residual,estimate);
        trace.refined_estimates[i]=estimate[0];
    }
    trace.normalized=op.mul(trace.candidate,estimate);
    for(unsigned i=0;i<4;++i)body[i]=trace.normalized[i];
    // Native constant at 82139A00. Do not replace sqrt2-scaled products with
    // 2*q_i*q_j: those give different rounded binary32 words.
    const V scaled=op.mul(trace.normalized,splat(0x3FB504F3));
    const V products=op.mul(scaled,perm(scaled,0x60));
    const V w_products=op.mul(splat(scaled[3]),perm(scaled,0x84));
    const V diagonal0=op.nmsub(scaled,scaled,half);
    const V diagonal=op.add(diagonal0,perm(diagonal0,0x60));
    const V plus=op.add(products,w_products),minus=op.sub(products,w_products);
    // Word selections resolved from native VPERM byte masks at 822FB8A0/B0/C0
    // and the following VRLIMI instructions; original W metadata is retained.
    const V ri={diagonal[1],plus[0],minus[2],body[19]};
    const V up={minus[0],diagonal[2],plus[1],body[23]};
    const V at={plus[2],minus[1],diagonal[0],body[27]};
    store_xyz(body,16,ri);store_xyz(body,20,up);store_xyz(body,24,at);
    const V r=op.mul(ri,splat(inertia[0])),s=op.mul(up,splat(inertia[1])),t=op.mul(at,splat(inertia[2]));
    const V full=op.madd(t,splat(at[0]),op.madd(r,splat(ri[0]),op.mul(s,splat(up[0]))));
    const V split=op.madd(perm(at,0x97),perm(t,0x9B),
                  op.madd(perm(ri,0x97),perm(r,0x9B),op.mul(perm(up,0x97),perm(s,0x9B))));
    store_xyz(body,28,full);store_xyz(body,32,split);
    return trace;
}
}
