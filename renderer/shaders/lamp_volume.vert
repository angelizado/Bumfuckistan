#version 450
#extension GL_ARB_shader_viewport_layer_array : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST ==== lamp volume ==== (lamp_volume.frag; vk_renderer.cpp record_lamp_volume) one triangle over each layer of the volume's
// image in a single draw: an instance a layer.
layout(location = 0) flat out int layer;
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
    gl_Layer = gl_InstanceIndex;
    layer = gl_InstanceIndex;
}
