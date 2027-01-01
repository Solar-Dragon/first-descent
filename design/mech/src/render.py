"""Renders the Cyber Siege mech for the player sprite, seen from above and behind.

Usage: blender -b --factory-startup -P render.py -- OUTPUT_DIR ELEVATION...
ELEVATION in degrees: 90 looks straight down, lower values from behind.
The model, material and pose code is shared with the title screen (scene.py).
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index("--") + 1:]
sys.argv = ["", "--", "a", args[0]]
shared = open(os.path.join(HERE, "../../title/src/scene.py")).read().split("def scene_a():")[0]
exec(compile(shared, "scene.py", "exec"))

SIZE = 512
scene.render.resolution_x = scene.render.resolution_y = SIZE
scene.cycles.samples = 32
bg.inputs[0].default_value = (0.25, 0.32, 0.45, 1)

pose = {"L": (-30, 55, -25, 10), "R": (-30, 55, -25, 10), "guns": 0}
mech("mech", Vector((0, 0, 0)), pose)
meshes = [o for o in LAYERS["mech"].objects if o.type == "MESH"]
light("SUN", Vector((-4, -3, 9)), (255, 255, 255), 4.0, aim=Vector((0, 0, 0)))
light("SUN", Vector((5, 4, 4)), (90, 160, 255), 2.0, aim=Vector((0, 0, 0)))

cam = camera(Vector((0, 0, 20)), Vector((0, 0, 0)), 50)
cam.data.type = "ORTHO"
dg = bpy.context.evaluated_depsgraph_get()
points = []
for o in meshes:
    e = o.evaluated_get(dg)
    points += [e.matrix_world @ v.co for v in e.to_mesh().vertices]

for elevation in map(float, args[1:]):
    a = math.radians(elevation)
    # behind is +Y, screen up is the direction of flight (-Y)
    back = Vector((0, math.cos(a), math.sin(a)))
    up = Vector((0, -math.sin(a), math.cos(a)))
    right = up.cross(back)
    xs = [p.dot(right) for p in points]
    ys = [p.dot(up) for p in points]
    span = max(max(xs) - min(xs), max(ys) - min(ys)) * 1.02
    cam.data.ortho_scale = span
    cam.matrix_world = Matrix((right, up, back)).transposed().to_4x4()
    cam.location = back * 20 + right * (max(xs) + min(xs)) / 2 + up * (max(ys) + min(ys)) / 2
    print("EXTENT", elevation, round(max(xs) - min(xs), 2), round(max(ys) - min(ys), 2))
    scene.render.filepath = os.path.join(args[0], f"mech_{int(elevation)}.png")
    bpy.ops.render.render(write_still=True)
shutil.rmtree(MECH_COPY, ignore_errors=True)
