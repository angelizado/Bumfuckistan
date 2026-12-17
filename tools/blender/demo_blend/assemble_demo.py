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

WORLD_LIGHT = 2.2  # the game's exposure on its lightmapped light, in Blender's Standard view (tuned against a frame of the game's video)
# The game lights its characters far brighter than a sun and sky do in Blender (its exposure and tone curve), so the skater also glows
# with its own colour x this ("S3 Character Light"); tuned by eye against the same frames (the clothes' colour tints are not carried).
CHARACTER_LIGHT = 4.0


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


def light_group(name="S3 World Light", value=WORLD_LIGHT):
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
    v.outputs[0].default_value = value
    g.links.new(v.outputs[0], out.inputs[0])
    return g


def image(folder, rel, cache):
    if not rel:
        return None
    if rel not in cache:
        path = os.path.join(folder, rel)
        cache[rel] = bpy.data.images.load(path, check_existing=True) if os.path.isfile(path) else None
    return cache[rel]


def make_material(m, folder, images):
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
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        bsdf.location = (300, 0)
        if colour:
            nt.links.new(colour, bsdf.inputs["Base Color"])
            glow = bsdf.inputs.get("Emission Color") or bsdf.inputs.get("Emission")
            group = nt.nodes.new("ShaderNodeGroup")
            group.node_tree, group.location = light_group("S3 Character Light", CHARACTER_LIGHT), (50, -200)
            nt.links.new(colour, glow)
            nt.links.new(group.outputs[0], bsdf.inputs["Emission Strength"])
        surface = bsdf.outputs[0]
    else:
        lightmap = image(folder, m.get("lightmap"), images)
        emission = nt.nodes.new("ShaderNodeEmission")
        emission.location = (300, 0)
        light = colour
        if lightmap and m.get("family") != 40:
            uv = nt.nodes.new("ShaderNodeUVMap")
            uv.uv_map, uv.location = "Lightmap", (-700, -150)
            tex = nt.nodes.new("ShaderNodeTexImage")
            tex.image, tex.location = lightmap, (-450, -150)
            nt.links.new(uv.outputs[0], tex.inputs[0])
            lm = tex.outputs["Color"]
            channel = m.get("lightmap_channel", -1)
            if channel >= 0:  # Skate 2 / Skate 1: four grey lightmaps in one texture, this material's in one channel
                sep = nt.nodes.new("ShaderNodeSeparateColor")
                sep.location = (-200, -150)
                nt.links.new(lm, sep.inputs[0])
                lm = sep.outputs[min(channel, 2)]
                if channel == 3:
                    lm = tex.outputs["Alpha"]
            if colour:
                mix = nt.nodes.new("ShaderNodeMix")
                mix.data_type, mix.blend_type, mix.location = "RGBA", "MULTIPLY", (50, 0)
                mix.inputs[0].default_value = 1.0
                nt.links.new(colour, mix.inputs[6])
                nt.links.new(lm, mix.inputs[7])
                light = mix.outputs[2]
            else:
                light = lm
            group = nt.nodes.new("ShaderNodeGroup")
            group.node_tree, group.location = light_group(), (50, -200)
            nt.links.new(group.outputs[0], emission.inputs["Strength"])
        if light:
            nt.links.new(light, emission.inputs["Color"])
        surface = emission.outputs[0]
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
    made, images = {}, {}

    def slot_of(i):
        if i not in made:
            made[i] = make_material(materials[i], folder, images)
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
