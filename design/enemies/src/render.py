"""Renders the two Cyber Siege drones for proposal A, with the view and light of the mech.

Usage: blender -b --factory-startup -P render.py -- SOURCE_DIR OUTPUT_DIR [--test]

SOURCE_DIR holds private copies of the game's files (never point it at the Unity
project): collector/Robot_Collector.fbx with the "Collector Drone Station Body"
textures and dark/drone.fbx with the "Dark Drone Station Body" textures.
The camera looks 60 degrees down from the lower edge of the screen, so an enemy
flying down shows its face. --test renders four yaw angles to find the front.

The collector's FBX is in the ASCII format which Blender cannot import; its one
mesh is read here directly.
"""
import math
import os
import re
import sys

import bpy
from mathutils import Matrix, Vector

argv = sys.argv[sys.argv.index("--") + 1:]
SOURCE, OUT = argv[0], argv[1]
TEST = "--test" in argv
ELEVATION = 60
SIZE = 512
# Turn of each model about the vertical axis so that its face looks at the camera
YAW = {"collector": 0, "dark": 180}


def lin(c):
    return tuple((v / 255 / 12.92) if v / 255 <= 0.04045 else (((v / 255) + 0.055) / 1.055) ** 2.4
                 for v in c) + (1.0,)


def read_ascii_fbx(path):
    """The single mesh of an ASCII FBX 6.1 file, turned from Y up to Z up."""
    text = open(path).read()

    def array(key):
        match = re.search(r"^\t\t(?:\t)?%s: ((?:[-\d.,e]+\s*)+)" % key, text, re.M)
        return [float(v) for v in match.group(1).replace("\n", "").replace(" ", "").split(",") if v]

    coords = array("Vertices")
    vertices = [(coords[i], -coords[i + 2], coords[i + 1]) for i in range(0, len(coords), 3)]
    faces, face = [], []
    for index in map(int, array("PolygonVertexIndex")):
        face.append(index if index >= 0 else -index - 1)
        if index < 0:
            faces.append(face)
            face = []
    mesh = bpy.data.meshes.new("collector")
    mesh.from_pydata(vertices, [], faces)
    uv = array("UV")
    layer = mesh.uv_layers.new()
    for loop, index in zip(layer.data, map(int, array("UVIndex"))):
        loop.uv = (uv[2 * index], uv[2 * index + 1])
    obj = bpy.data.objects.new("collector", mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def material(folder, prefix):
    """The game's station textures: paint, matte metal and glowing lamps."""
    m = bpy.data.materials.new(prefix)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    for socket, name in (("Base Color", "BaseColor"), ("Emission Color", "Emission")):
        tex = nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(os.path.join(folder, f"{prefix} {name}.png"))
        links.new(tex.outputs["Color"], bsdf.inputs[socket])
    bsdf.inputs["Emission Strength"].default_value = 1.8
    bsdf.inputs["Roughness"].default_value = 0.55
    bsdf.inputs["Metallic"].default_value = 0.25
    return m


def load(name):
    folder = os.path.join(SOURCE, name)
    if name == "collector":
        obj = read_ascii_fbx(os.path.join(folder, "Robot_Collector.fbx"))
        mat = material(folder, "Collector Drone Station Body")
    else:
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=os.path.join(folder, "drone.fbx"))
        obj = next(o for o in set(bpy.data.objects) - before if o.type == "MESH")
        mat = material(folder, "Dark Drone Station Body")
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    return obj


def sun(direction, color, energy):
    data = bpy.data.lights.new("sun", "SUN")
    data.color = lin(color)[:3]
    data.energy = energy
    light = bpy.data.objects.new("sun", data)
    bpy.context.scene.collection.objects.link(light)
    light.rotation_euler = (-Vector(direction)).to_track_quat("-Z", "Y").to_euler()


def render(name, yaw, path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.render.resolution_x = scene.render.resolution_y = SIZE
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs[0].default_value = (0.25, 0.32, 0.45, 1)

    obj = load(name)
    turn = Matrix.Rotation(math.radians(yaw), 4, "Z")
    obj.matrix_world = turn @ obj.matrix_world
    bpy.context.view_layer.update()
    # The mech's key light from the upper right and its blue rim from the lower left
    sun((4, 3, 9), (255, 255, 255), 4.0)
    sun((-5, -4, 4), (90, 160, 255), 2.0)

    a = math.radians(ELEVATION)
    back = Vector((0, -math.cos(a), math.sin(a)))
    up = Vector((0, math.sin(a), math.cos(a)))
    right = up.cross(back)
    points = [obj.matrix_world @ v.co for v in obj.data.vertices]
    xs = [p.dot(right) for p in points]
    ys = [p.dot(up) for p in points]
    span = max(max(xs) - min(xs), max(ys) - min(ys)) * 1.02
    data = bpy.data.cameras.new("cam")
    data.type = "ORTHO"
    data.ortho_scale = span
    data.clip_end = span * 100
    cam = bpy.data.objects.new("cam", data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.matrix_world = Matrix((right, up, back)).transposed().to_4x4()
    centre = right * (max(xs) + min(xs)) / 2 + up * (max(ys) + min(ys)) / 2
    mid = sum(points, Vector()) / len(points)
    cam.location = centre + back * (mid.dot(back) + span * 4)
    print("EXTENT", name, round(max(xs) - min(xs), 2), round(max(ys) - min(ys), 2))
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


for model in ("collector", "dark"):
    if TEST:
        for angle in (0, 90, 180, 270):
            render(model, angle, os.path.join(OUT, f"test_{model}_{angle}.png"))
    else:
        render(model, YAW[model], os.path.join(OUT, f"{model}_60.png"))
