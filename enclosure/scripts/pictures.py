"""Draws every picture in ../classic/pictures with Blender 4.2, without opening its window:

  blender -b --factory-startup --python pictures.py -- PARTS PHOTO OUT [name ...]

PARTS  folder from export.for_pictures(), made inside Fusion
PHOTO  folder from sample_photo.py, plus hello.png, a copy of firmware/docs/screens/hello-landscape.png
OUT    where the PNG files go. Names are the functions marked @picture
Millimetres and axes as in ../params.py. These are drawings, nothing here is a photo.
"""
import importlib.util
import math
import pathlib
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = pathlib.Path(__file__).resolve().parent
PARTS, PHOTO, OUT = (pathlib.Path(q) for q in sys.argv[sys.argv.index("--") + 1:][:3])
ONLY = sys.argv[sys.argv.index("--") + 4:]
sys.dont_write_bytecode = True


def _module(name):
    spec = importlib.util.spec_from_file_location(f"frame_{name}", HERE / f"{name}.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


ST = _module("stand")
P, SWAP = ST.P, ST.STL.SWAP
C, S = ST.C, ST.S
K = 0.01                                    # one Blender unit is 100 mm
SIZE = (2000, 1400)
WOOD, CREAM, ORANGE = (0.16, 0.070, 0.030), (0.80, 0.72, 0.58), (0.95, 0.09, 0.0)
RAILS = ["Rail top", "Rail bottom", "Rail left", "Rail right"]
PICTURES = {}


def picture(f):
    PICTURES[f.__name__.replace("_", "-")] = f
    return f


# --- Scene -----------------------------------------------------------------------------
def clean():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    bpy.context.preferences.addons["cycles"].preferences.compute_device_type = "METAL" if sys.platform == "darwin" else "NONE"
    bpy.context.preferences.addons["cycles"].preferences.get_devices()
    for q in bpy.context.preferences.addons["cycles"].preferences.devices:
        q.use = True
    sc.render.engine = "CYCLES"
    sc.cycles.device = "GPU"
    sc.cycles.samples = 128
    sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = SIZE
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.world = bpy.data.worlds.new("World")
    sc.world.use_nodes = True
    return sc


def world(colour, strength):
    b = bpy.context.scene.world.node_tree.nodes["Background"]
    b.inputs[0].default_value, b.inputs[1].default_value = (*colour, 1), strength


def material(name, colour, rough=0.5, metal=0.0, glow=0.0, round_by=0.35, coat=0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*colour, 1)
    b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value = rough, metal
    b.inputs["Coat Weight"].default_value = coat
    if glow:
        b.inputs["Emission Color"].default_value, b.inputs["Emission Strength"].default_value = (*colour, 1), glow
    if round_by:                            # edges catch a little light, like on a real part
        n = m.node_tree.nodes.new("ShaderNodeBevel")
        n.inputs["Radius"].default_value = round_by * K
        m.node_tree.links.new(n.outputs[0], b.inputs["Normal"])
    return m


LOOK = {"Glass": ((0.012, 0.012, 0.014), 0.12, 0, 0), "Metal back": ((0.55, 0.56, 0.58), 0.38, 0.9, 0), "Screw posts": ((0.75, 0.70, 0.55), 0.3, 1, 0),
        "Circuit board": ((0.015, 0.10, 0.16), 0.4, 0, 0), "Main chip": ((0.02, 0.02, 0.022), 0.4, 0, 0), "Wi-Fi module": ((0.6, 0.6, 0.62), 0.3, 1, 0),
        "microSD card": ((0.02, 0.10, 0.55), 0.4, 0, 0), "USB-C plug": ((0.03, 0.03, 0.033), 0.5, 0, 0)}


def part(name, at=None, colour=None):
    """Loads one component. Returns its objects, already in their place in the frame."""
    out = []
    for path in sorted(PARTS.glob(f"{name}--*.stl")):
        me = bpy.data.meshes.new(path.stem)
        tri = ST.STL.read(path)
        bm = bmesh.new()
        seen = {}
        for t in tri:
            v = [seen.setdefault(tuple(round(q, 4) for q in p), None) or seen.__setitem__(tuple(round(q, 4) for q in p), bm.verts.new([q * K for q in p]))
                 or seen[tuple(round(q, 4) for q in p)] for p in t]
            if len(set(v)) == 3:
                try:
                    bm.faces.new(v)
                except ValueError:
                    pass
        o = bpy.data.objects.new(path.stem, me)
        bpy.context.collection.objects.link(o)
        n = path.stem.split("--")[1][3:]
        if name in RAILS:                   # the light inner edge starts where the filament is swapped
            side = name.split()[1]
            up = {"bottom": (0, C, -S), "top": (0, -C, -S), "right": (-C, 0, -S), "left": (C, 0, -S)}[side]
            base = {"bottom": (0, -P.OUT_H / 2, P.FOOT_Z), "top": (0, P.OUT_H / 2, P.FOOT_Z), "right": (P.OUT_W / 2, 0, P.FOOT_Z), "left": (-P.OUT_W / 2, 0, P.FOOT_Z)}[side]
            up, spot = Vector(up), (Vector(base) + Vector(up) * SWAP) * K
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=spot, plane_no=up)
            me.materials.append(material("Main colour", WOOD))
            me.materials.append(material("Light colour", CREAM, 0.55))
            for f in bm.faces:
                f.material_index = 1 if (f.calc_center_median() - spot).dot(up) > 0 else 0
        elif colour:
            me.materials.append(material(f"Colour {colour}", colour))
        elif name.startswith("REF"):
            c, rough, metal, _ = LOOK.get(n, ((0.62, 0.62, 0.62), 0.4, 0.3, 0))
            me.materials.append(material(n, c, rough, metal))
        else:
            me.materials.append(material("Main colour", WOOD))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(me)
        bm.free()
        if at:
            o.matrix_world = at
        out.append(o)
    if not out:
        raise RuntimeError(f"no files for {name}")
    return out


def shift(x=0.0, y=0.0, z=0.0):
    return Matrix.Translation((x * K, y * K, z * K))


def around(point, axis, angle):
    p = Vector(point) * K
    return Matrix.Translation(p) @ Matrix.Rotation(math.radians(angle), 4, axis) @ Matrix.Translation(-p)


def tube(pts, d, colour, name="Cable", rough=0.5, at=None):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions, cu.bevel_depth, cu.bevel_resolution, cu.use_fill_caps = "3D", d / 2 * K, 6, True
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts) - 1)
    for q, p in zip(sp.points, pts):
        q.co = (*(v * K for v in p), 1)
    o = bpy.data.objects.new(name, cu)
    cu.materials.append(material(f"Wire {colour}", colour, rough, round_by=0))
    bpy.context.collection.objects.link(o)
    for s in cu.splines:
        s.use_smooth = True
    if at:
        o.matrix_world = at
    return o


def smooth(pts, steps=16):
    """A round line through the points."""
    out = []
    q = [pts[0], *pts, pts[-1]]
    for i in range(1, len(q) - 2):
        for k in range(steps):
            t = k / steps
            out.append(tuple(0.5 * (2 * q[i][j] + (q[i + 1][j] - q[i - 1][j]) * t + (2 * q[i - 1][j] - 5 * q[i][j] + 4 * q[i + 1][j] - q[i + 2][j]) * t * t
                                    + (3 * q[i][j] - q[i - 1][j] - 3 * q[i + 1][j] + q[i + 2][j]) * t ** 3) for j in range(3)))
    return out + [tuple(pts[-1])]


def strip(pts, across, width, colour, thick=0.35):
    """A flat cable. across is the direction of its width."""
    me, a = bpy.data.meshes.new("Ribbon"), Vector(across).normalized() * width / 2
    v = [tuple(((Vector(p) + s * a) * K)) for p in pts for s in (-1, 1)]
    me.from_pydata(v, [], [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(len(pts) - 1)])
    o = bpy.data.objects.new("Ribbon", me)
    o.modifiers.new("t", "SOLIDIFY").thickness = thick * K
    me.materials.append(material("Ribbon", colour, 0.45, round_by=0))
    for f in me.polygons:
        f.use_smooth = True
    bpy.context.collection.objects.link(o)
    return o


def box(x1, x2, y1, y2, z1, z2, colour, name="Box", rough=0.5, metal=0.0, at=None):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    o.matrix_world = (at or Matrix()) @ Matrix.Translation(Vector(((x1 + x2) / 2, (y1 + y2) / 2, (z1 + z2) / 2)) * K) @ Matrix.Diagonal((abs(x2 - x1) * K, abs(y2 - y1) * K, abs(z2 - z1) * K, 1))
    me.materials.append(material(f"{name} {colour}", colour, rough, metal, round_by=0))
    bpy.context.collection.objects.link(o)
    return o


def arrow(pts, thick=5.0, at=None):
    """An orange arrow along the points."""
    m = material("Arrow", ORANGE, 0.6, glow=0.16, round_by=0)
    a, b = Vector(pts[-2]), Vector(pts[-1])
    way = (b - a).normalized()
    o = tube(list(pts[:-1]) + [tuple(b - way * thick * 2.2)], thick, ORANGE, "Arrow", at=at)
    o.data.materials[0] = m
    bpy.ops.mesh.primitive_cone_add(vertices=48, radius1=thick * 1.25 * K, radius2=0, depth=thick * 2.8 * K)
    c = bpy.context.object
    c.matrix_world = (at or Matrix()) @ Matrix.Translation((b - way * thick * 1.4) * K) @ way.to_track_quat("Z", "Y").to_matrix().to_4x4()
    c.data.materials.append(m)
    for q in (o, c):
        q.visible_shadow = False


def screw(x, y, z, at=None):
    """Head at height z, shaft below it."""
    m = material("Screw", (0.60, 0.61, 0.63), 0.28, 1.0, round_by=0.2)
    bm = bmesh.new()
    r, h = P.SCREW_HEAD_D / 2, P.SCREW_HEAD_T
    bmesh.ops.create_cone(bm, cap_ends=True, segments=48, radius1=r * K, radius2=r * 0.72 * K, depth=h * K, matrix=Matrix.Translation((0, 0, h / 2 * K)))
    bmesh.ops.create_cone(bm, cap_ends=True, segments=32, radius1=1.2 * K, radius2=1.2 * K, depth=P.SCREW_L * K, matrix=Matrix.Translation((0, 0, -P.SCREW_L / 2 * K)))
    me = bpy.data.meshes.new("Screw")
    bm.to_mesh(me)
    bm.free()
    me.materials.append(m)
    o = bpy.data.objects.new("Screw", me)
    o.matrix_world = (at or Matrix()) @ shift(x, y, z)
    bpy.context.collection.objects.link(o)
    for a in (0, 90):                       # the cross
        q = box(-1.5, 1.5, -0.3, 0.3, h - 0.5, h + 0.02, (0.02, 0.02, 0.02), "Cross")
        q.matrix_world = o.matrix_world @ Matrix.Rotation(math.radians(a + 45), 4, "Z") @ q.matrix_world


SCREWS = [(x, s * P.POST_CORNER_Y) for x in P.POST_CORNER_X for s in (1, -1)] + [(P.POST_MIDDLE_X[1], P.POST_MIDDLE_Y), (P.POST_MIDDLE_X[1], -P.POST_MIDDLE_Y), (P.POST_MIDDLE_X[0], -P.POST_MIDDLE_Y)]


def light(at, aim, size, power, colour=(1, 1, 1)):
    la = bpy.data.lights.new("Light", "AREA")
    la.size, la.energy, la.color = size * K, power, colour
    o = bpy.data.objects.new("Light", la)
    p = Vector(at) * K
    o.matrix_world = Matrix.Translation(p) @ (Vector(aim) * K - p).to_track_quat("-Z", "Y").to_matrix().to_4x4()
    bpy.context.collection.objects.link(o)


def camera(at, aim, lens=70.0, up="Y"):
    ca = bpy.data.cameras.new("Camera")
    ca.lens, ca.clip_end = lens, 1000
    o = bpy.data.objects.new("Camera", ca)
    p = Vector(at) * K
    o.matrix_world = Matrix.Translation(p) @ (Vector(aim) * K - p).to_track_quat("-Z", up).to_matrix().to_4x4()
    bpy.context.collection.objects.link(o)
    bpy.context.scene.camera = o


def bench(aim=(0, -10, 0), eye=(0.10, -0.80, 1.0), far=980, lens=70.0):
    """The same table, light and view for all building steps."""
    clean().view_settings.exposure = 0.75
    world((0.95, 0.97, 1.0), 0.55)
    table = material("Table", (0.70, 0.68, 0.64), 0.85, round_by=0)
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, P.FRONT_Z * K))
    bpy.context.object.data.materials.append(table)
    light((-500, 300, 800), (0, 0, 0), 500, 130, (1.0, 0.97, 0.92))
    light((600, -400, 600), (0, 0, 0), 600, 40, (0.92, 0.96, 1.0))
    e = Vector(eye).normalized() * far
    camera(Vector(aim) + e, aim, lens)


def screen(at=None):
    out = part("REF screen", at)
    for (x, y), h in ((P.SCREEN_RIBBON, 10), (P.SCREEN_POWER, 4)):
        out.append(box(x - 2.5, x + 2.5, y - h, y + h, P.SCREEN_BODY_T, P.SCREEN_BODY_T + 2.2, (0.75, 0.73, 0.68), "Socket", at=at))
    return out


def photo(way, at, file=None, glow=1.15):
    """The picture on the screen, seen from the front."""
    w, h = P.PICTURE_W / 2, P.PICTURE_H / 2
    me = bpy.data.meshes.new("Photo")
    me.from_pydata([(w * K, -h * K, -0.0004), (-w * K, -h * K, -0.0004), (-w * K, h * K, -0.0004), (w * K, h * K, -0.0004)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new()
    places = [(0, 0), (1, 0), (1, 1), (0, 1)] if way == "landscape" else [(0, 0), (0, 1), (1, 1), (1, 0)]
    for i, q in enumerate(places):
        uv.data[i].uv = q
    m = bpy.data.materials.new("Photo")
    m.use_nodes = True
    t, b = m.node_tree, m.node_tree.nodes["Principled BSDF"]
    im = t.nodes.new("ShaderNodeTexImage")
    im.image = bpy.data.images.load(str(PHOTO / f"{file or way}.png"))
    b.inputs["Base Color"].default_value, b.inputs["Roughness"].default_value = (0.01, 0.01, 0.01, 1), 0.12
    t.links.new(im.outputs[0], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = glow
    me.materials.append(m)
    o = bpy.data.objects.new("Photo", me)
    o.matrix_world = at
    bpy.context.collection.objects.link(o)


def upright(way):
    """Stands the frame on a table at height 0. The viewer looks along +y."""
    high = P.OUT_H if way == "landscape" else P.OUT_W
    floor = -high / 2 * C - P.FOOT_Z * S
    if way == "landscape":
        m = Matrix(((-1, 0, 0, 0), (0, S, C, 0), (0, C, -S, -floor * K), (0, 0, 0, 1)))
    else:
        m = Matrix(((0, -1, 0, 0), (-S, 0, C, 0), (-C, 0, -S, -floor * K), (0, 0, 0, 1)))
    return m


def leg_turn(angle):
    return around((P.HUB_X, P.HUB_Y, 0), "Z", angle)


def frame(way, at=None, leg=True, cable=True, card=True, with_photo=True, leg_angle=None):
    """The finished frame."""
    at = at or upright(way)
    for n in RAILS + ["Back left", "Back right", "Board tray"]:
        part(n, at)
    screen(at)
    part("REF main board", at)
    turn = leg_turn((0 if way == "landscape" else 90) if leg_angle is None else leg_angle)
    part("Disc", at @ turn)
    if leg:
        part("Leg", at @ turn)
    for q in part("REF card and plug", at):
        q.hide_render = ("SD" in q.name and not card) or ("USB" in q.name and not cable)
    for x, y in SCREWS:
        screw(x, y, P.BACK_Z, at)
    if with_photo:
        photo(way, at)
    if cable:
        pts = ST.standing(way)
        a, b = pts[-2], pts[-1]                  # goes on along the table
        far = [tuple(b[i] + (b[i] - a[i]) / math.dist(a, b) * q for i in range(3)) for q in (40, 120, 400)]
        tube(smooth(pts[::2] + far, 6), P.CABLE_D, (0.03, 0.03, 0.033), at=at)


# --- Building steps -----------------------------------------------------------------------
@picture
def step_1():
    """The disc snaps into the right half of the back, from the inside."""
    bench((48, 4, 12), (-0.15, -0.85, 1.0), 590)
    flip = Matrix.Translation((0.9, 0, 0)) @ Matrix.Rotation(math.pi, 4, "Y")        # lies on its outside
    base = shift(z=P.FRONT_Z + P.BACK_Z) @ flip
    part("Back right", base)
    part("Disc", base @ shift(z=-48))
    x = 90 - P.HUB_X
    arrow([(x, P.HUB_Y, 92), (x, P.HUB_Y, 62)])


@picture
def step_2():
    """The tray slides into the bottom rail from the inner side."""
    bench((4, -66, 5), (0.10, -0.60, 1.0), 640)
    part("Rail bottom")
    part("Board tray", shift(y=44), CREAM)
    for x in (-2, 52):
        arrow([(x, -16, 24), (x, -56, 24)], 4.5)


@picture
def step_3():
    """Both long rails lie face down, a little too far apart. The screen goes in, then push them together."""
    bench((0, -6, 12), (0.10, -0.62, 1.0), 960)
    part("Rail top", shift(y=9))
    part("Rail bottom", shift(y=-9))
    part("Board tray", shift(y=-9), CREAM)
    screen(shift(z=46))
    for x in (-70, 70):
        arrow([(x, 0, 118), (x, 0, 78)])
    arrow([(0, -165, 2), (0, -125, 2)])
    arrow([(0, 165, 2), (0, 125, 2)])


@picture
def step_4():
    """The side rails slide in. Their tongues go into the long rails."""
    bench((0, -2, 0), far=990)
    part("Rail top")
    part("Rail bottom")
    part("Board tray", colour=CREAM)
    screen()
    part("Rail left", shift(x=-52))
    part("Rail right", shift(x=52))
    arrow([(-232, 0, 6), (-206, 0, 6)], 6)
    arrow([(232, 0, 6), (206, 0, 6)], 6)


def wires(angle):
    """Both cables of the screen. The board is tilted in its tray by this angle."""
    hinge = around((0, P.BOARD_Y, P.PCB_BACK_Z), "X", angle)
    part("REF main board", hinge)
    at = lambda x, y, z: tuple((hinge @ (Vector((x, y, z)) * K)) / K)                        # noqa: E731
    z, fold, w = P.SCREEN_BODY_T + 0.5, 26.5, P.RIBBON_W
    sx, sy = P.BOARD_X + P.BOARD_RIBBON_Y, P.BOARD_MID_Y
    a, b = at(sx, sy, P.BOARD_Z - P.BOARD_RIBBON_Z), at(sx, sy, P.BOARD_Z - P.BOARD_RIBBON_Z - 9)
    ribbon = (0.82, 0.83, 0.85)
    above = lambda pts: [(x, y, max(q, z)) if y > P.TRAY_METAL_Y else (x, y, q) for x, y, q in pts]          # on the metal, not in it     # noqa: E731
    strip(above(smooth([a, b, (sx - 4, -62, z + 10), (fold + 4, -44, z), (fold, -20, z), (fold, P.SCREEN_RIBBON[1] + w / 2, z)], 10)), (1, 0.12, 0), w, ribbon)
    strip([(fold - w / 2, P.SCREEN_RIBBON[1], z + 0.5), (P.SCREEN_RIBBON[0] - 1, P.SCREEN_RIBBON[1], z + 0.5)], (0, 1, 0), w, ribbon)
    px = P.BOARD_X + P.BOARD_POWER_Y
    for k, colour in ((-0.9, (0.55, 0.01, 0.01)), (0.9, (0.015, 0.015, 0.015))):
        a, b = at(px, sy + 2 * k, P.BOARD_Z - P.BOARD_TOP_T), at(px, sy + 2 * k, P.BOARD_Z - P.BOARD_TOP_T - 10)
        tube(above(smooth([a, b, (px + k, -62, z + 12), (px + 2 + k, -46, z + 1), (20 + k, -34, z + 1), (44, P.SCREEN_POWER[1] - 10 + k, z + 1), (P.SCREEN_POWER[0] - 2, P.SCREEN_POWER[1] + k, z + 1)], 10)),
             1.5, colour)


@picture
def step_5():
    """Both cables are plugged in. The board goes into its tray at a slant, then folds down."""
    bench((24, -44, 14), (-0.62, -0.42, 0.80), 600)
    for n in RAILS:
        part(n)
    part("Board tray", colour=CREAM)
    screen()
    wires(45)
    r, c = 37, (P.BOARD_Y, P.PCB_BACK_Z)
    arrow([(-22, c[0] + r * math.cos(math.radians(q)), c[1] + r * math.sin(math.radians(q))) for q in range(58, 6, -4)], 3.4)


@picture
def step_6():
    """Both halves of the back, then seven equal screws."""
    bench((0, 2, 26), far=880)
    for n in RAILS:
        part(n)
    part("Board tray", colour=CREAM)
    screen()
    wires(0)
    part("Back left", shift(x=-10, z=46))
    part("Back right", shift(x=10, z=46))
    part("Disc", shift(x=10, z=46))
    for x, y in SCREWS:
        s = -10 if x < 0 and (x, y) != (P.POST_MIDDLE_X[1], P.POST_MIDDLE_Y) else 10
        screw(x + s, y, 92)


@picture
def step_7():
    """Card and USB-C cable go into the open corner."""
    bench((66, -72, 14), (0.30, -0.50, 1.0), 470)
    frame("landscape", Matrix(), leg=False, cable=False, card=False, with_photo=False)
    for q in part("REF card and plug"):
        sd = "SD" in q.name
        q.matrix_world = shift(x=16, z=16) if sd else shift(x=20, z=0)
        q.hide_render = False
    z = P.PLUG_Z
    x0 = P.PLUG_X + P.PLUG_L + 18
    tube(smooth([(x0, P.BOARD_MID_Y, z), (x0 + 14, P.BOARD_MID_Y, z + 1), (x0 + 34, P.BOARD_MID_Y - 3, z + 16), (x0 + 60, P.BOARD_MID_Y - 10, z + 40), (x0 + 140, P.BOARD_MID_Y - 40, z + 60)]),
         P.CABLE_D, (0.03, 0.03, 0.033))
    arrow([(76, P.BOARD_MID_Y, 50), (57, P.BOARD_MID_Y, 32)], 3.2)
    arrow([(122, P.BOARD_MID_Y + 17, 20), (96, P.BOARD_MID_Y + 17, 20)], 3.2)


@picture
def step_8():
    """The hooks of the leg go into the two windows, then push it up until it clicks."""
    bench((25, 6, 50), (1.0, -0.72, 0.62), 760)
    frame("landscape", Matrix(), leg=False, cable=False, card=True, with_photo=False)
    part("Leg", shift(y=-P.SLIDE - 4, z=48))
    arrow([(P.HUB_X + 34, P.HUB_Y - 8, 78), (P.HUB_X + 34, P.HUB_Y - 8, 34)], 4.5)
    arrow([(P.HUB_X + 34, P.HUB_Y - 8, 25), (P.HUB_X + 34, P.HUB_Y + 30, 25)], 4.5)


@picture
def step_9():
    """Standing on the table and switched on."""
    bench((0, 0, 0), (0, -1, 1), 980)
    for o in list(bpy.data.objects):        # the table is at height 0 here, because the frame stands
        if o.type == "MESH":
            o.location.z = 0
        elif o.type == "CAMERA":
            bpy.data.objects.remove(o)
    light((-300, -900, 500), (0, 0, 90), 500, 60, (1.0, 0.98, 0.95))
    camera((-300, -900, 330), (-6, 10, 92), 62)
    frame("landscape", with_photo=False)
    photo("landscape", upright("landscape"), "hello", 0.62)


@picture
def turn_leg():
    """Lift the frame and turn the leg a quarter, until it clicks again."""
    bench((6, 4, 24), (0.22, -0.62, 1.0), 800)
    frame("landscape", Matrix(), cable=False, with_photo=False, leg_angle=0)
    for q in part("Leg", leg_turn(90)):
        q.data.materials[0] = ghost()
    r = 104
    arrow([(P.HUB_X + r * math.sin(math.radians(q)), P.HUB_Y - r * math.cos(math.radians(q)), 60) for q in range(24, 68, 3)], 6)


def ghost():
    m = material("Ghost", (0.9, 0.5, 0.25), 0.6, round_by=0)
    m.node_tree.nodes["Principled BSDF"].inputs["Alpha"].default_value = 0.35
    return m


@picture
def colour_swap():
    """A long rail on the printer, with the line where the light filament starts."""
    bench((0, -4, 8), (0.1, -0.75, 0.62), 720)
    t = P.PRINT_BED / 2
    z = P.FRONT_Z
    box(-t, t, -t, t, z, z + 1.5, (0.045, 0.05, 0.055), "Bed", 0.6)
    turn = ST.STL._rail("top")
    origin = Vector(turn(0, 0, 0))
    m = Matrix([[turn(*(1 if i == j else 0 for i in range(3)))[r] - origin[r] for j in range(3)] + [0] for r in range(3)] + [[0, 0, 0, 1]])
    low = min((m @ v.co).z for o in part("Rail top") for v in o.data.vertices)
    pts = [m @ v.co for o in bpy.data.objects if o.name.startswith("Rail top") for v in o.data.vertices]
    mid = [(min(p[i] for p in pts) + max(p[i] for p in pts)) / 2 for i in (0, 1)]
    at = Matrix.Translation((-mid[0], -mid[1], (z + 1.5) * K - low)) @ m
    for o in bpy.data.objects:
        if o.name.startswith("Rail top"):
            o.matrix_world = at
    h = z + 1.5 + SWAP
    for s in (-1, 1):                       # two arrows at the height of the swap
        arrow([(s * 62 + 60, s * 62 - 60, h), (s * 62 + 26, s * 62 - 26, h)], 4)


@picture
def fit_test():
    """The four test pieces, next to each other as they go together."""
    bench((0, 0, 4), (0.12, -0.75, 1.0), 390)
    tri = ST.STL.read(ST.STL.FILES / "fit-test.stl")
    me = bpy.data.meshes.new("Test")
    me.from_pydata([tuple(q * K for q in p) for t in tri for p in t], [], [(3 * i, 3 * i + 1, 3 * i + 2) for i in range(len(tri))])
    me.materials.append(material("Main colour", WOOD))
    o = bpy.data.objects.new("Test", me)
    o.matrix_world = shift(-76, -28, P.FRONT_Z)
    bpy.context.collection.objects.link(o)


@picture
def exploded():
    """All parts, pulled apart."""
    bench((0, 4, 100), (0.75, -0.95, 0.62), 1420, 70)
    for n, q in (("Rail top", dict(y=60)), ("Rail bottom", dict(y=-60)), ("Rail left", dict(x=-70)), ("Rail right", dict(x=70))):
        part(n, shift(**q))
    screen(shift(z=34))
    part("Board tray", shift(y=-60, z=30), CREAM)
    part("REF main board", shift(y=-60, z=56))
    part("Disc", shift(x=14, z=92))
    part("Back left", shift(x=-14, z=172))
    part("Back right", shift(x=14, z=172))
    part("Leg", shift(x=14, z=222))
    for x, y in SCREWS:
        screw(x + (-14 if x < 0 and y < 0 or x < -50 else 14), y, 216)


# --- The finished frame ----------------------------------------------------------------------
def shelf(way, eye, aim, lens=75.0):
    clean().view_settings.exposure = 0.6
    world((1.0, 0.95, 0.88), 0.35)
    m = material("Oak", (0.5, 0.3, 0.15), 0.42, round_by=0)
    t = m.node_tree
    tex, wave, ramp, co = (t.nodes.new(f"ShaderNode{n}") for n in ("TexNoise", "Mapping", "ValToRGB", "TexCoord"))
    wave.inputs["Scale"].default_value = (0.35, 7.0, 7.0)
    tex.inputs["Scale"].default_value, tex.inputs["Detail"].default_value, tex.inputs["Roughness"].default_value = 1.6, 9, 0.62
    ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[0].color = 0.32, (0.27, 0.15, 0.07, 1)
    ramp.color_ramp.elements[1].position, ramp.color_ramp.elements[1].color = 0.70, (0.52, 0.33, 0.17, 1)
    t.links.new(co.outputs["Object"], wave.inputs[0])
    t.links.new(wave.outputs[0], tex.inputs["Vector"])
    t.links.new(tex.outputs["Fac"], ramp.inputs[0])
    t.links.new(ramp.outputs[0], t.nodes["Principled BSDF"].inputs["Base Color"])
    o = box(-900, 900, -190, 330, -28, 0, (1, 1, 1), "Shelf")
    o.data.materials[0] = m
    wall = box(-3000, 3000, 330, 340, -1500, 3000, (0.60, 0.63, 0.58), "Wall", 0.9)
    wall.name = "Wall"
    light((-900, -700, 900), (0, 60, 80), 420, 260, (1.0, 0.90, 0.78))
    light((900, -900, 400), (0, 60, 80), 900, 60, (0.85, 0.92, 1.0))
    camera(eye, aim, lens)
    bpy.context.scene.camera.data.dof.use_dof = True
    bpy.context.scene.camera.data.dof.focus_distance = (Vector(eye) - Vector((aim[0], 0, aim[2]))).length * K
    bpy.context.scene.camera.data.dof.aperture_fstop = 2.0
    frame(way)


def pot(x, y):
    """A small plant."""
    import random
    rnd = random.Random(4)
    bpy.ops.mesh.primitive_cone_add(vertices=64, radius1=30 * K, radius2=40 * K, depth=62 * K, location=(x * K, y * K, 31 * K))
    bpy.context.object.data.materials.append(material("Pot", (0.82, 0.80, 0.74), 0.6))
    bpy.ops.object.shade_smooth_by_angle()
    green = material("Leaf", (0.06, 0.16, 0.05), 0.5, round_by=0)
    for i in range(26):
        a, lean, long = rnd.uniform(0, 6.28), rnd.uniform(0.1, 0.95), rnd.uniform(70, 130)
        pts = [(x + math.cos(a) * long * lean * q ** 1.6, y + math.sin(a) * long * lean * q ** 1.6, 60 + long * (q - 0.35 * lean * q * q)) for q in (0, 0.25, 0.5, 0.75, 1)]
        pts = smooth(pts, 6)
        side = Vector((-math.sin(a), math.cos(a), 0))
        v, n = [], len(pts) - 1
        for k, p in enumerate(pts):
            w = 5.5 * math.sin(math.pi * min(1, 0.12 + 0.88 * k / n)) + 0.2
            v += [tuple((Vector(p) + s * w * side) * K) for s in (-1, 1)]
        me = bpy.data.meshes.new("Leaf")
        me.from_pydata(v, [], [(2 * k, 2 * k + 1, 2 * k + 3, 2 * k + 2) for k in range(n)])
        me.materials.append(green)
        for f in me.polygons:
            f.use_smooth = True
        o = bpy.data.objects.new("Leaf", me)
        bpy.context.collection.objects.link(o)


@picture
def finished_landscape():
    shelf("landscape", (-330, -880, 250), (22, 30, 96))
    pot(232, 120)


@picture
def finished_portrait():
    shelf("portrait", (330, -960, 270), (-40, 30, 136))
    pot(-185, 90)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for name, f in PICTURES.items():
        if ONLY and name not in ONLY:
            continue
        f()
        bpy.context.scene.render.filepath = str(OUT / f"{name}.png")
        bpy.ops.render.render(write_still=True)
        print("drawn", name, flush=True)
