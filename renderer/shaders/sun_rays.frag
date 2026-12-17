#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3): the Graphics Overhaul's Sun Rays (render/host_sky.hpp HostLighting::sun_rays, vk_renderer.cpp
// sun_rays_for / record_half_post). Light shafts in screen space: the open, bright sky round the sun is smeared away from it, so whatever
// stands in front (buildings, trees, the skater) cuts dark shafts. Stages (pc.b.z):
//  0  half size: how much sunlight comes through here (the sky only), falling off with the distance from the sun;
//  1, 2  the average of that along the line to the sun: 16 coarse steps, then 16 fine ones inside one coarse step (256 in all);
//  3  full size, alpha blended over the scene; less on what is near (little lit air in front of it).
// Colour: the sky's own where the light comes through (carried along in rgb, the amount in alpha), so the rays follow the sky, its haze and
// the weather; then the sun's temperature and the fog's tint (pc.c).
layout(binding = 0) uniform sampler2D scene_depth; // full size, single-sampled
layout(binding = 1) uniform sampler2D source;      // stage 0: the scene; 1, 2: the previous stage; 3: the rays
layout(push_constant) uniform Push {
    mat4 inverse_view_projection; // clip -> world position round the camera
    vec4 a;                       // xy the sun on the picture (0..1, may lie outside it), z its light's reach (picture heights), w strength
    vec4 b;                       // xy the full size in pixels, z the stage
    vec4 c;                       // rgb the Sun Temperature's and Fog Colour's hue (1, 1, 1: neither)
} pc;
layout(location = 0) out vec4 result;
const float sky_depth = 1e-6; // reverse-Z: the sky dome stands at 1e-7 (map.vert), an empty pixel at 0

void main() {
    const int stage = int(pc.b.z + 0.5);
    if (stage == 0) {
        const ivec2 px = ivec2(gl_FragCoord.xy) * 2, last = ivec2(pc.b.xy) - 1;
        float open = 0.0;
        for (int i = 0; i < 4; ++i) open += texelFetch(scene_depth, min(px + ivec2(i & 1, i >> 1), last), 0).r <= sky_depth ? 0.25 : 0.0;
        const vec2 uv = (vec2(px) + 1.0) / pc.b.xy;
        const float reach = clamp(1.0 - length((uv - pc.a.xy) * vec2(pc.b.x / pc.b.y, 1.0)) / pc.a.z, 0.0, 1.0);
        const vec3 sky = texture(source, uv).rgb;
        const float bright = smoothstep(0.15, 0.75, dot(sky, vec3(0.2126, 0.7152, 0.0722))); // dark clouds hold it back
        result = vec4(sky, 1.0) * (open * reach * reach * reach * bright);
        return;
    }
    if (stage == 1 || stage == 2) {
        const vec2 uv = gl_FragCoord.xy / vec2(textureSize(source, 0));
        const vec2 step_uv = (pc.a.xy - uv) / (stage == 1 ? 16.0 : 256.0);
        vec4 sum = vec4(0.0);
        for (int i = 0; i < 16; ++i) sum += textureLod(source, uv + step_uv * float(i), 0.0);
        result = sum / 16.0;
        return;
    }
    const vec2 uv = gl_FragCoord.xy / pc.b.xy;
    const vec4 light = texture(source, uv);
    float rays = light.a * pc.a.w;
    if (rays <= 0.001) discard;
    // a sun in the clear gives an even haze, not shafts: held back by how much of the sky right round it is open
    float clear = texture(source, pc.a.xy).a;
    for (int i = 0; i < 4; ++i) clear += texture(source, pc.a.xy + vec2((i & 1) == 0 ? -0.03 : 0.03, i < 2 ? -0.05 : 0.05)).a;
    rays *= 1.0 - 0.8 * smoothstep(0.35, 0.85, clear / 5.0);
    const float depth = texelFetch(scene_depth, ivec2(gl_FragCoord.xy), 0).r;
    float air = 0.12; // the sky is bright there already: only a little glow round the sun
    if (depth > sky_depth) {
        const vec4 p = pc.inverse_view_projection * vec4(uv * 2.0 - 1.0, depth, 1.0);
        air = 1.0 - 0.7 * exp(-length(p.xyz / p.w) / 20.0);
    }
    vec3 colour = light.rgb / light.a;
    const float luma = dot(colour, vec3(0.2126, 0.7152, 0.0722));
    colour = clamp(mix(vec3(luma), colour, 1.6) * pc.c.rgb, 0.0, 1.0); // a little more colour than the pale sky has
    result = vec4(colour, 0.55 * (1.0 - exp(-rays * air))); // at most 0.55: never a white-out
}
