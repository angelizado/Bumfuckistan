#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== lamp volume ==== the Graphics Overhaul's street lamps as a volume of light round the
// camera (vk_renderer.cpp fit_lamp_volume / record_lamp_volume; research/PERFORMANCE.md section 23): map.frag's world pixels read it
// (host_lamp_volume) where each used to loop over every lamp in reach. One triangle per layer (a height, pc.mode.x) of a 3D image
// 384 x 64 x 16: x = box x 192 + part x 64 + the cell along world x, y = the cell along world z. Drawn with the map layout: the
// frame block (set 1) is this frame's, with its lamps, their grid and the boxes.
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
layout(push_constant) uniform Push { mat4 view_projection; vec4 camera_position; uvec4 mode; uvec4 extra; } pc; // (the map layout's)
layout(location = 0) out vec4 result;

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy);
    const vec4 low = s3_frame.host_lamp_volume[px.x / 192];
    const int part = (px.x % 192) / 64;
    const vec3 q = low.xyz + (vec3(px.x % 64, pc.mode.x, px.y) + 0.5) / low.w; // the cell's centre
    const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    vec3 a = vec3(0.0), d = vec3(0.0), behind_plus = vec3(0.0), behind_minus = vec3(0.0);
    uvec2 lamps = host_lamp_cell(q) & s3_frame.host_lamp_volume_mask.xy;
    while ((lamps.x | lamps.y) != 0u) {
        const int i = host_next_light(lamps);
        vec3 l;
        const float reach = host_lamp_reach(i, q, l);
        if (reach <= 0.0) continue;
        const vec3 colour = host_lamp_colour(i, lamp_base) * reach;
        const float w = dot(colour, vec3(0.2126, 0.7152, 0.0722));
        a += colour;
        d += w * l;
        behind_plus += w * max(-(0.4 + l), vec3(0.0));  // what the +axis normals' lamps behind take off (map.frag adds it back)
        behind_minus += w * max(-(0.4 - l), vec3(0.0)); // the -axis normals'
    }
    a *= 0.4 / 1.4;
    d /= 1.4;
    behind_plus /= 1.4;
    behind_minus /= 1.4;
    result = part == 0 ? vec4(a, d.x) : part == 1 ? vec4(d.yz, behind_plus.xy) : vec4(behind_plus.z, behind_minus);
}
