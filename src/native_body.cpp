#include "skate3/physics_probe.hpp"
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace skate3::research {
namespace {
static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559);
float as_float(std::uint32_t bits) { float value; std::memcpy(&value,&bits,sizeof(value)); return value; }
std::uint32_t as_bits(float value) { std::uint32_t bits; std::memcpy(&bits,&value,sizeof(bits)); return bits; }
float add(float a,float b) { return a+b; }
float multiply(float a,float b) { return a*b; }
float fused(float a,float b,float c) { return std::fmaf(a,b,c); }
void validate(Binary32Ops ops) {
    if (!ops.add || !ops.multiply || !ops.fused_multiply_add)
        throw std::invalid_argument("Incomplete binary32 numerical backend");
}
}
Binary32Ops host_ieee_candidate() { return {add,multiply,fused}; }

PrefixResult displacement_prefix(BodyWords& body, const ReactionWords& reactions,
                                 const SimulationWords& simulation, Binary32Ops ops) {
    validate(ops);
    const float dt=as_float(simulation[0xA0/4]);
    PrefixResult result;
    // ReXGlue decoder resolves IDA's extended-register display errors. Preserve
    // TWO fused steps; do not collapse dt*dt or reorder the reaction addition.
    for (std::size_t lane=0; lane<4; ++lane) {
        const float v=ops.fused_multiply_add(as_float(body[36+lane]),dt,as_float(body[8+lane]));
        const float w=ops.fused_multiply_add(as_float(body[40+lane]),dt,as_float(body[12+lane]));
        result.linear_displacement[lane]=as_bits(ops.fused_multiply_add(v,dt,as_float(reactions[lane])));
        result.angular_displacement[lane]=as_bits(ops.fused_multiply_add(w,dt,as_float(reactions[8+lane])));
    }
    for (std::size_t lane=0; lane<3; ++lane) {
        const float base=ops.add(as_float(body[4+lane]),as_float(reactions[4+lane]));
        body[4+lane]=as_bits(ops.add(base,as_float(result.linear_displacement[lane])));
    }
    // vrlimi preserves the original position W word, which may be metadata.
    for (std::size_t lane=0; lane<4; ++lane)
        result.orientation_displacement[lane]=as_bits(ops.add(as_float(result.angular_displacement[lane]),as_float(reactions[12+lane])));
    return result;
}

void sleep_tail(BodyWords& body, const InertiaWords& inertia,
                const SimulationWords& simulation, std::uint32_t angular_squared,
                std::uint32_t linear_squared, Binary32Ops ops) {
    validate(ops);
    const float factor=ops.multiply(as_float(inertia[0x14/4]),as_float(body[0x7C/4]));
    const float energy=ops.fused_multiply_add(factor,as_float(angular_squared),as_float(linear_squared));
    // PPC bge means LT clear, including unordered; !(a<b), NOT a>=b.
    if (!(energy < as_float(simulation[0xAC/4]))) {
        body[0xAC/4]=0;
    } else {
        // bgt skips increment only for ordered greater-than. Addition wraps.
        if (!(energy > as_float(body[0x9C/4]))) ++body[0xAC/4];
        if (body[0xAC/4] > simulation[0xA8/4]) body[0xAC/4]=simulation[0xA8/4];
    }
    body[0x9C/4]=as_bits(energy);
}

ProbeOutput replay(const Snapshot& capture, Binary32Ops ops) {
    ProbeOutput out; out.body=capture.body;
    switch (capture.kernel) {
    case Kernel::displacement_prefix:
        out.prefix=displacement_prefix(out.body,capture.reactions,capture.simulation,ops); break;
    case Kernel::sleep_tail:
        sleep_tail(out.body,capture.inertia,capture.simulation,capture.angular_squared,capture.linear_squared,ops); break;
    default: throw std::invalid_argument("Unknown physics probe kernel");
    }
    return out;
}

std::vector<WordDifference> compare(const ProbeOutput& expected,const ProbeOutput& actual) {
    std::vector<WordDifference> differences;
    std::uint32_t word=0;
    const auto section=[&](const auto& left,const auto& right) {
        for (std::size_t i=0; i<left.size(); ++i,++word)
            if(left[i]!=right[i]) differences.push_back({word,left[i],right[i]});
    };
    section(expected.body,actual.body);
    section(expected.prefix.linear_displacement,actual.prefix.linear_displacement);
    section(expected.prefix.angular_displacement,actual.prefix.angular_displacement);
    section(expected.prefix.orientation_displacement,actual.prefix.orientation_displacement);
    section(expected.reactions,actual.reactions);
    return differences;
}
}
