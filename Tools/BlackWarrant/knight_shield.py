# 21 BLACK KNIGHT: his tall folded shield. The owner's concept sheet shows its front, turned 50 degrees from us and seen a
# little from below; that was worked out from its left and right corners, which must lie level with each other, and every
# plate was put back where it belongs from there. He is taken to be 195 cm tall in his armour. The back (grip, arm band,
# ribs) is our own, as is the far edge, which mostly does not show and is taken to be like the near one.
# It faces x, with z up and his left at +y; 0,0,0 is where the left palm holds the grip.
import math

import bmesh
from mathutils import Matrix

import kit
from kit import add, bar, box, lathe, ring, screw

LIGHTER = (.62, .48, .40)
kit.WEAR = .45
HOLD = (-10.5, -9.0, 97.0)      # his palm: how far in front, across and up, measured as the plates below are
ARM = (-10.5, 10.5, 97.0)


def skin(rows, thick, paint, bevel=.12, name='plate', steps=1):
    """A folded plate: rows of points (across, up, forward) from its top down, so thick behind them."""
    bm = bmesh.new()
    front = [[bm.verts.new((d, s, z)) for s, z, d in row] for row in rows]
    back = [[bm.verts.new((d - thick, s, z)) for s, z, d in row] for row in rows]
    n, m = len(rows), len(rows[0])
    for i in range(n - 1):
        for j in range(m - 1):
            bm.faces.new((front[i][j], front[i + 1][j], front[i + 1][j + 1], front[i][j + 1]))
            bm.faces.new((back[i][j], back[i][j + 1], back[i + 1][j + 1], back[i + 1][j]))
        for j in (0, m - 1):
            bm.faces.new((front[i][j], back[i][j], back[i + 1][j], front[i + 1][j])[::1 if j else -1])
    for i in (0, n - 1):
        for j in range(m - 1):
            bm.faces.new((front[i][j], front[i][j + 1], back[i][j + 1], back[i][j])[::1 if i else -1])
    return add(name, bm, paint, 'Root', bevel, steps)


def both(rows, *a, **k):
    """The same plate on either side."""
    skin(rows, *a, **k)
    skin([[(-s, z, d) for s, z, d in row][::-1] for row in rows], *a, **k)


def fold(rows, *a, **k):
    """A plate across the middle, given by its near half: each row ends on the middle line."""
    return skin([row + [(-s, z, d) for s, z, d in row[:-1]][::-1] for row in rows], *a, **k)


def bolt(s, z, d, r=.42, paint='Steel', lean=0):
    t = (math.cos(lean), math.sin(lean), 0)
    lathe([(-.3, r), (.10, r), (.22, r * .8), (.22, r * .45), (.08, r * .38), (.08, 0)], (d, s, z), t, paint, 14, .03, name='bolt')


def front():
    # ---- the dark body that all the plates lie on, in two parts ----
    fold([[(-6.6, 138.4, -1.0), (0, 138.4, -.8)], [(-15.2, 131.6, -3.0), (0, 131.6, -.7)], [(-19.9, 122.8, -5.1), (0, 122.8, -.6)],
          [(-16.0, 80.2, -4.6), (0, 80.2, 1.2)], [(-9.0, 69.4, -1.9), (0, 66, 1.3)]], 1.3, 'Dull', .15, name='body')
    both([[(-15.8, 121.5, -3.1), (-9.6, 121.5, -1.9)], [(-13.2, 83, -2.5), (-8.2, 83, -1.0)]], .8, 'Black', .08, name='channel')
    fold([[(-11.8, 72.6, -2.9), (-7, 72.6, -.7), (0, 72.6, .7)], [(-10.8, 47, -2.3), (-7, 47, -.5), (0, 47, .8)], [(-9.5, 30, -2.7), (-6.2, 30, -.8), (0, 30, .2)],
          [(-8.9, 21.5, -3.1), (-5.8, 21.5, -1.4), (0, 21.5, -.6)], [(-9.4, 17.4, -4.1), (-4.5, 17.4, -1.9), (0, 17.4, -1.2)], [(-7.9, 3.0, -5.7), (-4.4, 3, -3.9), (0, 3, -3.4)]], 1.3, 'Dull', .15, name='foot')

    # ---- the crown and its shoulders ----
    fold([[(-6.9, 139.2, -.3), (0, 139.2, .1)], [(-6.0, 132.5, .9), (0, 132.5, 1.3)]], 1.5, 'Slotted', .2, name='crown', steps=2)
    both([[(-7.25, 139.0, -.35), (-15.6, 132.4, -2.1)], [(-6.35, 132.2, .8), (-10.9, 127.7, -.1)]][::1], 1.4, 'Plate', .2, name='shoulder', steps=2)
    both([[(-15.9, 131.9, -2.2), (-13.6, 129.6, -1.2), (-11.5, 127.4, -.4)], [(-20.6, 123.1, -4.3), (-16.3, 121.2, -2.2), (-11.6, 119.6, -.9)]], 1.4, 'Plate', .2, name='shoulder', steps=2)
    # ---- the sides ----
    both([[(-20.5, 122.5, -4.3), (-16.1, 120.6, -2.2)], [(-18.5, 101, -4.05), (-14.9, 101, -1.85)], [(-16.5, 79.9, -3.8), (-13.5, 82.7, -1.5)]], 1.5, 'Slotted', .2, name='side', steps=2)
    both([[(-13.4, 82.1, -1.6), (-16.5, 79.3, -3.8)], [(-5.6, 72.6, .7), (-8.8, 68.4, -.6)]], 1.4, 'Frame', .2, name='arm', steps=2)
    # a raised strip along the panel's edge, which walls the channel
    both([[(-11.5, 119.0, -.7), (-10.6, 119.0, -.2)], [(-10.2, 87.6, -.1), (-9.3, 88.2, .4)]], 1.6, 'Plate', .1, name='wall')

    # ---- the great panel, coming to a point ----
    fold([[(-5.9, 131.4, .95), (0, 131.4, 1.3)], [(-10.4, 126.8, 0), (0, 126.8, 1.25)], [(-9.7, 105, .3), (0, 105, 1.4)], [(-8.9, 89.2, .8), (0, 89.2, 2.0)], [(-.5, 81.8, 2.9), (0, 81.5, 3.0)]], 1.5, 'Slate', .2, name='panel', steps=2)
    fold([[(-9.3, 86.2, .3), (0, 78.7, 2.8)], [(-9.4, 82.9, .2), (0, 70.5, 3.0)]], 1.3, 'Slotted', .2, name='chevron', steps=2)
    fold([[(-9.0, 84.6, .3), (0, 76.9, 2.93)], [(-9.05, 84.0, .28), (0, 75.9, 2.95)]], .02 + .1, 'Black', 0, name='chevron line')

    # ---- the long lower part: a folded front with a channel down its middle ----
    both([[(-6.4, 74.3, .8), (-1.7, 71, 2.1)], [(-7.7, 68, .8), (-1.7, 65, 2.8)], [(-7.1, 47, .8), (-1.7, 47, 2.7)], [(-6.1, 24.9, .3), (-1.7, 29.4, 1.9)]], 1.5, 'Frame', .2, name='shin', steps=2)
    both([[(-12.3, 72.2, -1.9), (-8.1, 68.4, .2)], [(-11.3, 47, -1.3), (-7.5, 47, .3)], [(-10.0, 30, -1.8), (-6.7, 28, .1)], [(-9.3, 21.7, -2.2), (-6.3, 21.7, -.6)]], 1.4, 'Slotted', .2, name='flank', steps=2)
    both([[(-9.3, 21.3, -2.2), (-6.0, 21.3, -.7)], [(-10.0, 17.4, -3.2), (-4.6, 17.4, -.9)], [(-8.6, 5.7, -4.6), (-4.5, 5.7, -2.6)]], 1.4, 'Slotted', .2, name='ankle', steps=2)
    fold([[(-5.6, 24.2, -.3), (0, 28.6, 1.2)], [(-4.2, 17.2, -.95), (0, 17.2, -.4)], [(-4.1, 5.7, -2.6), (0, 5.7, -2.1)]], 1.3, 'Frame', .2, name='toe', steps=2)
    skin([[(-8.5, 5.2, -4.5), (-4.6, 5.2, -2.35), (4.6, 5.2, -2.35), (8.5, 5.2, -4.5)], [(-8.2, 2.4, -4.8), (-4.8, 0, -3.3), (4.8, 0, -3.3), (8.2, 2.4, -4.8)]], 2.0, 'Slotted', .2, name='shoe', steps=2)
    for s in (1, -1):       # (walls of the middle channel)
        bar([(s * 1.55, 31), (s * 1.95, 31), (s * 1.95, 66), (s * 1.55, 66)][::s], .6, 2.0, 'Slotted', .06, name='channel wall')
    box((.6, -1.6, 30.5), (1.35, 1.6, 70), 'Black', .05, name='channel floor')

    # ---- the lights ----
    def lamp(s, z0, z1, d, wide, slant=0, bright=True):
        at = lambda k: s + slant * k
        def strip(w, a, b, d0, d1, paint, bevel):
            bar([(at(a) - w, z0 + (z1 - z0) * a), (at(a) + w, z0 + (z1 - z0) * a), (at(b) + w, z0 + (z1 - z0) * b), (at(b) - w, z0 + (z1 - z0) * b)], d0, d1, paint, bevel, name='lamp')
        strip(wide + .45, -.07, 1.07, d - .9, d + .02, 'Slotted', .06)
        strip(wide, 0, 1, d - .5, d + .16, 'Core' if bright else 'Ember', .04)
        if bright:
            strip(wide * .45, .03, .97, d, d + .22, 'Blaze', .02)
    lamp(-11.6 - .6, 101.5, 111.5, -1.75, .55, -.5)
    lamp(.35, 48.2, 56.5, 2.1, .5)
    lamp(-3.9, 65.8, 69.0, 2.05, .22, 0, False)
    # ---- the company's strokes on the panel, and one on his left edge ----
    for k in (0, 1):
        s = -4.6 + k * 3.6
        rows = [[(s + 4.1, 114.2), (s + 6.2, 114.2)], [(s, 107.2), (s + 2.2, 107.2)]]
        deep = lambda q, z: 1.4 - abs(q) * (1.4 - .3) / 9.7 - (z - 105) * .0045 + .06
        cuts = []
        for (a, z), (b, _) in rows:
            cuts.append([(a + (b - a) * j / 3, z, deep(a + (b - a) * j / 3, z)) for j in range(4)])
        mid = [[tuple(p + (q - p) * i / 4 for p, q in zip(u, v))[:2] for u, v in zip(*cuts)] for i in range(5)]
        skin([[(q, z, deep(q, z)) for q, z in row] for row in mid], .12, 'Mark', 0, name='mark')
    skin([[(10.7, 91.4, .25), (14.3, 91.4, -.75)], [(10.2, 81.4, .35), (13.7, 81.4, -.6)]], 1.9, 'Plate', .12, name='tab')
    tab = lambda q, z: .25 - (q - 10.7) * .278 + (91.4 - z) * -.004 + .05
    skin([[(q, z, tab(q, z)) for q in (a, a + 1.25)] for a, z in ((12.4, 90.2), (10.75, 82.6))], .1, 'Mark', 0, name='mark')

    # ---- bolts and small fittings ----
    for s, z, d, lean in ((-9.6, 133.6, -.1, .2), (-14.0, 125.8, -1.65, .35), (-18.2, 118, -3.1, .45), (-16.0, 84, -2.6, .55), (-16.8, 96, -2.9, .5), (-10.6, 75.8, -.5, .35),
                          (-9.8, 62, -.6, .45), (-9.2, 40, -.5, .45), (-8.2, 25, -1.2, .45), (-7.0, 14, -2.2, .4), (-6.6, 7.4, -3.4, .45)):
        bolt(s, z, d, lean=-lean)
        bolt(-s, z, d, lean=lean)
    for s, z, d in ((-8.6, 124.6, .32), (-8.7, 96, .5), (-7.9, 90.2, 1.0), (-7.1, 83.2, .95), (-1.9, 77.0, 2.5), (-5.9, 55, 1.27), (-5.4, 33, .85), (-5.0, 136, .3)):
        bolt(s, z, d, .34, 'Black')
        bolt(-s, z, d, .34, 'Black')
    for z in (104, 98.5):
        box((-.9, -9.9, z), (.1, -8.8, z + 2.2), 'Black', .08, name='latch')


def back():
    # ---- ribs, and the plate that his grip and arm band are bolted to ----
    for s in (-7.0, 7.0):
        bar([(s - .9, 27), (s + .9, 27), (s + .9, 126), (s - .9, 126)], -4.6, -2.0, 'Slotted', .14, name='rib')
    box((-4.0, -8.4, 63.5), (-.7, 8.4, 77.5), 'Gun', .2, name='joint plate')      # (where the two parts of the body overlap)
    for s in (-4.2, 4.2):
        for z in (66, 75):
            screw((-3.98, s, z), (-1, 0, 0), .5, 'Steel')
    for z in (40, 118):
        box((-4.0, -8, z - 1.2), (-2.2, 8, z + 1.2), 'Gun', .14, name='cross rib')
    box((-5.4, -14.2, 87.5), (-3.8, 17.4, 106.5), 'Gun', .2, name='arm plate')
    box((-4.0, -13, 90), (-2.2, 16, 104), 'Dull', .1, name='arm plate back')
    for s in (-12.6, -4.2, 6.8, 15.8):
        for z in (89.4, 104.6):
            screw((-5.38, s, z), (-1, 0, 0), .5, 'Steel')

    def made(work, at):
        n = len(kit.PARTS)
        work()
        for o in kit.PARTS[n:]:
            o.data.transform(Matrix.Translation(at))

    def handle():
        ring([(5.2, 6.4), (.9, 6.4), (.2, 6.0), (0, 5.0), (0, -5.0), (.2, -6.0), (.9, -6.4), (5.2, -6.4)], 1.6, .9, 'Black', .1, name='bow')
        lathe([(0, 1.4), (.15, 1.7), (.6, 1.78), (2.6, 1.7), (4.8, 1.86), (7.0, 1.7), (9.0, 1.78), (9.45, 1.7), (9.6, 1.4)], (0, 0, -4.8), (0, 0, 1), 'Grip', 28, name='grip')
    made(handle, HOLD)

    def band():
        turn = [math.radians(a) for a in range(-90, 91, 15)]
        ring([(5.3, 7.0)] + [(-.6 - 6.2 * math.cos(a), 6.8 * math.sin(a)) for a in turn[::-1]] + [(5.3, -7.0)], 5.2, .5, 'Stock', .1, name='band')
        box((-7.6, -1.6, -1.7), (-6.7, 1.6, 1.7), 'Black', .12, name='buckle')
        box((3.6, -3.6, -5.4), (5.2, 3.6, 5.4), 'Grip', .4, name='pad')
    made(band, ARM)


def build():
    front()
    back()
    for o in kit.PARTS:
        o.data.transform(Matrix.Translation([-c for c in HOLD]))


BONES = {
    'Forearm': tuple(a - b for a, b in zip(ARM, HOLD)),
    'Front': (3.0 - HOLD[0], -HOLD[1], 81.5 - HOLD[2]),
}
