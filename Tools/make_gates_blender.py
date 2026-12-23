# Makes the gates to Kestrel Junction, one for each outdoor zone, in Blender, as ordinary .obj models in Art/Gates. Every
# shape here is our own. Run from the project folder (Blender 4 or 5), then run Tools/import_gates.py:
#   blender --background --python Tools/make_gates_blender.py
#
# Each gate is a Pad and a Crown, and each of those up to three models, one for each paint: Body, Trim and Light (the
# parts that shine in the zone's own colour). Rules the game relies on (centimetres, up is z):
# - a Pad is 300 from its middle to its edge with its flat top at 40, and goes 200 down into the ground, for slopes;
# - a Crown is measured from the top of the pad, and nothing of it hangs lower than 250: it is not solid, and nobody on
#   foot may walk through it. It stays within 580 of the middle, and leaves the middle open for the portal at 800.
import math
import os
import random

import bpy      # (first: outside Blender itself, bmesh is only there once bpy is)
import bmesh
from mathutils import Matrix, Vector

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Art', 'Gates')
os.makedirs(OUT, exist_ok=True)
PADTOP, DEEP = 40.0, -200.0
TAU = math.tau


class Gate:
    """The models of one gate, filled piece by piece: g['Crown', 'Body'] is a bmesh."""

    def __init__(self, name):
        self.name, self.parts, self.rand = name, {}, random.Random(name)

    def __getitem__(self, key):
        return self.parts.setdefault(key, bmesh.new())

    def save(self):
        for (what, paint), bm in self.parts.items():
            name = '%s_%s_%s' % (self.name, what, paint)
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            bmesh.ops.triangulate(bm, faces=bm.faces)
            if what == 'Crown':
                low = min(v.co.z for v in bm.verts)
                wide = max(math.hypot(v.co.x, v.co.y) for v in bm.verts)
                if low < 250 or wide > 580:
                    raise RuntimeError('%s breaks the rules: lowest %.0f, widest %.0f' % (name, low, wide))
            count = len(bm.faces)
            bm.loops.layers.uv.verify()     # (the paints need no picture coordinates, but the import asks for some)
            mesh = bpy.data.meshes.new(name)
            bm.to_mesh(mesh)
            bm.free()
            obj = bpy.data.objects.new(name, mesh)
            bpy.context.scene.collection.objects.link(obj)
            bpy.ops.object.select_all(action='DESELECT')
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            smooth = self.name in ('Halcyon', 'Aurelis') and what == 'Crown'
            for poly in mesh.polygons:
                poly.use_smooth = smooth
            if smooth:
                mesh.set_sharp_from_angle(angle=math.radians(40))
            bpy.ops.wm.obj_export(filepath=os.path.join(OUT, name + '.obj'), export_selected_objects=True, forward_axis='Y', up_axis='Z',
                                  export_materials=False, export_uv=True, export_normals=True)
            print('GATE', name, count, 'triangles')


def at(angle, radius, z=0.0):
    return Vector((math.cos(angle) * radius, math.sin(angle) * radius, z))


def hull(bm, points, bevel=0.0):
    """The solid that just holds these points, its edges cut off by bevel."""
    new = bmesh.new()
    for p in points:
        new.verts.new(p)
    made = bmesh.ops.convex_hull(new, input=new.verts)
    bmesh.ops.delete(new, geom=list({v for v in made['geom_interior'] + made['geom_unused'] if isinstance(v, bmesh.types.BMVert)}), context='VERTS')
    bmesh.ops.dissolve_limit(new, angle_limit=0.02, verts=new.verts, edges=new.edges)
    if bevel:
        bmesh.ops.bevel(new, geom=list(new.edges), offset=bevel, segments=1, affect='EDGES', profile=0.5, clamp_overlap=True)
    mesh = bpy.data.meshes.new('piece')
    new.to_mesh(mesh)
    new.free()
    bm.from_mesh(mesh)
    bpy.data.meshes.remove(mesh)


def frame(along, up=Vector((0, 0, 1))):
    """Across, up and along for something that points one way."""
    along = along.normalized()
    if abs(along.dot(up)) > 0.98:
        up = Vector((1, 0, 0))
    across = up.cross(along).normalized()
    return across, along.cross(across).normalized(), along


def beam(bm, a, b, wide, high, bevel=0.0, up=Vector((0, 0, 1)), end=1.0):
    """A straight bar from a to b; end: how much of its thickness is left at b."""
    x, y, _ = frame(b - a, up)
    hull(bm, [p + x * (sx * wide * k / 2) + y * (sy * high * k / 2) for p, k in ((a, 1.0), (b, end)) for sx in (1, -1) for sy in (1, -1)], bevel)


def prism(bm, outline, low, high, bevel=0.0):
    """A flat shape (corners as x, y) standing from low to high."""
    hull(bm, [Vector((x, y, z)) for x, y in outline for z in (low, high)], bevel)


def ring(bm, inner, outer, low, high, sides=64, start=0.0, sweep=TAU):
    """A flat hoop, or part of one."""
    whole = sweep >= TAU - 1e-6
    n = sides if whole else sides + 1
    rows = []
    for i in range(n):
        a = start + sweep * i / sides
        rows.append([bm.verts.new(at(a, r, z)) for r, z in ((inner, low), (outer, low), (outer, high), (inner, high))])
    for i in range(sides):
        p, q = rows[i], rows[(i + 1) % n]
        for j in range(4):
            bm.faces.new((p[j], p[(j + 1) % 4], q[(j + 1) % 4], q[j]))
    if not whole:
        bm.faces.new(rows[0][::-1])
        bm.faces.new(rows[-1])


def tube(bm, path, thick, sides=6, closed=False):
    """A round line along a path."""
    n, rows = len(path), []
    for i, p in enumerate(path):
        ahead = path[(i + 1) % n] if closed or i < n - 1 else p
        behind = path[i - 1] if closed or i else p
        x, y, _ = frame(ahead - behind)
        rows.append([bm.verts.new(p + (x * math.cos(TAU * k / sides) + y * math.sin(TAU * k / sides)) * thick) for k in range(sides)])
    for i in range(n if closed else n - 1):
        for k in range(sides):
            bm.faces.new((rows[i][k], rows[i][(k + 1) % sides], rows[(i + 1) % n][(k + 1) % sides], rows[(i + 1) % n][k]))
    if not closed:
        bm.faces.new(rows[0][::-1])
        bm.faces.new(rows[-1])


def crystal(bm, root, tip, wide, rand, sides=6, blunt=0.12):
    """A six-sided crystal, a little uneven, pointed at the tip and shorter-pointed at the root."""
    x, y, z = frame(tip - root)
    long = (tip - root).length
    turn = rand.uniform(0, TAU)
    points = [root, tip]
    for k in range(sides):
        a = turn + TAU * k / sides
        out = (x * math.cos(a) + y * math.sin(a)) * (wide / 2)
        points += [root + out * rand.uniform(.75, .95) + z * long * blunt, root + out * rand.uniform(.9, 1.1) + z * long * rand.uniform(.55, .74)]
    hull(bm, points)


def boulder(bm, centre, size, rand, flat=0.75, bevel=2.5):
    turn = Matrix.Rotation(rand.uniform(0, TAU), 3, Vector((rand.uniform(-1, 1), rand.uniform(-1, 1), rand.uniform(-1, 1))).normalized())
    points = []
    for _ in range(13):
        d = Vector((rand.gauss(0, 1), rand.gauss(0, 1), rand.gauss(0, 1))).normalized() * rand.uniform(.8, 1.0)
        points.append(centre + turn @ Vector((d.x, d.y * .85, d.z * flat)) * size / 2)
    hull(bm, points, bevel)


def polygon(sides, radius, turn=0.0):
    return [(math.cos(turn + TAU * k / sides) * radius, math.sin(turn + TAU * k / sides) * radius) for k in range(sides)]


def foot(g, sides, radius=300.0, turn=0.0, paint='Body'):
    """What a pad stands on, a hand lower than its top."""
    prism(g['Pad', paint], polygon(sides, radius, turn), DEEP, PADTOP - 8, 3)


def wedge(inner, outer, a0, a1, gap, steps=1):
    """The outline of a slab between two radii and two angles, with a gap left all round it."""
    g0, g1 = gap / 2 / max(inner, 1), gap / 2 / outer
    return ([(math.cos(a) * inner, math.sin(a) * inner) for a in [a1 - g0 + (a0 - a1 + 2 * g0) * i / steps for i in range(steps + 1)]] if inner > 1 else []) + \
           [(math.cos(a) * outer, math.sin(a) * outer) for a in [a0 + g1 + (a1 - a0 - 2 * g1) * i / steps for i in range(steps + 1)]]


def glow_bed(g, sides, radius, turn=0.0):
    """Light lying under the slabs of a pad, seen in the gaps between them."""
    prism(g['Pad', 'Light'], polygon(sides, radius, turn), PADTOP - 8, PADTOP - 2.5)


# ---- the zones ----
def frostfall():
    """A corona of ice: a wreath of crystals grown outward, with great fangs of it hanging about the pad."""
    g = Gate('Rimewatch')
    r = g.rand
    crown = g['Crown', 'Body']
    for i in range(40):
        a = TAU * i / 40 + r.uniform(-.05, .05)
        root = at(a, r.uniform(235, 285), 800 + r.uniform(-26, 26))
        big = i % 4 == 0
        out = at(a + r.uniform(-.16, .16), 1.0) * r.uniform(.8, 1.0) + Vector((0, 0, r.uniform(-.55, .95)))
        tip = root + out.normalized() * (r.uniform(230, 285) if big else r.uniform(95, 190))
        crystal(crown, root, tip, r.uniform(48, 66) if big else r.uniform(22, 42), r)
    for i in range(7):
        a = TAU * i / 7 + .2
        root, tip = at(a, 372, 790 + r.uniform(-20, 40)), at(a + .10, 455, r.uniform(262, 330))
        crystal(crown, root, tip, r.uniform(74, 92), r, blunt=.2)
        for k in range(3):
            side = a + r.uniform(-.26, .26)
            crystal(crown, at(side, 385, 790), at(side, r.uniform(400, 470), r.uniform(430, 620)), r.uniform(26, 44), r, blunt=.2)
    for i in range(9):      # the heart of the ice, darker, standing up
        a = TAU * i / 9
        crystal(g['Crown', 'Trim'], at(a, 262, 790), at(a + .1, r.uniform(280, 330), r.uniform(900, 985)), r.uniform(26, 40), r)
    ring(g['Crown', 'Light'], 212, 224, 792, 808, 6)
    ring(g['Crown', 'Light'], 226, 240, 770, 776, 48)
    foot(g, 6)
    glow_bed(g, 6, 288)
    prism(g['Pad', 'Body'], polygon(6, 126), PADTOP - 6, PADTOP, 1.5)
    for k in range(6):
        c = [Vector(p) for p in polygon(6, 1.0)]
        p, q = c[k], c[(k + 1) % 6]
        cut = r.uniform(.42, .58)
        mid = p.lerp(q, cut)
        n = (p + q).normalized() * 3
        for s, e in ((p, mid), (mid, q)):
            along = (q - p).normalized() * 3
            prism(g['Pad', 'Body'], [tuple(s * 134 + n * 0 + along), tuple(e * 134 - along), tuple(e * 292 - along), tuple(s * 292 + along)], PADTOP - 6, PADTOP + r.uniform(-1.5, 0), 1.5)
    g.save()


def petal(g, a, root, tip, wide, lift, thick=9.0, rib=True):
    """A curved petal from root to tip (radius, height), fullest in the middle, with a line of light down it."""
    body, n, m = g['Crown', 'Body'], 18, 8
    spine, rows = [], []
    for i in range(n + 1):
        t = i / n
        rad = (1 - t) ** 2 * root[0] + 2 * t * (1 - t) * lift[0] + t * t * tip[0]
        z = (1 - t) ** 2 * root[1] + 2 * t * (1 - t) * lift[1] + t * t * tip[1]
        spine.append((t, rad, z))
    face = []
    for i, (t, rad, z) in enumerate(spine):
        p, q = spine[max(i - 1, 0)], spine[min(i + 1, n)]
        d = Vector((q[1] - p[1], 0, q[2] - p[2])).normalized()
        out = Vector((-d.z, 0, d.x))        # (square to the petal, in the plane of its spine)
        half = wide / 2 * (math.sin(math.pi * min(t * .86 + .14, 1)) ** .75) + .4
        row = []
        for side in (1, -1):
            for j in range(m + 1):
                u = (j / m * 2 - 1) * side
                cup = (1 - u * u) * wide * .11
                off = out * (cup + side * thick / 2 * (1 - abs(u) ** 3 * .8))
                row.append(Matrix.Rotation(a, 3, 'Z') @ Vector((rad + off.x, u * half, z + off.z)))
        rows.append([body.verts.new(v) for v in row])
        face.append((Matrix.Rotation(a, 3, 'Z') @ Vector((rad + out.x * (wide * .11 + thick / 2), 0, z + out.z * (wide * .11 + thick / 2))),
                     Matrix.Rotation(a, 3, 'Z') @ Vector((rad + out.x * (wide * .11 - thick / 2), 0, z + out.z * (wide * .11 - thick / 2)))))
    k = 2 * (m + 1)
    for i in range(n):
        for j in range(k):
            body.faces.new((rows[i][j], rows[i][(j + 1) % k], rows[i + 1][(j + 1) % k], rows[i + 1][j]))
    body.faces.new(rows[0][::-1])
    body.faces.new(rows[-1])
    if rib:
        for side in (0, 1):
            tube(g['Crown', 'Light'], [f[side] for f in face[1:-1]], 2.6)


def aeternum():
    """A white flower opening over the pad: petals hanging out and down, a smaller cup standing in it, gold at its throat."""
    g = Gate('Halcyon')
    for i in range(8):
        petal(g, TAU * i / 8, (262, 800), (520, 330), 215, (560, 850))
    for i in range(8):
        petal(g, TAU * (i + .5) / 8, (250, 812), (400, 1010), 150, (260, 930), 7)
    ring(g['Crown', 'Trim'], 222, 262, 780, 816, 96)
    ring(g['Crown', 'Light'], 212, 222, 790, 806, 96)
    foot(g, 48)
    glow_bed(g, 64, 291)
    prism(g['Pad', 'Body'], polygon(48, 118), PADTOP - 6, PADTOP, 1)
    ring(g['Pad', 'Trim'], 121, 128, PADTOP - 6, PADTOP + .4, 96)
    for i in range(8):      # (the flower again, laid flat)
        prism(g['Pad', 'Body'], wedge(132, 296, TAU * i / 8, TAU * (i + 1) / 8, 5, 8), PADTOP - 6, PADTOP)
    g.save()


def kemet():
    """The sun, lying flat overhead: a bronze disc of rays, with blocks of carved sandstone adrift round it."""
    g = Gate('Amarketh')
    r = g.rand
    ring(g['Crown', 'Trim'], 226, 262, 778, 822, 72)
    ring(g['Crown', 'Light'], 262, 270, 790, 810, 72)
    ring(g['Crown', 'Body'], 270, 334, 772, 828, 24)
    ring(g['Crown', 'Trim'], 334, 344, 764, 836, 72)
    for i in range(24):
        a = TAU * i / 24
        long = 566 if i % 2 == 0 else 458
        x = at(a + math.pi / 2, 1)
        drop = Vector((0, 0, -46 if i % 2 == 0 else 26))
        wide = 27 if i % 2 == 0 else 17
        s, e = at(a, 342, 800), at(a, long, 800) + drop
        hull(g['Crown', 'Trim'], [s + x * wide, s - x * wide, s + Vector((0, 0, 15)), s - Vector((0, 0, 15)), s.lerp(e, .3) + x * wide * 1.25, s.lerp(e, .3) - x * wide * 1.25, e])
        if i % 2 == 0:
            beam(g['Crown', 'Light'], s.lerp(e, .10) - Vector((0, 0, 17)), s.lerp(e, .72) - Vector((0, 0, 8)), 5, 4, end=.3)
            beam(g['Crown', 'Light'], s.lerp(e, .10) + Vector((0, 0, 17)), s.lerp(e, .72) + Vector((0, 0, 8)), 5, 4, end=.3)
    for i in range(8):
        a = TAU * (i + .5) / 8
        high = 210 if i % 2 else 290
        low = 270 + (i * 37 % 60)
        turn = Matrix.Rotation(a + r.uniform(-.10, .10), 3, 'Z')
        lean = Matrix.Rotation(r.uniform(-.05, .05), 3, 'X')
        c = at(a, 470, low)
        place = lambda v: c + turn @ (lean @ Vector(v))
        # (Needles broken off at the foot, narrowing to a bronze point.)
        slim = lambda z: 1 - .38 * z / high
        square = lambda z, more=0.0: [(sx * (34 * slim(z) + more), sy * (46 * slim(z) + more), z) for sx in (1, -1) for sy in (1, -1)]
        hull(g['Crown', 'Body'], [place(v) for v in square(high)] + [place((x, y, r.uniform(0, 44))) for x, y, _ in square(0)] + [place((r.uniform(-14, 14), r.uniform(-18, 18), -4))], 3)
        hull(g['Crown', 'Trim'], [place(v) for v in square(high, 1.5)] + [place((0, 0, high + 44))])
        hull(g['Crown', 'Trim'], [place(v) for z in (high - 30, high - 22) for v in square(z, 2.5)], 1)
        for face in (-1, 1):        # cut lines, lit from inside: a sun over three steps
            f = face * 34.0
            for k, (half, z) in enumerate(((26, 40), (19, 58), (12, 76))):
                beam(g['Crown', 'Light'], place((f * slim(z) * .97, -half, z)), place((f * slim(z) * .97, half, z)), 7, 5)
            hub = [place((f * slim(118) * .97 + o, 15 * math.cos(TAU * q / 16), 118 + 15 * math.sin(TAU * q / 16))) for q in range(16) for o in (-3, 3)]
            hull(g['Crown', 'Light'], hub)
    foot(g, 24)
    glow_bed(g, 48, 288)
    prism(g['Pad', 'Trim'], polygon(48, 92), PADTOP - 6, PADTOP + .3, 1)
    for i in range(12):
        prism(g['Pad', 'Body'], wedge(98, 188, TAU * i / 12, TAU * (i + 1) / 12, 4, 3), PADTOP - 6, PADTOP)
        prism(g['Pad', 'Body'], wedge(195, 296, TAU * (i + .5) / 12, TAU * (i + 1.5) / 12, 4, 4), PADTOP - 6, PADTOP)
    g.save()


def temples():
    """Black obelisks hanging point down in a circle, inlaid with light, under a small pyramid that floats over all."""
    g = Gate('Ushemra')
    for i in range(8):
        a = TAU * i / 8
        big = i % 2 == 0
        top, low, w = (905, 262, 41) if big else (850, 420, 30)
        turn = Matrix.Rotation(a, 3, 'Z')
        place = lambda v: at(a, 425) + turn @ Vector(v)
        sq = lambda half, z: [place((sx * half, sy * half, z)) for sx in (1, -1) for sy in (1, -1)]
        neck = low + (70 if big else 52)
        hull(g['Crown', 'Body'], sq(w, top) + sq(w * .66, neck), 2)
        hull(g['Crown', 'Trim'], sq(w * .69, neck + 1) + [place((0, 0, low))])
        hull(g['Crown', 'Trim'], sq(w * 1.12, top) + sq(w * 1.12, top + 13), 1.5)
        hull(g['Crown', 'Body'], sq(w * .95, top + 13) + [place((0, 0, top + 13 + w * 1.1))])
        for q in range(4):      # a line of light down every face, broken by bars
            f = Matrix.Rotation(q * math.pi / 2, 3, 'Z')
            on = lambda u, z: place(f @ Vector((w * (.66 + .34 * (z - neck) / (top - neck)) + .6, u, z)))
            z = neck + 22
            for k, long in enumerate((90, 40, 130, 40, 90) if big else (60, 34, 90)):
                beam(g['Crown', 'Light'], on(0, z), on(0, z + long), 3.5, 5)
                z += long + 9
                if z < top - 20:
                    beam(g['Crown', 'Light'], on(-w * .42, z), on(w * .42, z), 3.5, 5)
                z += 9
    ring(g['Crown', 'Trim'], 226, 246, 788, 812, 8)
    ring(g['Crown', 'Light'], 216, 226, 793, 807, 8)
    for i in range(8):
        beam(g['Crown', 'Trim'], at(TAU * i / 8, 240, 800), at(TAU * i / 8, 392, 800), 12, 9, 1.5)
    ring(g['Crown', 'Body'], 246, 300, 780, 820, 8)
    base = [at(TAU * (k + .5) / 4, 150, 905) for k in range(4)]
    hull(g['Crown', 'Body'], base + [at(TAU * (k + .5) / 4, 52, 1004) for k in range(4)], 2)
    hull(g['Crown', 'Trim'], [at(TAU * (k + .5) / 4, 50, 1010) for k in range(4)] + [Vector((0, 0, 1062))])
    ring(g['Crown', 'Light'], 92, 100, 900, 905, 4, math.pi / 4)
    foot(g, 8, turn=math.pi / 8)
    glow_bed(g, 8, 289, math.pi / 8)
    prism(g['Pad', 'Body'], polygon(8, 110, math.pi / 8), PADTOP - 6, PADTOP, 1.5)
    for i in range(8):
        a0, a1 = TAU * (i + .5) / 8, TAU * (i + 1.5) / 8
        prism(g['Pad', 'Trim'], wedge(116, 126, a0, a1, 3), PADTOP - 6, PADTOP + .3)
        prism(g['Pad', 'Body'], wedge(132, 214, a0, a1, 5), PADTOP - 6, PADTOP, 1)
        prism(g['Pad', 'Body'], wedge(221, 296, a0, a1, 5), PADTOP - 6, PADTOP, 1)
    g.save()


def meridian():
    """Broken six-sided frames of black chrome, one over another and each turned on the last, edged with neon."""
    g = Gate('LumenRow')
    r = g.rand
    for tier, (rad, z, turn, gone, wide, high) in enumerate(((520, 330, .0, (1, 4), 26, 40), (440, 500, .5, (3,), 30, 46), (500, 665, .2, (0, 2), 24, 34), (300, 800, .0, (), 52, 54), (390, 925, .5, (1, 3, 5), 20, 28))):
        c = [at(TAU * (k + turn) / 6, rad, z) for k in range(6)]
        for k in range(6):
            p, q = c[k], c[(k + 1) % 6]
            if k in gone:       # (a stub at each end, its cut face lit)
                for s, e in ((p, q), (q, p)):
                    beam(g['Crown', 'Body'], s, s.lerp(e, .16), wide, high, 4)
                    beam(g['Crown', 'Light'], s.lerp(e, .16), s.lerp(e, .175), wide * .6, high * .6)
                continue
            n = (p + q) / 2 - Vector((0, 0, z))
            n.normalize()
            beam(g['Crown', 'Body'], p, q, wide, high, 4)
            for up, reach in ((high * .22, .96), (-high * .22, .7 if tier % 2 else .96)):
                for side in (1, -1):
                    lift = n * side * (wide / 2 + .5) + Vector((0, 0, up))
                    m = (p + q) / 2
                    beam(g['Crown', 'Light'], m.lerp(p, reach * .92) + lift, m.lerp(q, reach * .92) + lift, 3, 4.5)
            for t in (.24, .76):
                m = p.lerp(q, t)
                d = (q - p).normalized()
                beam(g['Crown', 'Trim'], m - d * 9, m + d * 9, wide + 9, high + 9, 3)
    for i in range(12):     # thin plates adrift between the frames
        a = TAU * i / 12 + r.uniform(-.1, .1)
        z, high = r.uniform(380, 700), r.uniform(50, 130)
        x, o = at(a + math.pi / 2, 1), at(a, 1)
        c = at(a, r.uniform(455, 545), z)
        half = r.uniform(9, 20)
        hull(g['Crown', 'Trim'], [c + x * (sx * half) + o * so + Vector((0, 0, sz * high / 2)) for sx in (1, -1) for so in (-2, 2) for sz in (1, -1)], 1)
        for sx in (1, -1):
            beam(g['Crown', 'Light'], c + x * sx * (half + 1) - Vector((0, 0, high * .44)), c + x * sx * (half + 1) + Vector((0, 0, high * .44)), 2, 3)
    foot(g, 6)
    glow_bed(g, 6, 291)
    prism(g['Pad', 'Body'], polygon(6, 108), PADTOP - 6, PADTOP, 1.5)
    prism(g['Pad', 'Trim'], polygon(6, 60), PADTOP - 6, PADTOP + .4, 1)
    for k in range(6):
        a0, a1 = TAU * k / 6, TAU * (k + 1) / 6
        prism(g['Pad', 'Body'], wedge(113, 196, a0, a1, 3.5), PADTOP - 6, PADTOP, 1.5)
        mid = (a0 + a1) / 2
        inner = 201
        p = [Vector((math.cos(a) * inner, math.sin(a) * inner)) for a in (a0, a1)]
        q = [Vector((math.cos(a) * 297, math.sin(a) * 297)) for a in (a0, a1)]
        for s, e, paint in ((.015, .32, 'Body'), (.34, .66, 'Trim'), (.68, .985, 'Body')):
            prism(g['Pad', paint], [tuple(p[0].lerp(p[1], s)), tuple(p[0].lerp(p[1], e)), tuple(q[0].lerp(q[1], e)), tuple(q[0].lerp(q[1], s))], PADTOP - 6, PADTOP, 1.5)
    g.save()


def reach():
    """A ring of red rock torn out of the ground and left hanging, leaning, with the light showing in its breaks."""
    g = Gate('Canyon')
    r = g.rand
    lean = Matrix.Rotation(math.radians(9), 3, 'X')
    for i in range(30):
        a = TAU * i / 30
        big = 128 + 34 * math.sin(a * 1.0 + .7) + r.uniform(-16, 16)
        c = lean @ at(a, 372 + r.uniform(-16, 20), r.uniform(-14, 14)) + Vector((0, 0, 790))
        boulder(g['Crown', 'Body'], c, big, r)
    for i in range(30):     # what shines between the rocks
        c = lean @ at(TAU * (i + .5) / 30, 366) + Vector((0, 0, 790))
        boulder(g['Crown', 'Light'], c, 62, r, bevel=0)
    for i in range(26):     # darker stone under it, in long broken teeth
        a = TAU * i / 26 + r.uniform(-.08, .08)
        root = lean @ at(a, r.uniform(340, 430)) + Vector((0, 0, 762))
        long = r.uniform(230, 400) if i % 4 == 0 else r.uniform(70, 190)
        tip = root + Vector((root.x * .06, root.y * .06, -long))
        tip.z = max(tip.z, 262)
        crystal(g['Crown', 'Trim' if i % 3 else 'Body'], root, tip, r.uniform(46, 84), r, sides=5, blunt=.05)
    for i in range(24):     # and crumbs adrift
        a = r.uniform(0, TAU)
        boulder(g['Crown', 'Body' if i % 3 else 'Trim'], at(a, r.uniform(400, 535), r.uniform(330, 960)), r.uniform(16, 46), r, bevel=1)
    foot(g, 11, turn=.2)
    glow_bed(g, 24, 280)
    corners = 0
    rows = ((0, 104, 5), (104, 200, 9), (200, 298, 13))
    for k, (lo, hi, n) in enumerate(rows):
        for i in range(n):
            a0, a1 = TAU * i / n + k * .37, TAU * (i + 1) / n + k * .37
            o = [Vector(p) * r.uniform(.965, 1.0) for p in wedge(lo, hi, a0, a1, 7, 2)]
            prism(g['Pad', 'Trim' if r.random() < .16 else 'Body'], [tuple(p) for p in o] + ([(math.cos((a0 + a1) / 2) * 5, math.sin((a0 + a1) / 2) * 5)] if lo == 0 else []), PADTOP - 6, PADTOP + r.uniform(-1.5, .3), 2)
    g.save()


def atlantis():
    """Two ribbons of sea-coloured shell winding through one another round the portal, edged with light, with pearls between."""
    g = Gate('Aurelis')
    n = 180
    for turn in (0, 1):
        rows, edges = [], ([], [])
        for i in range(n):
            a = TAU * i / n
            wave = 3 * a + turn * math.pi
            c = at(a, 425 + 62 * math.cos(wave), 645 + 170 * math.sin(wave))
            twist = 1.5 * wave
            o, up = at(a, 1), Vector((0, 0, 1))
            across = o * math.cos(twist) + up * math.sin(twist)
            square = o * -math.sin(twist) + up * math.cos(twist)
            half = 58 + 12 * math.sin(2 * wave)
            rows.append([c + across * (u * half) + square * (s * (6.5 * (1 - abs(u) ** 2 * .6))) for s, us in ((1, (-1, -.6, -.2, .2, .6, 1)), (-1, (1, .6, .2, -.2, -.6, -1))) for u in us])
            edges[0].append(c + across * (half + 1.5))
            edges[1].append(c - across * (half + 1.5))
        # (three waves of one and a half half-turns come round nine half-turns on: the ribbon meets itself the other way up)
        body = g['Crown', 'Body']
        vs = [[body.verts.new(p) for p in row] for row in rows]
        k = len(vs[0])
        for i in range(n):
            p, last = vs[i], i == n - 1
            q = vs[(i + 1) % n]
            if last:
                q = q[k // 2:] + q[:k // 2]
            for j in range(k):
                body.faces.new((p[j], p[(j + 1) % k], q[(j + 1) % k], q[j]))
        tube(g['Crown', 'Light'], edges[0] + edges[1], 3.4, 6, True)
    for i in range(12):
        a = TAU * (i + .5) / 12
        big = 26 if i % 2 else 17
        bmesh.ops.create_uvsphere(g['Crown', 'Trim'], u_segments=20, v_segments=12, radius=big, matrix=Matrix.Translation(at(a, 300 if i % 2 else 540, 645 + (110 if i % 4 == 1 else -110 if i % 2 else 0))))
    ring(g['Crown', 'Trim'], 224, 250, 788, 812, 96)
    ring(g['Crown', 'Light'], 214, 224, 793, 807, 96)
    foot(g, 48)
    glow_bed(g, 64, 291)
    prism(g['Pad', 'Trim'], polygon(48, 70), PADTOP - 6, PADTOP + .3, 1)
    arms, steps = 12, 14        # a whirl of long curved slabs, as in a shell
    spin = lambda rad: 1.5 * (rad / 296) ** .8
    for i in range(arms):
        radii = [76 + (296 - 76) * k / steps for k in range(steps + 1)]
        side = lambda s: [at(TAU * (i + s) / arms + spin(q) + (1 if s == 0 else -1) * 3 / q, q) for q in radii]
        left, right = side(0), side(1)
        for k in range(steps):
            prism(g['Pad', 'Body'], [tuple(v.xy) for v in (left[k], right[k], right[k + 1], left[k + 1])], PADTOP - 6, PADTOP)
    g.save()


bpy.ops.wm.read_factory_settings(use_empty=True)
for old in os.listdir(OUT):
    if old.endswith('.obj'):
        os.remove(os.path.join(OUT, old))
for make in (frostfall, aeternum, kemet, temples, meridian, reach, atlantis):
    make()
