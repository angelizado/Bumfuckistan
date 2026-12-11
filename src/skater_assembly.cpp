#include "skate3/skater_assembly.hpp"
#include "skater_frames.hpp"
namespace skate3::research {
SkaterSelfCulling cull_all_skater_pairs(){SkaterSelfCulling out;for(auto& row:out)row.fill(true);return out;}
namespace {
// ==== bail physics ==== the cleared bits of 82BE82C0 / 82BE8728 (row = part, lower index first; the builders clear both (a, b)
// and (b, a)). Parts: 1 NECK1 (head), 2 NECK, 3 LEFTHAND, 4 LEFTFOREARM, 5 LEFTARM, 7 RIGHTHAND, 8 RIGHTFOREARM, 9 RIGHTARM,
// 11..14 SPINE3..SPINE, 16 LEFTFOOT, 17 LEFTLEG, 18 LEFTUPLEG, 20 RIGHTFOOT, 21 RIGHTLEG, 22 RIGHTUPLEG, 23 HIPS.
struct CullRow{unsigned part;std::initializer_list<unsigned> collides;};
SkaterSelfCulling clear_pairs(std::initializer_list<CullRow> rows){
    auto out=cull_all_skater_pairs();
    for(const auto& row:rows)for(unsigned other:row.collides){out.at(row.part).at(other)=false;out.at(other).at(row.part)=false;}
    return out;
}
}
SkaterSelfCulling skater_normal_culling(){return clear_pairs({{4,{14,18,23}},{8,{14,22,23}}});}
SkaterSelfCulling skater_ragdoll_culling(){
    return clear_pairs({{1,{3,4,5,7,8,9,11}},{2,{3,4,5,7,8,9}},{3,{7,8,9,11,12,13,14,18,21,22}},{4,{7,8,9,11,12,13,14,18,22}},
        {5,{7,8,9,11,12,13,14,21,22}},{7,{11,12,13,14,17,18,22}},{8,{11,12,13,14,18,22}},{9,{11,12,13,14,17,18}},
        {16,{20,21,22}},{17,{20,21,22}},{18,{20,21}}});
}
bool native_collision_groups_allow(unsigned a,unsigned b,bool online){
    constexpr std::array<std::uint32_t,21> rows{0x1876fd,0,0x120001,1,0x79d1,0x1079e1,0x1079f1,0x279f1,0x1676f0,0x7101,0x5101,0x1008f0,0x1d77f1,0x233f1,0xa57f1,0,0x1000,0x6184,0x1100,0x5001,0x1965};
    if(a>=rows.size()||b>=rows.size())throw std::out_of_range("Collision group outside native table");
    auto row=rows[a];
    if(online)switch(a){ // ==== online physics ==== InitCullingTable's online part (827679B4: Island flags != 3)
        case 4:row=0x79c1;break;   // no 4-4: riding board against riding board
        case 5:row=0x107901;break; // no 5-5, 5-6, 5-7: skater against skater, a bailing skater, a loose board
        case 6:row=0x1079d1;break; // no 6-5
        case 7:row=0x279d1;break;  // no 7-5
        default:break;}
    return (row&(1u<<b))!=0;
}
SkaterAssembly::SkaterAssembly(SkaterProfile p,SkaterRigPose r,SkaterJointTopology t,const PoseWords& spawn,const SimulationWords& simulation,SkaterSelfCulling culling)
    :self_culling(culling),profile_(std::move(p)),rig_(std::move(r)),topology_(std::move(t)){
    definition=build_skater_body(profile_,reference_query_candidate());
    joints=build_skater_joints(profile_,rig_,topology_,reference_skater_spawn_candidate());reset(spawn,simulation);
}
void SkaterAssembly::reset(const PoseWords& spawn,const SimulationWords& simulation){
    const auto ops=reference_skater_spawn_candidate();state=spawn_skater(profile_,definition,rig_,spawn,simulation,ops);
    drives=build_skater_drives(rig_,topology_,state,spawn,simulation,skater_drive_settings(profile_,ops),ops);
    update_animation(mapped_bind_pose(),false,0x3f800000);
    // Init 82BD7FF0..804C: Reset seeds +16144, 82BEBAA8 weights, then two
    // record observations with skater part 0 as the board frame.
    weights=skater_com_weights(definition,reference_query_candidate());record={};com={};seed_com_publication(com,state);
    for(unsigned k=0;k<2;++k)update_physical_record(record,skater_part_transform(state.parts[0].local_mass_frame,state.parts[0].body,ops),state,weights,ops);
}
void SkaterAssembly::observe(const PoseWords& deck_frame,std::uint32_t dt,bool flag){
    const auto ops=reference_skater_spawn_candidate();
    update_physical_record(record,deck_frame,state,weights,ops);
    publish_centre_of_mass(com,record.centre_of_mass,dt,flag,ops);
}
VectorWords skater_velocity_clamp_candidate(const VectorWords& input,std::uint32_t maximum,const SkaterSpawnOps& ops){
    using namespace vmx;const Ops v{ops.vector.feature};const listing::Machine m{ops.vector};const auto squared=v.dot(input,input);
    const auto estimate=v.rsqrt(squared,2);const auto product=v.mul(squared,estimate);const auto magnitude=v.eq(squared,0)?0:product;
    if(f(magnitude)<f(0x37800000))return input; //82BD3DFC strict, unordered continues
    const auto bounded=m.fsel(m.fsubs(maximum,magnitude),magnitude,maximum);
    return v.scaled(v.scaled(input,bounded),v.reciprocal2(magnitude));
}
void SkaterAssembly::set_targets(const std::array<PoseWords,4>& poses){for(unsigned i=0;i<4;++i)set_skater_drive_target(drives,i,poses[i],reference_skater_spawn_candidate());update_extra_followers();}
void SkaterAssembly::update_extra_followers(){
    using namespace vmx;const auto ops=reference_skater_spawn_candidate();const Ops v{ops.vector.feature};
    for(unsigned i=0;i<2;++i){auto& part=state.parts[24+i];
        constexpr PoseWords identity{one,0,0,0,0,one,0,0,0,0,one,0,0,0,0,0};
        if(part.local_mass_frame!=identity)throw std::runtime_error("Extra capsule follower requires recovered local mass-frame transform");
        V current{part.body[4],part.body[5],part.body[6],0};const auto target=skater_frames::row(drives.targets[2+i].requested,3);
        const auto velocity=skater_velocity_clamp_candidate(v.scaled(v.vsub(target,current),0x42700000),0x42200000,ops);
        std::copy_n(velocity.begin(),3,part.body.begin()+8); //82BE1AA0/1AC0 preserve W
    }
}
void SkaterAssembly::update_animation(const std::array<PoseWords,24>& pose,bool partial,std::uint32_t weight){update_skater_drives(drives,pose,partial,weight,reference_skater_spawn_candidate());}
std::array<PoseWords,24> SkaterAssembly::mapped_bind_pose()const{
    const auto ops=reference_skater_spawn_candidate();const auto machine=listing::Machine{ops.vector};std::array<PoseWords,24> pose;
    for(unsigned i=0;i<24;++i)pose[i]=skater_frames::compose(machine,rig_.parts[i],physics_bone_frame(profile_.bones[i],ops));return pose;
}
bool SkaterAssembly::collision_enabled(unsigned part)const{if(part>=26)throw std::out_of_range("Skater collision part");
    if(part_enabled)return (*part_enabled)[part]&&(profile_.skeleton[208/4]>>24)!=0&&!collision_disabled[part]; // ==== offboard: the Biped policy ====
    return part>0&&part<24&&(profile_.skeleton[208/4]>>24)!=0&&!collision_disabled[part];}
std::array<PoseWords,24> SkaterAssembly::bind_world_pose(const PoseWords& carrier)const{
    const auto ops=reference_skater_spawn_candidate();const listing::Machine m{ops.vector};std::array<PoseWords,24> frames;
    for(unsigned i=0;i<24;++i)frames[i]=part_frame(physics_bone_frame(profile_.bones[i],ops),rig_.parts[i],ops);
    const auto world=skater_frames::compose(m,carrier,skater_frames::inverse(m,frames[0]));for(auto& frame:frames)frame=skater_frames::compose(m,world,frame);return frames;
}
std::array<PoseWords,24> SkaterAssembly::animation_world_pose(const std::array<PoseWords,24>& mapped,const PoseWords& carrier)const{
    const auto ops=reference_skater_spawn_candidate();const listing::Machine m{ops.vector};
    const auto world=skater_frames::compose(m,carrier,skater_frames::inverse(m,mapped[0]));
    std::array<PoseWords,24> out;for(unsigned i=0;i<24;++i)out[i]=skater_frames::compose(m,world,mapped[i]);return out;
}
ContactMaterialWords SkaterAssembly::material(unsigned part)const{if(part>=26)throw std::out_of_range("Skater material part");if(material_override[part])return *material_override[part];if(part==0||part>=24)return {};return {profile_.skeleton[196/4],profile_.skeleton[196/4],profile_.skeleton[172/4]};}
std::array<GpInstance,26> SkaterAssembly::volumes()const{
    using namespace vmx;std::array<GpInstance,26> out;const auto q=reference_query_candidate();
    for(unsigned i=0;i<26;++i){const auto& b=state.parts[i].body;const auto& d=definition.parts[i];auto& gp=out[i];
        const auto get=[&](unsigned n){return V{b[n],b[n+1],b[n+2],0};};auto center=get(4);center[3]=one;
        if(d.shape==SkaterShape::sphere)gp=sphere_gp_instance(center,d.radius,0,0);
        else if(d.shape==SkaterShape::capsule)capsule_gp_instance(center,get(24),d.half_length,d.radius,0,0,nullptr,gp,q);
        else if(d.shape==SkaterShape::box){std::copy(center.begin(),center.end(),gp.words.begin());for(unsigned axis=0;axis<3;++axis){const auto v=get(16+4*axis);std::copy(v.begin(),v.end(),gp.words.begin()+4+4*axis);std::copy(v.begin(),v.end(),gp.words.begin()+16+4*axis);gp.words[28+axis]=d.half_extents[axis];}gp.words[32]=d.radius;gp.words[35]=0x03030000;gp.words[36]=4;}
        else throw std::runtime_error("Unsupported physical skater shape");
    }return out;
}
}
