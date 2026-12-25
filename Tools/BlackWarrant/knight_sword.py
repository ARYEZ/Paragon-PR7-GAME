# 21 BLACK KNIGHT: his broadsword, lit from edge to edge with a darker core. The owner's concept sheet shows it rolled and
# pointing a little away from us; how far (40 degrees and 32) was judged from the slant of the guard and from how far the
# raised core stands off the middle of the blade, so its true length rests on that. He is taken to be 195 cm tall in his
# armour. His fist hides the handle and the pommel: those are our own, as is the thickness of it all.
# Centimetres, x along the blade from the palm (0,0,0).
import math

import bmesh

from kit import add, bar, box, eight, lathe, loft, screw, slab

LIGHTER = (.84, .72, .62)       # (all of it from the hilt: the blade only loses its steps, or the light in it would ripple)
SPARE = ('Root',)
FROM = 1
FINE = 2
ROOT, SHOULDER, TIP = 11.0, 94.8, 113.7
LONGER = 9.72                   # (the owner asked for the handle twice as long: this much more, behind the hand)


def sides(make):
    for s in (1, -1):
        make(s)


def wide(x):
    """Half the blade's width there."""
    w = 4.0 - .6 * (x - ROOT) / (SHOULDER - ROOT)
    if x > SHOULDER:
        k = (x - SHOULDER) / (TIP - SHOULDER)
        w = 3.4 * (1 - k ** 1.12)
    return max(w, .03)


# across one half of a side, from the middle out: how far of the half width, how thick (1 is the core's rim), how hot
ACROSS = ((0, .92, .56), (.06, .84, .38), (.18, .82, .30), (.30, .82, .32), (.395, .84, .40), (.435, 1, .72), (.485, 1, .74),
          (.56, .84, .58), (.68, .62, .57), (.80, .40, .63), (.90, .21, .82), (1, .035, 1))


def mottle(x, z, s):
    """The core's light is uneven, as if something moved in it."""
    return (math.sin(x * .83 + z * 1.9 + s) + math.sin(x * 1.37 - z * 2.6 + 2.1 * s) + .8 * math.sin(x * .31 + 1.3 * s) + .6 * math.sin(x * 2.3 + z * 3.1)) / 3.4


def blade():
    along = [ROOT + (SHOULDER - ROOT) * k / 80 for k in range(80)] + [SHOULDER + (TIP - SHOULDER) * k / 22 for k in range(22)] + [TIP - .08]
    bm = bmesh.new()
    layer = bm.verts.layers.float.new('heat')
    line = [(-u, t, h) for u, t, h in ACROSS[:0:-1]] + list(ACROSS)
    sheets = []
    for s in (1, -1):
        rows = []
        for x in along:
            w = wide(x)
            point = max(0, (x - SHOULDER) / (TIP - SHOULDER))
            deep = 1.05 * (1 - .12 * (x - ROOT) / 100) * (1 - point ** 1.5) + .05 * point
            row = []
            for u, t, h in line:
                v = bm.verts.new((x, s * t * deep, u * w))
                m = mottle(x, u * w, s)
                if abs(u) < .41:
                    h = h * (1 + .42 * m) + (.68 - h) * min(1, max(0, point - .12) * 2.2)
                else:
                    h = h + .07 * m * (abs(u) < .85)
                young = min(1, max(0, (x - 13) / 9))
                v[layer] = min(1, max(0, h * (.62 + .38 * young)))
                row.append(v)
            rows.append(row)
        sheets.append(rows)
    left, right = sheets
    for rows, turn in ((left, 1), (right, -1)):
        for a, b in zip(rows, rows[1:]):
            for j in range(len(line) - 1):
                bm.faces.new((a[j], a[j + 1], b[j + 1], b[j])[::turn])
    for a, b, c, d in zip(left, left[1:], right, right[1:]):
        bm.faces.new((a[0], b[0], d[0], c[0]))
        bm.faces.new((a[-1], c[-1], d[-1], b[-1]))
    bm.faces.new(left[-1] + right[-1][::-1])
    bm.faces.new(left[0][::-1] + right[0])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    add('blade', bm, 'Kindled', 'Root', 0)


def oval(x, high, half, n=24):
    f = lambda v: math.copysign(abs(v) ** .84, v)
    return [(x, f(math.cos(math.tau * k / n)) * half, f(math.sin(math.tau * k / n)) * high) for k in range(n)]


def build():
    blade()
    # ---- the handle, ribbed, with a collar at each end, and the pommel ----
    loft([oval(x, 1.62, 1.30) for x in (-6.2 - LONGER, -5.4 - LONGER, -5.4, 0, 4.6, 5.4)], 'Black', name='core')
    for k in range(-9, 9):
        x = -5.0 + k * 1.08
        loft([oval(x, 1.66, 1.34), oval(x + .16, 1.86 + .08 * math.sin(k * .8), 1.52), oval(x + .72, 1.86 + .08 * math.sin(k * .8), 1.52), oval(x + .88, 1.66, 1.34)], 'Grip', name='rib')
    loft([oval(4.6, 1.9, 1.5), oval(4.8, 2.1, 1.7), oval(5.4, 2.1, 1.7)], 'Slotted', name='collar')
    loft([oval(x - LONGER, h, y) for x, h, y in ((-6.3, 1.9, 1.5), (-6.1, 2.05, 1.65), (-5.4, 2.05, 1.65), (-5.2, 1.9, 1.5))], 'Slotted', name='collar')
    bar(eight(3.7, -2.35, 2.35, .7), -8.6 - LONGER, -6.3 - LONGER, 'Gun', .16, name='pommel', steps=2)
    bar(eight(2.7, -1.7, 1.7, .6), -9.5 - LONGER, -8.5 - LONGER, 'Frame', .22, name='pommel end', steps=2)
    sides(lambda s: slab([(x - LONGER, z) for x, z in ((-8.2, -1.3), (-6.7, -1.3), (-6.7, 1.3), (-8.2, 1.3))], .2, 'Black', .05, s * 1.86, name='pommel plate'))
    sides(lambda s: screw((-7.45 - LONGER, s * 1.96, 0), (0, s, 0), .42, 'Steel'))

    # ---- the guard: a block, two wings swept forward, and a claw from each that holds the blade ----
    bar(eight(4.6, -4.4, 4.4, .8), 5.3, 10.4, 'Gun', .18, name='guard', steps=2)
    bar(eight(3.4, -3.7, 3.7, .7), 10.2, 13.6, 'Black', .14, name='throat', steps=2)
    for t in (1, -1):
        Z = lambda pts: [(x, z * t) for x, z in pts][::t]
        slab(Z([(5.0, 1.9), (9.6, 1.9), (10.6, 3.6), (9.4, 4.9), (5.6, 5.3), (5.0, 4.6)]), 5.3, 'Pale', .2, name='shoulder', steps=2)
        slab(Z([(6.1, 4.2), (10.6, 3.4), (14.4, 6.2), (14.1, 7.5), (12.8, 8.0), (9.0, 7.2)]), 3.0, 'Black', .2, name='wing', steps=2)
        slab(Z([(5.6, 4.7), (6.8, 4.4), (9.7, 6.7), (13.2, 7.6), (12.9, 8.4), (8.7, 7.6)]), 3.5, 'Pale', .14, name='wing edge', steps=2)
        sides(lambda s: slab(Z([(8.6, 5.0), (10.5, 4.5), (13.3, 6.3), (12.8, 7.0), (10.4, 6.4)]), .24, 'Slotted', .06, s * 1.56, name='wing plate'))
        sides(lambda s: screw((11.4, s * 1.68, t * 5.9), (0, s, 0), .36, 'Black'))
        # the claw: a dark finger, a pale back to it, and a hooked end
        slab(Z([(10.2, 3.4), (12.8, 4.15), (20.6, 4.15), (22.6, 4.6), (22.9, 5.2), (21.9, 5.6), (13.4, 5.7), (10.6, 4.9)]), 2.0, 'Black', .14, name='claw', steps=2)
        sides(lambda s: slab(Z([(13.4, 4.55), (20.4, 4.5), (21.6, 4.9), (20.9, 5.25), (13.6, 5.3)]), .3, 'Plate', .08, s * 1.04, name='claw plate'))
        for x in (14.2, 17.0, 19.6):
            sides(lambda s: screw((x, s * 1.19, t * 4.9), (0, s, 0), .22, 'Black'))
        # a lamp let into each shoulder, and the light the blade throws up inside the throat
        sides(lambda s: lathe([(0, 1.0), (.22, 1.0), (.30, .86), (.30, .66), (.12, .62), (.12, 0)], (6.9, s * 2.6, t * 3.1), (0, s, 0), 'Slotted', 24, .04, name='lamp rim'))
        sides(lambda s: lathe([(0, .60), (.10, .56), (.18, .34), (.20, 0)], (6.9, s * 2.68, t * 3.1), (0, s, 0), 'Core', 20, name='lamp'))
        sides(lambda s: lathe([(0, .28), (.06, .2), (.08, 0)], (6.9, s * 2.86, t * 3.1), (0, s, 0), 'Blaze', 14, name='lamp heart'))
        sides(lambda s: box((11.2, min(s * 1.6, s * 1.82), min(t * 1.9, t * 2.7)), (13.0, max(s * 1.6, s * 1.82), max(t * 1.9, t * 2.7)), 'Core', .07, name='throat light'))
        sides(lambda s: slab(Z([(13.2, 1.7), (15.2, 1.9), (17.4, 2.7), (15.0, 3.6), (13.2, 3.5)]), .5, 'Gun', .08, s * 1.0, name='tooth'))
    # ---- the long steel tongue down the middle of each side ----
    def tongue(s):
        slab([(5.6, -1.1), (9.0, -1.5), (13.8, -1.4), (17.4, -1.0), (17.4, 1.0), (13.8, 1.4), (9.0, 1.5), (5.6, 1.1)], 1.5, 'Slotted', .12, s * 1.95, name='tongue root', steps=2)
        rows = [[(x, s * y, z) for y, z in ((.7, -h), (o - .16, -h), (o, -h * .45), (o, h * .45), (o - .16, h), (.7, h))][::s] for x, h, o in ((16.8, .82, 1.75), (20.0, .72, 1.5), (29.0, .52, 1.27), (32.4, .34, 1.17), (33.6, .06, 1.0))]
        loft(rows, 'Pale', name='tongue', bevel=.03)
        slab([(10.4, -.55), (13.6, -.55), (14.2, 0), (13.6, .55), (10.4, .55)], .3, 'Black', .05, s * 2.72, name='tongue slot')
        slab([(14.7, -.6), (16.6, -.5), (16.6, .5), (14.7, .6)], .3, 'Brass', .06, s * 2.72, name='contact')
        for x in (7.0, 9.0):
            screw((x, s * 2.70, 0), (0, s, 0), .38, 'Brass' if x > 8 else 'Black')
    sides(tongue)


# Where things are, for the game: the two ends of the blade, for a trail when it swings.
BONES = {
    'BladeStart': (20.0, 0, 0),
    'BladeEnd': (TIP, 0, 0),
}


def coarser(p, level):
    return p


def whole(p):
    """The blade, the lamps and the lights beside it."""
    if p.x > 23.2 and abs(p.y) < 1.2 or p.x > 13.7 and abs(p.z) < 4.1 and abs(p.y) < 1.06:
        return True
    return abs(p.x - 6.9) < 1.05 and abs(abs(p.z) - 3.1) < 1.05 and abs(p.y) > 2.5 or 11.1 < p.x < 13.1 and 1.8 < abs(p.z) < 2.8 and abs(p.y) > 1.58


def even(p):
    """The blade, clear of the hilt."""
    return p.x > 13.7 and abs(p.z) < 4.1 and abs(p.y) < 1.06
