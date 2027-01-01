"""Blender scenes for the First Descent title screen proposals.

Usage: blender -b --factory-startup -P scene.py -- <a|b|c> <output_dir>

Renders each depth layer to its own transparent PNG and writes the screen
positions of engines, drone eyes etc. to <scene>_points.json. Compositing,
glows, lettering and Amiga conversion are done in compose.py.
"""
import json
import math
import os
import random
import shutil
import sys

import bmesh
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector, noise

argv = sys.argv[sys.argv.index("--") + 1:]
SCENE, OUT = argv[0], argv[1]
W, H = 1280, 1024
random.seed({"a": 11, "b": 23, "c": 37, "final": 11}[SCENE])
FINAL = SCENE == "final"      # the chosen picture: scene A with a few touch-ups

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 48
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 4
scene.render.resolution_x, scene.render.resolution_y = W, H
scene.render.film_transparent = True
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.view_settings.view_transform = "Standard"
world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
bg.inputs[0].default_value = (0.012, 0.022, 0.05, 1)
bg.inputs[1].default_value = 1.0

LAYERS = {}
POINTS = {}


def lin(c):
    """sRGB 0..255 to linear RGBA."""
    return tuple((v / 255 / 12.92) if v / 255 <= 0.04045 else (((v / 255) + 0.055) / 1.055) ** 2.4
                 for v in c) + (1.0,)


def layer(name):
    if name not in LAYERS:
        col = bpy.data.collections.new(name)
        scene.collection.children.link(col)
        LAYERS[name] = col
    return LAYERS[name]


def material(name, color, rough=0.7, metal=0.0, emit=None, strength=0.0, mottling=0.0, fog=None):
    """fog = (color, start_distance, end_distance): blend to flat colour with distance."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
    bsdf.inputs["Base Color"].default_value = lin(color)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if emit:
        bsdf.inputs["Emission Color"].default_value = lin(emit)
        bsdf.inputs["Emission Strength"].default_value = strength
    if mottling:
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        tex = nt.nodes.new("ShaderNodeTexNoise")
        tex.inputs["Scale"].default_value = 0.55
        tex.inputs["Detail"].default_value = 6.0
        nt.links.new(geo.outputs["Position"], tex.inputs["Vector"])
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].position = 0.38
        ramp.color_ramp.elements[0].color = lin(tuple(int(v * (1 - mottling)) for v in color))
        ramp.color_ramp.elements[1].position = 0.66
        ramp.color_ramp.elements[1].color = lin(tuple(min(255, int(v * (1 + mottling))) for v in color))
        nt.links.new(tex.outputs["Fac"], ramp.inputs["Fac"])
        nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    if fog:
        fcol, d0, d1 = fog
        cam = nt.nodes.new("ShaderNodeCameraData")
        mr = nt.nodes.new("ShaderNodeMapRange")
        mr.inputs["From Min"].default_value = d0
        mr.inputs["From Max"].default_value = d1
        nt.links.new(cam.outputs["View Distance"], mr.inputs["Value"])
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Color"].default_value = lin(fcol)
        mix = nt.nodes.new("ShaderNodeMixShader")
        nt.links.new(mr.outputs["Result"], mix.inputs["Fac"])
        nt.links.new(bsdf.outputs[0], mix.inputs[1])
        nt.links.new(em.outputs[0], mix.inputs[2])
        nt.links.new(mix.outputs[0], out.inputs["Surface"])
    return m


def mesh_obj(name, bm, mat, lay, smooth=False):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for p in me.polygons:
        p.use_smooth = smooth
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    layer(lay).objects.link(ob)
    return ob


def rock(center, size, mat, lay, sub=3, rough=0.45, seed=None):
    """Jagged faceted boulder."""
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    off = Vector((random.random() * 99, random.random() * 99, random.random() * 99))
    for v in bm.verts:
        n = noise.fractal(v.co * 1.3 + off, 1.0, 2.0, 3)
        r = noise.noise(v.co * 3.1 + off)
        v.co *= 1.0 + rough * n + rough * 0.45 * r
    ob = mesh_obj("rock", bm, mat, lay)
    ob.location = center
    ob.scale = size if hasattr(size, "__len__") else (size,) * 3
    ob.rotation_euler = [random.random() * 6.28 for _ in range(3)]
    return ob


def tube(origin, axis, s0, s1, radius, mat, lay, seg=72, step=0.6, jag=0.3, bend=None, flare=None):
    """Jagged shaft seen from inside; `bend(s)` offsets the centre line."""
    axis = axis.normalized()
    u = axis.orthogonal().normalized()
    w = axis.cross(u)
    bm = bmesh.new()
    n = int((s1 - s0) / step) + 1
    rings = []
    for i in range(n + 1):
        s = s0 + i * step
        c = origin + axis * s + (bend(s) if bend else Vector((0, 0, 0)))
        ring = []
        for k in range(seg):
            a = 2 * math.pi * k / seg
            d = u * math.cos(a) + w * math.sin(a)
            p = c + d * radius
            big = noise.fractal(p * 0.17, 1.0, 2.0, 3)
            ridge = 1.0 - abs(noise.noise(p * 0.42))
            fine = noise.noise(p * 1.1)
            r = radius * (flare(s) if flare else 1.0) * (1 + jag * (1.3 * big - 0.9 * ridge ** 3 + 0.22 * fine) + 0.2)
            jitter = axis * (noise.noise(p * 0.9 + Vector((7, 3, 1))) * step * 0.7)
            ring.append(bm.verts.new(c + d * r + jitter))
        rings.append(ring)
    for i in range(n):
        for k in range(seg):
            q = (rings[i][k], rings[i][(k + 1) % seg], rings[i + 1][(k + 1) % seg], rings[i + 1][k])
            bm.faces.new((q[0], q[1], q[2]))
            bm.faces.new((q[0], q[2], q[3]))
    return mesh_obj("tube", bm, mat, lay)


def cyl(p0, p1, r0, r1, mat, lay, seg=8, parent=None):
    d = p1 - p0
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r0, radius2=r1, depth=d.length)
    ob = mesh_obj("cyl", bm, mat, lay)
    ob.matrix_basis = Matrix.Translation((p0 + p1) / 2) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    if parent:
        ob.parent = parent
    return ob


def box(center, size, mat, lay, parent=None, rot=0.0, bevel=0.06):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1, affect="EDGES")
    ob = mesh_obj("box", bm, mat, lay)
    ob.location = center
    ob.rotation_euler.z = rot
    ob.parent = parent
    return ob


# The mech is the Battle Robot model of Cyber Siege (the only asset taken from that
# project). It is copied to <output_dir>/model for the render and removed afterwards.
# The folder "Assets/Models/Battle Robot" of the Cyber Siege project: the bought
# model is not part of this repository
MECH_SRC = os.environ.get("MECH_SRC", "")
MECH_FBX = MECH_SRC + "/Models/BattleRobot.fbx"
MECH_TEX = {"diffuse": "T_Robot_3_diffuse.png", "emissive": "T_Robot_emissive.png",   # blue variant
            "mask": "T_Robot_MaskMap.png", "normal": "T_Robot_normal.png"}
MECH_COPY = os.path.join(OUT, "model")


def mech_material():
    m = bpy.data.materials.new("mech")
    m.use_nodes = True
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")

    def tex(key, data=False):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(os.path.join(MECH_COPY, MECH_TEX[key]))
        if data:
            n.image.colorspace_settings.name = "Non-Color"
        return n

    hsv = nt.nodes.new("ShaderNodeHueSaturation")
    hsv.inputs["Value"].default_value = 2.4
    hsv.inputs["Saturation"].default_value = 1.15
    nt.links.new(tex("diffuse").outputs["Color"], hsv.inputs["Color"])
    nt.links.new(hsv.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Metallic"].default_value = 0.55
    bsdf.inputs["Roughness"].default_value = 0.34
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(tex("normal", True).outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    return m


def swing(arm, bone, axis, deg):
    """Rotate a pose bone about a model-space axis through its head."""
    pb = arm.pose.bones[bone]
    head = pb.head.copy()
    unit = {"X": Vector((1, 0, 0)), "Y": Vector((0, 1, 0))}[axis]
    axis = (arm.matrix_world.to_3x3().inverted() @ unit).normalized()
    pb.matrix = Matrix.Translation(head) @ Matrix.Rotation(math.radians(deg), 4, axis) \
        @ Matrix.Translation(-head) @ pb.matrix
    bpy.context.view_layer.update()


def mech(lay, loc, pose, yaw=0.0, pitch=0.0, roll=0.0, scale=1.0):
    """pose = {"L"/"R": (hip, knee, ankle, splay) in degrees, "guns": degrees}."""
    if not MECH_SRC:
        sys.exit("Set MECH_SRC to the folder of the mech's model")
    os.makedirs(MECH_COPY, exist_ok=True)
    shutil.copy(MECH_FBX, MECH_COPY)
    for f in MECH_TEX.values():
        shutil.copy(os.path.join(MECH_SRC, "Textures", f), MECH_COPY)
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(MECH_COPY, "BattleRobot.fbx"))
    new = [o for o in bpy.data.objects if o not in before]
    arm = next(o for o in new if o.type == "ARMATURE")
    parts = []
    for o in new:
        if o.type == "MESH" and not o.name[-4:].startswith(".00"):    # LOD0 only
            parts.append(o)
        elif o != arm:
            bpy.data.objects.remove(o)
    skin = mech_material()
    eye_mat = material("eye", (40, 20, 0), 0.3, emit=(255, 178, 20), strength=1.35)
    for o in [arm] + parts:
        for c in o.users_collection:
            c.objects.unlink(o)
        layer(lay).objects.link(o)
    for o in parts:
        o.data.materials.clear()
        o.data.materials.append(eye_mat if "Light1" in o.name else skin)

    bpy.context.view_layer.update()
    for side, sgn in (("L", 1), ("R", -1)):
        hip, knee, ankle, splay = pose[side]
        swing(arm, f"Hip_01_{side}", "Y", -sgn * splay)
        swing(arm, f"Hip_03_{side}", "X", hip)
        swing(arm, f"Knee_{side}", "X", knee)
        swing(arm, f"Ankle_{side}", "X", ankle)
        swing(arm, f"armor_{side}", "X", pose.get("guns", 0))

    root = bpy.data.objects.new("mechroot", None)
    layer(lay).objects.link(root)
    base = arm.matrix_world.copy()
    arm.parent = root
    pivot = Vector((0, 0, 2.3))
    arm.matrix_parent_inverse = Matrix.Translation(-pivot)
    arm.matrix_basis = base

    # thrusters (own geometry): a backpack with two bells and a jet under each sole
    dark = material("jetdark", (30, 34, 46), 0.4, 0.7)
    steel = material("jetsteel", (86, 98, 128), 0.35, 0.8)
    hot = material("jethot", (10, 10, 10), 0.5, emit=(255, 172, 70), strength=4.0)
    jets = []       # (position, radius) in root space
    box(Vector((0, 1.05, 3.0)) - pivot, (1.5, 0.5, 0.85), steel, lay, root, 0.0, 0.14)
    for sgn in (-1, 1):
        p = Vector((sgn * 0.72, 1.3, 2.45)) - pivot
        cyl(p, p + Vector((0, -0.05, 0.75)), 0.34, 0.24, dark, lay, 14, root)
        cyl(p + Vector((0, 0, -0.01)), p + Vector((0, 0, 0.03)), 0.26, 0.26, hot, lay, 14, root)
        jets.append((p, 1.0))
    for side, sgn in (("L", 1), ("R", -1)):
        pb = arm.pose.bones[f"Ankle_{side}"]
        delta = base @ pb.matrix @ pb.bone.matrix_local.inverted() @ base.inverted()
        sole = delta @ Vector((sgn * 0.97, 0.0, 0.1)) - pivot
        down = (delta.to_3x3() @ Vector((0, 0, -1))).normalized()
        cyl(sole, sole + down * 0.06, 0.22, 0.18, hot, lay, 12, root)
        jets.append((sole + down * 0.08, 0.62))

    root.location = loc
    root.rotation_euler = (pitch, roll, yaw)
    root.scale = (scale,) * 3
    bpy.context.view_layer.update()
    M = root.matrix_world
    POINTS["jets"] = [(M @ p, M @ p + Vector((0, 0, -1)) * scale, r) for p, r in jets]
    POINTS["centre"] = M @ Vector((0, 0, 0))

    # eyes: centroid of each lamp after posing, with how directly it faces the camera
    dg = bpy.context.evaluated_depsgraph_get()
    lamp = next(o for o in parts if "Light1" in o.name).evaluated_get(dg)
    me = lamp.to_mesh()
    verts = [lamp.matrix_world @ v.co for v in me.vertices]
    front = (M.to_3x3() @ Vector((0, -1, 0))).normalized()
    xaxis = (M.to_3x3() @ Vector((1, 0, 0))).normalized()
    mid = sum(verts, Vector()) / len(verts)
    POINTS["lamps"] = []
    for sgn in (-1, 1):
        vs = [v for v in verts if (v - mid).dot(xaxis) * sgn > 0]
        c = sum(vs, Vector()) / len(vs)
        rad = max((v - c).length for v in vs)
        POINTS["lamps"].append((c + front * 0.1, rad, front))


def camera(pos, target, lens, shift=(0, 0)):
    cam = bpy.data.cameras.new("cam")
    cam.lens = lens
    cam.sensor_width = 36
    cam.shift_x, cam.shift_y = shift
    ob = bpy.data.objects.new("cam", cam)
    scene.collection.objects.link(ob)
    ob.location = pos
    ob.rotation_euler = (target - pos).to_track_quat("-Z", "Y").to_euler()
    scene.camera = ob
    bpy.context.view_layer.update()
    return ob


def light(kind, pos, color, energy, size=1.0, aim=None, lay=None):
    d = bpy.data.lights.new("l", kind)
    d.color = lin(color)[:3]
    d.energy = energy
    if kind == "AREA":
        d.size = size
    elif kind == "POINT":
        d.shadow_soft_size = size
    ob = bpy.data.objects.new("l", d)
    (LAYERS[lay] if lay else scene.collection).objects.link(ob)
    ob.location = pos
    if aim is not None:
        ob.rotation_euler = (aim - pos).to_track_quat("-Z", "Y").to_euler()
    return ob


def project(p):
    c = world_to_camera_view(scene, scene.camera, p)
    return [c.x * W, (1 - c.y) * H]


# ---------------------------------------------------------------- scene A
def scene_a():
    cam_pos = Vector((0.0, -13.0, -8.2))
    axis = Vector((0.0, 13.0, 8.6)).normalized()       # shaft runs away from the camera
    camera(cam_pos, Vector((0, 0, 0.45)), 45)
    fog = ((92, 150, 214), 34, 92)
    rk = material("rock", (78, 84, 108), 0.82, mottling=0.45, fog=fog)
    rk2 = material("rock2", (58, 60, 84), 0.8, mottling=0.4, fog=fog)
    tube(cam_pos, axis, 2.0, 100, 9.2, rk, "bg", seg=90, step=0.75, jag=0.34)
    up = Vector((0, -axis.z, axis.y))
    right = Vector((1, 0, 0))
    for _ in range(90):
        s = random.uniform(19, 70)
        a = random.uniform(0, 6.283)
        r = random.uniform(8.0, 10.0)
        p = cam_pos + axis * s + (right * math.cos(a) + up * math.sin(a)) * r
        rock(p, (random.uniform(.6, 1.7), random.uniform(.6, 1.7), random.uniform(1.0, 2.8)), rk2, "bg")
    mech("mod", Vector((0, 0, 0.72)),
         {"L": (-38, 62, -6, 9), "R": (-6, 34, 14, 12), "guns": 4},
         yaw=math.radians(-14), pitch=math.radians(9), roll=math.radians(8), scale=1.33)
    end = cam_pos + axis * 100
    light("POINT", cam_pos + axis * 62, (150, 205, 255), 60000, 2.0)
    light("POINT", cam_pos + axis * 40, (120, 180, 255), 13000, 1.5)
    light("POINT", cam_pos + axis * 25 + up * 4, (110, 160, 255), 2500, 1.0)
    light("POINT", Vector((-7, -1, 0)), (70, 120, 235), 900, 1.0)
    light("POINT", Vector((7.5, -2, -2)), (70, 120, 235) if FINAL else (140, 90, 220), 650, 1.0)
    # key and rim lights for the mech
    light("AREA", Vector((-6, -8, 1)), (196, 214, 255), 420, 3.0, Vector((0, 0, 0)))
    light("AREA", Vector((5, 3, 6)), (150, 214, 255), 1400, 2.0, Vector((0, 0, 0.5)))
    light("AREA", Vector((-5, 4, 2)), (110, 170, 255), 800, 2.0, Vector((0, 0, 0)))
    light("POINT", Vector((0.3, 0.2, -3.2)), (255, 160, 70), 420, 0.5)
    light("AREA", Vector((-9, -4, 4)), (90, 170, 255), 900, 2.0, Vector((0, 0, 0)))
    light("AREA", Vector((9, -3, 1)), (120, 190, 255), 900, 2.0, Vector((0, 0, 0)))
    POINTS["mouth"] = [project(cam_pos + axis * 80)]
    if FINAL:
        # extra fill and rim that only the mech receives: lifts thighs and hips off the body
        for pos, energy, size, aim in ((Vector((-4.5, -6.5, -2.5)), 170, 2.0, Vector((-0.8, 0, -0.6))),
                                       (Vector((4.5, -6.5, -3.0)), 120, 2.0, Vector((0.8, 0, -0.6))),
                                       (Vector((-4.0, 1.5, -1.5)), 420, 1.0, Vector((-0.8, 0, -0.6))),
                                       (Vector((4.0, 1.5, -1.5)), 420, 1.0, Vector((0.8, 0, -0.6)))):
            ob = light("AREA", pos, (150, 200, 255), energy, size, aim, lay="mod")
            ob.light_linking.receiver_collection = LAYERS["mod"]


# ---------------------------------------------------------------- scene B
def scene_b():
    mpos = Vector((0.0, 0.0, 0.0))
    cam_pos = Vector((0.0, -10.5, 16.0))
    camera(cam_pos, Vector((0.0, -1.2, -1.0)), 34)
    axis = Vector((0.0, 0.36, -1.0)).normalized()
    fog = ((70, 168, 232), 30, 112)
    rk = material("rock", (66, 74, 104), 0.82, mottling=0.45, fog=fog)
    rk2 = material("rock2", (84, 90, 122), 0.8, mottling=0.4, fog=fog)
    cry = material("crystal", (60, 120, 180), 0.2, emit=(90, 196, 255), strength=1.2, fog=fog)
    origin = Vector((0.0, -2.2, 2.0))

    def bend(s):
        t = max(0.0, s - 24)
        return Vector((t * t * 0.0050 - t * 0.02, 0, 0))

    tube(origin, axis, -12, 118, 11.0, rk, "bg", seg=96, step=0.8, jag=0.36, bend=bend)
    u = Vector((1, 0, 0))
    v = axis.cross(u).normalized()
    # ledges jutting into the shaft, with glowing crystal clusters for scale
    for s, a, sz in ((13, 3.3, 3.2), (19, 0.2, 3.6), (27, 4.4, 3.4), (34, 2.0, 4.0), (43, 5.7, 3.8),
                     (52, 3.6, 4.2), (62, 1.0, 4.4), (73, 4.9, 4.4), (10, 6.0, 2.2)):
        d = u * math.cos(a) + v * math.sin(a)
        c = origin + axis * s + bend(s) + d * 10.6
        rock(c, (sz, sz, sz * 0.62), rk2, "bg", sub=3, rough=0.5)
        for _ in range(7):
            q = c - d * (sz * random.uniform(.55, 1.0)) + Vector(
                (random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(.4, 1.3)))
            tip = q + Vector((random.uniform(-.3, .3), random.uniform(-.3, .3), random.uniform(.5, 1.3)))
            cyl(q, tip, random.uniform(.1, .2), 0.0, cry, "bg", 5)
        light("POINT", c - d * (sz + 0.6) + Vector((0, 0, 1.2)), (90, 190, 255), 420, 0.3)
    mech("mod", mpos, {"L": (-30, 55, 0, 14), "R": (-4, 30, 18, 14), "guns": 8},
         yaw=math.radians(-32), pitch=math.radians(-22), roll=math.radians(-10), scale=1.34)
    light("AREA", Vector((-6, 4, 2)), (90, 200, 255), 1500, 2.0, mpos)
    light("AREA", Vector((6, 1, -3)), (90, 200, 255), 1200, 2.0, mpos)
    deep = origin + axis * 75 + bend(75)
    light("POINT", deep, (110, 200, 255), 110000, 3.0)
    light("POINT", origin + axis * 42 + bend(42), (80, 160, 255), 9000, 2.0)
    light("POINT", origin + axis * 20, (90, 130, 240), 1500, 1.5)
    light("AREA", Vector((-9, -5, 10)), (214, 226, 255), 1300, 4.0, mpos)
    light("AREA", Vector((3, 6, -6)), (90, 200, 255), 2200, 3.0, mpos)
    light("AREA", Vector((8, -2, 3)), (150, 130, 255), 500, 2.0, mpos)
    POINTS["deep"] = [project(deep)]


# ---------------------------------------------------------------- scene C
def drone(lay, pos, s, yaw):
    """Voidborn drone: a chitin shell with hooked limbs; its eyes are painted in 2D."""
    skin = material("chitin%d" % len(POINTS.get("eyes", [])), (58, 42, 76), 0.28, 0.6)
    rock(pos, (s * 0.85, s * 0.6, s * 0.6), skin, lay, sub=2, rough=0.22)
    for sgn in (-1, 1):
        for k, (dz, ln) in enumerate(((0.55, 1.7), (-0.1, 2.0), (-0.6, 1.6))):
            a = pos + Vector((sgn * s * 0.5, 0, dz * s * 0.6))
            b = a + Vector((sgn * s * ln * 0.62, -s * 0.2, dz * s * 0.9 + s * 0.3))
            c = b + Vector((sgn * s * ln * 0.34, -s * 0.25, -s * (0.9 + 0.15 * k)))
            cyl(a, b, s * 0.11, s * 0.075, skin, lay, 5)
            cyl(b, c, s * 0.08, 0.0, skin, lay, 5)
    eyes = POINTS.setdefault("eyes", [])
    look = Vector((-pos.x, -6, -pos.z * 0.3)).normalized()
    side = Vector((1, 0, 0))
    front = pos + look * s * 0.85
    eyes.append([project(front + side * s * 0.3 + Vector((0, 0, s * 0.08))),
                 project(front - side * s * 0.3 + Vector((0, 0, s * 0.08))), s])
    light("POINT", front + look * s * 0.5, (120, 255, 190), 22 * s * s, 0.15)


def scene_c():
    camera(Vector((0, -46, 0)), Vector((0, 0, 0)), 100)        # view is 16.6 x 13.3 units
    fog_back = ((24, 52, 100), 48, 66)
    back = material("back", (60, 72, 112), 0.9, mottling=0.5, fog=fog_back)
    side = material("side", (64, 62, 86), 0.82, mottling=0.45)
    front = material("front", (14, 14, 24), 0.9, mottling=0.3)
    cry = material("crystal", (60, 120, 180), 0.2, emit=(90, 190, 255), strength=1.1)
    # back wall of the cavern
    for _ in range(330):
        x, z = random.uniform(-13, 13), random.uniform(-10, 10)
        hole = math.exp(-((x + 0.6 * math.sin(z * 0.45)) / 4.2) ** 2)
        y = 7 + 7.5 * hole + random.uniform(-1, 1)
        rock(Vector((x, y, z)), (random.uniform(.9, 2.0), random.uniform(.8, 1.4), random.uniform(.7, 1.9)),
             back, "bg", sub=2, rough=0.5)
    # jagged side walls: half width of the passage as a function of height
    def halfw(z, sgn):
        base = 6.3 + 1.25 * noise.noise(Vector((z * 0.42, sgn * 5.1, 0.3))) \
            + 0.7 * noise.noise(Vector((z * 1.25, sgn * 9.7, 2.0)))
        if z > 3.0:
            base += (z - 3.0) * 0.45
        return base

    for sgn in (-1, 1):
        z = -9.0
        while z < 9.5:
            hw = halfw(z, sgn)
            for j in range(4):
                sx = random.uniform(1.0, 1.9)
                x = sgn * (hw + sx * 0.75 + j * 1.5)
                rock(Vector((x, random.uniform(-0.8, 1.6) + j * 0.4, z + random.uniform(-.4, .4))),
                     (sx, random.uniform(1.0, 1.8), random.uniform(.7, 1.3)), side, "mid", rough=0.42)
            # spurs
            if random.random() < 0.55:
                base = Vector((sgn * (hw + 0.5), random.uniform(-0.5, 1), z))
                tip = base + Vector((-sgn * random.uniform(.9, 2.0), random.uniform(-.5, .5), random.uniform(-1.3, .2)))
                cyl(base, tip, random.uniform(.35, .7), 0.0, side, "mid", 5)
            z += 0.85
    # foreground black rock in the lower corners
    for x, z, s in ((-9.3, -6.6, 2.7), (9.6, -6.2, 2.8), (-10.2, -3.2, 1.6), (10.4, -2.6, 1.5),
                    (-6.6, -8.3, 1.8), (6.8, -8.5, 1.9)):
        rock(Vector((x * 0.86, -7, z * 0.86)), s * 0.8, front, "fg", rough=0.6)
    for x, z, n in ((-6.0, -2.9, 6), (6.3, 1.5, 5), (-6.9, 3.0, 4), (5.6, -4.6, 5)):
        for _ in range(n):
            q = Vector((x + random.uniform(-.5, .5), -0.9, z + random.uniform(-.2, .2)))
            tip = q + Vector((-math.copysign(random.uniform(.1, .8), x), -.2, random.uniform(.3, 1.1)))
            cyl(q, tip, random.uniform(.1, .19), 0.0, cry, "mid", 5)
        light("POINT", Vector((x * 0.9, -2.0, z + 0.6)), (90, 190, 255), 90, 0.2)

    mech("mod", Vector((0.0, -1.0, 0.25)),
         {"L": (-34, 58, -4, 8), "R": (-2, 30, 16, 10), "guns": -6},
         yaw=math.radians(32), pitch=math.radians(2), roll=math.radians(7), scale=1.32)
    light("AREA", Vector((-7, 2, 1)), (90, 190, 255), 800, 2.0, Vector((0, -1, 0)))
    light("AREA", Vector((7, 1, 2)), (110, 180, 255), 800, 2.0, Vector((0, -1, 0)))
    drone("drone", Vector((-5.2, 1.0, 0.9)), 0.8, 0)
    drone("drone", Vector((5.0, 0.6, -2.1)), 0.95, 0)
    drone("drone", Vector((-4.2, 4.0, -4.3)), 0.7, 0)
    drone("drone", Vector((4.5, 5.0, 3.0)), 0.55, 0)

    light("POINT", Vector((0.0, 10.0, -7.5)), (80, 180, 255), 7000, 1.5)
    light("POINT", Vector((-1.5, 10.0, 2.0)), (90, 140, 255), 1600, 1.0)
    light("POINT", Vector((0.0, 3.0, -8.5)), (90, 180, 255), 2600, 1.0)
    light("AREA", Vector((-7, -12, 7)), (206, 218, 255), 900, 4.0, Vector((0, 0, 0)))
    light("AREA", Vector((5, 3, -5)), (90, 200, 255), 700, 2.0, Vector((0, -1, 0)))
    light("AREA", Vector((-5, 3, 3)), (150, 130, 255), 350, 2.0, Vector((0, -1, 0)))
    light("POINT", Vector((0, -1.8, -3.4)), (255, 160, 70), 300, 0.5)


{"a": scene_a, "b": scene_b, "c": scene_c, "final": scene_a}[SCENE]()

data = {"centre": project(POINTS["centre"])}
data["jets"] = [[project(a), project(b), r] for a, b, r in POINTS["jets"]]
cam = scene.camera.location
data["lamps"] = []
for c, rad, front in POINTS["lamps"]:
    right = scene.camera.matrix_world.to_3x3() @ Vector((1, 0, 0))
    size = abs(project(c + right * rad)[0] - project(c)[0])
    data["lamps"].append([project(c), size, front.dot((cam - c).normalized())])
for k in ("mouth", "deep", "eyes"):
    if k in POINTS:
        data[k] = POINTS[k]
with open(f"{OUT}/{SCENE}_points.json", "w") as f:
    json.dump(data, f)

# Layers in front of / behind the mech are rendered one at a time; other
# layers stay in the scene (hidden from the camera only) so light and shadows match.
for name, col in LAYERS.items():
    for other, c2 in LAYERS.items():
        for ob in c2.objects:
            if ob.type == "MESH":
                ob.visible_camera = other == name
    scene.render.filepath = f"{OUT}/{SCENE}_{name}.png"
    bpy.ops.render.render(write_still=True)

shutil.rmtree(MECH_COPY, ignore_errors=True)
