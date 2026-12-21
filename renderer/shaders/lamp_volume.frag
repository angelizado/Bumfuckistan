#version 450
#extension GL_GOOGLE_include_directive : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== lamp volume ==== the Graphics Overhaul's street lamps as a volume of light round the
// camera (vk_renderer.cpp fit_lamp_volume / record_lamp_volume; research/PERFORMANCE.md section 23): map.frag's world pixels read it
// (host_lamp_volume) where each used to loop over every lamp in reach. One triangle per layer (a height, lamp_volume.vert) of a 3D
// image 128 x 64 x 96: x = box x 64 + the cell along world x, y = the cell along world z, z = part x 16 + the layer; the six
// parts are this shader's six targets (16 of the image's layers each): three for the world's pixels, three for the far lamps of
// the skater and what else moves (map.frag host_lamp_far). Drawn with the map layout: the frame block
// (set 1) is this frame's, with its lamps, their grid and the boxes.
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
layout(location = 0) flat in int layer;
layout(location = 0) out vec4 part_a; // A.rgb, D.x
layout(location = 1) out vec4 part_b; // D.yz, K+.xy
layout(location = 2) out vec4 part_c; // K+.z, K-.xyz
layout(location = 3) out vec4 part_d; // the far lamps (s3_frame.host_lamp_far): sum colour x reach, S.x
layout(location = 4) out vec4 part_e; // S.yz, Q.xx, Q.yy
layout(location = 5) out vec4 part_f; // Q.xy, Q.yz, Q.zx

void main() {
    const ivec2 px = ivec2(gl_FragCoord.xy);
    const vec4 low = s3_frame.host_lamp_volume[px.x / 64];
    const vec3 q = low.xyz + (vec3(px.x % 64, layer, px.y) + 0.5) / low.w; // the cell's centre
    // only where it is read: the lamp grid's cells with many lamps and two rings round them (vk_renderer.cpp fit_lamp_volume)
    const ivec2 cell = ivec2(floor((q.xz - s3_frame.host_lamp_grid.xy) * s3_frame.host_lamp_grid.z));
    if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, ivec2(32))) ||
        ((s3_frame.host_lamp_filled[cell.y >> 2][cell.y & 3] >> uint(cell.x)) & 1u) == 0u) {
        part_a = part_b = part_c = part_d = part_e = part_f = vec4(0.0);
        return;
    }
    const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    vec3 a = vec3(0.0), d = vec3(0.0), behind_plus = vec3(0.0), behind_minus = vec3(0.0);
    vec3 far_a = vec3(0.0), far_s = vec3(0.0), far_q = vec3(0.0), far_cross = vec3(0.0);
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
        if ((((i < 32 ? s3_frame.host_lamp_far.x : s3_frame.host_lamp_far.y) >> uint(i & 31)) & 1u) == 0u) continue;
        far_a += colour;
        far_s += w * l;
        far_q += w * (1.5 * l * l - 0.5);
        far_cross += w * 1.5 * l * l.yzx;
    }
    a *= 0.4 / 1.4;
    d /= 1.4;
    behind_plus /= 1.4;
    behind_minus /= 1.4;
    part_a = vec4(a, d.x);
    part_b = vec4(d.yz, behind_plus.xy);
    part_c = vec4(behind_plus.z, behind_minus);
    part_d = vec4(far_a, far_s.x);
    part_e = vec4(far_s.yz, far_q.xy);
    part_f = vec4(far_cross, 0.0);
}
