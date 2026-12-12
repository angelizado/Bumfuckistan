#version 450
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3, whose open world has no depth of field): the Graphics Overhaul's Depth of Field (render/host_sky.hpp
// HostLighting::DepthOfField, vk_renderer.cpp record_depth_of_field). The scene depth (reverse-Z, 0 = the sky) gives each pixel's distance
// from the camera; how blurred it is (0 sharp .. 1 the most) grows with how far it is from the focus beyond the sharp range. Stages (pc.b.z):
//  0  half size: the scene (four pixels averaged by one bilinear fetch) and the blur amount (alpha), from the four pixels' distances;
//  1  across, 2 down: a blur of each half-size texel over its own blur radius, each sample weighted by whether ITS blur reaches this
//     texel, so a sharp thing (the skater in focus) is not smeared over the blurred background behind it;
//  3  full size, alpha blended over the scene: the blurred picture where the pixel's own blur amount is above about a pixel.
layout(binding = 0) uniform sampler2D scene_depth; // full size, single-sampled (the scene pass's resolve when multisampled)
layout(binding = 1) uniform sampler2D source;      // stage 0: the scene; 1, 2: the previous stage; 3: the blurred half-size picture
layout(push_constant) uniform Push {
    mat4 inverse_view_projection; // clip -> world position round the camera
    vec4 a;                       // focus distance (m), sharp range (m), the largest blur radius (full-size pixels), 1 = blur in front too
    vec4 b;                       // xy the full size in pixels, z the stage
} pc;
layout(location = 0) out vec4 result;

float distance_at(ivec2 px) {
    const float depth = texelFetch(scene_depth, clamp(px, ivec2(0), ivec2(pc.b.xy) - 1), 0).r;
    if (depth <= 0.0) return 1e6; // the sky
    const vec4 p = pc.inverse_view_projection * vec4((vec2(px) + 0.5) / pc.b.xy * 2.0 - 1.0, depth, 1.0);
    return length(p.xyz / p.w);
}
float blur_amount(float distance) {
    float d = distance - pc.a.x;
    if (d < 0.0 && pc.a.w < 0.5) d = 0.0; // only what is behind the focus
    // past the sharp range the blur grows over half the focus distance (+ 2 m): far scenery is fully blurred, near things gently
    return clamp((abs(d) - pc.a.y) / (0.5 * pc.a.x + 2.0), 0.0, 1.0);
}

void main() {
    const int stage = int(pc.b.z + 0.5);
    if (stage == 0) {
        const ivec2 px = ivec2(gl_FragCoord.xy) * 2;
        const vec3 colour = texture(source, (vec2(px) + 1.0) / pc.b.xy).rgb;
        const float amount = 0.25 * (blur_amount(distance_at(px)) + blur_amount(distance_at(px + ivec2(1, 0))) +
                                     blur_amount(distance_at(px + ivec2(0, 1))) + blur_amount(distance_at(px + ivec2(1, 1))));
        result = vec4(colour, amount);
        return;
    }
    if (stage == 1 || stage == 2) {
        const ivec2 px = ivec2(gl_FragCoord.xy), size = textureSize(source, 0);
        const vec4 centre = texelFetch(source, px, 0);
        const float half_radius = 0.5 * pc.a.z; // the largest radius in half-size texels
        const float radius = centre.a * half_radius;
        if (radius < 0.5) { result = centre; return; }
        const vec2 axis = stage == 1 ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
        const int taps = 10;
        vec3 sum = centre.rgb;
        float weights = 1.0;
        for (int k = 1; k <= taps; ++k) {
            const float o = radius * float(k) / float(taps);
            const float fall = 1.0 - 0.5 * float(k) / float(taps); // a soft-edged disc
            for (int side = -1; side <= 1; side += 2) {
                const vec2 uv = (gl_FragCoord.xy + axis * (o * float(side))) / vec2(size);
                const vec4 s = textureLod(source, uv, 0.0);
                // the sample counts where its own blur reaches this texel (a sharp sample does not spread into the blur round it)
                const float w = fall * clamp(s.a * half_radius - o + 1.0, 0.0, 1.0);
                sum += s.rgb * w;
                weights += w;
            }
        }
        result = vec4(sum / weights, centre.a);
        return;
    }
    // stage 3: over the full-size scene
    const ivec2 px = ivec2(gl_FragCoord.xy);
    const float amount = blur_amount(distance_at(px));
    const float alpha = clamp(amount * pc.a.z - 0.5, 0.0, 1.0); // blended in once its blur is over half a pixel
    if (alpha <= 0.0) discard;
    result = vec4(texture(source, gl_FragCoord.xy / pc.b.xy).rgb, alpha);
}
