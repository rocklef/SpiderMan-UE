# Spiderbench street props, modelled in Blender (Patch cloud Blender 5.2) to replace the browser game's low-poly ones.
# Each prop is built in the browser prop frame (x along the curb, y up, z toward the roadway, origin on the sidewalk
# at the placement point) and keeps the old model's footprint, so Data/props_browser.json places it unchanged.
# Browser (x, y, z) -> Blender (x, -z, y); the glTF export (+Y up) turns that back into (x, y, z), which Interchange
# brings into UE as (x, z, y) -- the same frame the old props and the Poly Haven scans use.
# Writes /work/out/<name>.glb (one mesh, bevelled, weighted normals, flat PBR materials) and /work/street_props.blend.
import math
import os
import bmesh
import bpy
from mathutils import Matrix, Vector

OUT = '/work/out'
os.makedirs(OUT, exist_ok=True)
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
for m in list(bpy.data.meshes):
    bpy.data.meshes.remove(m)


def lin(h):
    c = [((h >> s) & 255) / 255.0 for s in (16, 8, 0)]
    return [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c]


MATS = {}


def mat(name, hexc, metal=0.0, rough=0.5, emit=None, alpha=1.0):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new('SB_' + name)
    m.use_nodes = True
    b = m.node_tree.nodes.get('Principled BSDF')
    b.inputs['Base Color'].default_value = (*lin(hexc), 1.0)
    b.inputs['Metallic'].default_value = metal
    b.inputs['Roughness'].default_value = rough
    if emit is not None:
        b.inputs['Emission Color'].default_value = (*lin(emit[0]), 1.0)
        b.inputs['Emission Strength'].default_value = emit[1]
    if alpha < 1.0:
        b.inputs['Alpha'].default_value = alpha
        m.surface_render_method = 'BLENDED'
    MATS[name] = m
    return m


M = dict(
    steel=lambda: mat('steel_dark', 0x2e3234, 0.85, 0.45),
    galv=lambda: mat('galvanized', 0x9ea3a6, 1.0, 0.42),
    stainless=lambda: mat('stainless', 0xcfd0d0, 1.0, 0.22),
    black=lambda: mat('signal_black', 0x151617, 0.2, 0.5),
    usps=lambda: mat('usps_blue', 0x1d3e86, 0.3, 0.42),
    white=lambda: mat('white_paint', 0xe6e4df, 0.0, 0.5),
    red=lambda: mat('lens_red', 0x6a0a06, 0.0, 0.08, (0xff2a12, 0.6)),
    amber=lambda: mat('lens_amber', 0x6e4005, 0.0, 0.08),
    green=lambda: mat('lens_green', 0x05503a, 0.0, 0.08),
    glass=lambda: mat('glass', 0xbfd8da, 0.0, 0.04, None, 0.22),
    mta=lambda: mat('mta_blue', 0x1550a8, 0.1, 0.45),
    sgreen=lambda: mat('sign_green', 0x0b5a2b, 0.1, 0.4),
    kiosk=lambda: mat('newsstand_green', 0x274a37, 0.3, 0.55),
    soil=lambda: mat('soil', 0x2a1f15, 0.0, 0.96),
    mulch=lambda: mat('mulch', 0x4a3220, 0.0, 0.92),
    rubber=lambda: mat('rubber', 0x121212, 0.0, 0.9),
    brass=lambda: mat('brass', 0xb08a48, 1.0, 0.32),
    screen=lambda: mat('screen', 0x0b0f16, 0.0, 0.12, (0x9fc4ff, 1.6)),
    poster=lambda: mat('poster', 0xd9d2c4, 0.0, 0.3, (0xfff1d6, 1.2)),
    orange=lambda: mat('safety_orange', 0xd0541a, 0.0, 0.6),
    yellow=lambda: mat('umbrella_yellow', 0xe2b520, 0.0, 0.8),
    blue=lambda: mat('umbrella_blue', 0x1c4c9c, 0.0, 0.8),
    wood=lambda: mat('bench_wood', 0x6b4a2f, 0.0, 0.72),
    gray=lambda: mat('meter_grey', 0x4a5154, 0.6, 0.45),
    curb=lambda: mat('granite', 0x8a8a86, 0.0, 0.8),
    dark=lambda: mat('interior_dark', 0x101214, 0.0, 0.9),
)


class Prop:
    def __init__(self, name):
        self.name, self.bm, self.mats = name, bmesh.new(), []

    def _mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def _tag(self, n0, m):
        self.bm.faces.ensure_lookup_table()
        i = self._mi(m)
        for k in range(n0, len(self.bm.faces)):
            self.bm.faces[k].material_index = i

    # browser frame helpers
    def box(self, x0, y0, z0, x1, y1, z1, m):
        n0 = len(self.bm.faces)
        c = Vector(((x0 + x1) / 2, -(z0 + z1) / 2, (y0 + y1) / 2))
        s = (abs(x1 - x0), abs(z1 - z0), abs(y1 - y0))
        mtx = Matrix.Translation(c) @ Matrix.Diagonal((*s, 1.0))
        bmesh.ops.create_cube(self.bm, size=1.0, matrix=mtx, calc_uvs=True)
        self._tag(n0, m)
        return self

    def tube(self, p0, p1, r0, m, r1=None, seg=16, caps=True):
        a = Vector((p0[0], -p0[2], p0[1])); b = Vector((p1[0], -p1[2], p1[1]))
        d = b - a
        if d.length < 1e-6:
            return self
        rot = d.normalized().to_track_quat('Z', 'Y').to_matrix().to_4x4()
        n0 = len(self.bm.faces)
        bmesh.ops.create_cone(self.bm, cap_ends=caps, cap_tris=False, segments=seg, radius1=r0,
                              radius2=r0 if r1 is None else r1, depth=d.length,
                              matrix=Matrix.Translation((a + b) / 2) @ rot, calc_uvs=True)
        self._tag(n0, m)
        return self

    def cyl(self, x, y, z, r0, r1, h, m, seg=20):
        return self.tube((x, y, z), (x, y + h, z), r0, m, r1, seg)

    def arc(self, pts, r, m, seg=10):
        for p, q in zip(pts, pts[1:]):
            self.tube(p, q, r, m, seg=seg)
        for p in pts[1:-1]:   # joint balls hide the seams between straight tube pieces
            n0 = len(self.bm.faces)
            bmesh.ops.create_uvsphere(self.bm, u_segments=seg, v_segments=6, radius=r,
                                      matrix=Matrix.Translation((p[0], -p[2], p[1])), calc_uvs=True)
            self._tag(n0, m)
        return self

    def done(self, bevel=0.006):
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for m in self.mats:
            me.materials.append(m)
        for p in me.polygons:
            p.use_smooth = True
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        if bevel > 0:
            bv = ob.modifiers.new('Bevel', 'BEVEL')
            bv.width, bv.segments, bv.limit_method = bevel, 2, 'ANGLE'
            bv.angle_limit = math.radians(35)
            bv.harden_normals = True
        wn = ob.modifiers.new('WN', 'WEIGHTED_NORMAL')
        wn.keep_sharp = True
        return ob


def signal_head(P, x, y, z):
    """NYC 3-section vehicle signal, lenses facing +x, bottom at y."""
    P.box(x - 0.02, y - 0.06, z - 0.27, x + 0.0, y + 1.01, z + 0.27, M['black']())   # backplate
    P.box(x, y, z - 0.17, x + 0.26, y + 0.95, z + 0.17, M['black']())
    for k, lm in enumerate((M['green'], M['amber'], M['red'])):
        yc = y + 0.17 + k * 0.305
        P.tube((x + 0.26, yc, z), (x + 0.285, yc, z), 0.105, lm(), seg=24)
        P.box(x + 0.26, yc + 0.115, z - 0.13, x + 0.47, yc + 0.13, z + 0.13, M['black']())   # visor hood
        for sz in (-1, 1):
            P.box(x + 0.26, yc - 0.06, z + sz * 0.13 - 0.008, x + 0.42, yc + 0.13, z + sz * 0.13 + 0.008, M['black']())


def ped_signal(P, x, y, z, face):
    """countdown ped head (hand / walker), face = +1 lenses toward +z, used on mast and post."""
    P.box(x - 0.18, y - 0.2, z - 0.15 * face - 0.15, x + 0.18, y + 0.2, z + 0.15 * face - 0.15 + 0.3, M['black']())
    zf = z + 0.15 * face + (0.0 if face > 0 else -0.3) + 0.15
    P.box(x - 0.15, y - 0.17, zf - 0.006, x - 0.005, y + 0.17, zf + 0.006, M['red']())
    P.box(x + 0.005, y - 0.17, zf - 0.006, x + 0.15, y + 0.17, zf + 0.006, M['white']())


def street_blade(P, y, along_x):
    if along_x:
        P.box(-0.62, y, -0.018, 0.62, y + 0.22, 0.018, M['sgreen']())
        P.box(-0.5, y + 0.07, -0.022, 0.5, y + 0.14, 0.022, M['white']())
    else:
        P.box(-0.018, y, -0.62, 0.018, y + 0.22, 0.62, M['sgreen']())
        P.box(-0.022, y + 0.07, -0.5, 0.022, y + 0.14, 0.5, M['white']())


built = []

# ---------------------------------------------------------------- traffic mast (arm over the road, +z)
P = Prop('trafficMastHQ')
P.cyl(0, 0, 0, 0.30, 0.27, 0.12, M['steel']())
P.cyl(0, 0.12, 0, 0.24, 0.2, 0.45, M['steel']())
for a in range(4):   # anchor bolts
    ang = a * math.pi / 2 + math.pi / 4
    P.cyl(math.cos(ang) * 0.24, 0.12, math.sin(ang) * 0.24, 0.022, 0.022, 0.06, M['galv'](), 8)
P.cyl(0, 0.57, 0, 0.17, 0.125, 6.85, M['steel']())
P.cyl(0, 7.42, 0, 0.13, 0.03, 0.12, M['steel']())
P.box(-0.2, 6.15, -0.2, 0.2, 6.75, 0.2, M['steel']())     # arm clamp
P.tube((0, 6.45, 0.15), (0, 6.75, 10.5), 0.115, M['steel'](), 0.075)
P.tube((0, 7.15, 0.1), (0, 6.82, 4.6), 0.03, M['steel'](), seg=8)   # tie rod
for z in (4.2, 7.6):
    P.box(-0.03, 5.92 + 0.95 - 0.95, z - 0.03, 0.03, 6.7 - 0.02 * z / 10, z + 0.03, M['steel']())
    signal_head(P, 0, 5.15, z)
signal_head(P, 0.25, 3.25, 0)
ped_signal(P, 0, 2.55, 0.18, 1)
street_blade(P, 7.38, True)
street_blade(P, 7.66, False)
built.append(P.done())

# ---------------------------------------------------------------- traffic post
P = Prop('trafficPostHQ')
P.cyl(0, 0, 0, 0.22, 0.2, 0.4, M['steel']())
P.cyl(0, 0.4, 0, 0.1, 0.08, 4.0, M['steel']())
P.cyl(0, 4.4, 0, 0.08, 0.02, 0.08, M['steel']())
signal_head(P, 0.22, 3.4, 0)
P.box(0.06, 3.6, -0.04, 0.22, 3.7, 0.04, M['steel']())
P.box(0.08, 2.3, -0.18, 0.38, 2.7, 0.18, M['black']())        # ped head facing +x
P.box(0.38, 2.33, -0.15, 0.392, 2.5, -0.005, M['red']())
P.box(0.38, 2.33, 0.005, 0.392, 2.5, 0.15, M['white']())
P.box(-0.46, 3.0, -0.015, 0.46, 3.28, 0.015, M['black']())    # ONE WAY
P.box(-0.4, 3.1, -0.02, 0.22, 3.18, 0.02, M['white']())
P.box(0.22, 3.06, -0.02, 0.36, 3.22, 0.02, M['white']())
built.append(P.done())

# ---------------------------------------------------------------- USPS collection box
P = Prop('mailboxHQ')
for x in (-0.22, 0.22):
    for z in (-0.2, 0.2):
        P.box(x - 0.03, 0, z - 0.03, x + 0.03, 0.26, z + 0.03, M['usps']())
        P.box(x - 0.05, 0, z - 0.05, x + 0.05, 0.012, z + 0.05, M['usps']())
P.box(-0.27, 0.26, -0.25, 0.27, 0.3, 0.25, M['usps']())
P.box(-0.26, 0.3, -0.24, 0.26, 1.0, 0.24, M['usps']())
P.tube((-0.26, 1.0, 0), (0.26, 1.0, 0), 0.24, M['usps'](), seg=32)
P.box(-0.18, 0.9, 0.24, 0.18, 0.98, 0.33, M['usps']())        # pull-down chute
P.box(-0.16, 0.92, 0.33, 0.16, 0.95, 0.345, M['steel']())
P.box(-0.1, 0.55, 0.24, 0.1, 0.63, 0.247, M['white']())       # pickup times plate
P.box(-0.15, 0.68, 0.24, 0.15, 0.82, 0.244, M['white']())     # eagle decal
P.box(-0.262, 0.68, -0.15, -0.258, 0.82, 0.15, M['white']())
built.append(P.done())

# ---------------------------------------------------------------- Muni-Meter pay station
P = Prop('meterHQ')
P.box(-0.16, 0, -0.13, 0.16, 0.03, 0.13, M['galv']())
P.box(-0.09, 0.03, -0.08, 0.09, 0.62, 0.08, M['gray']())
P.box(-0.16, 0.62, -0.12, 0.16, 1.42, 0.12, M['gray']())
P.box(-0.17, 1.42, -0.13, 0.17, 1.47, 0.13, M['gray']())
P.box(-0.1, 1.1, 0.12, 0.1, 1.25, 0.13, M['screen']())       # display
P.box(-0.1, 0.88, 0.12, 0.1, 1.04, 0.135, M['black']())       # keypad / card slot
P.box(-0.06, 0.76, 0.12, 0.06, 0.8, 0.14, M['steel']())       # receipt slot
P.box(-0.15, 1.47, -0.02, 0.15, 1.65, 0.02, M['mta']())       # "Muni-Meter" topper
P.box(-0.1, 1.53, -0.025, 0.1, 1.59, 0.025, M['white']())
P.tube((0, 1.47, -0.1), (0, 1.56, 0.1), 0.004, M['steel'](), seg=4)
P.box(-0.15, 1.5, -0.13, 0.15, 1.52, -0.02, M['black']())     # solar panel
built.append(P.done())

# ---------------------------------------------------------------- newspaper vending boxes (row of 4)
P = Prop('newsboxesHQ')
cols = [0xb3241c, 0x1c4fa0, 0xe0b11f, 0x2d6a3a]
for i, c in enumerate(cols):
    x = -0.78 + i * 0.52
    body = mat('newsbox_%d' % i, c, 0.3, 0.45)
    P.box(x - 0.2, 0, -0.18, x + 0.2, 0.05, 0.18, M['steel']())
    P.box(x - 0.05, 0.05, -0.05, x + 0.05, 0.38, 0.05, M['steel']())
    P.box(x - 0.23, 0.38, -0.21, x + 0.23, 1.28, 0.21, body)
    P.box(x - 0.24, 1.28, -0.22, x + 0.24, 1.32, 0.22, body)
    P.box(x - 0.18, 0.62, 0.21, x + 0.18, 1.0, 0.215, M['glass']())
    P.box(x - 0.16, 0.64, 0.19, x + 0.16, 0.98, 0.2, M['white']())   # paper behind the window
    P.box(x - 0.2, 1.04, 0.21, x + 0.2, 1.24, 0.25, body)            # coin unit
    P.box(x - 0.05, 1.12, 0.25, x + 0.05, 1.18, 0.255, M['steel']())
    P.box(x - 0.15, 0.5, 0.21, x + 0.15, 0.56, 0.24, M['steel']())    # handle
built.append(P.done())

# ---------------------------------------------------------------- newsstand
P = Prop('newsstandHQ')
P.box(-1.3, 0, -0.8, 1.3, 0.12, 0.8, M['steel']())
P.box(-1.28, 0.12, -0.78, 1.28, 2.3, 0.78, M['kiosk']())
for x in (-1.3, 1.24):
    P.box(x, 0.12, -0.8, x + 0.06, 2.3, 0.8, M['kiosk']())
P.box(-1.45, 2.3, -0.95, 1.45, 2.42, 1.1, M['kiosk']())
P.box(-1.5, 2.42, -1.0, 1.5, 2.45, 1.15, M['steel']())
P.box(-1.1, 1.0, 0.78, 1.1, 2.0, 0.8, M['dark']())            # service window
P.box(-1.15, 0.95, 0.78, 1.15, 1.0, 1.02, M['steel']())       # counter
P.box(-1.2, 2.06, 0.8, 1.2, 2.26, 0.83, M['white']())         # NEWS fascia
P.box(-0.4, 2.1, 0.83, 0.4, 2.22, 0.835, M['sgreen']())
magc = [0xc0392b, 0xf1c40f, 0x2e86c1, 0xecf0f1, 0x8e44ad, 0x16a085, 0xe67e22, 0x2c3e50]
for r in range(3):
    for k in range(9):
        mm = mat('mag_%d' % ((r * 3 + k) % 8), magc[(r * 3 + k) % 8], 0.0, 0.35)
        x = -1.08 + k * 0.24
        y = 0.25 + r * 0.24
        P.box(x, y, 0.8, x + 0.2, y + 0.22, 0.83 + 0.02 * r, mm)
        P.box(x, y, 0.8, x + 0.2, y + 0.01, 0.86, M['steel']())   # rack lip
for x0 in (-1.3, 1.3):
    for r in range(2):
        for k in range(4):
            mm = mat('mag_%d' % ((r + k + 3) % 8), magc[(r + k + 3) % 8], 0.0, 0.35)
            z = -0.6 + k * 0.32
            P.box(x0 - 0.02 if x0 < 0 else x0, 1.1 + r * 0.3, z, x0 if x0 < 0 else x0 + 0.02, 1.36 + r * 0.3, z + 0.26, mm)
built.append(P.done())

# ---------------------------------------------------------------- bus shelter (open to the road, +z)
P = Prop('busShelterHQ')
for x in (-2.15, 2.15):
    for z in (-0.9, 0.85):
        P.box(x - 0.05, 0, z - 0.05, x + 0.05, 2.45, z + 0.05, M['steel']())
        P.box(x - 0.09, 0, z - 0.09, x + 0.09, 0.02, z + 0.09, M['steel']())
P.box(-2.25, 2.45, -1.0, 2.25, 2.56, 0.98, M['steel']())
P.box(-2.2, 2.56, -0.95, 2.2, 2.6, 0.93, M['glass']())
P.box(-2.25, 2.4, 0.95, 2.25, 2.58, 1.0, M['mta']())          # fascia
P.box(-1.0, 2.45, 1.0, 1.0, 2.53, 1.004, M['white']())
P.box(-2.1, 0.12, -0.92, 2.1, 2.35, -0.905, M['glass']())     # back glass
for y in (0.1, 1.2, 2.37):
    P.box(-2.12, y, -0.94, 2.12, y + 0.04, -0.89, M['steel']())
for x in (-0.7, 0.7):
    P.box(x - 0.025, 0.1, -0.94, x + 0.025, 2.4, -0.89, M['steel']())
P.box(-2.17, 0.12, -0.85, -2.155, 2.35, 0.55, M['glass']())   # end glass
P.box(2.07, 0.08, -0.85, 2.23, 2.33, 0.6, M['steel']())       # ad box, lit poster on both faces
P.box(2.06, 0.25, -0.75, 2.07, 2.2, 0.5, M['poster']())
P.box(2.23, 0.25, -0.75, 2.24, 2.2, 0.5, M['poster']())
P.box(-1.8, 1.25, -0.9, -0.9, 2.05, -0.885, M['mta']())       # route map
P.box(-1.75, 1.3, -0.885, -0.95, 2.0, -0.88, M['white']())
for x in (-1.2, 0.6):   # bench
    P.box(x - 0.03, 0, -0.75, x + 0.03, 0.42, -0.71, M['steel']())
P.box(-1.5, 0.42, -0.85, 0.9, 0.47, -0.55, M['wood']())
built.append(P.done())

# ---------------------------------------------------------------- bus stop sign
P = Prop('busStopSignHQ')
P.cyl(0, 0, 0, 0.045, 0.04, 3.0, M['galv'](), 16)
P.cyl(0, 3.0, 0, 0.045, 0.0, 0.05, M['galv'](), 16)
P.box(-0.24, 2.3, 0.045, 0.24, 2.95, 0.06, M['mta']())
P.box(-0.17, 2.68, 0.06, 0.17, 2.86, 0.064, M['white']())     # BUS
P.box(-0.2, 2.4, 0.06, 0.2, 2.6, 0.064, M['white']())         # route plate
P.box(-0.12, 2.46, 0.064, 0.12, 2.54, 0.067, M['mta']())
for y in (2.36, 2.9):
    P.box(-0.06, y, -0.05, 0.06, y + 0.03, 0.05, M['galv']())
P.box(-0.13, 1.45, 0.045, 0.13, 1.95, 0.13, M['mta']())       # Guide-a-Ride
P.box(-0.11, 1.49, 0.13, 0.11, 1.91, 0.135, M['white']())
built.append(P.done())

# ---------------------------------------------------------------- bike rack (4 hoops)
P = Prop('bikeRackHQ')
for i in range(4):
    x = -1.2 + i * 0.8
    pts = [(x + 0.3, 0.0, 0)] + [(x + math.cos(a) * 0.3, 0.55 + math.sin(a) * 0.3, 0) for a in [k / 12 * math.pi for k in range(13)]] + [(x - 0.3, 0.0, 0)]
    P.arc(pts, 0.03, M['galv']())
    for sx in (-0.3, 0.3):
        P.cyl(x + sx, 0, 0, 0.06, 0.06, 0.01, M['galv']())
built.append(P.done(0.0))

# ---------------------------------------------------------------- hot-dog cart with umbrella
P = Prop('hotdogCartHQ')
P.box(-0.75, 0.38, -0.4, 0.75, 1.0, 0.4, M['stainless']())
P.box(-0.78, 1.0, -0.43, 0.78, 1.03, 0.43, M['stainless']())
for x in (-0.35, 0.25):
    P.cyl(x, 1.03, 0, 0.16, 0.14, 0.12, M['stainless']())
    P.cyl(x, 1.15, 0, 0.05, 0.05, 0.03, M['black']())
P.box(-0.7, 0.45, 0.4, 0.7, 0.9, 0.405, M['blue']())          # sign panel
P.box(-0.55, 0.55, 0.405, 0.55, 0.8, 0.41, M['yellow']())
for z in (-0.42, 0.42):
    P.tube((-0.5, 0.3, z), (-0.5, 0.3, z * 1.12), 0.3, M['rubber'](), seg=24)
    P.tube((-0.5, 0.3, z), (-0.5, 0.3, z * 1.13), 0.12, M['stainless'](), seg=12)
P.tube((-0.5, 0.3, -0.48), (-0.5, 0.3, 0.48), 0.025, M['steel']())
for z in (-0.32, 0.32):
    P.box(0.68, 0, z - 0.025, 0.72, 0.38, z + 0.025, M['steel']())
P.tube((0.75, 0.9, -0.35), (1.05, 0.95, -0.35), 0.02, M['steel']())
P.tube((0.75, 0.9, 0.35), (1.05, 0.95, 0.35), 0.02, M['steel']())
P.tube((1.05, 0.95, -0.35), (1.05, 0.95, 0.35), 0.02, M['steel']())
P.cyl(0.1, 1.03, 0, 0.025, 0.025, 1.3, M['steel']())
n0 = len(P.bm.faces)
P.tube((0.1, 2.15, 0), (0.1, 2.55, 0), 1.22, M['yellow'](), 0.03, seg=16, caps=False)
P.bm.faces.ensure_lookup_table()
iy, ib = P._mi(M['yellow']()), P._mi(M['blue']())
for k in range(n0, len(P.bm.faces)):
    P.bm.faces[k].material_index = iy if (k - n0) % 2 == 0 else ib
P.cyl(0.1, 2.55, 0, 0.04, 0.01, 0.08, M['steel']())
built.append(P.done())

# ---------------------------------------------------------------- LinkNYC kiosk
P = Prop('linkKioskHQ')
P.box(-0.29, 0, -0.13, 0.29, 0.06, 0.13, M['steel']())
P.box(-0.27, 0.06, -0.12, 0.27, 2.86, 0.12, M['steel']())
P.box(-0.28, 2.86, -0.13, 0.28, 2.9, 0.13, M['galv']())
for s in (-1, 1):
    P.box(-0.23, 1.2, s * 0.12 - 0.004, 0.23, 2.75, s * 0.12 + 0.004, M['screen']())
P.box(-0.12, 0.95, 0.12, 0.12, 1.1, 0.13, M['black']())       # tablet
P.box(-0.06, 0.8, 0.12, 0.06, 0.86, 0.128, M['galv']())       # 911 / USB strip
P.box(-0.27, 0.06, -0.122, 0.27, 0.3, 0.122, M['gray']())
built.append(P.done(0.012))

# ---------------------------------------------------------------- steam stack (Con Ed)
P = Prop('steamStackHQ')
P.cyl(0, 0, 0, 0.5, 0.36, 0.22, M['orange']())
for k in range(6):
    P.cyl(0, 0.22 + k * 0.4, 0, 0.33, 0.33, 0.4, M['orange']() if k % 2 == 0 else M['white'](), 28)
P.cyl(0, 2.62, 0, 0.36, 0.36, 0.06, M['orange'](), 28)
P.cyl(0, 2.6, 0, 0.29, 0.29, 0.09, M['dark'](), 28)
built.append(P.done())

# ---------------------------------------------------------------- tree pit with guard
P = Prop('treePitHQ')
for a, b, c, d in ((-0.8, -0.8, 0.8, -0.72), (-0.8, 0.72, 0.8, 0.8), (-0.8, -0.72, -0.72, 0.72), (0.72, -0.72, 0.8, 0.72)):
    P.box(a, -0.02, b, c, 0.02, d, M['curb']())
P.box(-0.72, -0.05, -0.72, 0.72, -0.015, 0.72, M['soil']())
P.box(-0.5, -0.02, -0.5, 0.5, -0.005, 0.5, M['mulch']())
for (x0, z0, x1, z1) in ((-0.74, -0.74, 0.74, -0.74), (-0.74, 0.74, 0.74, 0.74), (-0.74, -0.74, -0.74, 0.74), (0.74, -0.74, 0.74, 0.74)):
    for y in (0.16, 0.42):
        P.tube((x0, y, z0), (x1, y, z1), 0.012, M['black'](), seg=8)
    L = math.hypot(x1 - x0, z1 - z0)
    n = int(L / 0.14)
    for k in range(n + 1):
        t = k / n
        P.tube((x0 + (x1 - x0) * t, 0.0, z0 + (z1 - z0) * t), (x0 + (x1 - x0) * t, 0.45, z0 + (z1 - z0) * t), 0.008, M['black'](), seg=6)
for x in (-0.74, 0.74):
    for z in (-0.74, 0.74):
        P.cyl(x, 0, z, 0.02, 0.02, 0.48, M['black'](), 8)
built.append(P.done(0.0))

# ---------------------------------------------------------------- blade signs (wall at z=0, sign out toward the road)
for vi, (face, trim, ink) in enumerate(((0xb21f1f, 0xe8e2d0, 0xf4efe2), (0x18263f, 0xc9a24a, 0xd9b45c), (0x1f4a32, 0xd8cfb0, 0xf1ead2))):
    P = Prop('bladeSignHQ%d' % vi)
    Y0, Y1, Z0, Z1, T = 3.35, 5.25, 0.25, 1.15, 0.07
    P.box(-0.12, Y1 - 0.2, 0, 0.12, Y1 + 0.28, 0.06, M['steel']())
    P.box(-0.025, Y1 + 0.12, 0.02, 0.025, Y1 + 0.17, Z1 + 0.05, M['steel']())
    P.tube((0, Y1 - 0.15, 0.04), (0, Y1 + 0.13, 0.75), 0.015, M['steel'](), seg=8)
    for z in (Z0 + 0.12, Z1 - 0.12):
        P.tube((0, Y1, z), (0, Y1 + 0.14, z), 0.012, M['steel'](), seg=8)
    P.box(-T, Y0, Z0, T, Y1, Z1, mat('blade_trim_%d' % vi, trim, 0.4, 0.4))
    fm = mat('blade_face_%d' % vi, face, 0.0, 0.35, (face, 0.35))
    im = mat('blade_ink_%d' % vi, ink, 0.0, 0.4, (ink, 0.8))
    for sx in (-1, 1):
        x = sx * (T + 0.004)
        P.box(min(x, sx * T), Y0 + 0.07, Z0 + 0.06, max(x, sx * T), Y1 - 0.07, Z1 - 0.06, fm)
        y = Y1 - 0.2
        for w in (0.32, 0.25, 0.3, 0.2, 0.28):
            h = 0.17
            y -= h + 0.1
            if y < Y0 + 0.14:
                break
            zc = (Z0 + Z1) / 2
            x2 = sx * (T + 0.008)
            P.box(min(x, x2), y, zc - w, max(x, x2), y + h, zc + w, im)
    built.append(P.done(0.004))

# ---------------------------------------------------------------- doorman canopies (posts at the curb, roof to the building at -z)
for vi, fab in enumerate((0x1e3b2c, 0x5a1a1f, 0x1b2540)):
    P = Prop('doormanCanopyHQ%d' % vi)
    Y = 3.2
    fm = mat('canopy_%d' % vi, fab, 0.0, 0.85)
    P.box(-1.25, Y, -4.25, 1.25, Y + 0.08, 0.12, fm)
    P.box(-1.25, Y - 0.34, 0.06, 1.25, Y + 0.02, 0.12, fm)
    for x in (-1.25, 1.19):
        P.box(x, Y - 0.34, -4.25, x + 0.06, Y + 0.02, 0.12, fm)
    ob = P.done(0.0)
    C = Prop('doormanCanopyHQ%d_crown' % vi)
    C.tube((0, Y + 0.06, -4.25), (0, Y + 0.06, 0.1), 1.2, fm, seg=40)   # barrel crown
    co = C.done(0.0)
    for v in co.data.vertices:   # Blender z = browser y: squash to a 0.22 m rise, fold the lower half into the roof
        v.co.z = Y + 0.06 + (v.co.z - (Y + 0.06)) * 0.18 if v.co.z > Y + 0.06 else Y + 0.04
    co.data.update()
    Q = Prop('doormanCanopyHQ%d_trim' % vi)
    Q.box(-0.55, Y - 0.24, 0.121, 0.55, Y - 0.1, 0.126, M['white']())
    Q.box(-1.26, Y - 0.36, 0.05, 1.26, Y - 0.32, 0.13, M['brass']())
    for x in (-1.15, 1.15):
        Q.cyl(x, 0, 0, 0.05, 0.035, Y, M['brass'](), 16)
        Q.cyl(x, 0, 0, 0.09, 0.08, 0.12, M['brass'](), 16)
        Q.cyl(x, Y - 0.02, 0, 0.06, 0.06, 0.04, M['brass'](), 16)
    qo = Q.done()
    # join trim into the canopy
    with bpy.context.temp_override(active_object=ob, selected_editable_objects=[ob, qo, co], object=ob):
        bpy.ops.object.join()

bpy.ops.wm.save_as_mainfile(filepath='/work/street_props.blend')
result = [o.name for o in bpy.data.objects]
