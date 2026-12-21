// SPDX-License-Identifier: GPL-3.0-only
// HOST mod Street Lamps: one lamp's light at a point (after frame_block.glsl), as map.frag's per-pixel loops and lamp_volume.frag's
// volume both take it. Moved out of map.frag unchanged (2026-12-20).
vec3 host_source_colour(vec3 original, vec4 temperature) {
    return temperature.w == 0.0 ? original : temperature.rgb * dot(original, vec3(0.2126, 0.7152, 0.0722));
}

// How much light the custom sky gives against the retail day: its sky (the upper hemisphere's median) at its scale over the retail
// sky level 0.35, 0.02..1. A night sky (or Sky Brightness turned down) darkens the scene; a day sky leaves it as it is.
float host_sky_level() {
    return clamp(s3_frame.host_light.z * s3_frame.host_sky_sun.w / 0.35, 0.02, 1.0);
}
// HOST mod Street Lamps: how lit they are, 0..1. Auto: lit while a custom sky's light level (host_sky_level) is below dusk, fully
// from 0.25 down, off from 0.5 up; the retail sky is day (off). On: always.
float host_lamp_strength() {
    const float mode = s3_frame.host_lamp_params.y;
    if (mode == 0.0 || (s3_frame.host_lamp_params.x == 0.0 && s3_frame.host_lamp_params.w == 0.0)) return 0.0;
    if (mode == 2.0) return 1.0;
    return s3_frame.host_sky.x != 0.0 ? 1.0 - smoothstep(0.25, 0.5, host_sky_level()) : 0.0;
}
// How lit lamp i is: a custom map's Blender light lit day and night (host_lamp_colours bit 30, HostLampStyle::day) fully, whatever
// the Street Lamps setting; every other lamp as the street lamps (host_lamp_strength).
float host_lamp_level(int i) {
    return (s3_frame.host_lamp_colours[i >> 2][i & 3] & (1u << 30)) != 0u ? 1.0 : host_lamp_strength();
}
// Visit the same lamps in the same order as the full list.
int host_next_light(inout uvec2 mask) {
    if (mask.x != 0u) {
        const int i = findLSB(mask.x);
        mask.x &= mask.x - 1u;
        return i;
    }
    const int i = findLSB(mask.y);
    mask.y &= mask.y - 1u;
    return i + 32;
}
vec3 unpack_lamp_colour(uint colour) {
    return vec3(uvec3(colour, colour >> 9, colour >> 18) & 511u) / 511.0;
}
vec3 host_lamp_colour(int i, vec3 fallback) {
    const uint colour = s3_frame.host_lamp_colours[i >> 2][i & 3];
    return (colour & (1u << 27)) != 0u ? unpack_lamp_colour(colour) : fallback;
}
// Lamp i's light reaching p before any facing (0 = out of its range or cone), and the direction to it, at its level (day / night:
// host_lamp_level).
// A custom map's Blender light (bit 31, HostLampStyle::physical; debug_viewer.cpp custom_map_lamp) is lit as Blender lights it: an
// inverse square softened only by its own size (a point / spot light's Radius), a spot light's cone edge softened by its Spot
// Blend, and an area light (form 2) as a flat emitter: the light of its whole rectangle (its half width and half height round the
// light's direction, host_lamp_shapes; Lambert's polygon formula below), to its front only. HOST (not retail data).
float host_lamp_reach(int i, vec3 p, out vec3 l) {
    const vec4 dir = s3_frame.host_lamp_dirs[i];
    const bool spot = dir.w > -0.5;
    const float size = spot ? length(dir.xyz) : -dir.w - 1.0;
    const uint bits = s3_frame.host_lamp_colours[i >> 2][i & 3];
    const uint form = (bits >> 28) & 3u;
    const uint packed_range = (s3_frame.host_lamp_ranges[i >> 4][(i >> 2) & 3] >> (8 * (i & 3))) & 255u;
    const float range = packed_range != 0u ? 0.5 * float(packed_range) : (spot ? 70.0 : 30.0) * size;
    vec3 to = s3_frame.host_lamps[i].xyz - p;
    const vec3 axis = dir.xyz / size;
    if ((bits & (1u << 31)) != 0u) {
        const vec4 shape = s3_frame.host_lamp_shapes[i];
        if (form == 2u) {
            // An area light: Lambert's formula for a flat uniform emitter, exact for any size and distance (user report
            // 2026-11-28: a 25 m strip lit from its nearest point came out about 2.4 x Blender's at 6 m). F = 1/2 sum over the
            // rectangle's edges of (the angle the edge subtends) x (the unit normal of the plane through p and the edge): a
            // surface at p facing n takes L dot(n, F), L the emitter's radiance; |F| is the most (facing F), the light's
            // direction F / |F|. The weight w is 4 x P / 1000 (debug_viewer.cpp custom_map_lamp: on its axis, far off, a flat
            // emitter gives 4 x a point light of the same Power), and far off |F| = area / d^2, so w |F| / area is the far
            // field's w / d^2 (the point lights' calibration). Behind its plane nothing (Blender's area light shines one way).
            if (dot(to, axis) >= 0.0) { l = vec3(0.0); return 0.0; }
            const float half_u = length(shape.xyz);
            const vec3 u = half_u > 1e-6 ? shape.xyz / half_u : vec3(1.0, 0.0, 0.0);
            const vec3 v = normalize(cross(axis, u));
            const vec3 nearest = to + u * clamp(dot(-to, u), -half_u, half_u) + v * clamp(dot(-to, v), -shape.w, shape.w);
            const float d2 = dot(nearest, nearest);
            if (d2 > range * range) { l = vec3(0.0); return 0.0; }
            const vec3 eu = u * half_u, ev = v * shape.w;
            const vec3 c0 = normalize(to - eu - ev), c1 = normalize(to + eu - ev), c2 = normalize(to + eu + ev), c3 = normalize(to - eu + ev);
            vec3 f = vec3(0.0);
            const vec3 a[4] = vec3[4](c0, c1, c2, c3);
            for (int k = 0; k < 4; ++k) {
                const vec3 e = cross(a[k], a[(k + 1) & 3]);
                const float sine = length(e);
                if (sine > 1e-7) f += e * (atan(sine, dot(a[k], a[(k + 1) & 3])) / sine);
            }
            f *= 0.5;
            if (dot(f, to) < 0.0) f = -f; // the corners' winding: F points toward the light
            const float amount = length(f);
            if (amount <= 0.0) { l = vec3(0.0); return 0.0; }
            l = f / amount;
            const float x = d2 / (range * range);
            const float window = (1.0 - x * x) * (1.0 - x * x);
            return window * s3_frame.host_lamps[i].w * amount / max(4.0 * half_u * shape.w, 1e-6) * host_lamp_level(i);
        }
        float beam = 1.0;
        const float d2 = dot(to, to);
        if (d2 > range * range) { l = vec3(0.0); return 0.0; }
        l = to * inversesqrt(max(d2, 1e-6));
        if (spot) beam = smoothstep(dir.w, mix(dir.w, 1.0, max(shape.w, 0.01)), dot(-l, axis));
        const float x = d2 / (range * range);
        const float window = (1.0 - x * x) * (1.0 - x * x);
        return window * beam * s3_frame.host_lamps[i].w / (d2 + size * size) * host_lamp_level(i);
    }
    // A tube lights from the closest point along its length instead of from its centre.
    if (form == 3u) to += axis * clamp(dot(-to, axis), -size, size);
    const float d2 = dot(to, to);
    if (d2 > range * range) { l = vec3(0.0); return 0.0; }
    l = to * inversesqrt(max(d2, 1e-6));
    float beam = 1.0;
    float falloff = 1.0 / (d2 + 16.0 * size * size);
    if (form == 2u) {
        // Broad front hemisphere with a soft near-field rolloff.
        beam = max(dot(-l, axis), 0.0);
        falloff = 0.22 / (d2 + 2.25 * size * size);
    } else if (form == 3u) {
        falloff = 0.16 / (d2 + size * size);
    } else if (spot) {
        float cosine = dot(-l, axis);
        if (form == 1u && cosine > 0.0) {
            // Widen the horizontal axis into an elliptical wash.
            const vec3 up = abs(axis.y) > 0.96 ? vec3(0, 0, 1) : vec3(0, 1, 0);
            const float lateral = dot(l, normalize(cross(axis, up)));
            const float off_axis = max(0.0, 1.0 - cosine * cosine - 0.79 * lateral * lateral);
            cosine *= inversesqrt(cosine * cosine + off_axis);
        }
        beam = smoothstep(dir.w, mix(dir.w, 1.0, form == 1u ? 0.58 : 0.35), cosine);
        falloff = 0.004 / (1.0 + d2 / (625.0 * size * size));
    }
    const float x = d2 / (range * range);
    const float window = (1.0 - x * x) * (1.0 - x * x);
    return window * beam * s3_frame.host_lamps[i].w * falloff * host_lamp_level(i);
}
// The lamps whose light reaches p's cell of the frame's grid (vk_renderer.cpp build_lamp_grid: a superset, by x / z).
uvec2 host_lamp_cell(vec3 p) {
    const vec4 grid = s3_frame.host_lamp_grid;
    if (grid.z <= 0.0) return uvec2(0u);
    const vec2 cell = floor((p.xz - grid.xy) * grid.z);
    if (any(lessThan(cell, vec2(0.0))) || any(greaterThanEqual(cell, vec2(32.0)))) return uvec2(0u);
    return s3_frame.host_lamp_cells[int(cell.y) * 32 + int(cell.x)].xy;
}
