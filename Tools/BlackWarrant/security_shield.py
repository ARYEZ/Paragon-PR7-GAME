# 06 SECURITY: the clear riot shield. The sheet shows it turned away and curved, so its true shape was solved from its
# corners there: 49.5 cm across the bend by 90 cm, bent to a 37 cm circle, and every bolt, light and mark was put back where
# it lies on that. Its back (grip, arm band) is our own: only the two bolts that hold them can be seen.
# It faces x, with z up and his left at +y; 0,0,0 is where the left palm holds the grip. The clear part is its own material.
import math

import bmesh
from mathutils import Matrix, Vector

import kit
from kit import add, bar, box, lathe, ring, screw

R = 37.0
W, H, CS, CZ, F = 49.5, 90.2, 7.6, 7.7, 5.4
GRIP = (-13.8, 25.6)        # (how far round, how high: the bolt in front of his hand)
GAP = .001                  # (between the pieces of its picture)
TILE = 16.0                 # (the frame's picture is cut up this often)
BACK = -6.2                 # (how far behind the pane his fist is)
# Cracks and scratches in the clear part, as they lie on the sheet: from, to (across, up), half width, how white.
MARKS = [((-6, -11.3), (12, -11.6), .07, .9), ((-19, 5.7), (1.5, 5.9), .035, .5), ((-11, 5.8), (-15.4, 9.4), .04, .7), ((-11, 5.8), (-8.2, 9.0), .035, .6),
         ((-11, 5.8), (-14.6, 2.6), .04, .7), ((-11, 5.8), (-8.0, 2.4), .035, .6), ((-11, 5.8), (-10.4, 10.4), .03, .5), ((-11, 5.8), (-11.6, 1.6), .03, .5), ((-12.4, 5.8), (-9.4, 5.8), .13, .9),
         ((-14.8, 20), (-14.6, -22), .025, .35), ((-17, -15.0), (-7.5, -15.2), .03, .45), ((-1, .9), (3, 1.5), .03, .4), ((12.5, -26), (15.5, -31), .05, .5), ((4, -30), (4.2, -37), .035, .5)]


def spot(x, s, z):
    a = s / R
    g = GRIP[0] / R
    return Vector(((R + x) * math.cos(a) - (R + BACK) * math.cos(g), (R + x) * math.sin(a) - (R + BACK) * math.sin(g), z - GRIP[1]))


kit.SCRATCHES = []
for (s0, z0), (s1, z1), wide, white in MARKS:
    p, q = spot(.2, s0, z0), spot(.2, s1, z1)
    kit.SCRATCHES.append(((p.y, p.z), (q.y, q.z), wide * 3.2, white))


def corners(inset):
    """The shield's eight-cornered outline (across, up), so far in from its rim."""
    w, h, c, d = W / 2 - inset, H / 2 - inset, CS - inset * .45, CZ - inset * .45
    return [(w - c, h), (w, h - d), (w, -h + d), (w - c, -h), (-w + c, -h), (-w, -h + d), (-w, h - d), (-w + c, h)]


def rim(a, b, x0, x1, paint, bevel, name, sides=range(8)):
    """A flat band between two outlines, all the way round or only some of its sides."""
    whole = len(sides) == 8
    bm = bmesh.new()
    o, i = corners(a), corners(b)
    v = {}

    def at(line, k, x):
        key = (line is o, k % 8, x)
        if key not in v:
            v[key] = bm.verts.new((x, *line[k % 8]))
        return v[key]
    for k in sides:
        bm.faces.new((at(o, k, x1), at(o, k + 1, x1), at(i, k + 1, x1), at(i, k, x1)))
        bm.faces.new((at(o, k, x0), at(i, k, x0), at(i, k + 1, x0), at(o, k + 1, x0)))
        bm.faces.new((at(o, k, x0), at(o, k + 1, x0), at(o, k + 1, x1), at(o, k, x1)))
        bm.faces.new((at(i, k, x1), at(i, k + 1, x1), at(i, k + 1, x0), at(i, k, x0)))
        if not whole:
            bm.faces.new((at(o, k, x1), at(i, k, x1), at(i, k, x0), at(o, k, x0)))
            bm.faces.new((at(o, k + 1, x0), at(i, k + 1, x0), at(i, k + 1, x1), at(o, k + 1, x1)))
    return add(name, bm, paint, bevel=bevel)


def wrap(parts, step=2.2):
    """Cuts wide pieces into strips and bends them round the shield's curve."""
    for o in parts:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        for k in range(-11, 12):
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, k * step + .37, 0), plane_no=(0, 1, 0), dist=1e-3)
        if o['paint'] != 'Clear':       # (and across, so that its picture is short strips, which pack close)
            for k in range(-3, 3):
                bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, (k + .5) * TILE), plane_no=(0, 0, 1), dist=1e-3)
        for v in bm.verts:
            v.co = spot(*v.co)
        bm.to_mesh(o.data)
        bm.free()


def stand(parts, s, z):
    """Sets small pieces, made round 0,0,0, square on the shield at a place."""
    m = Matrix.Translation(spot(0, s, z)) @ Matrix.Rotation(s / R, 4, 'Z')
    for o in parts:
        o.data.transform(m)


def made(work):
    n = len(kit.PARTS)
    work()
    return kit.PARTS[n:]


def build():
    def frame():
        rim(0, F, -.55, .75, 'Slotted', .10, 'frame')
        rim(-.12, 1.0, -.75, 1.0, 'Plate', .12, 'edge')
        rim(F - .55, F + .12, -.6, .95, 'Steel', .08, 'lip')
        for k in (0, 2, 4, 6):
            rim(.9, F - .6, .7, 1.05, 'Plate', .08, 'corner', [k])
        bar(corners(F - .5), -.2, .2, 'Clear', 0, name='pane')
        # the lit box and the slim rail on his right side
        bar([(-25.0, 7.2), (-19.9, 7.2), (-19.9, 26.0), (-20.5, 26.6), (-25.0, 26.6)], .6, 1.7, 'Black', .12, name='box')
        bar([(-23.4, 11.6), (-20.8, 11.6), (-20.8, 26.0), (-23.4, 26.0)], 1.6, 1.85, 'Gun', .06, name='boxface')
        for lo, hi in ((12.7, 18.4), (19.8, 25.4)):
            bar([(-22.6, lo), (-21.6, lo), (-21.6, hi), (-22.6, hi)], 1.8, 1.95, 'Lamp', .04, name='light')
        bar([(-23.4, -31), (-22.6, -31), (-22.6, 6.6), (-23.4, 6.6)], .7, 1.0, 'Black', .06, name='rail')
        for k in range(3):
            bar([(-.6 + k * 1.5, -42.0), (.7 + k * 1.5, -42.0), (.7 + k * 1.5, -41.4), (-.6 + k * 1.5, -41.4)], .7, .85, 'Lamp', .03, name='light')
            bar([(-.9 + k * .95, 41.7), (-.2 + k * .95, 41.7), (-.05 + k * .95, 42.4), (-.75 + k * .95, 42.4)], .7, .79, 'Cord', 0, name='mark')
        # the company's two strokes
        for s in (0, 4.5):
            bar([(-5.5 + s, 7.5), (-3.1 + s, 7.5), (2.0 + s, 16.2), (-.5 + s, 16.2)], .19, .25, 'Mark', 0, name='mark')
    wrap(made(frame))
    for s, z in ((-13.8, 41.6), (14.8, 41.7), (-21.8, 34.1), (21.8, 33.8), (-21.6, -12.1), (21.8, -12), (-21.4, -32.8), (21.8, -32.5), (-13.0, -41.2), (15.0, -41.3), (21.8, 17.8), (21.8, 3)):
        stand(made(lambda: lathe([(-.1, .82), (.12, .82), (.34, .62), (.46, .3), (.48, 0)], (.75, 0, 0), (1, 0, 0), 'Steel', 18, name='bolt')), s, z)

    # ---- his side: the grip, the arm band, and the bolts through the pane that carry them ----
    def through():
        lathe([(.15, 1.55), (.3, 1.7), (.6, 1.7), (.75, 1.5), (.75, 1.0), (1.7, .95), (1.85, .75), (1.85, 0)], (0, 0, 0), (1, 0, 0), 'Steel', 24, name='boss')
        box((-.75, -1.3, -7.6), (-.15, 1.3, 7.6), 'Gun', .15, name='backplate')
        for z in (-7.0, 7.0):
            screw((-.73, 0, z), (-1, 0, 0), .4, 'Steel')

    def handle():
        through()
        ring([(-.6, 6.0), (-4.6, 6.0), (-5.9, 5.6), (-6.2, 4.6), (-6.2, -4.6), (-5.9, -5.6), (-4.6, -6.0), (-.6, -6.0)], 1.5, .8, 'Black', .1, name='bow')
        lathe([(0, 1.3), (.15, 1.6), (.6, 1.68), (2.6, 1.6), (4.8, 1.75), (7.0, 1.6), (9.0, 1.68), (9.45, 1.6), (9.6, 1.3)], (BACK, 0, -4.8), (0, 0, 1), 'Grip', 28, name='grip')
    stand(made(handle), *GRIP)

    def band():
        through()
        box((-1.9, -2.6, -4.2), (-.7, 2.6, 4.2), 'Grip', .35, name='pad')
        turn = [math.radians(a) for a in range(-90, 91, 15)]
        ring([(-.6, 6.4)] + [(-5.6 - 5.4 * math.cos(a), 6.0 * math.sin(a)) for a in turn[::-1]] + [(-.6, -6.4)], 4.4, .45, 'Stock', .1, name='band')
        box((-11.6, -1.5, -1.6), (-10.9, 1.5, 1.6), 'Black', .12, name='buckle')
    stand(made(band), 11.2, 25.0)


def region(p):
    """Which side of the frame a face is on, and how high, for cutting its picture."""
    return side(p) + 20 * (3 + math.floor((p.z + GRIP[1]) / TILE + .5))


def side(p):
    up, across = p.z + GRIP[1], R * math.atan2(p.y + (R + BACK) * math.sin(GRIP[0] / R), p.x + (R + BACK) * math.cos(GRIP[0] / R))
    tall, wide = abs(up) > H / 2 - F - .7, abs(across) > W / 2 - F - .7
    if tall and not wide:
        return 1 if up > 0 else 2
    if wide and abs(up) < H / 2 - CZ:
        return (3 if across > 0 else 4) + (0 if up > 0 else 2)
    if tall or wide:
        return 7 + (up > 0) + 2 * (across > 0)
    if abs(up) < H / 2 - CZ and abs(across) < W / 2 - CS:
        return 0
    return 7 + (up > 0) + 2 * (across > 0)


BONES = {
    'Forearm': tuple(spot(BACK, 11.2, 25.0)),
    'Front': tuple(spot(.3, 0, 0)),
}
