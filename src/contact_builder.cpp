#include "skate3/contact_builder.hpp"
#include "skate3/bit_cast.hpp"
#include <stdexcept>

namespace skate3::research {
namespace {
using V=VectorWords;
float f(std::uint32_t value){return skate3::bit_cast<float>(value);}
std::uint32_t u(float value){return skate3::bit_cast<std::uint32_t>(value);}
float flush(float value){const auto bits=u(value);return f((bits&0x7F800000)==0?bits&0x80000000:bits);}
void validate(ContactOps ops){
    if(!ops.vector.add || !ops.vector.multiply || !ops.vector.fused_multiply_add || !ops.negative_multiply_subtract || !ops.greater_equal)
        throw std::invalid_argument("Incomplete contact-builder numerical backend");
}
V xyz(const UncompiledContact& input,std::size_t row){const auto at=row*4;return {input.words[at],input.words[at+1],input.words[at+2],0};}
void row(ContactWords& words,std::size_t index,V value){for(unsigned i=0;i<4;++i)words[index*4+i]=value[i];}
struct Ops {
    ContactOps ops;
    float add(float a,float b)const{return ops.vector.add(a,b);}
    float sub(float a,float b)const{return add(a,f(u(b)^0x80000000));}
    float mul(float a,float b)const{return ops.vector.multiply(a,b);}
    float madd(float a,float b,float c)const{return ops.vector.fused_multiply_add(a,b,c);}
    float nmsub(float a,float b,float c)const{return ops.negative_multiply_subtract(a,b,c);}
    V difference(const V& a,const V& b)const{return {u(sub(f(a[0]),f(b[0]))),u(sub(f(a[1]),f(b[1]))),u(sub(f(a[2]),f(b[2]))),0};}
    V cross(const V& arm,const V& axis)const{
        V out{};for(unsigned i=0;i<3;++i){const auto j=(i+1)%3,k=(i+2)%3;
            out[i]=u(nmsub(f(arm[k]),f(axis[j]),madd(f(arm[j]),f(axis[k]),0.f)));}return out;
    }
    V response(const V& full,const V& split,std::uint32_t mass,const V& jacobian)const{
        const std::array<V,3> columns={V{full[0],full[1],full[2],mass},V{full[1],split[1],split[2],mass},V{full[2],split[2],split[0],mass}};
        V out{};for(unsigned component=0;component<4;++component){
            float value=0;for(unsigned c=0;c<3;++c)value=madd(f(columns[c][component]),f(jacobian[c]),value);
            out[component]=u(value);
        }return out;
    }
    TripleWords project(const std::array<V,3>& axes,const V& value)const{
        TripleWords out{};for(unsigned axis=0;axis<3;++axis){float sum=0;
            for(unsigned c=0;c<3;++c)sum=madd(f(axes[axis][c]),f(value[c]),sum);
            out[axis]=u(sum);
        }return out;
    }
};
bool reciprocal(const TripleWords& mass,TripleWords& inverse,void*){
    // Existing ReXGlue VREFP lowering uses vector 1/x, not an invented epsilon
    // clamp. This candidate follows that lowering with explicit software FTZ.
    // Infinity/NaN results are retained, never silently replaced by zero.
    for(unsigned i=0;i<3;++i)inverse[i]=u(flush(1.f/flush(f(mass[i]))));
    return true;
}
}
ContactBuildOps reference_contact_build_candidate(){return {reference_contact_candidate(),{nullptr,reciprocal}};}
ContactPreparation prepare_contact_candidate(const UncompiledContact& input,std::uint32_t timestep,ContactOps backend){
    validate(backend);const Ops op{backend};const auto& words=input.words;
    ContactPreparation p;
    const std::array<V,2> positions={xyz(input,0),xyz(input,1)};
    p.body_ids={words[3],words[7]};p.reaction_ids={words[27],words[31]};
    p.static_friction=words[15];p.dynamic_friction=words[19];p.contact_tag=words[23];
    p.combined_state_bit_8=(words[43]|words[47])&8;
    for(unsigned axis=0;axis<3;++axis)p.axes[axis]=xyz(input,2+axis);
    std::array<std::array<V,3>,2> jacobians{};
    for(unsigned body=0;body<2;++body){
        p.arms[body]=op.difference(positions[body],xyz(input,6+body));
        p.active[body]=(words[(10+body)*4+3]&4)==4;
        p.inverse_mass[body]=p.active[body]?words[(8+body)*4+3]:0;
        const V full=p.active[body]?xyz(input,8+body):V{};
        const V split=p.active[body]?xyz(input,10+body):V{};
        auto& response=body==0?p.angular_a:p.angular_b;
        for(unsigned axis=0;axis<3;++axis){
            jacobians[body][axis]=op.cross(p.arms[body],p.axes[axis]);
            response[axis]=op.response(full,split,p.inverse_mass[body],jacobians[body][axis]);
        }
        if(p.active[body]){
            const V force=xyz(input,12+body),torque=xyz(input,14+body);
            for(unsigned i=0;i<3;++i){const auto j=(i+1)%3,k=(i+2)%3;
                const float first=op.nmsub(f(p.arms[body][j]),f(torque[k]),f(force[i]));
                p.point_acceleration[body][i]=u(op.madd(f(p.arms[body][k]),f(torque[j]),first));
            }
        }
    }
    for(unsigned axis=0;axis<3;++axis){
        std::array<float,3> products{};
        for(unsigned i=0;i<3;++i){
            const float a=op.madd(f(jacobians[0][axis][i]),f(p.angular_a[axis][i]),0);
            products[i]=op.madd(f(jacobians[1][axis][i]),f(p.angular_b[axis][i]),a);
        }
        // Native reduction grouping at 82AE1568..1588, not dot3 + masses.
        const float x=op.add(products[0],f(p.inverse_mass[0]));
        const float y=op.add(products[1],f(p.inverse_mass[1]));
        p.effective_mass[axis]=u(op.add(op.add(products[2],x),y));
    }
    const V separation=op.difference(positions[1],positions[0]);
    const V relative_acceleration=op.difference(p.point_acceleration[1],p.point_acceleration[0]);
    const V relative_velocity=xyz(input,5);const float dt=f(timestep),dt2=op.mul(dt,dt);
    V restitution{},predicted{};
    for(unsigned i=0;i<3;++i){
        const float velocity=op.madd(dt,f(relative_velocity[i]),0);
        const float acceleration=op.madd(f(relative_acceleration[i]),dt2,0);
        predicted[i]=u(op.add(velocity,op.add(f(separation[i]),acceleration)));
        restitution[i]=u(op.nmsub(velocity,f(words[11]),0));
    }
    p.separation=op.project(p.axes,separation);p.restitution=op.project(p.axes,restitution);p.predicted=op.project(p.axes,predicted);
    return p;
}
ContactWords publish_contact_candidate(const ContactPreparation& p,const TripleWords& inverse,ContactOps backend){
    validate(backend);const Ops op{backend};ContactWords out{};
    for(unsigned body=0;body<2;++body){auto arm=p.arms[body];arm[3]=p.reaction_ids[body];row(out,body,arm);}
    const std::array<std::uint32_t,3> carry={p.combined_state_bit_8,p.static_friction,p.dynamic_friction};
    for(unsigned component=0;component<3;++component){V column{};
        for(unsigned axis=0;axis<3;++axis)column[axis]=u(op.madd(f(p.axes[axis][component]),f(inverse[axis]),0));
        column[3]=carry[component];row(out,2+component,column);
    }
    // Row 5 accumulated impulses remains fully cleared.
    const float separation=op.madd(f(p.separation[0]),f(inverse[0]),0);
    const float restitution=op.madd(f(p.restitution[0]),f(inverse[0]),0);
    TripleWords predicted{};for(unsigned axis=0;axis<3;++axis)predicted[axis]=u(op.madd(f(p.predicted[axis]),f(inverse[axis]),0));
    float adjustment=backend.greater_equal(restitution,0.f)?0.f:op.add(separation,restitution);
    if(backend.greater_equal(separation,0.f))adjustment=restitution;
    if(backend.greater_equal(0.f,f(predicted[0])))adjustment=0.f;
    row(out,6,{u(op.sub(f(predicted[0]),adjustment)),u(op.sub(f(predicted[1]),0)),u(op.sub(f(predicted[2]),0)),u(separation)});
    const std::array<std::uint32_t,3> ids={p.body_ids[0],p.body_ids[1],p.contact_tag};
    for(unsigned axis=0;axis<3;++axis){
        auto vector=p.axes[axis];vector[3]=ids[axis];row(out,7+3*axis,vector);
        auto a=p.angular_a[axis],b=p.angular_b[axis];if(axis==0){a[3]=p.inverse_mass[0];b[3]=p.inverse_mass[1];}
        row(out,8+3*axis,a);row(out,9+3*axis,b);
    }
    return out;
}
bool build_contact_candidate(const UncompiledContact& input,std::uint32_t timestep,
    ContactWords& output,ContactBuildOps ops,ContactBuildTrace* trace){
    const auto prepared=prepare_contact_candidate(input,timestep,ops.vector);TripleWords inverse{};
    if(!ops.mass_response.evaluate || !ops.mass_response.evaluate(prepared.effective_mass,inverse,ops.mass_response.context))return false;
    const auto compiled=publish_contact_candidate(prepared,inverse,ops.vector);
    output=compiled;if(trace)*trace={prepared,inverse};return true;
}
ContactBuildOutput replay_contact_build(const ContactBuildSnapshot& capture,ContactBuildOps ops){
    ContactBuildOutput out;ContactBuildTrace trace;
    if(!build_contact_candidate(capture.input,capture.timestep,out.compiled,ops,&trace))throw std::runtime_error("Contact reciprocal response unavailable");
    out.effective_mass=trace.prepared.effective_mass;out.inverse_response=trace.inverse_response;return out;
}
std::vector<WordDifference> compare(const ContactBuildOutput& expected,const ContactBuildOutput& actual){
    std::vector<WordDifference> differences;std::uint32_t word=0;
    const auto section=[&](const auto& a,const auto& b){for(std::size_t i=0;i<a.size();++i,++word)if(a[i]!=b[i])differences.push_back({word,a[i],b[i]});};
    section(expected.compiled,actual.compiled);section(expected.effective_mass,actual.effective_mass);section(expected.inverse_response,actual.inverse_response);return differences;
}
}
