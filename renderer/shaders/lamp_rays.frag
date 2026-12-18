#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3): the Graphics Overhaul's God Rays at night (vk_renderer.cpp fit_lamp_rays / record_half_post):
// shafts of light under the street lamps nearest the camera. The view ray of each pixel is marched through each lamp's cone; the lamp's
// own depth tile (the map's casters, leaves cut out) cuts the gaps. The stages are god_rays.frag's: 0 half size the march (rgb = the
// light in the air, a = the pixel's distance), 1 across and 2 down a blur that does not cross depth edges, 3 full size the blend.
layout(binding = 0) uniform sampler2D scene_depth; // full size, single-sampled
layout(binding = 1) uniform sampler2D source;      // stage 1, 2, 3: the previous stage
layout(binding = 2) uniform sampler2D shadow_map;  // 4 x 4 lamp depth tiles (point sampled)
struct Lamp {
    vec4 at;     // xyz round the camera, w brightness
    vec4 axis;   // xyz the way it shines, w the cone's outer cosine
    vec4 right;  // xyz the tile's across, w the cone's inner cosine
    vec4 up;     // xyz the tile's down
    vec4 colour; // rgb (display values)
};
layout(binding = 3) uniform Lamps { Lamp lamp[16]; uvec4 count; } lamps;
layout(push_constant) uniform Push {
    mat4 inverse_view_projection; // clip -> world position round the camera
    layout(offset = 112) vec2 size; // the full size in pixels
    float stage;
    uint tint;                    // a = strength / 2
} pc;
layout(location = 0) out vec4 result;
const float sky_depth = 1e-6;
const float radius = 10.0;     // metres a lamp's shafts reach
const int steps = 10;
const float tile_tan = 2.747;  // tan(70 degrees): the tile's half angle (vk_renderer.cpp lamp_ray_tan)
const float near_plane = 0.5, far_plane = 20.0; // (lamp_ray_near / lamp_ray_far)

vec3 world_at(vec2 uv, float depth) {
    const vec4 p = pc.inverse_view_projection * vec4(uv * 2.0 - 1.0, depth, 1.0);
    return p.xyz / p.w;
}
float lit(int i, vec3 v) {
    const float z = dot(v, lamps.lamp[i].axis.xyz);
    if (z <= near_plane) return 1.0;
    const vec2 uv = vec2(dot(v, lamps.lamp[i].right.xyz), dot(v, lamps.lamp[i].up.xyz)) / (z * tile_tan) * 0.5 + 0.5;
    if (any(lessThanEqual(uv, vec2(0.002))) || any(greaterThanEqual(uv, vec2(0.998)))) return 1.0;
    const float d = far_plane / (far_plane - near_plane) * (1.0 - near_plane / max(z - 0.15, near_plane));
    const vec4 pass = step(vec4(d), textureGather(shadow_map, (uv + vec2(i & 3, i >> 2)) * 0.25));
    return dot(pass, vec4(0.25));
}
vec3 march(vec3 to, float distance) {
    const vec3 dir = to / max(length(to), 1e-4);
    const float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec3 sum = vec3(0.0);
    for (int i = 0; i < int(lamps.count.x); ++i) {
        const vec3 at = lamps.lamp[i].at.xyz;
        const float middle = dot(dir, at), disc = middle * middle - dot(at, at) + radius * radius;
        if (disc <= 0.0) continue;
        const float from = max(middle - sqrt(disc), 0.0), end = min(middle + sqrt(disc), distance);
        if (end <= from) continue;
        const float stride = (end - from) / float(steps);
        float light = 0.0;
        for (int k = 0; k < steps; ++k) {
            const vec3 v = dir * (from + (float(k) + jitter) * stride) - at;
            const float d = length(v);
            const float cone = smoothstep(lamps.lamp[i].axis.w, lamps.lamp[i].right.w, dot(v, lamps.lamp[i].axis.xyz) / max(d, 1e-4));
            if (cone <= 0.0 || d >= radius) continue;
            const float fade = 1.0 - d * d / (radius * radius);
            light += cone * fade * fade / (1.0 + 0.3 * d * d) * lit(i, v);
        }
        sum += lamps.lamp[i].colour.rgb * (light * stride * lamps.lamp[i].at.w);
    }
    return sum;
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
        result = vec4(march(to, distance), distance);
        return;
    }
    const ivec2 last = textureSize(source, 0) - 1;
    if (stage == 1 || stage == 2) {
        const vec4 centre = texelFetch(source, px, 0);
        const ivec2 axis = stage == 1 ? ivec2(1, 0) : ivec2(0, 1);
        vec3 sum = vec3(0.0);
        float weights = 0.0;
        for (int i = -4; i <= 4; ++i) {
            const vec4 s = texelFetch(source, clamp(px + axis * i, ivec2(0), last), 0);
            const float w = exp(-float(i * i) / 10.0 - abs(s.a - centre.a) / (0.08 * centre.a + 0.2));
            sum += s.rgb * w;
            weights += w;
        }
        result = vec4(sum / weights, centre.a);
        return;
    }
    const float depth = texelFetch(scene_depth, px, 0).r;
    const vec3 to = world_at(gl_FragCoord.xy / pc.size, max(depth, sky_depth));
    const float distance = depth <= sky_depth ? 1000.0 : min(length(to), 1000.0);
    const vec2 at = gl_FragCoord.xy * 0.5 - 0.5, f = fract(at);
    const ivec2 base = ivec2(floor(at));
    vec3 air = vec3(0.0);
    float weights = 0.0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const vec4 s = texelFetch(source, clamp(base + ivec2(i, j), ivec2(0), last), 0);
            const float w = ((i == 0 ? 1.0 - f.x : f.x) * (j == 0 ? 1.0 - f.y : f.y) + 0.01) / (0.05 + abs(s.a - distance) / (distance + 1.0));
            air += s.rgb * w;
            weights += w;
        }
    air /= weights;
    const float most = max(air.r, max(air.g, air.b));
    const float alpha = 0.5 * (1.0 - exp(-most * unpackUnorm4x8(pc.tint).a * 2.0 * 0.4));
    if (alpha <= 0.002) discard;
    result = vec4(air / most, alpha);
}
