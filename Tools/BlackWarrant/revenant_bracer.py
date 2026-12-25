# 22 REVENANT: the armoured rig on her forearm, which her claws (revenant_claws.py) run from. It is read off the owner's
# concept sheet, which shows the thumb side and some of the back; the far side is taken to be the same, so the one model
# serves for either arm. The black shell it all sits on is the sheet's dark sleeve; the straps underneath are our own.
# x runs down the arm to the hand, z is up off the back of the arm; 0,0,0 is the middle of the wrist.
import math

import bmesh

import kit
from kit import add, box, lathe, loft, screw, slab

LIGHTER = (.62, .48, .38)
kit.WEAR = .16


def between(table, x):
    for (a, p), (b, q) in zip(table, table[1:]):
        if x <= b:
            return p + (q - p) * max(0, (x - a) / (b - a))
    return table[-1][1]


def R(x):       # how thick her sleeved forearm is
    return between(((-23, 4.75), (-17, 4.7), (-9, 4.15), (-1, 3.55), (4, 3.55)), x)


def on(x, turn, high=0):
    """A point on the arm: turn 0 is the thumb side, 90 the back of the arm."""
    a = math.radians(turn)
    return (x, (R(x) + high) * math.cos(a), (R(x) + high) * math.sin(a))


def wrap(rows, low, high, paint, bevel=.1, name='wrap', steps=1, n=5, twin=True):
    """A plate lying on the arm: rows of (x, from this turn, to that one)."""
    for flip in ((0, 1) if twin else (0,)):
        bm = bmesh.new()
        grid = [[[bm.verts.new(on(x, (lambda t: 180 - t if flip else t)(a + (b - a) * j / n), h)) for j in range(n + 1)] for x, a, b in rows] for h in (high, low)]
        for g in grid:
            for r, s in zip(g, g[1:]):
                for j in range(n):
                    bm.faces.new((r[j], r[j + 1], s[j + 1], s[j]))
        up, dn = grid
        for i in range(len(rows) - 1):
            for j in (0, n):
                bm.faces.new((up[i][j], up[i + 1][j], dn[i + 1][j], dn[i][j]))
        for i in (0, len(rows) - 1):
            for j in range(n):
                bm.faces.new((up[i][j], up[i][j + 1], dn[i][j + 1], dn[i][j]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        add(name, bm, paint, 'Root', bevel, steps)


def strap(x0, x1, low, high, paint, name='strap', bevel=.08):
    bm = bmesh.new()
    n = 28
    rows = [[bm.verts.new(on(x, 360 * k / n, h)) for k in range(n)] for x, h in ((x0, high), (x1, high), (x1, low), (x0, low))]
    for a, b in zip(rows, rows[1:] + rows[:1]):
        for k in range(n):
            bm.faces.new((a[k], b[k], b[(k + 1) % n], a[(k + 1) % n]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    add(name, bm, paint, 'Root', bevel)


class Hump:
    """One length of the spine down the back of the arm: stations of (x, half width below, height, half width on top)."""
    def __init__(self, stations, paint, base=3.2):
        self.s, self.base = stations, base
        loft([[(x, w, base), (x, w, (base + z) / 2 + .2), (x, t, z), (x, -t, z), (x, -w, (base + z) / 2 + .2), (x, -w, base)] for x, w, z, t in stations], paint, name='hump', bevel=.16)

    def at(self, x, v, out):
        """On its slope, v 0 at the foot and 1 at the top."""
        w, z, t = (between([(q[0], q[k]) for q in self.s], x) for k in (1, 2, 3))
        foot = (self.base + z) / 2 + .2
        dy, dz = t - w, z - foot
        n = math.hypot(dy, dz)
        return (x, w + dy * v + dz / n * out, foot + dz * v - dy / n * out)

    def inset(self, corners, out, paint, deep=.5, bevel=.05, name='inset'):
        for s in (1, -1):
            bm = bmesh.new()
            a, b = ([bm.verts.new((p[0], s * p[1], p[2])) for p in (self.at(x, v, o) for x, v in corners)] for o in (out, out - deep))
            bm.faces.new(a)
            bm.faces.new(b[::-1])
            m = len(a)
            for i in range(m):
                bm.faces.new((a[i], b[i], b[(i + 1) % m], a[(i + 1) % m]))
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            add(name, bm, paint, 'Root', bevel)

    def light(self, x0, x1, v0, v1, paint='Core', lean=.5):
        e, g = .28, .09
        self.inset([(x0 - e, v0 - g), (x1 + lean - e * .4, v0 - g), (x1 + lean + e, v1 + g), (x0 + lean * .4, v1 + g)], .10, 'Slotted', name='light frame')
        lit = [(x0, v0), (x1 + lean * .6, v0), (x1 + lean, v1), (x0 + lean * .5, v1)]
        if paint != 'Core':
            return self.inset(lit, .16, paint, .4, .04, name='light')
        # (hotter in the middle: its points carry how hot, as a blade's do)
        n, m = 6, 4
        for s in (1, -1):
            bm = bmesh.new()
            layer = bm.verts.layers.float.new('heat')
            grid = []
            for i in range(n + 1):
                row = []
                for j in range(m + 1):
                    p, q = i / n, j / m
                    x = (lit[0][0] * (1 - p) + lit[1][0] * p) * (1 - q) + (lit[3][0] * (1 - p) + lit[2][0] * p) * q
                    at = self.at(x, v0 + (v1 - v0) * q, .16)
                    v = bm.verts.new((at[0], s * at[1], at[2]))
                    v[layer] = .36 + .64 * (math.sin(math.pi * p) * math.sin(math.pi * q)) ** .9
                    row.append(v)
                grid.append(row)
            for a, b in zip(grid, grid[1:]):
                for j in range(m):
                    bm.faces.new((a[j], a[j + 1], b[j + 1], b[j])[::-s])
            add('light', bm, 'Kindled', 'Root', 0)


def build():
    # ---- the black shell on her sleeve, and the straps right round ----
    wrap([(-21.8, -8, 90), (-18, -22, 90), (-13.5, -22, 90), (-11.5, -4, 90), (-5, 4, 90), (-2.2, 4, 90)], .02, .42, 'Matte', .1, 'shell', 1, 9)
    strap(-20.6, -11.8, .02, .52, 'Matte', 'elbow sleeve')
    strap(-17.6, -14.2, .05, .62, 'Grip')
    strap(-1.9, 1.5, .02, .66, 'Black')
    for x, a in ((-17.0, -40), (-14.8, -40), (-17.0, -150), (-14.8, -150)):
        p = on(x, a, .60)
        screw(p, (0, math.cos(math.radians(a)), math.sin(math.radians(a))), .32, 'Steel')
    # (the dark guard under her elbow)
    wrap([(-20.4, -66, -24), (-19.0, -78, -20), (-14.0, -78, -20), (-12.0, -60, -28)], .3, 1.15, 'Dull', .14, 'guard', 2)

    # ---- the pale forked plate on the side, and the long rail it runs down into ----
    wrap([(-21.0, 34, 52), (-20.2, 17, 60), (-16.6, 13, 50), (-15.6, 24, 58), (-13.0, 52, 72)], .35, 1.05, 'Pale', .14, 'fork', 2)
    wrap([(-19.6, 22, 34), (-17.0, 19, 32)], .9, 1.2, 'Plate', .08, 'fork face')
    wrap([(-12.8, 54, 72), (-4.8, 50, 68), (-4.2, 54, 66)], .35, 1.0, 'Pale', .12, 'rail', 2)
    wrap([(-11.8, 40, 50), (-5.4, 36, 46)], .35, .72, 'Slotted', .08, 'under rail')
    for x, a in ((-19.9, 42), (-17.2, 40), (-15.2, 44), (-12.0, 63), (-9.0, 61), (-5.6, 59)):
        t = math.radians(a)
        screw(on(x, a, 1.02), (0, math.cos(t), math.sin(t)), .24, 'Black')
        screw(on(x, 180 - a, 1.02), (0, -math.cos(t), math.sin(t)), .24, 'Black')
    # (dark works showing in the gap between plate and spine)
    for s in (1, -1):
        for x in (-18.6, -17.2, -15.8):
            lathe([(-.1, .55), (.5, .55), (.62, .42), (.62, .22), (.4, .2), (.4, 0)], (x, s * 2.75, 4.1), (0, s * .55, .83), 'Slotted', 18, .04, name='works')

    # ---- the spine: three lengths, stepped one over the next, pale along its outer edges ----
    a = Hump([(-23.2, 1.7, 5.7, .9), (-22.0, 2.5, 6.5, 1.3), (-18.6, 2.7, 7.3, 1.35), (-16.2, 2.5, 7.1, 1.25)], 'Veteran')
    b = Hump([(-15.6, 2.4, 6.9, 1.2), (-13.6, 2.7, 7.5, 1.4), (-10.4, 2.6, 7.4, 1.35), (-9.0, 2.2, 6.9, 1.1)], 'Plate')
    c = Hump([(-8.5, 2.1, 6.8, 1.05), (-7.0, 2.3, 7.0, 1.2), (-4.4, 2.0, 6.3, 1.0)], 'Plate')
    for x0, x1, w, z in ((-16.5, -15.2, 2.2, 6.5), (-9.4, -8.1, 2.0, 6.3), (-4.8, -2.0, 1.8, 5.8)):
        slab([(x0, 3.4), (x1, 3.4), (x1, z), (x0, z)], w * 2, 'Black', .1, 0, name='joint')
    a.light(-20.9, -18.0, .28, .72)
    b.light(-14.4, -13.2, .22, .72)
    b.light(-12.1, -10.9, .22, .72, 'Core', .3)
    c.light(-7.4, -5.6, .30, .66, 'Ember', .3)
    # a pale rail along each upper edge, a dark channel with a thin line of light between them
    for h, ends in ((a, (-21.8, -16.4)), (b, (-15.2, -9.3)), (c, (-8.2, -4.6))):
        z = lambda x: between([(q[0], q[2]) for q in h.s], x)
        n = 4
        xs = [ends[0] + (ends[1] - ends[0]) * k / n for k in range(n + 1)]
        slab([(x, z(x) + .12) for x in xs] + [(x, z(x) - .5) for x in xs[::-1]], 1.5, 'Slotted', .05, 0, name='spine channel')
        slab([(x, z(x) + .20) for x in xs[1:-1]] + [(x, z(x) - .3) for x in xs[1:-1][::-1]], .34, 'Core', .03, 0, name='spine light')
        for s in (1, -1):
            slab([(x, z(x) + .42) for x in xs] + [(x, z(x) - .4) for x in xs[::-1]], .42, 'Veteran', .08, s * .98, name='edge rail')
    slab([(-23.0, 5.2), (-22.0, 6.2), (-21.5, 6.95), (-22.3, 6.85), (-23.5, 5.7)], 2.2, 'Brass', .1, 0, name='cap')

    # ---- the wrist: a block with two lamps a side, held by a pale bracket ----
    w = Hump([(-2.4, 2.5, 6.3, 1.3), (-1.2, 3.0, 7.1, 1.7), (1.2, 2.9, 7.0, 1.6), (2.3, 2.3, 6.2, 1.2)], 'Frame')
    w.light(-.1, .9, .22, .76, 'Core', .2)
    w.light(-1.7, -1.0, .2, .62, 'Core', .1)
    slab([(-1.9, 6.7), (-1.0, 7.35), (1.0, 7.25), (1.9, 6.6), (1.9, 6.0), (-1.9, 6.0)], 1.7, 'Slotted', .1, 0, name='wrist ridge')
    slab([(-1.1, 7.2), (.9, 7.2), (.9, 7.5), (-1.0, 7.55)], .4, 'Core', .03, 0, name='wrist light')
    wrap([(-3.9, 36, 62), (-3.0, 32, 64), (-2.3, 32, 46), (.6, 28, 42), (1.5, 30, 66), (2.2, 40, 66)], .5, 1.2, 'Pale', .12, 'bracket', 2)
    wrap([(-1.9, 2, 18), (1.2, -4, 12)], .5, 1.15, 'Pale', .12, 'buckle', 2)
    wrap([(-1.6, -62, -10), (1.3, -62, -14)], .5, 1.0, 'Dull', .12, 'cuff', 1)
    for x in (-2.7, 1.8):
        t = math.radians(48)
        for s in (1, -1):
            p = on(x, 48, 1.16)
            screw((p[0], s * p[1], p[2]), (0, s * math.cos(t), math.sin(t)), .26, 'Black')


# Where things are, for the game: the end nearest her elbow, and where the claws' links come away.
BONES = {
    'Elbow': (-23.0, 0, 0),
    'Hand': (2.3, 0, 5.2),
}
