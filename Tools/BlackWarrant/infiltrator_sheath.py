# 05 INFILTRATOR: the sheath of the short sword, made round the same point as the sword (see infiltrator_sword.py).
import math

from infiltrator_sword import DOT, SIZE, X, Z, bend
from kit import loft, rounded, screw, slab
LIGHTER = (.60, .35, .22)


def ring(px, grow=0.0):
    t = max(0, (px - 1392) / 1488)
    m = Z(1480 + bend(px))
    return [(X(px), y, z) for y, z in rounded(m + 2.14 - .72 * t ** 1.5 + grow, m - 2.14 + .72 * t ** 1.5 - grow, 1.12 - .16 * t + grow, .62, 32)]


def build():
    # ---- the body, hollow at its mouth ----
    outer = [ring(1396 + (2712 - 1396) * k / 20) for k in range(21)]
    loft(outer, 'Lacquer', name='body')
    # ---- the mouth, with a dark slot for the blade ----
    loft([ring(x, g) for x, g in ((1382, .02), (1387, .1), (1462, .1), (1468, .02))], 'Black', name='mouth', bevel=.02)
    c = Z(1480)
    loft([[(X(x), y, z) for y, z in rounded(c + 1.5, c - 1.5, .5, .5, 20)] for x in (1379, 1384)], 'Bore', name='slot')
    # ---- the metal end, cut on a slant, with a pink rim ----
    tip = []
    for x, g in ((2690, .02), (2696, .1), (2800, .1)):
        tip.append(ring(x, g))
    for x, g, back in ((2862, .02, 60), (2880, -.3, 70)):
        r = ring(x, g)
        zs = [p[2] for p in r]
        hi, lo = max(zs), min(zs)
        tip.append([(p[0] - back / DOT * ((hi - p[2]) / (hi - lo)) ** 1.5, p[1], p[2]) for p in r])
    loft(tip, 'Black', name='end', bevel=.03)
    loft([ring(x, g) for x, g in ((2664, .02), (2668, .09), (2686, .09), (2690, .02))], 'Cord', name='endband')
    loft([ring(x, g) for x, g in ((1474, .02), (1478, .09), (1496, .09), (1500, .02))], 'Cord', name='mouthband')
    # ---- a thin pink line down each side ----
    for s in (1, -1):
        for a, b in ((1540, 1960), (2000, 2420), (2460, 2640)):
            n = 8
            for k in range(n):
                p, q = a + (b - a) * k / n, a + (b - a) * (k + 1) / n
                h = lambda x: Z(1480 + bend(x)) + .72
                w = lambda x: 1.12 - .16 * (x - 1392) / 1488
                slab([(X(p), h(p) - .07), (X(q) + .01, h(q) - .07), (X(q) + .01, h(q) + .07), (X(p), h(p) + .07)], .12, 'Cord', 0, s * ((w(p) + w(q)) / 2 - .015), name='line')
    # ---- a band with the loop it hangs by ----
    for x in (1580,):
        loft([ring(v, g) for v, g in ((x, .02), (x + 4, .11), (x + 44, .11), (x + 48, .02))], 'Gun', name='band', bevel=.02)
        z = Z(1480 + bend(x)) + 2.1
        slab([(X(x + 4), z - .2), (X(x + 44), z - .2), (X(x + 44), z + .42), (X(x + 36), z + .56), (X(x + 12), z + .56), (X(x + 4), z + .42)], .7, 'Gun', .06, name='loop')
        for s in (1, -1):
            screw((X(x + 24), s * (1.17), Z(1480 + bend(x)) - .3), (0, s, 0), .24, 'Slotted')


BONES = {'Mouth': (X(1384), 0, Z(1480))}
