# 20 HUNTER: his compound crossbow, with a lit bolt on it. The owner's concept sheet shows it from above and to the right:
# the bolt, the runners beside it, both limbs with their wheels, the strings, the sight and the skeleton stock are taken from
# there. The angle it is painted from (15 degrees round, 56 over) was worked out from the two round wheels. His hands hide the grip, the trigger and the front hold, and what is under it cannot be seen: those are our own.
import math

import bmesh
from mathutils import Matrix, Vector

from kit import PARTS, add, bar, box, cut, lathe, loft, screw, slab
from disruptor_cannon import tube

LIGHTER = (.62, .5, .42)
WHEEL = (23.6, 25.3)            # the axle of each wheel, and the level it turns at
LEVEL = -2.9
PALM = (-2.2, 0, -10.5)        # in the middle of the grip: all is moved so that this is (0,0,0)
CATCH = (14.2, 0, 0)            # where the string is held


def flat(outline, z0, z1, paint, bevel=.06, bone='Root', name='flat', steps=1):
    """An outline seen from above (x, y), from z0 up to z1."""
    return loft([[(x, y, z) for x, y in outline] for z in (z0, z1)], paint, bone, name, bevel)


def tied(a, b, r, first, second, paint='Rim'):
    """A string from a to b: each end goes with its own bone, so it stays straight while either moves."""
    tube([a, b], r, paint, 8, name='string')
    o = PARTS[-1]
    half = len(o.data.vertices) // 2
    near = [v.index for v in o.data.vertices if (v.co - Vector(a)).length < (v.co - Vector(b)).length]
    assert len(near) == half
    o.vertex_groups.new(name=first).add(near, 1.0, 'REPLACE')
    far = [v.index for v in o.data.vertices if v.index not in near]
    (o.vertex_groups.get(second) or o.vertex_groups.new(name=second)).add(far, 1.0, 'REPLACE')


def body():
    # ---- the long body: a groove for the bolt between two tan runners ----
    bar([(-1.75, -4.7), (1.75, -4.7), (2.0, -4.3), (2.0, -1.9), (1.8, -1.7), (-1.8, -1.7), (-2.0, -1.9), (-2.0, -4.3)], 2.6, 33.0, 'Gun', .1, name='rail')
    for s in (1, -1):
        for x0, x1 in ((3.4, 13.0), (16.6, 25.2)):
            box((x0, min(s * .55, s * 1.8), -1.75), (x1, max(s * .55, s * 1.8), -1.38), 'Tan', .07, name='runner')
        box((25.7, min(s * .55, s * 1.7), -1.75), (31.4, max(s * .55, s * 1.7), -1.45), 'Slotted', .06, name='runner end')
        for x in (9.2, 21.0):
            screw((x, s * 1.18, -1.38), (0, 0, 1), .26, 'Black')
        # the lit catch that holds the string
        box((13.3, min(s * .5, s * 1.9), -1.8), (15.6, max(s * .5, s * 1.9), -.95), 'Core', .1, name='catch light')
        box((13.9, min(s * .75, s * 1.6), -1.0), (15.1, max(s * .75, s * 1.6), -.90), 'Blaze', .03, name='catch heart')
        # the pale ledge along each side
        box((8.6, min(s * 1.9, s * 2.35), -4.75), (24.8, max(s * 1.9, s * 2.35), -4.35), 'Plate', .08, name='ledge')
        box((16.9, min(s * 1.95, s * 2.06), -3.5), (24.4, max(s * 1.95, s * 2.06), -2.5), 'Black', .04, name='side inlay')
        for x in (10.2, 23.6):
            screw((x, s * 2.02, -3.0), (0, s, 0), .3, 'Black')
    box((3.0, -.5, -1.75), (32.5, .5, -1.62), 'Bore', .0, name='groove floor')
    # the jaws the string sits in
    for s in (1, -1):
        slab([(12.7, -1.0), (15.2, -1.0), (15.2, -.55), (14.75, -.35), (14.65, .0), (14.45, .35), (13.5, .5), (12.9, .1)], .28, 'Steel', .05, s * .42, name='jaw')

    # ---- the receiver ----
    slab([(-3.9, -4.1), (-2.2, -2.2), (-1.0, -1.5), (3.6, -1.4), (4.6, -2.0), (9.4, -2.0), (9.4, -7.4), (3.6, -7.7), (.2, -7.0), (-2.2, -6.0), (-3.9, -6.0)], 3.7, 'Frame', .16, name='receiver', steps=2)
    for s in (1, -1):
        slab([(-.8, -2.3), (3.2, -2.3), (4.4, -3.2), (4.4, -4.6), (1.6, -4.6)], .16, 'Bore', .03, s * 1.84, name='window')
        slab([(-.9, -4.9), (4.6, -4.9), (4.6, -5.3), (-.5, -5.3)], .3, 'Plate', .06, s * 1.88, name='window sill')
        slab([(5.1, -5.0), (8.8, -5.0), (8.8, -6.8), (5.9, -6.8), (5.1, -6.2)], .22, 'Black', .05, s * 1.86, name='side plate')
        screw((6.0, s * 1.96, -5.6), (0, s, 0), .28, 'Steel')
        screw((8.2, s * 1.96, -6.2), (0, s, 0), .28, 'Steel')
        screw((-2.0, s * 1.84, -4.6), (0, s, 0), .34, 'Black')

    # ---- the deep fore end under the rail ----
    slab([(9.0, -4.6), (30.6, -4.6), (30.6, -5.0), (25.4, -7.6), (22.6, -11.0), (13.2, -11.0), (11.2, -9.2), (9.0, -7.6)], 2.7, 'Black', .16, name='fore end', steps=2)
    for s in (1, -1):
        box((13.6, min(s * 1.3, s * 1.62), -11.1), (22.4, max(s * 1.3, s * 1.62), -10.65), 'Slotted', .06, name='lower ledge')
        for z in (-6.4, -7.9, -9.4):
            slab([(12.4, z - .35), (12.9, z + .35), (22.8 + (z + 9.4) * .7, z + .35), (22.3 + (z + 9.4) * .7, z - .35)], .14, 'Dull', .04, s * 1.38, name='rib')
        screw((27.0, s * 1.36, -5.8), (0, s, 0), .34, 'Steel')

    # ---- the sight: a hoop, and a flat bar held over the catch ----
    tube([(-.6, .8, -1.6), (-.5, .8, .6), (.4, .8, 2.6), (1.6, .8, 3.5), (3.2, .8, 3.7)], .3, 'Black', 10, 5, name='hoop')
    slab([(2.6, -1.6), (6.0, -1.6), (5.3, .2), (5.2, 3.2), (3.0, 3.2), (3.1, .2)], .9, 'Black', .1, .8, name='sight post')
    box((2.4, .0, 3.1), (8.3, 1.6, 3.8), 'Gun', .1, name='sight bar')
    box((2.9, .3, 3.75), (7.7, 1.3, 4.05), 'Plate', .06, name='sight top')
    for x in (3.3, 7.4):
        box((x - .25, .25, 4.0), (x + .25, 1.35, 4.75), 'Black', .08, name='sight ear')
    lathe([(0, .0), (0, .62), (.5, .62), (.6, .5), (.6, 0)], (5.3, -.0, 2.2), (0, -1, 0), 'Slotted', 16, .05, name='sight knob')
    # the strip that keeps the bolt down
    slab([(5.0, .5), (6.6, .55), (13.4, .72), (16.6, .42), (17.2, .52), (17.2, .66), (13.4, .90), (5.0, .85)], .5, 'Bright', .03, 0, name='bolt strip')

    # ---- the skeleton stock ----
    slab([(-14.2, -4.5), (-13.4, -4.2), (-3.0, -4.1), (-3.0, -6.0), (-12.0, -6.3), (-12.6, -7.0), (-13.4, -18.2), (-14.6, -20.0), (-15.6, -20.0), (-15.9, -19.2)], 2.5, 'Stock', .22, name='stock', steps=2)
    slab([(-14.75, -4.6), (-14.1, -4.5), (-15.7, -19.4), (-16.6, -19.5)], 2.9, 'Grip', .2, name='butt pad', steps=2)
    slab([(-11.7, -7.7), (-4.6, -7.4), (-1.0, -6.6), (-1.0, -8.2), (-4.6, -8.3), (-10.6, -8.6), (-11.4, -9.6), (-12.3, -17.9), (-13.0, -17.9), (-12.4, -8.2)], 1.5, 'Slotted', .1, name='inner stay')
    slab([(-13.6, -18.4), (-5.4, -17.4), (-5.0, -18.4), (-13.4, -19.7)], 1.7, 'Stock', .16, name='lower stay', steps=2)
    for s in (1, -1):
        slab([(-12.4, -4.9), (-4.2, -4.75), (-4.2, -5.3), (-12.2, -5.5)], .16, 'Black', .04, s * 1.25, name='stock slot')
        screw((-13.75, s * 1.25, -7.0), (0, s, 0), .3, 'Black')

    # ---- the grip and the trigger ----
    rows = []
    for x, z, along, wide in ((-.6, -6.8, 2.6, 1.45), (-1.6, -9.0, 2.3, 1.45), (-2.8, -11.5, 2.35, 1.6), (-3.9, -14.0, 2.3, 1.6), (-4.8, -16.4, 2.2, 1.55), (-5.4, -18.4, 2.45, 1.65), (-5.5, -18.9, 2.3, 1.5)):
        rows.append([(x + math.cos(t) * along, math.sin(t) * wide, z + math.cos(t) * along * .3) for t in [math.tau * k / 20 for k in range(20)]])
    loft(rows, 'Grip', name='grip', bevel=.05)
    tube([(3.0, 0, -7.4), (3.6, 0, -10.6), (4.8, 0, -11.4), (8.6, 0, -11.2), (9.8, 0, -10.2), (10.4, 0, -8.2)], .34, 'Black', 10, 5, name='guard')
    slab([(6.1, -7.2), (7.3, -7.2), (7.0, -8.4), (7.1, -9.4), (7.7, -10.4), (7.1, -10.5), (6.4, -9.6), (6.1, -8.5)], .6, 'Steel', .08, 0, 'Trigger', 'trigger', 2)


def limb(s):
    """One side of the bow: s is 1 for the left and -1 for the right."""
    F = lambda pts: [(x, s * y) for x, y in pts]
    lo, hi = -5.4, -1.1
    # the block that carries the arm
    flat(F([(30.6, 1.5), (38.9, 1.5), (38.9, 4.5), (31.6, 4.5), (30.6, 3.6)]), lo - .2, hi + .1, 'Frame', .12, name='mount', steps=2)
    flat(F([(31.4, 2.4), (38.3, 2.4), (38.3, 2.75), (31.4, 2.75)]), hi, hi + .14, 'Bore', .0, name='mount line')
    # the arm: a frame with three windows
    outline = F([(32.6, 4.0), (32.7, 5.2), (31.3, 10.0), (30.9, 13.4), (30.0, 17.4), (30.5, 19.0), (33.4, 20.3), (35.0, 18.6), (35.3, 16.4), (36.3, 12.6), (37.9, 8.8), (38.7, 6.6), (38.5, 4.0)])
    windows = ([(33.6, 5.8), (36.6, 4.9), (37.6, 6.9), (35.3, 9.3)], [(32.7, 8.2), (34.6, 9.9), (35.8, 10.6), (34.9, 12.7), (31.8, 11.9)], [(31.7, 12.7), (34.7, 13.5), (34.1, 16.2), (33.4, 17.3), (30.9, 16.9)])
    for z0, z1, paint in ((-2.5, hi, 'Plate'), (lo, -2.5, 'Gun')):      # (pale above, dark below, as it is painted)
        cut(flat(outline, z0, z1, paint, .12, name='arm'), *[flat(F(w), lo - 1, hi + 1, 'Black', name='window') for w in windows])
    flat(F([(33.1, 4.6), (38.1, 4.6), (38.1, 8.0), (36.1, 11.0), (34.6, 18.0), (31.2, 17.8), (32.1, 10.6)]), -3.7, -3.2, 'Black', .0, name='web')
    for x, y, r in ((37.7, 5.3, .34), (32.0, 12.3, .3), (37.6, 8.3, .3), (31.6, 18.2, .42), (33.6, 18.9, .42)):
        screw((x, s * y, hi), (0, 0, 1), r, 'Black')
    # the round pin where the arm meets the body
    lathe([(0, 0), (0, .85), (.35, .85), (.45, .75), (.45, 0)], (31.7, s * 3.2, hi + .05), (0, 0, 1), 'Plate', 20, .05, name='pin')
    lathe([(0, 0), (0, .42), (.12, .42), (.12, 0)], (31.7, s * 3.2, hi + .5), (0, 0, 1), 'Bore', 16, name='pin eye')
    # the two springs, over and under the wheel, narrowing to its axle
    ax, ay = WHEEL
    spring = [(31.0, 17.0), (34.6, 18.4), (33.6, 20.2), (28.4, 24.2), (24.4, 26.5), (23.3, 26.7), (22.5, 25.9), (22.7, 24.9), (26.6, 21.8)]
    for z0, z1, paint in ((-1.75, -1.0, 'Plate'), (-5.0, -4.25, 'Slotted')):
        flat(F(spring), z0, z1, paint, .1, name='spring', steps=2)
    flat(F([(30.6, 18.6), (32.6, 19.6), (28.6, 23.2), (26.6, 22.8), (26.5, 22.5)]), -1.02, -.9, 'Black', .03, name='spring groove')
    flat(F([(29.4, 18.2), (33.8, 19.6), (32.0, 21.2), (28.6, 20.4)]), -4.4, -1.6, 'Black', .12, name='spring block')
    # the wheel: a rim with a groove, six bent spokes, and a smaller wheel for the cable
    bone = 'WheelL' if s > 0 else 'WheelR'
    at = (ax, s * ay)
    W, n = 4.45, 48
    section = [(W, -.36), (W, -.22), (W - .22, -.08), (W - .22, .08), (W, .22), (W, .36), (W - .5, .36), (W - .58, .2), (W - .58, -.2), (W - .5, -.36)]
    bm = bmesh.new()
    rows = [[bm.verts.new((at[0] + r * math.cos(t), at[1] + r * math.sin(t), LEVEL + z)) for r, z in section] for t in [math.tau * k / n for k in range(n)]]
    for k in range(n):
        for j in range(len(section)):
            i = (j + 1) % len(section)
            bm.faces.new((rows[k][j], rows[k][i], rows[(k + 1) % n][i], rows[(k + 1) % n][j]))
    add('rim', bm, 'Pale', bone, 0)
    for k in range(6):
        t = math.tau * k / 6 + .3
        P = lambda r, a: (at[0] + r * math.cos(t + a * s), at[1] + r * math.sin(t + a * s))
        flat([P(.7, -.38), P(2.4, .02), P(4.05, .10), P(4.05, .24), P(2.3, .24), P(.7, .38)], LEVEL - .2, LEVEL + .2, 'Plate', .05, bone, 'spoke')
    lathe([(-.62, 0), (-.62, 1.0), (.62, 1.0), (.62, 0)], (at[0], at[1], LEVEL), (0, 0, 1), 'Gun', 20, .08, bone, 'hub')
    lathe([(-1.3, 0), (-1.3, 1.9), (-1.18, 2.0), (-1.05, 1.75), (-.92, 2.0), (-.8, 1.9), (-.8, 0)], (at[0] - .5, at[1], LEVEL), (0, 0, 1), 'Black', 28, 0, bone, 'cable wheel')
    lathe([(-2.35, 0), (-2.35, .5), (2.2, .5), (2.2, 0)], (at[0], at[1], LEVEL), (0, 0, 1), 'Plate', 16, .08, name='axle')
    # the string, from a peg on the wheel to the catch
    peg = (20.7, s * 24.9, LEVEL + .75)
    lathe([(-.6, 0), (-.6, .3), (.32, .3), (.4, .2), (.4, 0)], peg, (0, 0, 1), 'Black', 12, .04, bone, 'peg')
    tied(peg, CATCH, .13, bone, 'String')
    return peg


def bolt():
    fwd = (1, 0, 0)
    lathe([(14.05, 0), (14.05, .36), (15.6, .36), (15.8, .3), (15.8, 0)], (0, 0, 0), fwd, 'Core', 12, .03, 'Bolt', 'nock')
    lathe([(15.7, 0), (15.7, .3), (32.2, .3), (32.2, 0)], (0, 0, 0), fwd, 'Bright', 12, 0, 'Bolt', 'shaft')
    lathe([(32.1, 0), (32.1, .38), (32.7, .38), (32.9, .32), (32.9, 0)], (0, 0, 0), fwd, 'Steel', 12, .03, 'Bolt', 'collar')
    lathe([(32.8, 0), (32.8, .33), (46.3, .33), (46.3, 0)], (0, 0, 0), fwd, 'Core', 12, 0, 'Bolt', 'lit shaft')
    for k in range(3):          # its vanes, one down in the groove and two up beside the string, and its three barbs
        t = math.tau * k / 3 - math.pi / 2
        c, s = math.cos(t), math.sin(t)
        def fin(pts, half, paint, name, bevel=0):
            rows = [[(x, r * c - y * s, r * s + y * c) for x, r in pts] for y in (-half, half)]
            loft(rows, paint, 'Bolt', name, bevel)
        fin([(17.6, .25), (18.2, 1.15), (20.0, 1.2), (26.8, .5), (27.2, .25)], .06, 'Ember', 'vane')
        fin([(45.6, .2), (45.2, 1.75), (47.2, 1.35), (52.4, .28), (52.4, .1)], .09, 'Core', 'barb')
        fin([(46.6, .2), (46.6, .85), (51.6, .3), (51.6, .1)], .14, 'Blaze', 'barb heart')
    lathe([(46.0, 0), (46.0, .4), (47.0, .5), (50.5, .36), (53.6, .02), (53.6, 0)], (0, 0, 0), fwd, 'Edge', 12, 0, 'Bolt', 'point')
    lathe([(33.4, 0), (33.4, .38), (33.9, .38), (33.9, 0)], (0, 0, 0), fwd, 'Edge', 12, 0, 'Bolt', 'lit collar')


def build():
    body()
    # ---- the middle of the bow, the rest the bolt slides over, and the hold for his left hand ----
    slab([(30.2, -1.9), (39.6, -1.9), (40.8, -3.0), (40.8, -5.4), (39.4, -6.2), (31.2, -6.2), (30.2, -5.0)], 3.4, 'Gun', .16, name='middle', steps=2)
    for s in (1, -1):
        slab([(37.4, -2.0), (40.4, -2.0), (40.0, -.6), (39.2, -.1), (38.2, -.6)], .5, 'Black', .08, s * .72, name='rest')
        screw((39.6, s * 1.7, -4.2), (0, s, 0), .36, 'Steel')
    rows = []
    for x, z, along, wide in ((36.0, -5.8, 2.2, 1.35), (36.4, -7.2, 1.9, 1.35), (36.7, -9.2, 1.95, 1.45), (37.0, -11.0, 1.9, 1.4), (37.1, -12.0, 2.1, 1.5), (37.1, -12.5, 1.9, 1.3)):
        rows.append([(x + math.cos(t) * along, math.sin(t) * wide, z) for t in [math.tau * k / 20 for k in range(20)]])
    loft(rows, 'Grip', name='front hold', bevel=.05)
    for s in (1, -1):
        limb(s)
    # the second line, from the left wheel to the sight, as it is painted
    tied((19.6, 27.0, LEVEL + .5), (5.4, 1.5, 3.4), .11, 'WheelL', 'Root')
    bolt()
    for o in PARTS:
        o.data.transform(Matrix.Translation([-c for c in PALM]))


# Where things are, for the game: bones the pieces turn about or slide on, and points it asks for.
BONES = {name: tuple(round(a - b, 2) for a, b in zip(at, PALM)) for name, at in {
    'String': CATCH, 'Bolt': (14.4, 0, 0), 'WheelL': (WHEEL[0], WHEEL[1], LEVEL), 'WheelR': (WHEEL[0], -WHEEL[1], LEVEL),
    'Trigger': (6.6, 0, -8.2), 'LeftHand': (36.7, 0, -9.0), 'Muzzle': (53.6, 0, 0)}.items()}
