# SPDX-License-Identifier: GPL-3.0-only
# ==== blend export ==== (research/DEMO_BLEND_EXPORT.md) Skate 3 Community Edition's demo export, assembled in Blender.
# The game (--export-blend DIR) writes DIR/scene.json, world/*.bin, textures/*.png, skater.bin + skater.pc2, then runs:
#   blender -b --factory-startup --python assemble_demo.py -- DIR NAME
# and this writes DIR/NAME.blend: the drawn world (World, World (far), Sky), the player moved by its baked positions (a Mesh Cache
# modifier on skater.pc2), the game's camera keyed on every frame, a sun along the game's sun. Positions are already in Blender's axes.
# The world's look: each surface shines with its own colour x its lightmap (the game lights it with its lightmaps, not with lamps);
# "S3 World Light" (a node group) scales all of them at once. Lines starting S3BLEND are read by the game.
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

# The exposure on the world's lightmapped light before the game's tone curve ("S3 World Light"), per game: tuned on frames of the
# game's own video (Skate 2's exposure meters itself in the game; this is its level in daylight). Skate 1 has no tone curve.
WORLD_LIGHT = {"skate3": 0.70, "skate2": 1.25}  # x "S3 Exposure" (University: 2.5; Skate 2 meters about 1 .. 2)
GAME = "skate3"
# Skate 1's distance fog (its common_defines.h Fog / PS_Fog_Tone, the values on most materials, read from the disc's skater.vlt):
# f = min(saturate(((d - 70) x 0.001))^0.7, 0.45), the colour mixed toward (0.713, 0.767, 0.897) on screen, before the exposure
SKATE1_FOG = (70.0, 0.001, 0.45, 0.7)
SKATE1_FOG_COLOUR = (0.713, 0.767, 0.897)
# The skater is shaded by the game's own character lighting, rebuilt as the node group "S3 Character Shading" (map.frag's native
# character programs, research/DEMO_BLEND_EXPORT.md 0): Lambert from the sun, (1, 0.95, 0.9), plus the sky's SH ambient
# 0.3 + 0.2 up + 0.3 along the game's +z + 0.01 x, times the clothes' colour, times 3 (the scene exposure 2.5 x the cloth's 1.2),
# then the game's tone curve sqrt(2t - t^2), t = min(x, 1). Matte (the game's cloth sheen is faint); Blender's lamps do not change it.
CHARACTER_EXPOSURE = 3.0
UNIVERSITY_SUN = (-0.604, -0.318, 0.731)  # toward the sun, Blender axes (University's authored character sun)


def say(text):
    print("S3BLEND " + text, flush=True)


def read_mesh(path):
    with open(path, "rb") as f:
        if f.read(8) != b"S3BXMSH1":
            raise ValueError("not a mesh file: " + path)
        nv, nt = np.frombuffer(f.read(8), np.uint32)
        nv, nt = int(nv), int(nt)
        pos = np.frombuffer(f.read(nv * 12), np.float32).reshape(nv, 3)
        uv0 = np.frombuffer(f.read(nv * 8), np.float32).reshape(nv, 2)
        uv1 = np.frombuffer(f.read(nv * 8), np.float32).reshape(nv, 2)
        corners = np.frombuffer(f.read(nt * 12), np.uint32)
        material = np.frombuffer(f.read(nt * 4), np.uint32)
    if len(material) != nt:
        raise ValueError("short mesh file: " + path)
    return pos, uv0, uv1, corners, material


def build_mesh(name, pos, uv0, uv1, corners, material, materials, slot_of):
    me = bpy.data.meshes.new(name)
    nv, nt = len(pos), len(material)
    me.vertices.add(nv)
    me.vertices.foreach_set("co", pos.ravel())
    me.loops.add(nt * 3)
    me.loops.foreach_set("vertex_index", corners.astype(np.int32))
    me.polygons.add(nt)
    me.polygons.foreach_set("loop_start", np.arange(0, nt * 3, 3, dtype=np.int32))
    for layer_name, uv in (("UV0", uv0), ("Lightmap", uv1)):
        layer = me.uv_layers.new(name=layer_name)
        layer.data.foreach_set("uv", uv[corners].ravel())
    used, slots = np.unique(material, return_inverse=True)
    for g in used:
        me.materials.append(slot_of(int(g)))
    me.polygons.foreach_set("material_index", slots.astype(np.int32))
    me.update(calc_edges=True)
    me.validate(verbose=False)
    return me


def light_group(name="S3 World Light", value=None):
    g = bpy.data.node_groups.get(name)
    if g:
        return g
    g = bpy.data.node_groups.new(name, "ShaderNodeTree")
    if hasattr(g, "interface"):
        g.interface.new_socket("Light", in_out="OUTPUT", socket_type="NodeSocketFloat")
    else:
        g.outputs.new("NodeSocketFloat", "Light")
    out = g.nodes.new("NodeGroupOutput")
    v = g.nodes.new("ShaderNodeValue")
    v.label = "The game's exposure"
    v.outputs[0].default_value = WORLD_LIGHT.get(GAME, WORLD_LIGHT["skate3"]) if value is None else value
    g.links.new(v.outputs[0], out.inputs[0])
    return g


def socket(g, name, in_out, kind):
    if hasattr(g, "interface"):
        g.interface.new_socket(name, in_out=in_out, socket_type=kind)
    else:
        (g.inputs if in_out == "INPUT" else g.outputs).new(kind, name)


def character_group(sun):
    g = bpy.data.node_groups.get("S3 Character Shading")
    if g:
        return g
    g = bpy.data.node_groups.new("S3 Character Shading", "ShaderNodeTree")
    socket(g, "Color", "INPUT", "NodeSocketColor")
    socket(g, "Shader", "OUTPUT", "NodeSocketShader")
    n, l = g.nodes, g.links

    def node(kind, x, y, **props):
        k = n.new(kind)
        k.location = (x, y)
        for a, v in props.items():
            setattr(k, a, v)
        return k

    gi, go = node("NodeGroupInput", -1200, 0), node("NodeGroupOutput", 900, 0)
    geo = node("ShaderNodeNewGeometry", -1200, -300)
    sun_v = node("ShaderNodeCombineXYZ", -1000, -500, label="Sun direction (toward the sun)")
    d = Vector(sun or UNIVERSITY_SUN).normalized()
    for i in range(3):
        sun_v.inputs[i].default_value = d[i]
    ndl = node("ShaderNodeVectorMath", -800, -300, operation="DOT_PRODUCT")
    l.new(geo.outputs["Normal"], ndl.inputs[0]); l.new(sun_v.outputs[0], ndl.inputs[1])
    lit = node("ShaderNodeMath", -600, -300, operation="MAXIMUM")
    lit.inputs[1].default_value = 0.0
    l.new(ndl.outputs["Value"], lit.inputs[0])
    sun_c = node("ShaderNodeCombineXYZ", -600, -500, label="Sun colour")
    for i, v in enumerate((1.0, 0.95, 0.9)):
        sun_c.inputs[i].default_value = v
    sun_term = node("ShaderNodeVectorMath", -400, -350, operation="SCALE")
    l.new(sun_c.outputs[0], sun_term.inputs[0]); l.new(lit.outputs[0], sun_term.inputs["Scale"])
    nxyz = node("ShaderNodeSeparateXYZ", -1000, -150)
    l.new(geo.outputs["Normal"], nxyz.inputs[0])
    amb = None  # the sky: 0.3 + 0.2 N.up + 0.3 N.(game +z = Blender -y) + 0.01 N.x
    for axis, weight, y in ((2, 0.2, 0), (1, -0.3, -80), (0, 0.01, -160)):
        m = node("ShaderNodeMath", -800, y, operation="MULTIPLY_ADD", label="Sky ambient")
        l.new(nxyz.outputs[axis], m.inputs[0])
        m.inputs[1].default_value = weight
        if amb is None:
            m.inputs[2].default_value = 0.3
        else:
            l.new(amb.outputs[0], m.inputs[2])
        amb = m
    amb_pos = node("ShaderNodeMath", -600, -80, operation="MAXIMUM")
    amb_pos.inputs[1].default_value = 0.0
    l.new(amb.outputs[0], amb_pos.inputs[0])
    light = node("ShaderNodeVectorMath", -200, -200, operation="ADD")
    l.new(sun_term.outputs[0], light.inputs[0]); l.new(amb_pos.outputs[0], light.inputs[1])
    lit_colour = node("ShaderNodeVectorMath", 0, 0, operation="MULTIPLY")
    l.new(gi.outputs["Color"], lit_colour.inputs[0]); l.new(light.outputs[0], lit_colour.inputs[1])
    exposure = node("ShaderNodeValue", 0, -250, label="Game exposure (2.5 x 1.2)")
    exposure.outputs[0].default_value = CHARACTER_EXPOSURE
    xe = node("ShaderNodeVectorMath", 200, 0, operation="SCALE")
    l.new(lit_colour.outputs[0], xe.inputs[0]); l.new(exposure.outputs[0], xe.inputs["Scale"])
    tone = node("ShaderNodeGroup", 650, 0)
    tone.node_tree = tone_group()
    l.new(xe.outputs[0], tone.inputs["Light"])
    l.new(tone.outputs[0], go.inputs["Shader"])
    return g


def exposure_group():
    """The world's exposure of every frame (FrameParams::world_exposure x the player's exposure setting; Skate 1 / 2 meter theirs),
    keyed on its Value node by main()."""
    g = bpy.data.node_groups.get("S3 Exposure")
    if g:
        return g
    g = bpy.data.node_groups.new("S3 Exposure", "ShaderNodeTree")
    socket(g, "Exposure", "OUTPUT", "NodeSocketFloat")
    out = g.nodes.new("NodeGroupOutput")
    v = g.nodes.new("ShaderNodeValue")
    v.label, v.name = "The game's exposure (keyed every frame)", "exposure"
    v.outputs[0].default_value = 1.0
    g.links.new(v.outputs[0], out.inputs[0])
    return g


def skate2_fog_group():
    """Skate 2's fog at the camera on every frame (map.frag s2_fog: f = clamp(d k1.x + k1.y, 0, 1)^k1.z; the light before the tone
    becomes light x (colour.a f + 1) + colour.rgb f), its seven values keyed by main()."""
    g = bpy.data.node_groups.get("S3 Skate 2 Fog")
    if g:
        return g
    g = bpy.data.node_groups.new("S3 Skate 2 Fog", "ShaderNodeTree")
    socket(g, "Light", "INPUT", "NodeSocketVector")
    socket(g, "Light", "OUTPUT", "NodeSocketVector")
    n, l = g.nodes, g.links
    gi, go = n.new("NodeGroupInput"), n.new("NodeGroupOutput")
    vals = []
    for i, name in enumerate(("k1x", "k1y", "k1z", "r", "g", "b", "a")):
        v = n.new("ShaderNodeValue")
        v.name = v.label = name
        v.location = (-600, -i * 90)
        vals.append(v.outputs[0])
    cam = n.new("ShaderNodeCameraData")
    m = lambda op, a, b: _math(n, l, op, a, b)
    f = m("POWER", m("MINIMUM", m("MAXIMUM", m("MULTIPLY_ADD_", cam.outputs["View Distance"], (vals[0], vals[1])), 0.0), 1.0), vals[2])
    colour = n.new("ShaderNodeCombineXYZ")
    for i in range(3):
        l.new(vals[3 + i], colour.inputs[i])
    keep = m("ADD", m("MULTIPLY", vals[6], f), 1.0)
    a = n.new("ShaderNodeVectorMath"); a.operation = "SCALE"
    l.new(gi.outputs["Light"], a.inputs[0]); l.new(keep, a.inputs["Scale"])
    b = n.new("ShaderNodeVectorMath"); b.operation = "SCALE"
    l.new(colour.outputs[0], b.inputs[0]); l.new(f, b.inputs["Scale"])
    c = n.new("ShaderNodeVectorMath"); c.operation = "ADD"
    l.new(a.outputs[0], c.inputs[0]); l.new(b.outputs[0], c.inputs[1])
    l.new(c.outputs[0], go.inputs["Light"])
    go.location = (600, 0)
    return g


def _math(nodes, links, op, a, b):
    """A Math node in a group: a, b sockets or numbers. MULTIPLY_ADD_ takes b = (multiplier, addend)."""
    k = nodes.new("ShaderNodeMath")
    k.operation = "MULTIPLY_ADD" if op == "MULTIPLY_ADD_" else op
    ins = [a] + (list(b) if op == "MULTIPLY_ADD_" else [b])
    for i, v in enumerate(ins):
        if isinstance(v, (int, float)):
            k.inputs[i].default_value = v
        else:
            links.new(v, k.inputs[i])
    return k.outputs[0]


def tone_group():
    """The game's tone curve (map.frag tone_out, then the post pass's 1.41): the screen shows sqrt(2t - t^2), t = min(light, 1).
    Blender's Standard view takes the power 1/2.2 itself, so this emits (2t - t^2)^1.1."""
    g = bpy.data.node_groups.get("S3 Tone")
    if g:
        return g
    g = bpy.data.node_groups.new("S3 Tone", "ShaderNodeTree")
    socket(g, "Light", "INPUT", "NodeSocketVector")
    socket(g, "Shader", "OUTPUT", "NodeSocketShader")
    n, l = g.nodes, g.links
    gi, go = n.new("NodeGroupInput"), n.new("NodeGroupOutput")
    lo = n.new("ShaderNodeVectorMath"); lo.operation = "MAXIMUM"; lo.inputs[1].default_value = (0.0, 0.0, 0.0)
    t = n.new("ShaderNodeVectorMath"); t.operation = "MINIMUM"; t.inputs[1].default_value = (1.0, 1.0, 1.0)
    two_minus = n.new("ShaderNodeVectorMath"); two_minus.operation = "SUBTRACT"; two_minus.inputs[0].default_value = (2.0, 2.0, 2.0)
    curve = n.new("ShaderNodeVectorMath"); curve.operation = "MULTIPLY"; curve.label = "2t - t^2"
    gamma = n.new("ShaderNodeGamma"); gamma.inputs["Gamma"].default_value = 1.1
    glow = n.new("ShaderNodeEmission")
    l.new(gi.outputs["Light"], lo.inputs[0]); l.new(lo.outputs[0], t.inputs[0]); l.new(t.outputs[0], two_minus.inputs[1])
    l.new(t.outputs[0], curve.inputs[0]); l.new(two_minus.outputs[0], curve.inputs[1]); l.new(curve.outputs[0], gamma.inputs["Color"])
    l.new(gamma.outputs[0], glow.inputs["Color"]); l.new(glow.outputs[0], go.inputs["Shader"])
    for k, x in zip((gi, lo, t, two_minus, curve, gamma, glow, go), range(0, 1600, 200)):
        k.location = (x, 0)
    return g


def image(folder, rel, cache, raw=False):
    """raw: the texels as numbers (Non-Color), for the lightmap channels, Skate 2's chromaticity and sky, Skate 1's ramp."""
    if not rel:
        return None
    key = rel + ("#raw" if raw else "")
    if key not in cache:
        path = os.path.join(folder, rel)
        cache[key] = bpy.data.images.load(path, check_existing=False) if os.path.isfile(path) else None
        if cache[key]:  # the game's alpha is often a mask (gloss, specular), not coverage: never multiply the colour by it
            cache[key].alpha_mode = "CHANNEL_PACKED"
            if raw:
                cache[key].colorspace_settings.name = "Non-Color"
    return cache[key]


class Nodes:
    """A material's node tree with short helpers."""
    def __init__(self, nt):
        self.nt, self.x = nt, -900

    def new(self, kind, **props):
        k = self.nt.nodes.new(kind)
        k.location = (self.x, -len(self.nt.nodes) * 40)
        self.x += 60
        for a, v in props.items():
            setattr(k, a, v)
        return k

    def link(self, a, b):
        self.nt.links.new(a, b)

    def tex(self, img, uv_map, extension=None):
        uv = self.new("ShaderNodeUVMap", uv_map=uv_map)
        t = self.new("ShaderNodeTexImage", image=img)
        if extension:
            t.extension = extension
        self.link(uv.outputs[0], t.inputs[0])
        return t

    def vmath(self, op, a, b=None):
        k = self.new("ShaderNodeVectorMath", operation=op)
        for i, v in enumerate((a, b)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                k.inputs[i].default_value = (v, v, v)
            elif isinstance(v, tuple):
                k.inputs[i].default_value = v
            else:
                self.link(v, k.inputs[i])
        return k.outputs[0]

    def math(self, op, a, b=None):
        k = self.new("ShaderNodeMath", operation=op)
        for i, v in enumerate((a, b)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                k.inputs[i].default_value = v
            else:
                self.link(v, k.inputs[i])
        return k.outputs[0]

    def channel(self, tex, channel):
        """A Skate 1 / 2 lightmap texel's selected channel (3: the grey of r g b, map.frag host_foreign_lightmap)."""
        sep = self.new("ShaderNodeSeparateColor")
        self.link(tex.outputs["Color"], sep.inputs[0])
        if channel < 3:
            return sep.outputs[channel]
        grey = self.new("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        self.link(tex.outputs["Color"], grey.inputs[0])
        grey.inputs[1].default_value = (0.33, 0.34, 0.33)
        return grey.outputs["Value"]

    def group(self, tree):
        k = self.new("ShaderNodeGroup")
        k.node_tree = tree
        return k

    def emit(self, colour):
        e = self.new("ShaderNodeEmission")
        self.link(colour, e.inputs["Color"])
        return e.outputs[0]

    def scaled(self, v, *factors):
        """v x each factor (sockets or numbers)."""
        for f in factors:
            k = self.new("ShaderNodeVectorMath", operation="SCALE")
            self.link(v, k.inputs[0])
            if isinstance(f, (int, float)):
                k.inputs["Scale"].default_value = f
            else:
                self.link(f, k.inputs["Scale"])
            v = k.outputs[0]
        return v

    def exposure(self):
        return self.group(exposure_group()).outputs[0]

    def toned(self, light):
        t = self.group(tone_group())
        self.link(light, t.inputs["Light"])
        return t.outputs[0]


def world_surface(m, folder, images, nodes, colour):
    """A world material's light as the game makes it, by game (research/DEMO_BLEND_EXPORT.md 0)."""
    sky, foreign = m.get("sky"), m.get("foreign")
    if sky == "skate2":  # map.frag's Skate 2 sky: (gradient + clouds - 0.5)^2 x 1.6, toned (the sun's glow table left out)
        grad = image(folder, m.get("albedo"), images, raw=True)
        clouds = image(folder, m.get("decal"), images, raw=True)
        g = nodes.tex(grad, "UV0").outputs["Color"] if grad else (0.5, 0.6, 0.8)
        d = nodes.tex(clouds, "UV0").outputs["Color"] if clouds else 0.5
        sum_ = nodes.vmath("SUBTRACT", nodes.vmath("ADD", g, d), 0.5)
        return nodes.toned(nodes.scaled(nodes.vmath("MULTIPLY", sum_, sum_), 1.6, nodes.exposure()))
    if sky == "skate1" and colour:  # Skate 1's sky: its picture x the frame's exposure, on screen as it is
        return nodes.emit(nodes.scaled(colour, nodes.math("POWER", nodes.exposure(), 2.2)))
    if sky or not colour:  # Skate 3's sky (its picture as it is), or a surface without a colour texture
        return nodes.emit(colour) if colour else nodes.emit(nodes.vmath("ADD", (0.5, 0.5, 0.5), 0.0))
    world_light = nodes.math("MULTIPLY", nodes.group(light_group()).outputs[0], nodes.exposure())
    if foreign and foreign.get("kind") == "skate1":
        # Skate 1 (GetLightMap): the lightmap channel picks a colour off a 32-texel ramp, x the ramp's alpha x 4; the programs put
        # diffuse x that on screen with no tone curve
        lmt = image(folder, m.get("lightmap"), images, raw=True)
        ramp = image(folder, foreign.get("texture"), images, raw=True)
        shown = image(folder, m.get("albedo"), images, raw=True)  # Skate 1 mixes on screen values
        if lmt and ramp and shown:
            sel = nodes.channel(nodes.tex(lmt, "Lightmap"), foreign.get("channel", 0))
            at = nodes.new("ShaderNodeCombineXYZ")
            nodes.link(sel, at.inputs[0]); at.inputs[1].default_value = 0.5
            rt = nodes.new("ShaderNodeTexImage", image=ramp, extension="EXTEND")
            nodes.link(at.outputs[0], rt.inputs[0])
            lm_col = nodes.scaled(rt.outputs["Color"], nodes.math("MULTIPLY", rt.outputs["Alpha"], 4.0))
            screen = nodes.vmath("MULTIPLY", nodes.tex(shown, "UV0").outputs["Color"], lm_col)
            cam = nodes.new("ShaderNodeCameraData")
            near, taper, most, power = SKATE1_FOG
            fog = nodes.math("MINIMUM", nodes.math("POWER", nodes.math("MINIMUM", nodes.math("MAXIMUM", nodes.math("MULTIPLY",
                  nodes.math("SUBTRACT", cam.outputs["View Distance"], near), taper), 0.0), 1.0), power), most)
            mix = nodes.new("ShaderNodeMix", data_type="RGBA")
            nodes.link(fog, mix.inputs[0]); nodes.link(screen, mix.inputs[6]); mix.inputs[7].default_value = SKATE1_FOG_COLOUR + (1.0,)
            gamma = nodes.new("ShaderNodeGamma"); gamma.inputs["Gamma"].default_value = 2.2
            nodes.link(nodes.scaled(mix.outputs[2], nodes.exposure()), gamma.inputs["Color"])
            return nodes.emit(gamma.outputs[0])
        return nodes.emit(colour)
    if foreign and foreign.get("kind") == "skate2":
        # Skate 2: the light = the lightmap channel^2 x the chromaticity texture x 4.5 (Skate 2's environment programs), toned
        lmt = image(folder, m.get("lightmap"), images, raw=True)
        chroma = image(folder, foreign.get("texture"), images, raw=True)
        if lmt:
            sel = nodes.channel(nodes.tex(lmt, "Lightmap"), foreign.get("channel", 0))
            light = nodes.math("MULTIPLY", sel, sel)
            c = nodes.tex(chroma, "Lightmap").outputs["Color"] if chroma else (1.0, 1.0, 1.0)
            l2 = nodes.vmath("SCALE", c, None)
            nodes.link(nodes.math("MULTIPLY", light, 4.5), l2.node.inputs["Scale"])
            lit = nodes.vmath("MULTIPLY", colour, l2)
            xe = nodes.vmath("SCALE", lit, None)
            nodes.link(world_light, xe.node.inputs["Scale"])
            fog = nodes.group(skate2_fog_group())
            nodes.link(xe, fog.inputs["Light"])
            return nodes.toned(fog.outputs["Light"])
        return nodes.emit(colour)
    lightmap = image(folder, m.get("lightmap"), images)
    if not lightmap:  # the game shows a surface without a lightmap as its colour
        return nodes.emit(colour)
    # Skate 3: colour^2 x lightmap^2 (sRGB textures are about that) x the exposure, toned
    lit = nodes.vmath("MULTIPLY", colour, nodes.tex(lightmap, "Lightmap").outputs["Color"])
    xe = nodes.vmath("SCALE", lit, None)
    nodes.link(world_light, xe.node.inputs["Scale"])
    return nodes.toned(xe)


def make_material(m, folder, images, sun=None):
    mat = bpy.data.materials.new(m["name"][:60] or "material")
    if hasattr(mat, "use_nodes"):
        mat.use_nodes = True
    nt = mat.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    out.location = (900, 0)
    albedo = image(folder, m.get("albedo"), images)
    colour = alpha = None
    if albedo:
        uv = nt.nodes.new("ShaderNodeUVMap")
        uv.uv_map, uv.location = "UV0", (-700, 200)
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image, tex.location = albedo, (-450, 200)
        nt.links.new(uv.outputs[0], tex.inputs[0])
        colour, alpha = tex.outputs["Color"], tex.outputs["Alpha"]
    if m.get("player"):
        shade = nt.nodes.new("ShaderNodeGroup")
        shade.node_tree, shade.location = character_group(sun), (300, 0)
        if colour:
            nt.links.new(colour, shade.inputs["Color"])
        else:
            shade.inputs["Color"].default_value = (0.5, 0.5, 0.5, 1.0)
        surface = shade.outputs[0]
    else:
        surface = world_surface(m, folder, images, Nodes(nt), colour)
    mode = m.get("alpha_mode", 0)
    if alpha is not None and mode in (1, 2):
        mix = nt.nodes.new("ShaderNodeMixShader")
        mix.location = (650, 0)
        clear = nt.nodes.new("ShaderNodeBsdfTransparent")
        clear.location = (450, 150)
        factor = alpha
        if mode == 1:
            cut = nt.nodes.new("ShaderNodeMath")
            cut.operation, cut.location = "GREATER_THAN", (450, 300)
            cut.inputs[1].default_value = m.get("alpha_cutoff", 0.5)
            nt.links.new(alpha, cut.inputs[0])
            factor = cut.outputs[0]
        nt.links.new(factor, mix.inputs[0])
        nt.links.new(clear.outputs[0], mix.inputs[1])
        nt.links.new(surface, mix.inputs[2])
        surface = mix.outputs[0]
        if hasattr(mat, "surface_render_method"):
            mat.surface_render_method = "BLENDED" if mode == 2 else "DITHERED"
        elif hasattr(mat, "blend_method"):
            mat.blend_method = "BLEND" if mode == 2 else "CLIP"
    nt.links.new(surface, out.inputs["Surface"])
    mat.use_backface_culling = bool(m.get("culls_back"))
    return mat


def collection(name):
    c = bpy.data.collections.get(name)
    if not c:
        c = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    return c


def main():
    folder, name = sys.argv[sys.argv.index("--") + 1:][:2]
    with open(os.path.join(folder, "scene.json"), encoding="utf-8") as f:
        scene_data = json.load(f)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    frames = max(1, scene_data["frames"])
    scene.render.fps = scene_data["fps"]
    scene.frame_start, scene.frame_end = 1, frames
    if scene_data.get("width") and scene_data.get("height"):
        scene.render.resolution_x, scene.render.resolution_y = scene_data["width"], scene_data["height"]
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    world = bpy.data.worlds.new("S3 Sky light")
    scene.world = world
    if hasattr(world, "use_nodes"):
        world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.55, 0.62, 0.75, 1.0)
        bg.inputs["Strength"].default_value = 0.6

    materials = scene_data["materials"]
    global GAME
    kinds = {(m.get("foreign") or {}).get("kind") for m in materials} | {m.get("sky") for m in materials}
    GAME = "skate2" if "skate2" in kinds else "skate1" if "skate1" in kinds else "skate3"
    scene["s3_game"] = GAME
    made, images = {}, {}

    def slot_of(i):
        if i not in made:
            made[i] = make_material(materials[i], folder, images, scene_data.get("sun"))
        return made[i]

    triangles = 0
    for o in scene_data["objects"]:
        pos, uv0, uv1, corners, material = read_mesh(os.path.join(folder, o["file"]))
        me = build_mesh(o["name"], pos, uv0, uv1, corners, material, materials, slot_of)
        ob = bpy.data.objects.new(o["name"], me)
        collection(o["collection"]).objects.link(ob)
        triangles += len(material)
        if o["collection"] == "Sky":
            ob["s3_sky"] = True
    say(f"world: {len(scene_data['objects'])} objects, {triangles} triangles, {len(made)} materials, {sum(1 for i in images.values() if i)} images")

    # the game's camera, every frame
    cam_data = bpy.data.cameras.new("Game camera")
    cam_data.sensor_fit = "VERTICAL"
    cam_data.clip_end = 10000.0
    cam = bpy.data.objects.new("Game camera", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.rotation_mode = "QUATERNION"
    keys = scene_data["camera"]
    if keys:
        cam_data.clip_start = max(0.01, keys[0][13])
    previous = None
    for f, k in enumerate(keys, start=1):
        basis = Matrix(((k[3], k[6], k[9]), (k[4], k[7], k[10]), (k[5], k[8], k[11])))
        q = basis.to_quaternion()
        if previous is not None:
            q.make_compatible(previous)
        previous = q
        cam.location = (k[0], k[1], k[2])
        cam.rotation_quaternion = q
        cam_data.lens = 0.5 * cam_data.sensor_height / math.tan(k[12] * 0.5)
        cam.keyframe_insert("location", frame=f)
        cam.keyframe_insert("rotation_quaternion", frame=f)
        cam_data.keyframe_insert("lens", frame=f)
    say(f"camera: {len(keys)} keys")

    # the sky dome is centred on the eye every frame (map.vert): it follows the camera
    for ob in collection("Sky").objects:
        c = ob.constraints.new("COPY_LOCATION")
        c.target = cam
        if hasattr(ob, "visible_shadow"):
            ob.visible_shadow = False

    # the player: its first frame's shape, moved by its baked positions
    sk = scene_data.get("skater")
    if sk:
        pos, uv0, uv1, corners, material = read_mesh(os.path.join(folder, sk["file"]))
        me = build_mesh("Skater", pos, uv0, uv1, corners, material, materials, slot_of)
        me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), dtype=bool))
        ob = bpy.data.objects.new("Skater", me)
        collection("Skater").objects.link(ob)
        mc = ob.modifiers.new("Game positions (every frame)", "MESH_CACHE")
        mc.cache_format = "PC2"
        mc.filepath = "//" + sk["cache"]
        mc.forward_axis, mc.up_axis = "POS_Y", "POS_Z"
        mc.frame_start = 1.0
        say(f"skater: {len(pos)} vertices, {len(material)} triangles, cache {sk['cache']} ({sk['frames']} frames)")

    sun_dir = scene_data.get("sun")
    if sun_dir:
        sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
        sun.data.energy = 3.0
        sun.data.color = (1.0, 0.95, 0.86)
        sun.rotation_mode = "QUATERNION"
        sun.rotation_quaternion = Vector(sun_dir).normalized().to_track_quat("Z", "Y")  # a sun lamp shines down its -Z
        scene.collection.objects.link(sun)

    exposure = scene_data.get("exposure") or []
    v = exposure_group().nodes["exposure"]
    for f, e in enumerate(exposure, start=1):
        v.outputs[0].default_value = e
        v.outputs[0].keyframe_insert("default_value", frame=f)
    if exposure:
        say(f"exposure: {min(exposure):.3f} .. {max(exposure):.3f} ({GAME})")
    fogs = scene_data.get("skate2_fog")
    if fogs and bpy.data.node_groups.get("S3 Skate 2 Fog"):
        nodes = bpy.data.node_groups["S3 Skate 2 Fog"].nodes
        for f, values in enumerate(fogs, start=1):
            for key, value in zip(("k1x", "k1y", "k1z", "r", "g", "b", "a"), values):
                nodes[key].outputs[0].default_value = value
                nodes[key].outputs[0].keyframe_insert("default_value", frame=f)
        say(f"skate 2 fog: keyed on {len(fogs)} frames, the first {[round(v, 3) for v in fogs[0]]}")

    scene.frame_set(1)
    blend = os.path.join(folder, name + ".blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend, relative_remap=True)

    # self-check: the player's evaluated shape at frame 1 is the cache's first frame
    if sk:
        ob = bpy.data.objects["Skater"]
        scene.frame_set(1)
        ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
        got = np.empty(len(ev.vertices) * 3, np.float32)
        ev.vertices.foreach_get("co", got)
        with open(os.path.join(folder, sk["cache"]), "rb") as f:
            f.seek(32)
            first = np.frombuffer(f.read(len(got) * 4), np.float32)
        error = float(np.abs(got - first).max()) if len(first) == len(got) else float("inf")
        say(f"check: skater frame 1 against its cache, largest difference {error:.6f}")
        if error > 1e-3:
            raise RuntimeError("the skater's cache does not play back on its mesh")
    say(f"OK {blend}")


try:
    main()
except Exception as e:  # the game shows this line
    import traceback
    traceback.print_exc()
    say(f"ERROR: {e}")
    sys.exit(1)
