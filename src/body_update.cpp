#include "skate3/body_update.hpp"
#include "skate3/bit_cast.hpp"
#include <stdexcept>

namespace skate3::research {
namespace {
float f(std::uint32_t value){return skate3::bit_cast<float>(value);}
std::uint32_t u(float value){return skate3::bit_cast<std::uint32_t>(value);}
float divide(float a,float b){return a/b;}
struct Capped {VectorWords value;CapTrace trace;};
Capped cap(VectorWords value,std::uint32_t maximum,BodyUpdateOps ops){
    CapTrace trace;trace.uncapped_squared=ops.vector.dot3(value,value);
    trace.selected_squared=trace.uncapped_squared;
    trace.scale=u(1.f);
    const float maximum_squared=ops.scalar.multiply(f(maximum),f(maximum));
    // PPC BLE skips on GT clear, including unordered. The energy input is the
    // selected squared cap, not a fresh dot of the rounded scaled vector.
    if(f(trace.uncapped_squared)>maximum_squared){
        trace.capped=true;trace.selected_squared=u(maximum_squared);
        trace.ratio=u(ops.divide(maximum_squared,f(trace.uncapped_squared)));
        float estimate=f(ops.vector.reciprocal_sqrt_estimate(trace.ratio));
        for(unsigned i=0;i<2;++i){
            const float square=ops.vector.scalar.multiply(estimate,estimate);
            const float half=ops.vector.scalar.multiply(estimate,.5f);
            const float residual=ops.vector.negative_multiply_subtract(f(trace.ratio),square,1.f);
            estimate=ops.vector.scalar.fused_multiply_add(half,residual,estimate);
        }
        float scale=ops.vector.scalar.multiply(f(trace.ratio),estimate);
        // Native computes the estimate/refinements even for zero then VSEL
        // overrides the NaN product. Do not silently skip that instruction path.
        if(ops.vector.equal(f(trace.ratio),0.f))scale=0.f;
        trace.scale=u(scale);
        for(auto& word:value)word=u(ops.vector.scalar.multiply(f(word),scale));
    }
    return {value,trace};
}
}
BodyUpdateOps reference_body_candidate(){return {reference_rotation_candidate(),host_ieee_candidate(),divide};}
BodyUpdateTrace dynamic_update_candidate(BodyWords& body,ReactionWords& reactions,
    const SimulationWords& simulation,const InertiaWords& inertia,BodyUpdateOps ops){
    const auto& v=ops.vector;
    if(!v.scalar.add || !v.scalar.multiply || !v.scalar.fused_multiply_add ||
       !v.negative_multiply_subtract || !v.dot3 || !v.dot4 || !v.reciprocal_sqrt_estimate || !v.equal ||
       !ops.scalar.add || !ops.scalar.multiply || !ops.scalar.fused_multiply_add || !ops.divide)
        throw std::invalid_argument("Incomplete body update numerical backend");
    BodyUpdateTrace trace;
    trace.prefix=displacement_prefix(body,reactions,simulation,v.scalar);
    trace.rotation=rotation_inertia(body,inertia,trace.prefix.orientation_displacement,v);
    const float frequency=f(simulation[0xA4/4]);
    const auto rate=[&](std::uint32_t drag){
        const float difference=v.scalar.add(frequency,f(drag^0x80000000));
        return difference>0.f?difference:0.f;
    };
    VectorWords angular=trace.prefix.angular_displacement,linear=trace.prefix.linear_displacement;
    const float angular_rate=rate(inertia[0x24/4]),linear_rate=rate(inertia[0x20/4]);
    for(unsigned lane=0;lane<4;++lane){
        angular[lane]=u(v.scalar.multiply(f(angular[lane]),angular_rate));
        linear[lane]=u(v.scalar.multiply(f(linear[lane]),linear_rate));
    }
    const auto angular_cap=cap(angular,inertia[0x1C/4],ops);
    const auto linear_cap=cap(linear,inertia[0x18/4],ops);
    trace.angular=angular_cap.trace;trace.linear=linear_cap.trace;
    sleep_tail(body,inertia,simulation,trace.angular.selected_squared,trace.linear.selected_squared,ops.scalar);
    for(unsigned lane=0;lane<3;++lane){
        body[8+lane]=linear_cap.value[lane];body[12+lane]=angular_cap.value[lane];
        body[36+lane]=simulation[36+lane];body[40+lane]=0;
    }
    reactions.fill(0);
    return trace;
}
ProbeOutput replay_body(const Snapshot& capture,BodyUpdateOps ops){
    if(capture.kernel!=Kernel::body_update)throw std::invalid_argument("Snapshot is not a body-update probe");
    ProbeOutput out;out.body=capture.body;auto reactions=capture.reactions;
    dynamic_update_candidate(out.body,reactions,capture.simulation,capture.inertia,ops);
    out.reactions=reactions;
    return out;
}
}
