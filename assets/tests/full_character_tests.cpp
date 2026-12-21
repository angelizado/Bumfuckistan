// SPDX-License-Identifier: GPL-3.0-only
// ==== full characters ==== (full_character.hpp) skate3_full_character_tests, on synthetic data (no game files):
//  1. ids: the 0xCE61 tag, the profile text's hex, stable ids;
//  2. info.json: a "character": true entry, and its refusals (no gender, not a .glb, no mesh, two of one id);
//  3. the build on a three-bone game skeleton: driven / added bones, the game's binds, the rest positions kept, a moved count, the
//     host PBR maps; the refusals (an added root, a game bone under an added one, no game bone);
//  4. the retarget: a rigid move of the whole game skeleton moves the character the same way (added bones too); a bent spine turns
//     the character's own head about its own (moved) spine joint; a skin without a rest set is left alone;
//  5. the bundle: save_skater_model / load_skater_model keep the rest set (the S3RST01 chunk).
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/full_character.hpp"
#include "skate3/assets/skater_model.hpp"
#include "skate3/io/long_path.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace skate3::assets;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += ok ? 0 : 1;
}
template <class F> bool throws(F&& f, const char* text = nullptr) {
    try { f(); } catch (const std::exception& e) { return !text || std::string(e.what()).find(text) != std::string::npos; }
    return false;
}
using M = std::array<float, 16>;
M translate(float x, float y, float z) { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1}; }
M mul(const M& a, const M& b) {
    M r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[c * 4 + k];
            r[c * 4 + row] = s;
        }
    return r;
}
M rot_x90() { return {1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1}; } // y -> z
M rot_y90() { return {0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1}; }
std::array<float, 3> xform(const M& m, const std::array<float, 3>& p) {
    return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13], m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
}
bool near(const std::array<float, 3>& a, const std::array<float, 3>& b, float eps = 1e-4f) {
    return std::abs(a[0] - b[0]) < eps && std::abs(a[1] - b[1]) < eps && std::abs(a[2] - b[2]) < eps;
}
bool near_m(const M& a, const M& b, float eps = 1e-4f) {
    for (std::size_t i = 0; i < 16; ++i) if (std::abs(a[i] - b[i]) > eps) return false;
    return true;
}
void put_vertex(SkaterModel& m, std::array<float, 3> p) {
    SkateVertex v{};
    v.position[0] = p[0], v.position[1] = p[1], v.position[2] = p[2];
    v.normal[0] = 1;  // T = x
    v.decal_uv[1] = 1; // B = y: N = T x B = z
    float bz = 0;
    std::memcpy(v.tangent_frame, &bz, sizeof bz);
    v.material = 1;
    m.vertices.push_back(v);
}
// The game skeleton: Hips at y 1.0, Spine 1.3 (under Hips), Head 1.6 (under Spine); a triangle facing +z, counter-clockwise.
SkaterModel game_skeleton() {
    SkaterModel m;
    m.native_frames = true;
    auto& s = m.skin.emplace();
    s.joint_names = {"Hips", "Spine", "Head"};
    s.joint_parents = {-1, 0, 1};
    s.inverse_bind = {translate(0, -1.0f, 0), translate(0, -1.3f, 0), translate(0, -1.6f, 0)};
    put_vertex(m, {0, 0, 0});
    put_vertex(m, {1, 0, 0});
    put_vertex(m, {0, 1, 0});
    m.indices = {0, 1, 2};
    s.joints.assign(3, {0, 0, 0, 0});
    s.weights.assign(3, {1, 0, 0, 0});
    m.materials.push_back({"Retail_Torso", 0, 0, .5f, 0, 0, 0, 0, false, false, true});
    return m;
}
// A character on it: every game bone 20 / 20 / 30 cm higher (taller), its own name case for the hips, a Tail under the hips; one
// triangle on the head, one material with a base colour picture.
FullCharacterGlb character_glb() {
    FullCharacterGlb g;
    g.joints = {{"HIPS", -1, {0, 1.2f, 0}}, {"Spine", 0, {0, 1.5f, 0}}, {"Head", 1, {0, 1.9f, 0}}, {"Tail", 0, {0, 1.1f, -0.2f}}};
    FullCharacterGlb::Material mat;
    mat.name = "skin";
    SkateTexture t;
    t.width = t.height = 4;
    t.rgba.assign(64, 200);
    mat.base = t;
    mat.colour = {1, 0.5f, 1, 1};
    g.materials.push_back(mat);
    FullCharacterGlb::Primitive p;
    p.positions = {{0, 1.9f, 0}, {0.1f, 1.9f, 0}, {0, 2.0f, 0}};
    p.normals = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    p.uvs = {{0, 0}, {1, 0}, {0, 1}};
    p.joints = {{2, 0, 0, 0}, {2, 0, 0, 0}, {3, 0, 0, 0}};
    p.weights = {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}};
    p.indices = {0, 1, 2};
    g.primitives.push_back(p);
    return g;
}
} // namespace

int main() {
    // 1. ids
    {
        const auto id = full_character_id("pack", "robot");
        check(is_full_character(id) && id == full_character_id("pack", "robot") && id != full_character_id("pack", "robot2"), "a character id is tagged 0xCE61 and stable");
        char hex[17];
        std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(id));
        check(parse_full_character(hex) == id && parse_full_character(std::string("0x") + hex) == id, "its hex reads back (with or without 0x)");
        check(!parse_full_character("ce5c000000000001") && !parse_full_character("ce61zz0000000001") && !parse_full_character("ce61"), "other ids and bad hex are refused");
    }
    // 2. info.json
    {
        std::error_code ec;
        const auto dir = fs::temp_directory_path(ec) / "skate3_full_character_tests";
        skate3::io::create_directories(dir / "mod", ec);
        { skate3::io::ofstream f(dir / "mod" / "robot.glb", std::ios::binary); f << "glTF"; }
        { skate3::io::ofstream f(dir / "mod" / "robot.png", std::ios::binary); f << "png"; }
        const auto pack = [&](const std::string& entries) {
            return parse_custom_cosmetic_pack("{\"id\":\"chars\",\"name\":\"Chars\",\"type\":\"cosmetics_texture\",\"cosmetic_data\":[" + entries + "]}", dir);
        };
        const auto p = pack(R"({"id":"robot","name":"Robot","character":true,"gender":"female","mesh_file":"robot.glb","thumbnail":"robot.png"})");
        check(p.items.empty() && p.characters.size() == 1 && p.characters[0].key == "robot" && p.characters[0].name == "Robot" && p.characters[0].female &&
                  p.characters[0].mesh.filename() == "robot.glb" && p.characters[0].thumbnail.filename() == "robot.png",
              "a character entry is read (and a pack of characters only is a pack)");
        check(throws([&] { pack(R"({"character":true,"mesh_file":"robot.glb"})"); }, "gender"), "no gender is refused");
        check(throws([&] { pack(R"({"character":true,"gender":"male","mesh_file":"robot.png"})"); }, ".glb"), "a mesh that is not a .glb is refused");
        check(throws([&] { pack(R"({"character":true,"gender":"male"})"); }, "mesh_file"), "no mesh is refused");
        check(throws([&] { pack(R"({"id":"a","character":true,"gender":"male","mesh_file":"robot.glb"},{"id":"a","character":true,"gender":"male","mesh_file":"robot.glb"})"); }, "has the id"),
              "two characters of one id are refused");
        check(throws([&] { pack(R"({"character":"yes","gender":"male","mesh_file":"robot.glb"})"); }, "true or false"), "\"character\" must be a bool");
        fs::remove_all(dir, ec);
    }
    // 3. the build
    const auto reference = game_skeleton();
    FullCharacterBuild built;
    check(!throws([&] { built = build_full_character(character_glb(), reference, "Robot"); }), "the character builds on the game skeleton");
    const auto& skin = *built.model.skin;
    check(built.driven == 3 && built.extra == 1 && built.moved == 3, "3 game bones (all moved), 1 added (HIPS matched case aside)");
    check(skin.driven == std::vector<std::uint8_t>{1, 1, 1, 0} && skin.joint_parents == std::vector<std::int32_t>{-1, 0, 1, 0}, "its driven set and hierarchy");
    check(near_m(skin.inverse_bind[0], reference.skin->inverse_bind[0]) && near_m(skin.inverse_bind[2], reference.skin->inverse_bind[2]) &&
              near_m(skin.inverse_bind[3], skin.inverse_bind[0]),
          "game bones carry the game's binds, the added one its parent's");
    check(near(skin.rest[2], {0, 1.9f, 0}) && near(skin.rest[3], {0, 1.1f, -0.2f}), "the rest positions are the glb's");
    check(built.model.vertices.size() == 3 && built.model.indices.size() == 3 && built.model.materials.size() == 1 &&
              built.model.materials[0].name == "Retail_FullCharacter0" && built.model.materials[0].albedo == 1,
          "one triangle, one material with its base colour");
    {
        bool strip = false, base = false, orm = false;
        for (const auto& m : built.maps) {
            strip |= m.kind == 11 && m.material == "Retail_FullCharacter0";
            base |= m.kind == 12 && m.texture.rgba.size() == 64 && m.texture.rgba[1] == 100; // green 200 x 0.5
            orm |= m.kind == 14;
        }
        check(strip && base && orm, "the host PBR maps: strip, base colour (the factor in it), occlusion / roughness / metallic");
    }
    {
        auto g = character_glb();
        g.joints[3].parent = -1;
        check(throws([&] { build_full_character(g, reference, "x"); }, "root"), "an added root bone is refused");
        g = character_glb();
        g.joints = {{"Hips", -1, {0, 1, 0}}, {"Tail", 0, {0, 1, -0.2f}}, {"Spine", 1, {0, 1.3f, 0}}};
        g.primitives[0].joints.assign(3, {0, 0, 0, 0});
        check(throws([&] { build_full_character(g, reference, "x"); }, "hangs under"), "a game bone under an added one is refused");
        g = character_glb();
        for (auto& j : g.joints) j.name = "Other" + j.name;
        g.joints[0].name = "Root";
        check(throws([&] { build_full_character(g, reference, "x"); }), "a skeleton without a game bone is refused");
    }
    // 4. the retarget
    {
        const M move = mul(translate(5, 0, 0), rot_y90());
        std::vector<M> poses(4, move); // the whole game skeleton moved rigidly: every skinning matrix is that move
        retarget_full_character_poses(skin, poses);
        bool same = true;
        for (const auto& p : poses) same = same && near_m(p, move);
        check(same, "a rigid move of the game skeleton moves the character (and its added bone) the same way");
        // the spine bent 90 degrees about x at the game's spine joint (y 1.3); the hips stay
        const M bend = mul(translate(0, 1.3f, 0), mul(rot_x90(), translate(0, -1.3f, 0)));
        poses = {M{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, bend, bend, M{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
        retarget_full_character_poses(skin, poses);
        check(near(xform(poses[1], skin.rest[1]), {0, 1.5f, 0}), "the character's spine stays at its own height (1.5, not the game's 1.3)");
        check(near(xform(poses[2], skin.rest[2]), {0, 1.5f, 0.4f}), "its head turns about its own spine: 40 cm out along z");
        check(near(xform(poses[2], {0, 2.0f, 0}), {0, 1.5f, 0.5f}), "a head point turns with it");
        check(near(xform(poses[3], skin.rest[3]), skin.rest[3]), "the tail stays with the hips");
        SkaterModel::Skin plain = *reference.skin;
        std::vector<M> kept(3, bend);
        retarget_full_character_poses(plain, kept);
        check(near_m(kept[2], bend), "a skin without a rest set is left alone");
    }
    // 5. the bundle
    {
        std::error_code ec;
        const auto file = fs::temp_directory_path(ec) / "skate3_full_character_tests.s3skater";
        save_skater_model(built.model, file);
        const auto back = load_skater_model(file);
        check(back.skin && back.skin->rest.size() == 4 && near(back.skin->rest[3], {0, 1.1f, -0.2f}) && back.skin->driven == skin.driven,
              "the bundle keeps the rest set (S3RST01)");
        SkaterModel plain = reference;
        plain.skin->inverse_bind.resize(3);
        save_skater_model(plain, file);
        check(load_skater_model(file).skin->rest.empty(), "a bundle without one reads as before");
        fs::remove(file, ec);
    }
    // 6. a glb whose numbers would wrap the size sums is refused: a stride of 2^63 (3 points: it read far outside the file), and a
    //    count of 2^63 + 2048 UVs (the list made for them wrapped to 4096 values and was written far past its end)
    {
        std::error_code ec;
        const auto file = fs::temp_directory_path(ec) / "skate3_full_character_tests_wrap.glb";
        const auto refused = [&](const char* uvs, const char* stride) {
            std::string json = R"({"asset":{"version":"2.0"},"nodes":[{"mesh":0}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1}}]}],)"
                               R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":)" + std::string(uvs) +
                               R"(,"type":"VEC2"}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36)" + std::string(stride) +
                               R"(},{"buffer":0,"byteOffset":0,"byteLength":24}],"buffers":[{"byteLength":20000}]})";
            while (json.size() % 4) json += ' ';
            const std::string bytes(20000, '\0');
            const std::uint32_t head[] = {0x46546C67u, 2u, static_cast<std::uint32_t>(12 + 8 + json.size() + 8 + bytes.size()), static_cast<std::uint32_t>(json.size()), 0x4E4F534Au};
            const std::uint32_t bin[] = {static_cast<std::uint32_t>(bytes.size()), 0x004E4942u};
            {
                skate3::io::ofstream out(file, std::ios::binary | std::ios::trunc);
                out.write(reinterpret_cast<const char*>(head), sizeof head).write(json.data(), static_cast<std::streamsize>(json.size()));
                out.write(reinterpret_cast<const char*>(bin), sizeof bin).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            }
            return throws([&] { read_custom_cosmetic_mesh(file); }, "out of range");
        };
        check(refused("3", R"(,"byteStride":9223372036854775808)"), "a glb stride that wraps the bounds check is refused");
        check(refused("9223372036854777856", ""), "a glb count that wraps its list's size is refused");
        fs::remove(file, ec);
    }
    std::printf("%s: %d failed\n", failures ? "FULL CHARACTER TESTS FAILED" : "full character tests passed", failures);
    return failures ? 1 : 0;
}
