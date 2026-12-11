#pragma once
#include "skate3/skater_drives.hpp"
#include "skate3/skater_record.hpp"
#include "skate3/world_contacts.hpp"

namespace skate3::research {
using SkaterSelfCulling=std::array<std::array<bool,26>,26>;
// Explicit constructor input: owner+8227 is not recovered for live TU3 Easy.
SkaterSelfCulling cull_all_skater_pairs();
// ==== bail physics ==== (research/BAILS.md section 8) The two code-built SkeletonCullingTable bit tables of the SkeletonBody
// (rw::BitTable 26 x 26, a set bit culls: RunIntersectionTests 8277A508's same-assembly test 8277A62C..8277A674), as TU3 builds
// them when SkeletonBody+8227 is 0 (single player: Actor::Actor 82590DC0 passes sGameInfo+0x143 || 0x83082929, the online-game
// flags). RECOVERED, decoded by emulating the builders' bit stores: all bits set, then the listed symmetric pairs cleared.
// CreateNormalCullingTable 82BE82C0 (SkeletonBody+3032, installed by SetUpNormal 82BE7280): 6 pairs, each forearm against
// SPINE, its own upper leg and HIPS. CreateRagdollCullingTable 82BE8728 (SkeletonBody+3036, installed by SetUpRagdoll 82BE6D60
// at 82BE6DBC..6DCC as the assembly's table): 68 pairs (head, neck, hands, forearms, arms, legs; never part 0, 6, 10, 15, 19, 23,
// 24 or 25).
SkaterSelfCulling skater_normal_culling();
SkaterSelfCulling skater_ragdoll_culling();
// 82765FF8..827679B0, zero-initialized by82A81E38:21x21 group table.
// ==== online physics ==== online: the network game's table (827679B4, the island's flags != 3): 4-4, 5-5, 5-6 and 5-7 never collide.
bool native_collision_groups_allow(unsigned a,unsigned b,bool online=false);
VectorWords skater_velocity_clamp_candidate(const VectorWords&,std::uint32_t maximum,const SkaterSpawnOps&);
// Owns actual dynamic bodies and static drive endpoints, never a separate
// integrator. DeckLab borrows these into its contact/joint/drive iteration.
class SkaterAssembly {
public:
    SkaterAssembly(SkaterProfile,SkaterRigPose,SkaterJointTopology,const PoseWords&,
        const SimulationWords&,SkaterSelfCulling);
    void reset(const PoseWords&,const SimulationWords&);
    void set_targets(const std::array<PoseWords,4>&);
    //82BE18B8 after target publication; centered extra capsules only.
    void update_extra_followers();
    void update_animation(const std::array<PoseWords,24>&,bool partial,std::uint32_t collision_weight);
    std::array<GpInstance,26> volumes()const;
    bool collision_enabled(unsigned part)const;
    // Per-part collision suppression requested by a physical state (grind
    // Enter 82D91330 disables the four foot parts 19/15/20/16; Exit restores
    // them). Default: none suppressed.
    std::array<bool,26> collision_disabled{};
    // Skeleton collision assembly group (SkeletonCollisionMode::set_group, collision_mode.rs):
    // 5 normal (82BE70D8), 6 ragdoll (82BE6D60), 7 for the wipeout request 10 (selector
    // 82D913C0 mode 9). Gates the world and board pairs in DeckLab with the native table.
    std::uint32_t assembly_group{5};
    // Per-part contact material while the ragdoll owns it (82BE6D60 FrictionRagdoll /
    // FrictionRagdollHead, selector mode 8 constructor material 3076); nullopt = the
    // normal FrictionNormal / RestitutionNormal (SetUpNormal 82BE7280).
    std::array<std::optional<ContactMaterialWords>,26> material_override{};
    // ==== offboard: the driven selector's Biped policy (collision_mode.rs select_biped, request 4 ->
    // mode 3, 82D914B0 / 82BE5248): per-part Volume92 enable bits while that policy owns them (nullopt:
    // the normal policy, parts 1..23) and the per-part Part92 groups the board / skater pair walker
    // 8277A6C0 culls with (0: the assembly group, as set_group writes every part in the other modes).
    std::optional<std::array<bool,26>> part_enabled;
    std::array<std::uint32_t,26> part_group{};
    std::uint32_t pair_group(unsigned part)const{return part_group.at(part)!=0?part_group[part]:assembly_group;}
    // ==== end offboard ====
    ContactMaterialWords material(unsigned part)const;
    // HOST diagnostic carrier for a static rig. Does not implement animation/IK.
    // Caller supplies all four world targets, including physical COM capsules.
    std::array<PoseWords,24> mapped_bind_pose()const;
    std::array<PoseWords,24> bind_world_pose(const PoseWords& carrier)const;
    // HOST carrier for a clip pose: animation-space mapped parts placed so the
    // clip's board part (part 0) lands on `carrier`. Not SkeletonRootFrames.
    std::array<PoseWords,24> animation_world_pose(const std::array<PoseWords,24>& mapped,const PoseWords& carrier)const;
    SkaterSpawn state;
    SkaterBody definition;
    SkaterJoints joints;
    SkaterDrives drives;
    SkaterSelfCulling self_culling;
    // Step 7: SkeletonState physical record and Skeleton+16144 COM publication.
    SkaterComWeights weights;
    SkaterPhysicalRecord record;
    SkaterComPublication com;
    // After the shared solve: 82BD9EA8 record update with the deck part's
    // 82585CB0 frame, then 82BD9FB0 publication with dt. The 0x400 flag
    // (Skeleton[0]+2472) is an explicit caller input.
    void observe(const PoseWords& deck_frame,std::uint32_t dt,bool flag_0x400=false);
    const SkaterProfile& profile()const{return profile_;}
private:
    SkaterProfile profile_;
    SkaterRigPose rig_;
    SkaterJointTopology topology_;
};
}
