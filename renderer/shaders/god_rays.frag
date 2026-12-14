#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3): the Graphics Overhaul's God Rays (render/host_sky.hpp HostLighting::god_rays, vk_renderer.cpp
// fit_god_ray_frame / record_half_post). Shafts of sunlight hanging in the air, also with the sun off the picture: the view ray of each
// pixel is marched through a sun shadow map of its own (the map's casters, leaves cut out). Air counts where the sun reaches it AND the
// air beside it (across the sun's direction) is shaded, so gaps in trees and past buildings stand out and open ground stays as it was.
// Stages (pc.stage):
//  0  half size: the march. r = metres of lit air (weighted as above), g = the pixel's distance;
//  1  across, 2 down: a blur that does not cross depth edges;
//  3  full size, alpha blended over the scene toward the atmosphere's colour.
layout(binding = 0) uniform sampler2D scene_depth; // full size, single-sampled
layout(binding = 1) uniform sampler2D source;      // stage 1, 2, 3: the previous stage
layout(binding = 2) uniform sampler2D shadow_map;  // the god ray shadow map (depth, point sampled)
layout(push_constant) uniform Push {
    mat4 inverse_view_projection; // clip -> world position round the camera
    vec4 row[3];                  // camera-relative position -> shadow map x, y (-1..1) and depth (0..1, grows away from the sun)
    vec2 size;                    // the full size in pixels
    float stage;
    uint tint;                    // packUnorm4x8(the atmosphere's colour, strength / 2)
} pc;
layout(location = 0) out vec4 result;
const float sky_depth = 1e-6;  // reverse-Z: the sky dome stands at 1e-7 (map.vert), an empty pixel at 0
const float reach = 50.0;      // metres marched at most (the shadow map covers 60 round the camera)
const float map_half = 60.0;   // the shadow map's half extent (vk_renderer.cpp god_ray_half)
const int steps = 14;

vec3 world_at(vec2 uv, float depth) {
    const vec4 p = pc.inverse_view_projection * vec4(uv * 2.0 - 1.0, depth, 1.0);
    return p.xyz / p.w;
}
// 1 lit .. 0 shaded: the four nearest texels compared, then filtered
float lit(vec2 tc, float d) {
    if (max(abs(tc.x - 0.5), abs(tc.y - 0.5)) >= 0.495) return 1.0;
    const float size = float(textureSize(shadow_map, 0).x);
    const vec2 st = tc * size - 0.5, f = fract(st);
    const vec4 pass = step(vec4(d - 0.0015), textureGather(shadow_map, (floor(st) + 1.0) / size)); // (0,1), (1,1), (1,0), (0,0)
    return mix(mix(pass.w, pass.z, f.x), mix(pass.x, pass.y, f.x), f.y);
}
float march(vec3 to, float distance) {
    const vec3 dir = to / max(length(to), 1e-4);
    const float len = min(distance, reach), jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float sum = 0.0;
    for (int i = 0; i < steps; ++i) {
        const vec4 p = vec4(dir * ((float(i) + jitter) * len / float(steps)), 1.0);
        const vec2 tc = vec2(dot(pc.row[0], p), -dot(pc.row[1], p)) * 0.5 + 0.5;
        const float d = clamp(dot(pc.row[2], p), 0.0, 1.0);
        const float open = lit(tc, d);
        if (open <= 0.0) continue;
        // two taps beside this air (about 1.2 and 3.5 m), turned from step to step
        const float turn = jitter * 6.2831853 + float(i) * 2.3999632;
        const vec2 side = vec2(cos(turn), sin(turn)) / (2.0 * map_half);
        const float shaded = 1.0 - 0.5 * (lit(tc + side * 1.2, d) + lit(tc - side * 3.5, d));
        sum += open * (0.015 + shaded);
    }
    return sum * len / float(steps);
}

void main() {
    const int stage = int(pc.stage + 0.5);
    const ivec2 px = ivec2(gl_FragCoord.xy);
    if (stage == 0) {
        const ivec2 full = min(px * 2, ivec2(pc.size) - 1);
        const float depth = texelFetch(scene_depth, full, 0).r;
        const vec2 uv = (vec2(full) + 0.5) / pc.size;
        const vec3 to = world_at(uv, max(depth, sky_depth));
        const float distance = depth <= sky_depth ? 1000.0 : min(length(to), 1000.0);
        result = vec4(march(to, distance), distance, 0.0, 0.0);
        return;
    }
    const ivec2 last = textureSize(source, 0) - 1;
    if (stage == 1 || stage == 2) {
        const vec2 centre = texelFetch(source, px, 0).rg;
        const ivec2 axis = stage == 1 ? ivec2(1, 0) : ivec2(0, 1);
        float sum = 0.0, weights = 0.0;
        for (int i = -4; i <= 4; ++i) {
            const vec2 s = texelFetch(source, clamp(px + axis * i, ivec2(0), last), 0).rg;
            const float w = exp(-float(i * i) / 10.0 - abs(s.g - centre.g) / (0.08 * centre.g + 0.2));
            sum += s.r * w;
            weights += w;
        }
        result = vec4(sum / weights, centre.g, 0.0, 0.0);
        return;
    }
    const float depth = texelFetch(scene_depth, px, 0).r;
    const vec3 to = world_at(gl_FragCoord.xy / pc.size, max(depth, sky_depth));
    const float distance = depth <= sky_depth ? 1000.0 : min(length(to), 1000.0);
    // the four half-size texels round this pixel, those at its own distance first
    const vec2 at = gl_FragCoord.xy * 0.5 - 0.5, f = fract(at);
    const ivec2 base = ivec2(floor(at));
    float air = 0.0, weights = 0.0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const vec2 s = texelFetch(source, clamp(base + ivec2(i, j), ivec2(0), last), 0).rg;
            const float w = ((i == 0 ? 1.0 - f.x : f.x) * (j == 0 ? 1.0 - f.y : f.y) + 0.01) / (0.05 + abs(s.g - distance) / (distance + 1.0));
            air += s.r * w;
            weights += w;
        }
    air /= weights;
    const vec4 tint = unpackUnorm4x8(pc.tint);
    // more light toward the sun (Henyey-Greenstein, g 0.45); row[2] points away from it
    const float g = 0.45, c = dot(normalize(to), -normalize(pc.row[2].xyz));
    const float phase = (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * c, 1.5);
    // the sky stays nearly as it was (and light bloom works on what is bright)
    const float alpha = 0.55 * (1.0 - exp(-air * phase * tint.a * 2.0 * 0.14)) * (depth <= sky_depth ? 0.35 : 1.0);
    if (alpha <= 0.002) discard;
    result = vec4(tint.rgb, alpha);
}
