#version 450
#extension GL_EXT_nonuniform_qualifier : require
// ==== optimize ==== HOST: the world's depth pre-pass (vk_renderer.cpp, SKATE3_DEPTH_PREPASS). Drawn with the world opaque pass's own
// vertex shader and ranges, colour writes off, depth write on, GREATER_OR_EQUAL (reverse-Z): afterwards the depth buffer holds the
// nearest opaque surface, so the world pass that follows (same test, ties pass) shades each covered pixel once instead of once per
// overlapping triangle. The picture is unchanged: with GREATER_OR_EQUAL the last of several equal depths wins with or without the
// pre-pass, and a fragment the pre-pass rejects would have been painted over. Only plain opaque materials write here; every material
// whose map.frag can discard (alpha test, dithered fade, DMO ghost / park item techniques, water planes) or that sits at the far
// plane (the sky) is left to the world pass alone, so its own depth test is what it was.
// ==== performance ==== (research/PERFORMANCE.md section 17) the alpha-tested pre-pass: the renderer marks the draws of the
// DrawCluster::alpha_prepass clusters (push mode.y bit 31), alpha-tested materials whose alpha this shader takes exactly as map.frag's
// alpha test does (the stand-in path's albedo; a translated program that outputs its i_diffuse texel's alpha: visual_map.cpp from
// SkateMaterial::native_diffuse_alpha, map.frag s3_world_diffuse_alpha); their fragments that test keeps write depth here. The world
// pass then draws those clusters with depth EQUAL and no depth write, its own alpha test off (the same bit): the see-through part of
// a leaf card and the leaves behind the front one are rejected before shading.
layout(set = 0, binding = 0) uniform texture2D textures[];
layout(set = 0, binding = 1, std430) readonly buffer Materials { uvec4 materials[]; };
layout(set = 0, binding = 2) uniform sampler samplers[4];
layout(set = 0, binding = 25, std430) readonly buffer WorldBank { uint world_bank[]; }; // map.frag's: the world bank's rows
// map.frag ShadowFrame (vk_renderer.cpp ShadowUniform): flags at 192 (map.vert reads it there too)
layout(set = 1, binding = 0, std140) uniform ShadowFrame { layout(offset = 192) uvec4 flags; } s3_frame;
layout(push_constant) uniform Push {
    mat4 view_projection;
    vec4 camera_position;
    uvec4 mode;
    uvec4 extra;
} pc;
layout(constant_id = 1) const uint s3_frame_off = 0u; // the set's mask (map.frag): OFF_REFINEMENTS 2
layout(location = 0) in vec2 uv;
layout(location = 2) flat in uint material;
layout(location = 4) in vec3 world_position;
layout(location = 11) in vec2 native_uv2;

const uint FLAG_WATER_SURFACE = 1u << 27;
const uint FLAG_DYNAMIC_LIT = 8u, FLAG_NATIVE_WORLD = 64u, FLAG_CULL_BACK = 1024u, FLAG_HOST_DETAIL = 2147483648u;

// map.frag's s3_world_word (the world bank: 96 words a material, the buffer map.frag reads; the bank texture cost every
// cut-out fragment a dependent fetch: research/PERFORMANCE.md 18)
uint s3_world_word(uint profile, uint material, int word) { return world_bank[(material - 1u) * 96u + uint(word)]; }

void main() {
    const uvec4 m = materials[3u * material];
    const uvec4 m2 = materials[3u * material + 1u];
    const uvec4 m3 = materials[3u * material + 2u];
    const bool park_item = native_uv2.y > 255.5;       // a live skate.Park prop's item technique (map.frag park_technique)
    const bool sky = (m2.w & 128u) != 0u;
    const bool water = (m2.w & FLAG_WATER_SURFACE) != 0u;
    const bool look = ((m2.w >> 16) & 255u) != 0u;     // a living-world look slot (map.frag's dithered fade)
    // (the material's own exclusions stay as a guard: the renderer marks no such cluster)
    if (m.z == 1u && (pc.mode.y & 0x80000000u) != 0u && !park_item && !sky && !water && !look &&
        (m2.w & (FLAG_DYNAMIC_LIT | FLAG_HOST_DETAIL)) == 0u) {
        const float cutoff = uintBitsToFloat(m.w);
        if ((m2.w & FLAG_CULL_BACK) != 0u && !gl_FrontFacing) discard;
        if ((m2.w & FLAG_NATIVE_WORLD) != 0u && m3.w != 0u) {
            // map.frag native_world (not Performance Mode: no pre-pass there): one of the three programs (bank word 24), layout 0 / 1,
            // a static world material (retail_world.cpp native_diffuse_alpha), so map.frag's dmo / layout checks pass
            // map.frag: s3_world_footprint (Scene Refinements' softer distant leaves; host_scene_refinements = flags.z bit 5)
            float footprint = 1.0;
            if ((s3_frame_off & 2u) == 0u && (s3_frame.flags.z & 32u) != 0u && pc.mode.x == 0u && (m3.x == 9u || m3.x == 10u))
                footprint += 0.45 * smoothstep(30.0, 130.0, distance(world_position, pc.camera_position.xyz));
            // map.frag s3_world_diffuse_alpha with inputs[0].xy = (uv.x, 1 - uv.y)
            const uint id = s3_world_word(m3.w, material, 32);
            const ivec2 size = textureSize(sampler2D(textures[nonuniformEXT(id)], samplers[0]), 0);
            const uint packed_size = uint(size.x - 1) | (uint(size.y - 1) << 13);
            precise float u = uv.x + 0.00146484375 / float(bitfieldExtract(packed_size, 0, 13) + 1u);
            precise float v = (1.0 - uv.y) + 0.00146484375 / float(bitfieldExtract(packed_size, 13, 13) + 1u);
            const vec2 p = vec2(u, v);
            precise vec2 dx = dFdxCoarse(p) * exp2(0.0);
            precise vec2 dy = dFdyCoarse(p) * exp2(0.0);
            const float a = textureGrad(sampler2D(textures[nonuniformEXT(id)], samplers[0]), vec2(p.x, 1.0 - p.y),
                                        vec2(dx.x, -dx.y) * footprint, vec2(dy.x, -dy.y) * footprint).w;
            if (a < cutoff) discard;
            return;
        }
        // the stand-in path (Skate 1 / 2 worlds, custom maps without surface detail): map.frag's albedo, the same fetch
        if (texture(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), uv).a < cutoff) discard;
        return;
    }
    if (m.z != 0u || park_item || sky || water || look) discard;
}
