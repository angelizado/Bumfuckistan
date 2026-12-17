#include "skate3/collision.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
unsigned checks = 0;
void require(bool condition, const char* label) { ++checks; if (!condition) throw std::runtime_error(label); }
template<class F> void rejects(F action, const char* label) {
    bool rejected = false; try { action(); } catch (const std::exception&) { rejected = true; }
    require(rejected,label);
}
std::vector<std::uint8_t> fixture() {
    std::ifstream file(SKATE3_TEST_DATA,std::ios::binary);
    if (!file) throw std::runtime_error("Missing synthetic vertex fixture");
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
skate3::Triangle ground(float height) {
    skate3::Triangle t; t.points = {{{-10,height,-10},{-10,height,10},{10,height,-10}}};
    t.one_sided = true; t.has_surface = true; t.surface = 37; t.edges = {32,66,154}; t.has_edges = true; return t;
}
}
int main() {
    try {
        using namespace skate3;
        auto bytes = fixture(); const auto decoded = decode_rwcmset(bytes);
        require(decoded.triangles.size() == 3,"All three original vertex encodings");
        for (std::size_t i = 0; i < decoded.triangles.size(); ++i) {
            const auto& t = decoded.triangles[i]; const float x = static_cast<float>(i)*10.f;
            require(t.points[0].x == x && t.points[1].z == 1 && t.points[2].x == x+1,"Authored positions");
            require(t.surface == 0x4321 && t.group == 0x1234,"Mixed-endian surface/group IDs");
            require(t.has_edges && t.edges == std::array<std::uint8_t,3>{0x20,0x42,0x9a},"Native edge bytes unchanged");
            require(t.one_sided && t.mesh == i && t.cluster == 0 && t.unit == 0,"Native identity and sidedness");
        }
        require(decode_offset_vertex(-32768,0x8000,0.25f) == 0,"Unsigned offset at sign boundary");
        require(decode_offset_vertex(-40000,0xffff,0.25f) == 6383.75f,"Unsigned high offset");
        require(decode_offset_vertex(std::numeric_limits<std::int32_t>::max()-2,0xffff,0.25f) == 536870912.f,"Signed saturating add before float conversion");
        for (const auto length : {std::size_t(0),std::size_t(8),bytes.size()-1})
            rejects([&]{ decode_rwcmset(std::span(bytes).first(length)); },"Truncated archives rejected");
        bytes.push_back(0); rejects([&]{ decode_rwcmset(bytes); },"Trailing archive data rejected");
        CollisionAsset asset; asset.triangles = {ground(0),ground(2)};
        const auto before = collision_fingerprint(asset.triangles);
        CollisionWorld world(std::move(asset));
        require(collision_fingerprint(world.asset().triangles) == before,"BVH never rewrites native collision");
        const auto hit = world.debug_raycast({-1,5,-1},{0,-1,0},20);
        require(hit.has_value() && hit->triangle == 1 && hit->distance == 3 && hit->normal.y == 1,"Nearest debug ground hit");
        require(!world.debug_raycast({-1,-1,-1},{0,1,0},20),"One-sided back faces ignored");
        require(world.debug_raycast({-1,-1,-1},{0,1,0},20,false).has_value(),"Two-sided audit query");
        require(!world.debug_raycast({100,5,100},{0,-1,0},20),"Out-of-world miss");
        require(!world.debug_raycast({-1,5,-1},{0,-1,0},2),"Bounded range");
        rejects([&]{ world.debug_raycast({0,0,0},{0,-2,0},20); },"Non-unit debug rays rejected");
        rejects([&]{ world.debug_raycast({0,std::numeric_limits<float>::quiet_NaN(),0},{0,-1,0},20); },"Nonfinite rays rejected");
        // Force interior BVH nodes and compare many exact vertical hits.
        CollisionAsset many; for (int i = 0; i < 100; ++i) many.triangles.push_back(ground(static_cast<float>(i)));
        CollisionWorld indexed(std::move(many));
        for (int i = 0; i < 100; ++i) {
            const auto ray = indexed.debug_raycast({-1,static_cast<float>(i)+0.5f,-1},{0,-1,0},1);
            require(ray && ray->triangle == static_cast<std::uint32_t>(i) && ray->distance == 0.5f,"BVH layered nearest query");
        }
        { // HOST performance (research/PERFORMANCE.md): the parallel tree build equals the one-thread recursive build, node for node.
            // 300k triangles (parallel subtrees), many with equal centroids (the index tie-break), on a jittered grid.
            CollisionAsset big;
            std::uint32_t seed = 12345u;
            const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return static_cast<float>(seed >> 8) / 16777216.f; };
            for (int i = 0; i < 300000; ++i) {
                Triangle t = ground(static_cast<float>(i % 7));
                const float x = static_cast<float>(i % 500) * 2.f + (i % 3 == 0 ? 0.f : rnd()), z = static_cast<float>(i / 500) * 2.f;
                for (auto& p : t.points) { p.x += x; p.z += z; }
                big.triangles.push_back(t);
            }
            CollisionWorld built(std::move(big));
            require(built.static_tree_matches_serial_build(), "Parallel collision tree equals the serial build");
        }
        // Dynamic body ranges (DMO props): out of the dynamic tree, found by every query, moved in place.
        CollisionAsset floor; floor.triangles = {ground(0)};
        CollisionWorld moving(std::move(floor));
        moving.set_dynamic({ground(5),ground(3),ground(4)},{{1u,2u}});
        const auto top = moving.debug_raycast({-1,10,-1},{0,-1,0},20);
        require(top && top->triangle == 1 && top->distance == 5,"Dynamic tree before a body");
        const auto mid = moving.debug_raycast({-1,3.5f,-1},{0,-1,0},20);
        require(mid && mid->triangle == 2 && mid->distance == 0.5f,"Body range ray");
        Triangle lifted = ground(8);
        require(moving.move_dynamic(2,std::span(&lifted,1)),"Body moved in place");
        const auto after = moving.debug_raycast({-1,10,-1},{0,-1,0},20);
        require(after && after->triangle == 2 && after->distance == 2,"Ray sees the body's new pose");
        require(!moving.debug_raycast({-1,3.5f,-1},{0,-1,0},0.75f),"The old pose is gone");
        const auto boxed = moving.query_bounds({-1,7.5f,-1},{1,8.5f,1});
        require(boxed.size() == 1 && boxed[0] == 2,"Bounds query finds the moved body");
        const auto swept = moving.sphere_cast({-1,10,-1},{0,-1,0},20,0.1f), ground_only = moving.sphere_cast({-1,10,-1},{0,-1,0},20,0.1f,false);
        require(swept && std::abs(*swept - 1.9f) < 1e-4f,"Sphere cast sees the body (DMOPool)");
        require(ground_only && std::abs(*ground_only - 4.9f) < 1e-4f,"GroundPool-only sphere cast skips the body");
        require(!moving.move_dynamic(1,std::span(&lifted,1)) && !moving.move_dynamic(2,{}),"Only whole body ranges move");
        rejects([&]{ moving.set_dynamic({ground(1)},{{0u,2u}}); },"Body ranges stay inside the dynamic triangles");
        { // A set_dynamic that changes only the bodies keeps the dynamic tree (a fused park's), one that moves a tree triangle rebuilds it
            // (object-dropper 2026-12-04: a DMO placed in the park editor no longer rebuilds the whole park's tree)
            CollisionAsset shell; shell.triangles = {ground(0)};
            CollisionWorld park(std::move(shell));
            std::vector<Triangle> pieces; for (int i = 0; i < 40; ++i) pieces.push_back(ground(1.f + 0.05f * static_cast<float>(i)));
            auto first = pieces; first.push_back(ground(9));
            park.set_dynamic(first,{{40u,41u}});
            const auto body = park.debug_raycast({-1,10,-1},{0,-1,0},20);
            require(body && body->triangle == 41 && body->distance == 1,"The body above the tree");
            auto second = pieces; second.push_back(ground(9.5f)); second.push_back(ground(9));
            park.set_dynamic(second,{{40u,42u}});
            const auto bodies = park.debug_raycast({-1,10,-1},{0,-1,0},20);
            require(bodies && bodies->triangle == 41 && bodies->distance == 0.5f,"The new bodies with the kept tree");
            const auto low = park.query_bounds({-1,0.99f,-1},{1,1.01f,1});
            require(std::find(low.begin(),low.end(),1u) != low.end(),"The kept tree still finds its own triangles");
            const auto under = park.debug_raycast({-1,8.9f,-1},{0,-1,0},20);
            require(under && under->triangle == 40 && std::abs(under->distance - 5.95f) < 1e-4f,"A ray under the bodies hits the kept tree's top");
            auto moved = pieces; moved[39] = ground(5);
            park.set_dynamic(moved);
            const auto rebuilt = park.debug_raycast({-1,10,-1},{0,-1,0},20);
            require(rebuilt && rebuilt->triangle == 40 && rebuilt->distance == 5,"A moved tree triangle rebuilds the tree");
            const auto below = park.debug_raycast({-1,4.f,-1},{0,-1,0},20);
            require(below && below->triangle == 39 && std::abs(below->distance - 1.1f) < 1e-4f,"The rebuilt tree no longer has the old pose");
            // A tree built away from the world (the fuser job's) for the indices the triangles land at is taken, and the same as a build
            // there; one for other indices or points is not used
            std::vector<Triangle> cloud; for (int i = 0; i < 3000; ++i) { auto t = ground(0.001f * static_cast<float>(i)); for (auto& p : t.points) p.x += static_cast<float>(i % 37); cloud.push_back(t); }
            const auto prebuilt = CollisionWorld::build_dynamic_tree(cloud, 1);
            CollisionAsset s1; s1.triangles = {ground(-5)}; CollisionWorld built_here(std::move(s1));
            CollisionAsset s2; s2.triangles = {ground(-5)}; CollisionWorld taken(std::move(s2));
            built_here.set_dynamic(cloud);
            taken.set_dynamic(cloud,{},&prebuilt);
            for (int x = -8; x <= 40; x += 3) {
                const auto a = built_here.debug_raycast({static_cast<float>(x),10,-1},{0,-1,0},20), b = taken.debug_raycast({static_cast<float>(x),10,-1},{0,-1,0},20);
                require(a.has_value() == b.has_value() && (!a || (a->triangle == b->triangle && a->distance == b->distance)),"The prebuilt tree answers as the one built in place");
                const auto qa = built_here.query_bounds({static_cast<float>(x),1.f,-1},{static_cast<float>(x)+1.f,2.f,1}), qb = taken.query_bounds({static_cast<float>(x),1.f,-1},{static_cast<float>(x)+1.f,2.f,1});
                require(qa == qb,"The prebuilt tree's candidates are the in-place tree's");
            }
            const auto shifted = CollisionWorld::build_dynamic_tree(cloud, 2);
            CollisionAsset s3; s3.triangles = {ground(-5)}; CollisionWorld refused(std::move(s3));
            auto moved_one = cloud; moved_one[10] = ground(50);
            refused.set_dynamic(moved_one,{},&shifted);
            const auto refused_top = refused.debug_raycast({-1,60,-1},{0,-1,0},20);
            require(refused_top && refused_top->triangle == 11 && refused_top->distance == 10,"A prebuilt tree for other indices is not taken (built here)");
            refused.set_dynamic(moved_one,{},&prebuilt);
            const auto top2 = refused.debug_raycast({-1,60,-1},{0,-1,0},20);
            require(top2 && top2->triangle == 11 && top2->distance == 10,"Nor one for other points");
        }
        { // No Invisible Walls: an upright out-of-bounds box is left out of every query while the switch is on; a floor of that surface stays
            const auto box = [](Vec3 lo, Vec3 hi, std::uint16_t surface) {
                const auto at = [&](int c) { return Vec3{c & 1 ? hi.x : lo.x, c & 2 ? hi.y : lo.y, c & 4 ? hi.z : lo.z}; };
                std::vector<Triangle> out;
                for (const auto& f : {std::array{0,2,3,1}, std::array{4,5,7,6}, std::array{0,4,6,2}, std::array{1,3,7,5}, std::array{0,1,5,4}, std::array{2,6,7,3}})
                    for (const auto& c : {std::array{0,1,2}, std::array{0,2,3}}) {
                        Triangle t; t.points = {at(f[c[0]]), at(f[c[1]]), at(f[c[2]])}; t.surface = surface; t.has_surface = true; out.push_back(t);
                    }
                return out;
            };
            CollisionAsset edge;
            for (const auto& part : {box({10,0,-20},{13,30,20},0x300), box({-50,-1,-50},{50,-0.5f,50},0x300), box({-13,0,-20},{-10,30,20},0x30A)})
                edge.triangles.insert(edge.triangles.end(), part.begin(), part.end());
            const auto walls = invisible_wall_triangles(edge.triangles);
            require(walls.size() == 12 && walls.front() == 0 && walls.back() == 11,"Only the upright 0x300 box is an invisible wall");
            CollisionWorld map(std::move(edge));
            const auto blocked = [&](float side) { return map.debug_raycast({0,5,0},{side,0,0},20,false).has_value() && map.sphere_cast({0,5,0},{side,0,0},20,0.3f).has_value(); };
            const auto listed = [&] { const auto near_wall = map.query_bounds({9,4,-1},{14,6,1}); return !near_wall.empty() && near_wall.front() < 12; }; // the broadphase: ascending
            const auto open = [&](float side) { return !map.debug_raycast({0,5,0},{side,0,0},20,false) && !map.sphere_cast({0,5,0},{side,0,0},20,0.3f); };
            require(blocked(1) && blocked(-1) && listed(),"Switch off: both walls block");
            invisible_walls_off = true;
            require(open(1) && blocked(-1) && !listed(),"Switch on: the invisible wall is gone, the other stays");
            require(map.debug_raycast({0,5,0},{0,-1,0},20,false).has_value(),"Switch on: the out-of-bounds floor stays");
            invisible_walls_off = false;
            require(blocked(1),"Switch off again: the wall is back");
        }
        std::cout << "PASS " << checks << " collision contract checks\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
