"""Blender scenes for the GAME OVER proposals.

Usage: /snap/bin/blender -b --factory-startup -P src/scenes.py -- <a|b|c> <render_dir>

The title scene (../title/src/scene.py) supplies materials, rocks, the shaft and the mech.
The posed mech is baked into rigid assemblies (head, guns, pelvis, legs) that can be
thrown around independently.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import common

args = sys.argv[sys.argv.index("--") + 1:]
NAME, OUT_DIR = args[0], args[1]
common.load(globals(), OUT_DIR)
random.seed({"a": 5, "b": 23, "c": 9}[NAME])
scene.cycles.samples = 40

ZERO = {"L": (0, 0, 0, 0), "R": (0, 0, 0, 0)}
GROUPS = {"cabin": ["Cabin_M"], "pelvis": ["Root_M", "Hip_01_R", "Hip_02_R", "Hip_01_L", "Hip_02_L"]}
for s in "RL":
    GROUPS["gun" + s] = [f"armor_{s}", f"gun_02_{s}", f"gun_01_{s}", f"cannon_barrel_{s}"]
    GROUPS["thigh" + s] = [f"Hip_03_{s}"]
    GROUPS["shin" + s] = [f"Knee_{s}"]
    GROUPS["foot" + s] = [f"Ankle_{s}"] + [f"Finger_0{i}_{s}" for i in range(1, 7)]


def soot(mat, value, amount):
    """Scorch marks: darken the mech texture with large noise blotches."""
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    hsv = next(n for n in nt.nodes if n.type == "HUE_SAT")
    hsv.inputs["Value"].default_value = value
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    tex = nt.nodes.new("ShaderNodeTexNoise")
    tex.inputs["Scale"].default_value = 2.1
    tex.inputs["Detail"].default_value = 7.0
    nt.links.new(geo.outputs["Position"], tex.inputs["Vector"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.47
    ramp.color_ramp.elements[0].color = (1 - amount,) * 3 + (1,)
    ramp.color_ramp.elements[1].position = 0.56
    ramp.color_ramp.elements[1].color = (1, 1, 1, 1)
    nt.links.new(tex.outputs["Fac"], ramp.inputs["Fac"])
    mix = nt.nodes.new("ShaderNodeVectorMath")
    mix.operation = "MULTIPLY"
    nt.links.new(hsv.outputs["Color"], mix.inputs[0])
    nt.links.new(ramp.outputs["Color"], mix.inputs[1])
    nt.links.new(mix.outputs[0], bsdf.inputs["Base Color"])


class Part:
    def __init__(self, name):
        self.name, self.obs, self.m = name, [], Matrix.Identity(4)

    def points(self):
        return [ob.matrix_world @ v.co for ob in self.obs for v in ob.data.vertices]

    def centre(self):
        p = self.points()
        return Vector([(min(v[i] for v in p) + max(v[i] for v in p)) / 2 for i in range(3)])

    def apply(self, m):
        for ob in self.obs:
            ob.matrix_world = m @ ob.matrix_world
        self.m = m @ self.m
        bpy.context.view_layer.update()

    def turn(self, pivot, *rots):
        """rots = (axis, degrees) applied in order about the pivot."""
        r = Matrix.Identity(4)
        for axis, deg in rots:
            r = Matrix.Rotation(math.radians(deg), 4, axis) @ r
        self.apply(Matrix.Translation(pivot) @ r @ Matrix.Translation(-pivot))

    def move(self, d):
        self.apply(Matrix.Translation(Vector(d)))

    def put(self, pos):
        self.move(Vector(pos) - self.centre())

    def rest(self, z):
        self.move((0, 0, z - min(v.z for v in self.points())))


def wrecked_mech(lay, pose=ZERO, eye=(None, None), value=1.9, scorch=0.75):
    """eye = emission strength of the screen-left / screen-right lamp, None = dead glass."""
    before = set(bpy.data.objects)
    mech(lay, Vector((0, 0, 0)), pose)
    new = [o for o in bpy.data.objects if o not in before]
    dg = bpy.context.evaluated_depsgraph_get()
    skin = next(m for m in bpy.data.materials if m.name == "mech")
    soot(skin, value, scorch)
    dead = material("deadeye", (16, 20, 34), 0.08, 0.6)
    off = material("deadjet", (14, 14, 20), 0.6, 0.5)
    parts = {k: Part(k) for k in GROUPS}
    owner = {g: k for k, gs in GROUPS.items() for g in gs}
    lamps = [None, None]
    for o in [o for o in new if o.type == "MESH"]:
        me = bpy.data.meshes.new_from_object(o.evaluated_get(dg), depsgraph=dg)
        me.transform(o.matrix_world)
        names = [g.name for g in o.vertex_groups]
        if not names:       # own thruster geometry
            zs = sum(v.co.z for v in me.vertices) / len(me.vertices)
            xs = sum(v.co.x for v in me.vertices) / len(me.vertices)
            key = "cabin" if zs > -1.0 else ("footR" if xs < 0 else "footL")
            for i, m in enumerate(me.materials):
                if m.name.startswith("jethot"):
                    me.materials[i] = off
            ob = bpy.data.objects.new("p", me)
            layer(lay).objects.link(ob)
            parts[key].obs.append(ob)
            continue
        vgroup = [owner.get(names[max(v.groups, key=lambda g: g.weight).group]) if v.groups else "cabin"
                  for v in me.vertices]
        is_lamp = "Light1" in o.name
        chunks = [("cabin", -1), ("cabin", 1)] if is_lamp else [(k, 0) for k in set(vgroup) if k]
        for key, side in chunks:
            bm = bmesh.new()
            bm.from_mesh(me)
            bm.verts.ensure_lookup_table()
            kill = [v for v in bm.verts if (v.co.x * side < 0 if is_lamp else vgroup[v.index] != key)]
            bmesh.ops.delete(bm, geom=kill, context="VERTS")
            nm = bpy.data.meshes.new("p")
            for m in me.materials:
                nm.materials.append(m)
            bm.to_mesh(nm)
            bm.free()
            if is_lamp:
                i = 0 if side < 0 else 1
                nm.materials.clear()
                nm.materials.append(dead if eye[i] is None else
                                    material("lit%d" % i, (40, 20, 0), 0.3, emit=(255, 186, 30), strength=eye[i]))
            ob = bpy.data.objects.new("p", nm)
            layer(lay).objects.link(ob)
            parts[key].obs.append(ob)
            if is_lamp:
                lamps[0 if side < 0 else 1] = ob
    for o in new:
        bpy.data.objects.remove(o)
    bpy.context.view_layer.update()
    parts["lamps"] = lamps
    return parts


def lamp_data(parts, cam_pos):
    out = []
    head = parts["cabin"]
    front = (head.m.to_3x3() @ Vector((0, -1, 0))).normalized()
    right = scene.camera.matrix_world.to_3x3() @ Vector((1, 0, 0))
    for ob in parts["lamps"]:
        vs = [ob.matrix_world @ v.co for v in ob.data.vertices]
        c = sum(vs, Vector()) / len(vs)
        rad = max((v - c).length for v in vs)
        c = c + front * 0.1
        out.append([project(c), abs(project(c + right * rad)[0] - project(c)[0]), front.dot((cam_pos - c).normalized())])
    return out


def crystal(base, direction, length, width, mat, lay):
    cyl(base, base + direction.normalized() * length, width, 0.0, mat, lay, 5)


DATA = {}


# ---------------------------------------------------------------- A: the wreck
def scene_a():
    cam_pos = Vector((0.0, -11.6, 2.9))
    camera(cam_pos, Vector((0, 0, -0.45)), 43, (0, -0.075))
    fog = ((34, 70, 128), 18, 46)
    rk = material("rock", (70, 80, 112), 0.55, mottling=0.45, fog=fog)
    rk2 = material("rock2", (48, 54, 84), 0.5, mottling=0.4, fog=fog)
    cry = material("cry", (50, 110, 170), 0.15, emit=(70, 170, 255), strength=0.55, fog=fog)
    floor = -2.0
    # crystal floor: flat slabs with low shards
    for ix in range(-11, 12):
        for iy in range(-6, 12):
            p = Vector((ix * 1.05 + random.uniform(-.4, .4), iy * 1.05 + random.uniform(-.4, .4),
                        floor - 0.3 + random.uniform(-.08, .08)))
            slab = rock(p, (random.uniform(.75, 1.0), random.uniform(.75, 1.0), random.uniform(.14, .22)),
                        rk if random.random() < 0.6 else rk2, "bg", sub=2, rough=0.28)
            slab.rotation_euler = (random.uniform(-.12, .12), random.uniform(-.12, .12), random.uniform(0, 6.28))
    for x, y, n, h in ((-4.6, 1.6, 7, 1.9), (4.9, 2.4, 8, 2.3), (-3.4, 4.5, 5, 1.4), (3.0, 5.5, 5, 1.6),
                       (-5.2, -2.2, 4, 1.0), (5.0, -1.8, 4, 0.9), (0.8, 7.0, 4, 1.3)):
        for _ in range(n):
            q = Vector((x + random.uniform(-.7, .7), y + random.uniform(-.5, .5), floor - 0.1))
            crystal(q, Vector((random.uniform(-.6, .6), random.uniform(-.4, .4), 1)),
                    h * random.uniform(.4, 1.0), random.uniform(.1, .24), cry, "bg")
        light("POINT", Vector((x, y - 0.8, floor + h * 0.7)), (80, 170, 255), 70, 0.3)
    # shaft walls rising around the floor, open towards the top
    for _ in range(520):
        a = random.uniform(-0.35, math.pi + 0.35)
        z = random.uniform(floor, 17)
        r = random.uniform(9.0, 11.0) + max(0, z - 5) * 0.08
        p = Vector((math.cos(a) * r * 0.82, math.sin(a) * r + 1.0, z))
        rock(p, (random.uniform(.7, 1.7), random.uniform(.7, 1.5), random.uniform(.9, 2.6)), rk2, "bg", sub=2, rough=0.55)

    # slumped against the floor: hips on the ground, head sagging, one leg stretched
    # towards the viewer, the other broken off at the knee
    m = wrecked_mech("mod", {"L": (-6, 24, 0, 0), "R": (-8, 30, -12, 0), "guns": 0}, value=2.4, scorch=0.7)
    p = m["pelvis"]
    p.turn(p.centre(), ("X", -12), ("Y", -8))
    p.put((0.0, 0.2, 0))
    p.rest(floor + 0.2)
    head = m["cabin"]
    head.turn(Vector((0, 0, 0.7)), ("X", 7), ("Y", -15), ("Z", -10))
    head.move((-0.05, 0.0, -1.15))
    # screen-left gun still hangs on the head, barrel dropped to the floor
    g = m["gunR"]
    g.apply(head.m)
    shoulder = head.m @ Vector((-1.1, 0, 0.62))
    g.turn(shoulder, ("X", 24), ("Y", -16), ("Z", -20))
    g.move((-0.12, -0.05, 0))
    # the other one is torn off and lies on the floor
    g = m["gunL"]
    g.turn(g.centre(), ("Y", 20), ("Z", 52))
    g.put((3.0, 0.35, 0))
    g.rest(floor + 0.05)
    def lay_down(keys, start, end):
        """Stretch a chain of parts from `start` to `end` (both resting just above the floor)."""
        def mid(k):
            return m[k].centre()
        a, b = mid(keys[0]), mid(keys[-1])
        q = (b - a).normalized().rotation_difference((Vector(end) - Vector(start)).normalized())
        r = Matrix.Translation(Vector(start)) @ q.to_matrix().to_4x4() @ Matrix.Translation(-a)
        for k in keys:
            m[k].apply(r)
        low = min(v.z for k in keys for v in m[k].points())
        for k in keys:
            m[k].move((0, 0, floor - 0.02 - low))

    # both soles towards the viewer: the left leg is still attached, the right one has
    # broken off at the knee
    lay_down(("thighR", "shinR", "footR"), (-0.9, 0.0, floor + 0.7), (-2.05, -2.0, floor + 0.25))
    m["thighL"].turn(Vector((0.97, 0, -0.16)), ("X", -55), ("Z", 36))
    m["thighL"].move((0.0, 0.0, -1.1))
    lay_down(("shinL", "footL"), (1.45, -0.5, floor + 0.4), (2.0, -1.9, floor + 0.25))
    # the feet have flopped over: soles down, toes towards the viewer
    for k, yaw in (("footR", -34), ("footL", 30)):
        foot = m[k]
        c = foot.centre()
        foot.turn(c, ("X", 66), ("Z", yaw))
        foot.rest(floor - 0.02)
    # loose plates
    steel = material("scrap", (90, 104, 140), 0.35, 0.8)
    for x, y, s in ((-2.2, -2.3, .42), (-1.2, -2.6, .2), (1.2, -2.5, .3), (1.9, -0.4, .26), (-3.4, -0.9, .24),
                    (0.3, -2.1, .16), (3.9, -0.3, .3)):
        ob = box(Vector((x, y, floor + 0.06)), (s, s * random.uniform(.5, 1.2), s * 0.22), steel, "mod",
                 rot=random.uniform(0, 3), bevel=0.02)
        ob.rotation_euler.x = random.uniform(-.4, .4)

    # light from far above, cool rim all around, a low warm spark light in the torn joints
    top = Vector((0.5, 3.0, 14))
    light("AREA", Vector((0.8, 1.8, 7.5)), (190, 228, 255), 2100, 2.2, Vector((0, 0, -1)))
    light("POINT", Vector((0.5, 7.0, 13)), (130, 195, 255), 9000, 2.0)
    light("AREA", Vector((-6, 2, 1.5)), (80, 160, 255), 420, 2.0, Vector((0, 0, -0.8)))
    light("AREA", Vector((6, 2.5, 2)), (110, 190, 255), 600, 2.0, Vector((0, 0, -0.8)))
    light("AREA", Vector((-3, -8, 3)), (170, 190, 240), 190, 4.0, Vector((0, 0, -1)))
    joint = head.m @ Vector((1.05, -0.3, 0.55))
    light("POINT", joint + Vector((0.2, -0.3, 0.1)), (255, 140, 50), 45, 0.1)
    DATA["lamps"] = lamp_data(m, cam_pos)
    DATA["joint"] = project(joint)
    DATA["torn_gun"] = project(m["gunL"].centre())
    DATA["knee"] = project(m["thighL"].centre() + Vector((0.3, -0.35, -0.1)))
    DATA["head"] = project(head.m @ Vector((-0.2, 0.3, 1.5)))
    DATA["centre"] = project(Vector((0, 0, -0.9)))


# ---------------------------------------------------------------- B: the fall
def scene_b():
    cam_pos = Vector((0.0, -10.5, 16.0))
    camera(cam_pos, Vector((0.0, -1.2, -1.0)), 34)
    axis = Vector((0.0, 0.36, -1.0)).normalized()
    fog = ((48, 150, 222), 24, 92)
    rk = material("rock", (56, 62, 96), 0.7, mottling=0.45, fog=fog)
    rk2 = material("rock2", (70, 76, 110), 0.65, mottling=0.4, fog=fog)
    cry = material("crystal", (60, 120, 180), 0.2, emit=(90, 196, 255), strength=1.2, fog=fog)
    origin = Vector((0.0, -2.2, 2.0))

    def bend(s):
        t = max(0.0, s - 30)
        return Vector((t * t * 0.0030, 0, 0))

    tube(origin, axis, -12, 118, 10.0, rk, "bg", seg=96, step=0.8, jag=0.4, bend=bend)
    u = Vector((1, 0, 0))
    v = axis.cross(u).normalized()
    ledges = [(13, 3.3, 3.0), (19, 0.2, 3.4), (27, 4.4, 3.4), (34, 2.0, 4.0), (43, 5.7, 3.8), (52, 3.6, 4.2),
              (62, 1.0, 4.4), (73, 4.9, 4.4), (10, 6.0, 2.2)]
    for s in range(12, 80, 4):
        ledges.append((s, random.uniform(0, 6.28), random.uniform(1.6, 3.0)))
    for s, a, sz in ledges:
        d = u * math.cos(a) + v * math.sin(a)
        c = origin + axis * s + bend(s) + d * 9.8
        rock(c, (sz, sz, sz * 0.62), rk2, "bg", sub=3, rough=0.55)
        for _ in range(5):
            q = c - d * (sz * random.uniform(.55, 1.0)) + Vector(
                (random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(.4, 1.3)))
            crystal(q, Vector((random.uniform(-.3, .3), random.uniform(-.3, .3), 1)), random.uniform(.5, 1.3),
                    random.uniform(.1, .2), cry, "bg")
        light("POINT", c - d * (sz + 0.6) + Vector((0, 0, 1.2)), (90, 190, 255), 200, 0.3)

    m = wrecked_mech("mod", {"L": (-48, 40, 16, 40), "R": (26, 66, -18, 48), "guns": -16}, value=2.0)
    cam_rot = scene.camera.matrix_world.to_3x3().to_4x4()
    base = Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1)))    # front -> viewer

    def screen_point(x, y, dist):
        """World point seen at pixel (x, y) of 320x256, dist units in front of the camera."""
        k = 36 / 34 / 320 * dist
        return scene.camera.matrix_world @ Vector(((x - 160) * k, (128 - y) * k, -dist))

    # the whole body tumbles head down; the screen-left arm and right foot have come off
    spin = cam_rot @ Matrix.Rotation(math.radians(142), 4, "Z") @ Matrix.Rotation(math.radians(8), 4, "X") \
        @ Matrix.Rotation(math.radians(24), 4, "Y") @ base
    body = ["cabin", "gunL", "pelvis", "thighR", "shinR", "footR", "thighL", "shinL"]
    where = screen_point(178, 120, 15.6)
    for k in body:
        m[k].apply(Matrix.Translation(where) @ spin @ Matrix.Translation(Vector((0, 0, 0.1))))
    for k, x, y, dist, rz, rx in (("gunR", 72, 84, 17.0, 60, 50), ("footL", 114, 55, 14.0, -40, 70)):
        p = m[k]
        c = p.centre()
        p.turn(c, ("X", rx), ("Z", rz))
        p.put(screen_point(x, y, dist))
    steel = material("scrap", (90, 104, 140), 0.35, 0.8)
    for x, y, dist, s in ((138, 82, 17, .34), (96, 108, 19, .22), (128, 66, 13, .16), (152, 68, 16, .2),
                          (60, 52, 12, .3), (206, 76, 21, .28), (116, 96, 22, .24)):
        ob = box(screen_point(x, y, dist), (s, s * 0.7, s * 0.25), steel, "mod", bevel=0.02)
        ob.rotation_euler = [random.uniform(0, 6.28) for _ in range(3)]

    mpos = where
    light("AREA", mpos + Vector((-6, 4, 2)), (90, 205, 255), 1500, 2.0, mpos)
    light("AREA", mpos + Vector((6, 2, -3)), (90, 205, 255), 1800, 2.0, mpos)
    light("AREA", mpos + Vector((2, 6, -5)), (140, 225, 255), 2600, 3.0, mpos)
    light("AREA", mpos + Vector((-7, -5, 9)), (214, 226, 255), 520, 4.0, mpos)
    deep = origin + axis * 60 + bend(60)
    light("POINT", deep, (110, 200, 255), 100000, 3.0)
    light("POINT", origin + axis * 38 + bend(38), (70, 170, 255), 12000, 2.0)
    light("POINT", origin + axis * 18, (90, 130, 240), 1200, 1.5)
    DATA["lamps"] = lamp_data(m, cam_pos)
    DATA["deep"] = project(screen_point(196, 152, 60))
    DATA["centre"] = project(where)
    DATA["torn"] = {k: project(m[k].centre()) for k in ("gunR", "footL", "cabin", "shinL")}


# ---------------------------------------------------------------- C: close-up
def scene_c():
    fog = ((10, 24, 54), 12, 30)
    cam_pos = Vector((-0.55, -8.6, 1.25))
    target = Vector((-0.42, 0, 0.66))
    camera(cam_pos, target, 76, (0, -0.02))
    rk = material("rock", (44, 54, 86), 0.6, mottling=0.45, fog=fog)
    cry = material("cry", (50, 110, 170), 0.15, emit=(70, 170, 255), strength=0.5, fog=fog)
    for _ in range(300):
        x, z = random.uniform(-10, 10), random.uniform(-7, 8)
        y = random.uniform(9, 13) + 5 * math.exp(-((x - 2) / 3.5) ** 2)
        rock(Vector((x, y, z)), (random.uniform(.7, 1.7), random.uniform(.7, 1.3), random.uniform(.7, 1.9)),
             rk, "bg", sub=2, rough=0.6)
    for x, z, n in ((-4.6, -2.0, 6), (5.2, 2.4, 5), (4.0, -2.6, 5)):
        for _ in range(n):
            q = Vector((x + random.uniform(-.6, .6), 6, z + random.uniform(-.3, .3)))
            crystal(q, Vector((-math.copysign(random.uniform(.1, .8), x), -.2, random.uniform(.3, 1.1))),
                    random.uniform(.6, 1.7), random.uniform(.12, .22), cry, "bg")
        light("POINT", Vector((x, 4.5, z + 0.5)), (80, 170, 255), 220, 0.2)
    light("POINT", Vector((3.5, 8, -2)), (70, 150, 255), 1500, 1.0)
    light("POINT", Vector((-4.5, 8, 3)), (80, 120, 230), 700, 1.0)

    m = wrecked_mech("mod", ZERO, eye=(0.55, None), value=2.2, scorch=0.82)
    pivot = Vector((0, 0, 0.8))
    keys = ["cabin", "gunR", "pelvis"]
    for k in keys:
        m[k].turn(pivot, ("X", 9), ("Y", -10), ("Z", -12))
    # the torn-off side and the legs are out of the picture
    for k in [k for k in GROUPS if k not in keys]:
        for ob in m[k].obs:
            bpy.data.objects.remove(ob)
        m[k].obs = []
    g = m["gunR"]
    shoulder = m["cabin"].m @ Vector((-1.1, 0, 0.62))
    g.turn(shoulder, ("X", 13), ("Z", -3), ("Y", -5))
    g.move((0.02, 0, -0.1))

    head = m["cabin"].m
    light("AREA", head @ Vector((4.0, 1.6, 2.2)), (110, 200, 255), 520, 1.0, head @ Vector((0.3, 0, 0.7)))
    light("AREA", head @ Vector((-4.0, 2.5, 0.5)), (90, 150, 255), 300, 1.5, head @ Vector((-0.8, 0, 0.6)))
    light("AREA", Vector((-2.5, -4.5, 4.0)), (150, 176, 240), 100, 2.5, Vector((0, 0, 0.7)))
    light("AREA", Vector((1.5, -3.5, -2.5)), (255, 120, 50), 28, 1.5, Vector((0.3, 0, 0.5)))
    eye = m["lamps"][0]
    vs = [eye.matrix_world @ v.co for v in eye.data.vertices]
    ec = sum(vs, Vector()) / len(vs)
    front = (head.to_3x3() @ Vector((0, -1, 0))).normalized()
    light("POINT", ec + front * 0.4, (255, 176, 40), 16, 0.12)
    DATA["lamps"] = lamp_data(m, cam_pos)
    DATA["torn"] = project(head @ Vector((1.05, -0.2, 0.62)))
    DATA["muzzle"] = [project(v) for v in [g.m @ Vector((-1.68, -1.56, 0.61))]][0]
    DATA["top"] = project(head @ Vector((0.3, -0.3, 1.6)))


{"a": scene_a, "b": scene_b, "c": scene_c}[NAME]()

with open(f"{OUT_DIR}/{NAME}_points.json", "w") as f:
    json.dump(DATA, f)
for name, col in LAYERS.items():
    for other, c2 in LAYERS.items():
        for ob in c2.objects:
            if ob.type == "MESH":
                ob.visible_camera = other == name
    scene.render.filepath = f"{OUT_DIR}/{NAME}_{name}.png"
    bpy.ops.render.render(write_still=True)
shutil.rmtree(MECH_COPY, ignore_errors=True)
