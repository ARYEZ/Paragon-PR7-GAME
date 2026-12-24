# 15 PHANTOM BLADE: her sword, dark along its back and white hot at its edge. The numbers below are dots of the owner's
# concept sheet turned nearly level (14 to one of the sheet's own); 43.3 of them make a centimetre, taking her to stand
# 178 cm in her boots. Her hand hides the middle of the handle: that and the thickness of it all are our own. The sheet
# shows a curved blade; the owner asked for a straight one instead, as long as that and lit in the same way.
import math

import bmesh
import bpy

from kit import add, curve, lathe, loft

DOT = 43.3
HAND = (610, 447)
TILT = math.radians(26)         # (the handle lies along the hand, and the blade runs straight on from it)
LIGHTER = (.76, .69, .64)       # (all of it from the rest: the blade stays whole, or the light in it would ripple)
SPARE = ('Root',)
FROM = 1
FINE = 2


def at(px, py):
    """A dot of the picture as a place (x, z) in centimetres from the hand."""
    dx, dy = (px - HAND[0]) / DOT, (py - HAND[1]) / DOT
    return dx * math.cos(TILT) + dy * math.sin(TILT), dx * math.sin(TILT) - dy * math.cos(TILT)


MIDDLE = curve(((352, 290), (470, 362), (610, 447), (750, 531), (850, 594), (930, 643), (1010, 688), (1090, 728), (1180, 772)), 260)
LONG, POINT = 54.0, 7.5        # the blade in centimetres, and how much of that is its point


def on(line, px):
    for a, b in zip(line, line[1:]):
        if a[0] <= px <= b[0]:
            return a[1] + (b[1] - a[1]) * (px - a[0]) / max(b[0] - a[0], 1e-6)
    return line[0][1] if px < line[0][0] else line[-1][1]


def place(px, y, up):
    """A point beside the middle line where that passes px: y to the left, up across it, in centimetres."""
    x0, z0 = at(px - 4, on(MIDDLE, px - 4))
    x1, z1 = at(px + 4, on(MIDDLE, px + 4))
    long = math.hypot(x1 - x0, z1 - z0)
    c, s = (x1 - x0) / long, (z1 - z0) / long
    x, z = at(px, on(MIDDLE, px))
    return x - s * up, y, z + c * up


def oval(px, high, half, square=.86, n=28):
    f = lambda v: math.copysign(abs(v) ** square, v)
    return [place(px, f(math.cos(math.tau * k / n)) * half, f(math.sin(math.tau * k / n)) * high) for k in range(n)]


def block(px, top, low, half, cut=.35):
    return [place(px, y, u) for y, u in ((half - cut, top), (half, top - cut), (half, low + cut), (half - cut, low), (cut - half, low), (-half, low + cut), (-half, top - cut), (cut - half, top))]


def cord(px, lean, wide, out, paint, n=28):
    """One turn of the binding, leaning as it goes round."""
    rows = []
    for k in range(n):
        a = math.tau * k / n
        u, y = math.copysign(abs(math.sin(a)) ** .86, math.sin(a)), math.copysign(abs(math.cos(a)) ** .86, math.cos(a))
        row = []
        for d, r in ((-wide / 2, -.03), (-wide * .32, out), (wide * .32, out), (wide / 2, -.03)):
            row.append(place(px + (d + lean * u) * DOT * .86, y * (1.22 + r), u * (1.66 + r)))
        rows.append(row)
    bm = bmesh.new()
    vs = [[bm.verts.new(p) for p in row] for row in rows]
    for a, b in zip(vs, vs[1:] + vs[:1]):
        for j in range(3):
            bm.faces.new((a[j], a[j + 1], b[j + 1], b[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    add('cord', bm, paint, 'Root', 0)


def heat(u, px):
    """How hot the blade is, u of the way from its back to its edge."""
    h = 0
    for (a, p), (b, q) in zip(WARMTH, WARMTH[1:]):
        if a <= u <= b:
            h = p + (q - p) * (u - a) / (b - a)
    grown = min(1, max(0, (px - 1120) / 520))
    h = min(h, .62 + .38 * grown)
    young = min(1, max(0, (2050 - px) / 500))       # near the hilt a bright thread runs down it, with a shadow below
    if u > .5:
        h -= .34 * min(1, max(0, (1650 - px) / 350)) * max(0, 1 - abs(u - .57) / .09)
    h = max(h, .88 * young * max(0, 1 - (abs(u - .45) / .055) ** 2))
    return max(0, h)


WARMTH = ((0, .06), (.12, .15), (.27, .24), (.38, .36), (.50, .53), (.61, .67), (.72, .84), (.83, .98), (.93, 1), (1, .94))


def outline(t):
    """The back and the edge of the blade, t centimetres from its root: how far above and below the middle line."""
    top, low = 1.74 - .10 * t / LONG, 1.84 - .22 * t / LONG
    k = max(0, (t - LONG + POINT) / POINT)
    return top, -low + (top + low) * k ** 2.1


def blade():
    across = (0, .08, .16, .24, .32, .39, .42, .45, .48, .51, .57, .63, .69, .75, .81, .87, .94, 1)
    along = [(LONG - POINT) * k / 26 for k in range(26)] + [LONG - POINT + POINT * k / 14 for k in range(14)] + [LONG - .06]
    (x, _, z), (xn, _, zn) = place(1090, 0, 0), place(1130, 0, 0)
    long = math.hypot(xn - x, zn - z)
    c, s0 = (xn - x) / long, (zn - z) / long
    bm = bmesh.new()
    layer = bm.verts.layers.float.new('heat')

    def half(u):        # flat at the back, thickest a third of the way down, then ground to the edge
        return .21 + .09 * u / .33 if u < .33 else .30 - .288 * (u - .33) / .67
    sheets = []
    for s in (1, -1):
        rows = []
        for t in along:
            top, low = outline(t)
            thin = min(1, (LONG - t) / 7.5 + .06)
            row = []
            for u in across:
                up = top + (low - top) * u
                v = bm.verts.new((x + c * t - s0 * up, s * half(u) * thin, z + s0 * t + c * up))
                v[layer] = heat(u, 1085 + 2298 * t / LONG)
                row.append(v)
            rows.append(row)
        sheets.append(rows)
    left, right = sheets
    for rows, turn in ((left, 1), (right, -1)):
        for a, b in zip(rows, rows[1:]):
            for j in range(len(across) - 1):
                bm.faces.new((a[j], a[j + 1], b[j + 1], b[j])[::turn])
    for a, b, c, d in zip(left, left[1:], right, right[1:]):
        bm.faces.new((a[0], b[0], d[0], c[0]))
        bm.faces.new((a[-1], c[-1], d[-1], b[-1]))
    bm.faces.new(left[-1] + right[-1][::-1])
    bm.faces.new(left[0][::-1] + right[0])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    add('blade', bm, 'Kindled', 'Root', 0)


def build():
    blade()
    # ---- the handle: pink, bound in black ----
    loft([oval(x, 1.62, 1.18) for x in range(420, 801, 38)], 'Cord', name='handle')
    for k in range(9):
        for way in (1, -1):
            cord(478 + k * 36, .46 * way, .46, .15 + .03 * way, 'Black')
    for x, wide in ((446, .75), (800, .62)):
        cord(x, 0, wide, .20, 'Slotted')
    # ---- the cap at its end ----
    loft([oval(352, 1.18, .84), oval(355, 1.44, 1.08), oval(364, 1.66, 1.26), oval(376, 1.76, 1.34)], 'Pale', name='cap')
    loft([oval(376, 1.64, 1.22), oval(383, 1.64, 1.22)], 'Black', name='capgroove')
    loft([oval(383, 1.72, 1.30), oval(388, 1.80, 1.38), oval(424, 1.80, 1.38), oval(430, 1.70, 1.28)], 'Black', name='cap')
    for s in (1, -1):
        p, q = place(406, s * 1.34, 0), place(406, s * 1.35, 0)
        lathe([(0, .42), (.10, .38), (.10, .20), (.05, .16), (.05, 0)], p, (0, s, 0), 'Slotted', 20, name='capstud')
    # ---- the square guard: two pale plates and a brass inlay, then a lit ring ----
    loft([oval(806, 1.86, 1.40), oval(812, 1.98, 1.52), oval(840, 1.98, 1.52), oval(848, 1.90, 1.44)], 'Black', name='ferrule')
    loft([block(848, 2.38, -2.38, 1.78, .5), block(852, 2.50, -2.50, 1.90, .5), block(872, 2.50, -2.50, 1.90, .5), block(875, 2.40, -2.40, 1.80, .5)], 'Pale', name='guard')
    loft([block(874, 2.30, -2.30, 1.70, .5), block(884, 2.30, -2.30, 1.70, .5)], 'Black', name='guardgroove')
    loft([block(883, 2.40, -2.40, 1.80, .5), block(886, 2.50, -2.50, 1.90, .5), block(914, 2.50, -2.50, 1.90, .5), block(918, 2.38, -2.38, 1.78, .5)], 'Pale', name='guard')

    def panel(x0, x1, u0, u1, out, deep, paint, name):       # a plate let into both sides
        for s in (1, -1):
            rows = [[place(x, s * (out - deep), u) for x, u in ((x0, u0), (x1, u0), (x1, u1), (x0, u1))],
                    [place(x, s * out, u) for x, u in ((x0, u0), (x1, u0), (x1, u1), (x0, u1))]]
            loft(rows if s > 0 else [r[::-1] for r in rows], paint, name=name, bevel=.02)
    panel(889, 911, .10, 1.88, 1.96, .2, 'Brass', 'inlay')
    panel(889, 911, -1.88, -.10, 1.94, .2, 'Slotted', 'inlay')
    loft([[place(x, y, u) for y, u in ((1.2, 2.42), (1.2, 2.56), (-1.2, 2.56), (-1.2, 2.42))] for x in (890, 910)], 'Brass', name='inlay', bevel=.02)
    loft([block(916, 2.10, -2.10, 1.50, .5), block(968, 2.10, -2.10, 1.50, .5)], 'Black', name='neck')
    loft([block(927, 2.24, -2.24, 1.64, .5), block(929, 2.30, -2.30, 1.70, .5), block(948, 2.30, -2.30, 1.70, .5), block(950, 2.24, -2.24, 1.64, .5)], 'Arc', name='ring')
    loft([block(934, 2.33, -2.33, 1.73, .5), block(943, 2.33, -2.33, 1.73, .5)], 'Blaze', name='ring')
    # ---- the sleeve that holds the blade: black above, pale below ----
    loft([block(962, 2.22, -2.0, 1.30, .4), block(968, 2.32, -2.1, 1.40, .4), block(1022, 2.26, -2.1, 1.30, .4), block(1040, 1.96, -2.0, 1.0, .35), block(1106, 1.84, -1.9, .72, .3)], 'Black', name='sleeve')
    loft([block(966, -.50, -2.16, 1.46, .3), block(971, -.45, -2.24, 1.52, .3), block(1024, -.50, -2.22, 1.40, .3), block(1042, -.56, -2.12, 1.10, .3), block(1096, -.62, -2.02, .82, .25), block(1100, -.66, -1.96, .76, .25)], 'Pale', name='sleevelow')
    for s in (1, -1):       # (the light starts inside it, in a groove on either side)
        for u0, u1, out, paint in ((-.34, .16, .00, 'Bore'), (-.24, .06, .03, 'Arc'), (-.15, -.03, .05, 'Edge')):
            rows = [[place(x, s * (w + out + d), u) for d, u in ((-.2, u0), (0, u0), (0, u1), (-.2, u1))] for x, w in ((1030, 1.21), (1042, 1.01), (1099, .765))]
            loft(rows, paint, name='sleevelight')
    loft([block(1099, 1.86, -1.92, .66, .2), block(1108, 1.86, -1.92, .66, .2)], 'Bore', name='slit')
    loft([block(1107, 1.86, -1.94, .70, .2), block(1110, 1.94, -2.02, .76, .2), block(1122, 1.92, -2.00, .72, .2), block(1126, 1.80, -1.90, .58, .2)], 'Slotted', name='lip')
    for s in (1, -1):
        lathe([(0, .30), (.12, .26), (.12, .14), (.06, .11), (.06, 0)], place(998, s * 1.36, .85), (0, s, 0), 'Slotted', 18, name='pin')


def where(t, down):
    (x, _, z), (xn, _, zn) = place(1090, 0, 0), place(1130, 0, 0)
    long = math.hypot(xn - x, zn - z)
    c, s = (xn - x) / long, (zn - z) / long
    up = outline(t)[down]
    return x + c * t - s * up, 0, z + s * t + c * up


# Where things are, for the game: the two ends of the hot edge, for a trail when it swings.
BONES = {
    'BladeStart': where(2.2, 1),
    'BladeEnd': where(LONG, 1),
}


def coarser(p, level):
    return p


def whole(p):
    """The blade and the end of it inside the sleeve, the lit ring, the lit groove, and the small round studs."""
    if p.x > at(1129, on(MIDDLE, 1129))[0] + .6 or p.x > at(1060, on(MIDDLE, 1060))[0] and abs(p.y) < .31:
        return True
    for px, up, far in ((998, .85, .34), (406, 0, .46)):
        x, _, z = place(px, 0, up)
        if math.hypot(p.x - x, p.z - z) < far and abs(p.y) > 1.3:
            return True
    (x0, _, z0), (x1, _, z1) = place(938, 0, -1), place(938, 0, 1)
    if abs((p.x - x0) * (z1 - z0) - (p.z - z0) * (x1 - x0)) / 2 < .29:
        return True
    x, _, z = place(1064, 0, -.09)
    return abs(p.x - x) < .95 and abs(p.z - z) < .40
