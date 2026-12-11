#include "skate3/deck_lab.hpp"
#include <bit>
#include <cmath>
#include <iostream>
using namespace skate3;using namespace skate3::research;
namespace {
unsigned checks{};float f(std::uint32_t w){return std::bit_cast<float>(w);}std::uint32_t u(float x){return std::bit_cast<std::uint32_t>(x);}
void require(bool b,const char* text){++checks;if(!b)throw std::runtime_error(text);}
PoseWords carrier(const BodyWords& b,float dt){PoseWords pose{};for(unsigned c=0;c<3;++c)std::copy_n(b.begin()+16+4*c,3,pose.begin()+4*c);for(unsigned k=0;k<3;++k)pose[12+k]=u(std::fma(f(b[8+k]),dt,f(b[4+k])));return pose;}
void target_bind(DeckLab& lab){auto& actor=*lab.skater();const auto root=carrier(lab.body(),lab.timestep());const auto pose=actor.bind_world_pose(root);auto com=pose[23];const auto weights=skater_com_weights(actor.definition,reference_query_candidate());
    // Explicit HOST static-pose diagnostic, not live native IK/COM producer.
    for(unsigned k=0;k<3;++k){float sum=0;for(unsigned i=0;i<24;++i)sum+=f(weights.fractional[i])*f(pose[i][12+k]);com[12+k]=u(sum);}actor.set_targets({pose[23],root,com,com});
}
}
int main(int argc,char**argv){try{
    require(!native_collision_groups_allow(4,5)&&!native_collision_groups_allow(5,4),"Normal board/rider groups filter own contacts");require(native_collision_groups_allow(5,0),"Normal skater admits world group");
    const auto ops=reference_skater_spawn_candidate();
    const VectorWords short_input{u(1e-8f),0,0,u(7)};require(skater_velocity_clamp_candidate(short_input,u(40),ops)==short_input,"Native short clamp preserves all four lanes");
    const auto capped=skater_velocity_clamp_candidate({u(30),u(40),0,0},u(40),ops);require(std::abs(f(capped[0])-24)<1e-5f&&std::abs(f(capped[1])-32)<1e-5f,"Native velocity cap independent 3-4-5 oracle");
    for(unsigned a=0;a<21;++a)for(unsigned b=0;b<21;++b)require(native_collision_groups_allow(a,b)==native_collision_groups_allow(b,a),"Native group matrix symmetric");
    for(unsigned a=0;a<21;++a)for(unsigned b=0;b<21;++b){ // ==== online physics ==== 827679B4: online only 4-4, 5-5, 5-6 / 6-5 and 5-7 / 7-5 stop colliding
        const bool dropped=(a==4&&b==4)||(a==5&&b==5)||(a==5&&(b==6||b==7))||(b==5&&(a==6||a==7));
        require(native_collision_groups_allow(a,b,true)==native_collision_groups_allow(b,a,true),"Online group matrix symmetric");
        require(native_collision_groups_allow(a,b,true)==(!dropped&&native_collision_groups_allow(a,b)),"Online group matrix differs only in its four pairs");
        if(dropped)require(native_collision_groups_allow(a,b),"The online-only pairs collide offline");}
    {   // 82BD9FB0 arithmetic: velocity = refined(1/dt) * (new - previous); 0x400 flag copies previous.
        SkaterComPublication pub;pub.centre_of_mass={u(1),u(2),u(3),0};
        publish_centre_of_mass(pub,{u(1.5f),u(2),u(2),0},u(1.f/60),false,ops);
        require(pub.previous[0]==u(1)&&std::abs(f(pub.velocity[0])-30)<1e-3f&&f(pub.velocity[1])==0&&std::abs(f(pub.velocity[2])+60)<1e-3f,"COM publication velocity is (new-old)/dt");
        publish_centre_of_mass(pub,{u(2),u(2),u(2),0},u(1.f/60),true,ops);require(pub.previous==pub.centre_of_mass,"0x400 flag replaces previous COM after the velocity");
    }
    if(argc!=5)throw std::runtime_error("Usage: skater_solve_tests BOARD PROFILE RIG PARENTS");
    auto p=read_deck_profile(argv[1]);auto s=SkaterProfile::read(argv[2]);auto r=SkaterRigPose::read(argv[3]);auto t=SkaterJointTopology::read(argv[4],s);
    CollisionAsset floor;floor.name="shared analytic floor";Triangle tri;tri.points={Vec3{-100,0,-100},Vec3{0,0,100},Vec3{100,0,-100}};tri.one_sided=true;tri.has_edges=true;tri.edges={0x20,0x20,0x20};floor.triangles={tri};CollisionWorld world(std::move(floor));
    DeckLab lab(p),replay(p),legacy(p);lab.reset({0,.2f,0},{0,0,2});replay.reset({0,.2f,0},{0,0,2});legacy.reset({0,.2f,0},{0,0,2});
    { // ==== online physics ==== 82763E00: 25 passes online, the profile's (50) offline
        DeckLab on(p);require(!on.online()&&on.solver_passes()==p.iterations,"A lab starts offline with the profile's passes");
        on.set_online(true);require(on.solver_passes()==25u,"Online solves with 25 passes");
        on.set_online(false);require(on.solver_passes()==p.iterations,"Back offline: the profile's passes");}
    const auto root=carrier(lab.body(),0);lab.attach_skater(SkaterAssembly(s,r,t,root,p.simulation,cull_all_skater_pairs()));replay.attach_skater(SkaterAssembly(s,r,t,root,p.simulation,cull_all_skater_pairs()));
    std::uint64_t contact_ticks=0,actor_contact_ticks=0;float half_height=0;
    for(unsigned tick=0;tick<300;++tick){target_bind(lab);target_bind(replay);lab.tick(world);replay.tick(world);legacy.tick(world);
        require(lab.body()==replay.body(),"Shared board replay deterministic");for(unsigned i=0;i<26;++i)require(lab.skater()->state.parts[i].body==replay.skater()->state.parts[i].body,"Shared skater replay deterministic");
        require(lab.body()==legacy.body(),"Native normal board/rider exclusion preserves board momentum word-exactly");
        const auto debug=lab.last_solve();require(debug.joints==28&&debug.drives==51&&debug.reactions==39,"One shared board/skater row batch and reaction array");
        for(const auto& target:lab.skater()->drives.targets)require(target.body[35]==1&&target.body[31]==0,"Targets stay static zero response");
        contact_ticks+=debug.contacts>0;bool actor_contact=false;for(const auto& contact:lab.last_contacts())if(contact.body_a>=8&&contact.body_a<34)actor_contact=true;actor_contact_ticks+=actor_contact;
        if(tick==149)half_height=f(lab.body()[5]);
    }
    require(contact_ticks>0,"Shared board contacts reach solver");require(actor_contact_ticks>0,"Actual skater/world contacts reach shared solver");require(std::abs(f(lab.body()[5])-half_height)<.02f,"Shared board height bounded (HOST smoke threshold)");
    {   // Step 7: record part 0 is the deck frame; COM is the 24-part weighted sum of record translations.
        const auto& a=*lab.skater();require(a.record.pose[0][12]==lab.body()[4]&&a.record.pose[0][14]==lab.body()[6],"Record part 0 is the deck body frame");
        float host[3]{};for(unsigned i=0;i<24;++i)for(unsigned k=0;k<3;++k)host[k]+=f(a.weights.fractional[i])*f(a.record.pose[i][12+k]);
        bool close=true;for(unsigned k=0;k<3;++k)close=close&&std::abs(host[k]-f(a.record.centre_of_mass[k]))<1e-4f&&a.com.centre_of_mass[k]==a.record.centre_of_mass[k];
        require(close,"Published COM equals the weighted record COM (independent host sum)");
        const float height=f(a.com.centre_of_mass[1])-f(lab.body()[5]);require(height>.3f&&height<1.3f,"Physical COM sits above the deck (HOST smoke bounds)");
        std::cout<<"physical COM height above deck "<<height<<" m, COM velocity y "<<f(a.com.velocity[1])<<'\n';
    }
    const auto gp=lab.skater()->volumes();for(unsigned i=0;i<26;++i)require(gp[i].type()>=GpType::sphere&&gp[i].type()<=GpType::box,"Live primitive pose exported");
    std::cout<<"PASS "<<checks<<" shared checks; contacts ticks="<<contact_ticks<<" actor world ticks="<<actor_contact_ticks<<" board y="<<f(lab.body()[5])<<" velocity="<<f(lab.body()[10])<<" legacy="<<f(legacy.body()[10])<<" extras y="<<f(lab.skater()->state.parts[24].body[5])<<','<<f(lab.skater()->state.parts[25].body[5])<<" [static-pose HOST carrier; not Xbox capture]\n";
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
