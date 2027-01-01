"""Blender scenes for the story picture proposals (issue #14).

Usage: /snap/bin/blender -b --factory-startup -P src/scenes.py -- <1a..4b> <render_dir>

The title scene (../title/src/scene.py) supplies materials, rocks, the shaft and the mech,
through the loader of the Game Over scenes. Only renders go into the repository: the mech
model is copied into <render_dir> for the render and removed again.
"""
import os
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(HERE, "..", "..", "gameover", "src"))
import common

args = sys.argv[sys.argv.index("--") + 1:]
NAME, OUT_DIR = args[0], args[1]
common.load(globals(), OUT_DIR)
random.seed({"1a": 3, "1b": 8, "2a": 12, "2b": 21, "3a": 31, "3b": 44, "4a": 52, "4b": 67}[NAME])
W, H = 1280, 576
scene.render.resolution_x, scene.render.resolution_y = W, H
scene.cycles.samples = 40
DATA = {}
os.makedirs(OUT_DIR, exist_ok=True)


def black_world():
    bg.inputs[0].default_value = (0, 0, 0, 1)


def fissured(name, color, glow_color, strength, scale, width, fog=None):
    """Rock with a network of glowing cracks (the lit mines), clustered by noise."""
    m = material(name, color, 0.85, mottling=0.5)
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = scale
    warp = nt.nodes.new("ShaderNodeTexNoise")
    warp.inputs["Scale"].default_value = scale * 1.4
    nt.links.new(geo.outputs["Position"], warp.inputs["Vector"])
    bent = nt.nodes.new("ShaderNodeVectorMath")
    bent.operation = "MULTIPLY_ADD"
    nt.links.new(warp.outputs["Color"], bent.inputs[0])
    bent.inputs[1].default_value = (1.1, 1.1, 1.1)
    nt.links.new(geo.outputs["Position"], bent.inputs[2])
    nt.links.new(bent.outputs[0], vor.inputs["Vector"])
    line = nt.nodes.new("ShaderNodeMapRange")
    line.inputs["From Min"].default_value = 0.0
    line.inputs["From Max"].default_value = width
    line.inputs["To Min"].default_value = 1.0
    line.inputs["To Max"].default_value = 0.0
    nt.links.new(vor.outputs["Distance"], line.inputs["Value"])
    noi = nt.nodes.new("ShaderNodeTexNoise")
    noi.inputs["Scale"].default_value = scale * 0.28
    nt.links.new(geo.outputs["Position"], noi.inputs["Vector"])
    mask = nt.nodes.new("ShaderNodeMapRange")
    mask.inputs["From Min"].default_value = 0.50
    mask.inputs["From Max"].default_value = 0.60
    nt.links.new(noi.outputs["Fac"], mask.inputs["Value"])
    mul = nt.nodes.new("ShaderNodeMath")
    mul.operation = "MULTIPLY"
    nt.links.new(line.outputs["Result"], mul.inputs[0])
    nt.links.new(mask.outputs["Result"], mul.inputs[1])
    mul2 = nt.nodes.new("ShaderNodeMath")
    mul2.operation = "MULTIPLY"
    mul2.inputs[1].default_value = strength
    nt.links.new(mul.outputs[0], mul2.inputs[0])
    bsdf.inputs["Emission Color"].default_value = lin(glow_color)
    nt.links.new(mul2.outputs[0], bsdf.inputs["Emission Strength"])
    return m


def sun(direction, color, energy):
    ob = light("SUN", Vector((0, 0, 0)), color, energy)
    ob.rotation_euler = Vector(direction).normalized().to_track_quat("Z", "Y").to_euler()
    return ob


def planet(name, center, radius, sub, mat, rough):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    for v in bm.verts:
        d = v.co.normalized()
        big = noise.fractal(d * 2.1, 1.0, 2.0, 5)
        ridge = 1.0 - abs(noise.noise(d * 5.3))
        v.co = d * (1.0 + rough * (big + 0.6 * ridge ** 3))
    ob = mesh_obj(name, bm, mat, "bg")
    ob.location = center
    ob.scale = (radius,) * 3
    return ob


# ------------------------------------------------- 1a: the globe
def s1a():
    black_world()
    camera(Vector((0, -20, 0)), Vector((0, 0, 0)), 50)
    centre, radius = Vector((2.1, 0, -0.75)), 3.9
    planet("veridia", centre, radius, 7,
           fissured("crust", (70, 86, 124), (60, 180, 255), 3.4, 1.15, 0.045), 0.022)
    sun((0.85, -0.25, 0.5), (190, 214, 255), 3.6)
    sun((-0.7, -0.5, -0.4), (50, 80, 170), 0.25)
    planet("moon", Vector((-4.9, 4, 1.9)), 0.62, 4, material("moon", (92, 92, 112), 0.9, mottling=0.5), 0.06)
    DATA["planet"] = [project(centre), abs(project(centre + Vector((radius, 0, 0)))[0] - project(centre)[0])]
    towards = (scene.camera.location - centre).normalized()
    sites = []
    while len(sites) < 7:
        d = Vector((random.uniform(-1, 0.1), random.uniform(-1, 0), random.uniform(-0.2, 0.9))).normalized()
        p = centre + d * radius * 1.03
        x, y = project(p)
        if d.dot(towards) > 0.45 and 0 < x < W and 0 < y < H:
            sites.append([x, y])
    DATA["sites"] = sites


# ------------------------------------------------- 1b: low over the mines
def s1b():
    black_world()
    cam_pos = Vector((0.0, -14.0, 9.0))
    camera(cam_pos, cam_pos + Vector((0, 20, -11.2)), 32)
    R = 62.0
    pit = Vector((2.6, 0.6, 0))

    def ground(x, y):
        z = math.sqrt(max(0.0, R * R - x * x - y * y)) - R
        p = Vector((x * 0.16, y * 0.16, 0.7))
        hills = noise.fractal(p, 1.0, 2.0, 4) * 1.5 + (1 - abs(noise.noise(p * 2.3))) ** 3 * 0.9
        d = math.hypot(x - pit.x, y - pit.y)
        calm_ = min(1.0, max(0.12, (d - 4.5) / 6.0))
        z += hills * calm_
        if d < 3.6:
            z -= min(1.0, (3.6 - d) / 1.2) * 7.5
        elif d < 4.8:
            z += (1 - abs(d - 4.2) / 0.6) * 0.7
        return z

    rk = material("ground", (66, 74, 108), 0.85, mottling=0.5, fog=((30, 70, 130), 34, 62))
    bm = bmesh.new()
    step = 0.62
    nx, ny = 150, 120
    grid = []
    for j in range(ny):
        row = []
        for i in range(nx):
            x = (i - nx / 2) * step + random.uniform(-.22, .22)
            y = -16 + j * step + random.uniform(-.22, .22)
            row.append(bm.verts.new((x, y, ground(x, y) + random.uniform(-.09, .09))))
        grid.append(row)
    for j in range(ny - 1):
        for i in range(nx - 1):
            q = (grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i])
            bm.faces.new(q[:3])
            bm.faces.new((q[0], q[2], q[3]))
    mesh_obj("ground", bm, rk, "bg")
    blue = material("lit", (40, 90, 160), 0.3, emit=(70, 190, 255), strength=2.2, fog=((60, 140, 220), 34, 62))
    metal = material("derrick", (96, 104, 134), 0.4, 0.7)
    warm = material("lamp", (60, 30, 0), 0.4, emit=(255, 170, 60), strength=5.0)
    # crystals down the walls of the pit
    for _ in range(90):
        a = random.uniform(0, 6.28)
        q = pit + Vector((math.cos(a) * 3.2, math.sin(a) * 3.2, random.uniform(-4.5, -1.0)))
        cyl(q, q + Vector((-math.cos(a) * .8, -math.sin(a) * .8, random.uniform(.5, 1.4))), .18, 0, blue, "bg", 5)
    light("POINT", pit + Vector((0, 0, -2.2)), (70, 180, 255), 900, 1.0)
    light("POINT", pit + Vector((0, 0, 1.0)), (70, 170, 255), 140, 0.6)
    # lit trenches leading from the pit: the tunnels of Veridia
    for a0, ln in ((3.5, 17), (2.55, 20), (0.35, 15), (1.35, 24), (5.3, 7)):
        a = a0
        p = Vector((pit.x + math.cos(a) * 4.7, pit.y + math.sin(a) * 4.7, 0))
        for _ in range(int(ln / 1.4)):
            a = a * 0.6 + a0 * 0.4 + random.uniform(-.55, .55)
            q = p + Vector((math.cos(a) * 1.4, math.sin(a) * 1.4, 0))
            n = 4
            for k in range(n):
                s, t = p.lerp(q, k / n), p.lerp(q, (k + 1) / n)
                s.z, t.z = ground(s.x, s.y) + 0.22, ground(t.x, t.y) + 0.22
                cyl(s, t, 0.065, 0.065, blue, "bg", 5)
            p = q
    # headframes around the pit and a few sheds
    for a, hh in ((2.6, 3.0), (0.9, 2.4), (3.9, 1.5)):
        base = pit + Vector((math.cos(a) * 4.5, math.sin(a) * 4.5, 0))
        base.z = ground(base.x, base.y)
        top = base + Vector((-math.cos(a) * 1.4, -math.sin(a) * 1.4, hh))
        for dx, dy in ((-.55, -.4), (.55, -.4), (-.55, .4), (.55, .4)):
            cyl(base + Vector((dx, dy, 0)), top, .09, .06, metal, "bg", 6)
        cyl(base + Vector((-.35, -.25, hh * .4)), base + Vector((.35, -.25, hh * .4)), .06, .06, metal, "bg", 6)
        box(top, (0.5, 0.4, 0.3), metal, "bg")
        box(top + Vector((0, -0.22, 0)), (0.16, 0.05, 0.12), warm, "bg", bevel=0.01)
    for x, y in ((-3.6, -1.2), (-4.6, 0.2), (-2.9, 1.8), (8.4, 2.6), (7.9, -0.9), (-5.6, -2.4), (-1.5, 5.8)):
        z = ground(x, y)
        box(Vector((x, y, z + .3)), (random.uniform(.8, 1.4), random.uniform(.6, 1.0), .6), metal, "bg",
            rot=random.uniform(0, 3))
        for k in range(2):
            box(Vector((x - .25 + k * .4, y - .56, z + .34)), (.14, .05, .12), warm, "bg", bevel=0.01)
    sun((-0.75, 0.15, 0.38), (150, 184, 255), 2.4)
    sun((0.6, -0.5, 0.5), (60, 80, 160), 0.35)
    # screen position of the horizon straight ahead and towards the sides
    hz = []
    for ang in (-0.55, -0.27, 0.0, 0.27, 0.55):
        h = cam_pos.z
        dip = math.acos(R / (R + h))
        d = Vector((math.sin(ang) * math.cos(dip), math.cos(ang) * math.cos(dip), -math.sin(dip)))
        hz.append(project(cam_pos + d * 30))
    DATA["horizon"] = hz
    DATA["pit"] = project(pit + Vector((0, 0, -1)))


# ------------------------------------------------- 2a: dark tunnel, head on
def s2a():
    black_world()
    camera(Vector((0, -12, 0)), Vector((0, 0, 0)), 30)
    fog = ((3, 8, 22), 20, 50)
    rk = material("rock", (62, 72, 110), 0.6, mottling=0.45, fog=fog)
    rk2 = material("rock2", (48, 54, 88), 0.5, mottling=0.4, fog=fog)
    cry = material("cry", (50, 110, 170), 0.15, emit=(70, 170, 255), strength=0.9, fog=fog)
    tube(Vector((0, -14, 0)), Vector((0, 1, 0)), 0, 70, 7.0, rk, "bg", seg=72, step=1.0, jag=0.36,
         bend=lambda s: Vector((max(0, s - 22) ** 2 * 0.006, 0, 0)))
    for _ in range(60):
        a, y = random.uniform(0, 6.28), random.uniform(0, 26)
        r = random.uniform(6.2, 7.6)
        rock(Vector((math.cos(a) * r * 1.25, y, math.sin(a) * r * 0.75)),
             (random.uniform(.5, 1.5), random.uniform(.6, 1.6), random.uniform(.4, 1.3)), rk2, "bg", sub=2)
    for x, z, y in ((-6.3, -2.0, 2), (6.8, 1.0, 7), (-4.4, 2.6, 14)):
        for _ in range(5):
            q = Vector((x + random.uniform(-.4, .4), y, z + random.uniform(-.2, .2)))
            cyl(q, q + Vector((-math.copysign(random.uniform(.2, .8), x), 0, random.uniform(.2, .9))), .14, 0,
                cry, "bg", 5)
        light("POINT", Vector((x * 0.85, y - 0.5, z + 0.4)), (70, 160, 255), 55, 0.2)
    light("POINT", Vector((3, 30, 0)), (40, 110, 220), 2600, 2.0)
    light("AREA", Vector((-6, -9, 4)), (90, 130, 230), 170, 3.0, Vector((0, 4, 0)))


# ------------------------------------------------- 2b: swarm rising in a shaft
def s2b():
    black_world()
    cam_pos = Vector((0.0, -9.0, 17.0))
    camera(cam_pos, Vector((0.0, -0.5, -2.0)), 30)
    axis = Vector((0.0, 0.34, -1.0)).normalized()
    fog = ((24, 76, 140), 26, 80)
    rk = material("rock", (56, 64, 100), 0.75, mottling=0.45, fog=fog)
    rk2 = material("rock2", (72, 80, 116), 0.7, mottling=0.4, fog=fog)
    origin = Vector((0.0, -2.2, 2.0))
    tube(origin, axis, -10, 100, 11.5, rk, "bg", seg=90, step=1.0, jag=0.38)
    u = Vector((1, 0, 0))
    v = axis.cross(u).normalized()
    for s, a, sz in ((12, 3.3, 3.0), (17, 0.2, 3.2), (24, 4.4, 3.2), (33, 2.0, 3.8), (43, 5.7, 3.8),
                     (52, 3.6, 4.2), (62, 1.0, 4.4)):
        d = u * math.cos(a) + v * math.sin(a)
        rock(origin + axis * s + d * 11.0, (sz, sz, sz * 0.6), rk2, "bg", sub=3, rough=0.5)
    deep = origin + axis * 62
    light("POINT", deep, (90, 180, 255), 42000, 3.0)
    light("POINT", origin + axis * 38, (60, 140, 255), 3200, 2.0)
    light("AREA", Vector((-9, -5, 11)), (120, 140, 230), 260, 4.0, Vector((0, 0, 0)))
    DATA["deep"] = project(deep)


# ------------------------------------------------- 3a: falling, seen from above
def s3a():
    cam_pos = Vector((0.0, -15.0, 25.0))
    camera(cam_pos, Vector((0.0, 0.0, -1.0)), 34)
    axis = Vector((0.06, 0.52, -1.0)).normalized()
    fog = ((52, 132, 204), 30, 104)
    rk = material("rock", (62, 70, 104), 0.82, mottling=0.45, fog=fog)
    rk2 = material("rock2", (82, 90, 124), 0.8, mottling=0.4, fog=fog)
    cry = material("crystal", (60, 120, 180), 0.2, emit=(90, 196, 255), strength=1.4, fog=fog)
    origin = Vector((0.0, -1.0, 2.0))
    tube(origin, axis, -18, 120, 12.5, rk, "bg", seg=96, step=1.0, jag=0.36)
    u = Vector((1, 0, 0))
    v = axis.cross(u).normalized()
    ledges = [(6, 3.1, 3.4), (10, 0.1, 3.8), (18, 4.3, 3.6), (24, 2.1, 4.0), (31, 5.9, 3.6), (38, 3.5, 4.4),
              (47, 0.9, 4.4), (57, 4.9, 4.6), (68, 2.6, 4.6)]
    for s, a, sz in ledges:
        d = u * math.cos(a) + v * math.sin(a)
        c = origin + axis * s + d * 11.8
        rock(c, (sz, sz, sz * 0.6), rk2, "bg", sub=3, rough=0.5)
        for _ in range(6):
            q = c - d * (sz * random.uniform(.55, 1.0)) + Vector(
                (random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(.4, 1.3)))
            cyl(q, q + Vector((random.uniform(-.3, .3), random.uniform(-.3, .3), random.uniform(.5, 1.3))),
                random.uniform(.12, .22), 0.0, cry, "bg", 5)
        light("POINT", c - d * (sz + 0.6) + Vector((0, 0, 1.2)), (90, 190, 255), 320, 0.3)
    mpos = Vector((-1.4, -0.6, 1.2))
    mech("mod", mpos, {"L": (-38, 62, -6, 9), "R": (-6, 34, 14, 12), "guns": 4},
         yaw=math.radians(-16), pitch=math.radians(-40), roll=math.radians(13), scale=1.2)
    deep = origin + axis * 70
    light("POINT", deep, (120, 200, 255), 105000, 3.0)
    light("POINT", origin + axis * 40, (80, 160, 255), 9000, 2.0)
    light("POINT", origin + axis * 16, (90, 130, 240), 1300, 1.5)
    light("AREA", mpos + Vector((-6, -6, 5)), (196, 214, 255), 620, 3.0, mpos)
    light("AREA", mpos + Vector((5, 4, 3)), (150, 214, 255), 1600, 2.0, mpos)
    light("AREA", mpos + Vector((-5, 4, 0)), (110, 170, 255), 900, 2.0, mpos)
    light("POINT", mpos + Vector((0.3, -0.4, -3.0)), (255, 160, 70), 380, 0.5)
    DATA["deep"] = project(deep)


# ------------------------------------------------- 3b: falling, seen from below
def s3b():
    cam_pos = Vector((0.0, -11.0, -24.0))
    camera(cam_pos, Vector((0.0, 0.0, 0.5)), 38)
    mpos = Vector((0.6, 0.0, -1.2))
    up = (Vector((0.0, 0.0, 3.0)) - cam_pos).normalized()
    fog = ((110, 176, 236), 38, 108)
    rk = material("rock", (64, 70, 106), 0.82, mottling=0.45, fog=fog)
    rk2 = material("rock2", (50, 54, 86), 0.8, mottling=0.4, fog=fog)
    cry = material("crystal", (60, 120, 180), 0.2, emit=(90, 196, 255), strength=1.3, fog=fog)
    tube(cam_pos, up, 2, 125, 11.0, rk, "bg", seg=96, step=1.0, jag=0.38)
    u = up.orthogonal().normalized()
    v = up.cross(u)
    for i in range(26):
        s = 20 + i * 3.0 + random.uniform(-1, 1)
        a = i * 2.4
        d = u * math.cos(a) + v * math.sin(a)
        c = cam_pos + up * s + d * 10.6
        sz = random.uniform(2.0, 3.8)
        rock(c, (sz, sz, sz * 0.7), rk2, "bg", sub=3, rough=0.55)
        if i % 3 == 0:
            for _ in range(5):
                q = c - d * (sz * random.uniform(.8, 1.0)) + Vector([random.uniform(-.8, .8) for _ in range(3)])
                cyl(q, q - d * random.uniform(.6, 1.4) + up * random.uniform(-.5, .5), .16, 0.0, cry, "bg", 5)
            light("POINT", c - d * (sz + 1.2), (90, 190, 255), 340, 0.3)
    mech("mod", mpos, {"L": (-30, 50, -4, 14), "R": (-2, 30, 14, 14), "guns": 8},
         yaw=math.radians(-12), pitch=math.radians(-6), roll=math.radians(16), scale=1.2)
    top = cam_pos + up * 82 + u * -5 + v * 5
    light("POINT", top, (170, 218, 255), 90000, 3.0)
    light("POINT", cam_pos + up * 52, (100, 170, 255), 9000, 2.0)
    light("POINT", cam_pos + up * 22 + v * 5, (80, 120, 230), 900, 1.0)
    light("AREA", mpos + Vector((-6, -4, -3)), (120, 150, 240), 300, 3.0, mpos)
    light("AREA", mpos + Vector((6, 2, 4)), (150, 214, 255), 1500, 2.0, mpos)
    light("AREA", mpos + Vector((-4, -6, -8)), (170, 196, 255), 420, 2.0, mpos)
    light("AREA", mpos + Vector((-5, 4, 3)), (120, 180, 255), 1100, 2.0, mpos)
    light("POINT", mpos + Vector((0.2, -0.3, -2.8)), (255, 150, 60), 520, 0.5)
    DATA["top"] = project(top)


# ------------------------------------------------- 4: the cavern
def cavern(glow_x, fog_far):
    black_world()
    fog = (fog_far, 30, 96)
    rk = material("rock", (66, 74, 108), 0.8, mottling=0.45, fog=fog)
    rk2 = material("rock2", (50, 56, 90), 0.75, mottling=0.4, fog=fog)
    # back wall, set back around the glow
    for _ in range(520):
        x, z = random.uniform(-44, 44), random.uniform(-19, 19)
        hole = math.exp(-((x - glow_x) / 13) ** 2 - (z / 11) ** 2)
        rock(Vector((x, 40 + 14 * hole + random.uniform(-2, 2), z)),
             (random.uniform(2, 4.5), random.uniform(1.5, 3), random.uniform(1.5, 4)), rk2, "bg", sub=2, rough=0.55)
    # floor and roof with stalagmites and stalactites
    for side in (-1, 1):
        for _ in range(240):
            x, y = random.uniform(-34, 34), random.uniform(0, 40)
            edge = (abs(x - glow_x) / 34) ** 2 * 5
            z = side * (12.5 - edge * (1.0 if side > 0 else 0.6) + random.uniform(-1, 1))
            rock(Vector((x, y, z)), (random.uniform(1.4, 3.4), random.uniform(1.4, 3.4), random.uniform(.8, 2.2)),
                 rk, "bg", sub=2, rough=0.5)
        for _ in range(46):
            x, y = random.uniform(-26, 26), random.uniform(3, 36)
            if abs(x - glow_x) < 6 and y < 24:
                continue
            base = Vector((x, y, side * (12 - (abs(x - glow_x) / 34) ** 2 * 5)))
            tip = base - Vector((random.uniform(-1, 1), random.uniform(-1, 1), side * random.uniform(2.5, 9)))
            cyl(base, tip, random.uniform(.7, 1.7), 0.0, rk, "bg", 6)
    light("POINT", Vector((glow_x, 46, -1)), (80, 180, 255), 44000, 4.0)
    light("POINT", Vector((glow_x - 12, 28, -8)), (70, 140, 255), 5000, 2.0)
    light("POINT", Vector((glow_x + 16, 24, 6)), (110, 110, 240), 3000, 2.0)
    light("AREA", Vector((-14, -8, 12)), (120, 150, 230), 900, 6.0, Vector((0, 14, 0)))


def silhouette_mech(pos, scale, yaw):
    mech("mod", pos, {"L": (-10, 22, -10, 14), "R": (-4, 14, -8, 14), "guns": 2}, yaw=yaw, scale=scale)
    light("AREA", pos + Vector((3, 5, 3)), (130, 210, 255), 500, 1.0, pos)
    light("AREA", pos + Vector((-3, 5, 1)), (130, 210, 255), 350, 1.0, pos)


def s4a():
    camera(Vector((0, -22, 1.5)), Vector((0, 10, -0.6)), 28)
    cavern(2.0, (22, 70, 132))
    ledge = material("ledge", (34, 40, 70), 0.8, mottling=0.4)
    for x, y, z, s in ((-9.5, -6, -6.6, 3.0), (-6.6, -6.5, -7.4, 2.6), (10.5, -5, -7.2, 3.2),
                       (13.0, -4, -4.8, 2.4), (-13, -4, -4.6, 2.6), (3.6, -7, -8.2, 2.2), (-2.4, -7, -8.4, 2.4), (-6.0, -6, -5.3, 1.7)):
        rock(Vector((x, y, z)), (s, s, s * 0.7), ledge, "fg", sub=3, rough=0.55)
    silhouette_mech(Vector((-6.0, -6.0, -2.35)), 0.55, math.radians(200))
    DATA["glow"] = project(Vector((2.0, 44, -1)))


def s4b():
    camera(Vector((0, -20, -2.5)), Vector((0, 10, 0.6)), 30)
    cavern(0.0, (22, 58, 118))
    chit = material("hive", (34, 26, 48), 0.6, 0.2, mottling=0.4, fog=((30, 74, 140), 30, 80))
    pod = material("pod", (60, 20, 0), 0.4, emit=(255, 130, 40), strength=2.4, fog=((60, 90, 150), 30, 80))
    # the hive: a twisted column of chitin studded with glowing pods
    for i in range(34):
        t = i / 33
        z = -12 + 24 * t
        w = 1.2 + 3.8 * abs(t - 0.5) ** 1.5 * 2
        for k in range(3):
            a = t * 9 + k * 2.1
            p = Vector((math.cos(a) * w, 30 + math.sin(a) * w, z))
            rock(p, (1.1, 1.1, 0.9), chit, "bg", sub=2, rough=0.5)
            if random.random() < 0.42:
                q = p + Vector((p.x * 0.28, -1.15, random.uniform(-.4, .4)))
                rock(q, (.28, .28, .38), pod, "bg", sub=2, rough=0.15)
    for x, z in ((-13, 5), (12, -4), (17, 7)):
        for _ in range(16):
            p = Vector((x + random.uniform(-2.2, 2.2), 32 + random.uniform(-2, 2), z + random.uniform(-2, 2)))
            rock(p, random.uniform(.8, 1.6), chit, "bg", sub=2, rough=0.5)
            if random.random() < 0.35:
                rock(p + Vector((0, -1.5, 0)), .22, pod, "bg", sub=2, rough=0.1)
    light("POINT", Vector((0, 26, -2)), (255, 120, 40), 900, 1.0)
    silhouette_mech(Vector((-1.9, -8.0, -3.0)), 0.58, math.radians(195))
    ledge = material("ledge", (16, 20, 38), 0.8, mottling=0.4)
    for x, z, s in ((-1.5, -6.2, 1.7), (-4.6, -7.0, 2.2), (1.2, -7.2, 2.0), (6.5, -7.6, 2.0)):
        rock(Vector((x, -7.5, z)), (s, s, s * 0.6), ledge, "fg", sub=3, rough=0.55)
    DATA["glow"] = project(Vector((0, 40, -2)))
    DATA["mech"] = project(POINTS["centre"])


{"1a": s1a, "1b": s1b, "2a": s2a, "2b": s2b, "3a": s3a, "3b": s3b, "4a": s4a, "4b": s4b}[NAME]()

if "jets" in POINTS:
    DATA["centre"] = project(POINTS["centre"])
    DATA["jets"] = [[project(a), project(b), r] for a, b, r in POINTS["jets"]]
    cam = scene.camera.location
    right = scene.camera.matrix_world.to_3x3() @ Vector((1, 0, 0))
    DATA["lamps"] = [[project(c), abs(project(c + right * rad)[0] - project(c)[0]),
                      front.dot((cam - c).normalized())] for c, rad, front in POINTS["lamps"]]
for ob in scene.objects:
    if ob.type == "LIGHT":
        ob.visible_camera = False      # only their light, never the lamp itself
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
