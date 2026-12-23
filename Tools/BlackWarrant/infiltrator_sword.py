# 05 INFILTRATOR: the short sword on her hip. The sheath is a model of its own (infiltrator_sheath.py), made round the same
# point, so that the two fit when they hang from the same place and she can draw the one out of the other. What shows on
# the owner's concept sheet is traced from it, as the knife was: 59 dots to a centimetre. The blade is hidden there, so it
# is made to fit its sheath.
import math

from kit import blade, curve, lathe, loft, rounded, slab

DOT = 59.0
HAND = (880, 1480)
SIZE = 1024
LIGHTER = (.60, .42, .30)


def X(px):
    return (px - HAND[0]) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def bend(px):       # it curves a little: how far its middle has dropped by here
    return 34 * max(0, (px - 1390) / 1490) ** 2


def build():
    c = Z(1480)
    # ---- the pale cap, the bound handle ----
    lathe([(0, .9), (.12, 1.22), (.3, 1.36), (1.35, 1.4), (1.45, 1.32), (1.6, 1.32), (1.68, 1.42), (1.85, 1.42), (1.92, 1.3)], (X(484), 0, c), (1, 0, 0), 'Plate', 32, name='cap')
    lathe([(0, .5), (.1, .5), (.1, 0)], (X(484) - .06, 0, c), (1, 0, 0), 'Black', 20, name='capeye')
    lathe([(0, 1.18), (11.9, 1.24), (11.9, 0)], (X(590), 0, c), (1, 0, 0), 'Cord', 32, name='handle')
    for k in range(9):      # black cord crossing over the pink
        for way in (1, -1):
            a = math.radians(21) * way
            x = X(672) + k * 1.2
            lathe([(-.19, 1.22), (-.13, 1.42), (.13, 1.42), (.19, 1.22)], (x, 0, c), (math.cos(a), 0, math.sin(a)), 'Black', 28, name='cord')
    lathe([(0, 1.24), (.05, 1.42), (.75, 1.42), (.8, 1.3)], (X(594), 0, c), (1, 0, 0), 'Black', 32, name='collar')
    lathe([(0, 1.3), (.06, 1.46), (1.0, 1.5), (1.1, 1.36)], (X(1252), 0, c), (1, 0, 0), 'Black', 32, name='collar')
    # ---- the round guard ----
    lathe([(0, 2.9), (.02, 3.15), (.14, 3.3), (.56, 3.3), (.68, 3.15), (.7, 2.9), (.56, 2.75), (.56, 0)], (X(1318), 0, c), (1, 0, 0), 'Plate', 48, name='guard')
    lathe([(0, 0), (0, 2.8), (.14, 2.78), (.14, 0)], (X(1318) - .02, 0, c), (1, 0, 0), 'Slotted', 48, name='guardface')
    for k in range(8):
        a = math.tau * (k + .5) / 8
        lathe([(-.05, .2), (.74, .2), (.74, 0)], (X(1318), math.cos(a) * 2.28, c + math.sin(a) * 2.28), (1, 0, 0), 'Black', 12, name='guardstud')
    # ---- the blade ----
    loft([[(X(x), y, z) for y, z in rounded(c + 1.38, c - 1.38, .42, .5, 20)] for x in (1352, 1424)], 'Slotted', name='bladecollar', bevel=.03)
    xs = [1404 + (2700 - 1404) * k / 24 for k in range(25)]
    top = [(X(x), Z(1480 + bend(x)) + 1.18) for x in xs]
    low = [(X(x), Z(1480 + bend(x)) - 1.28) for x in xs]
    # (the point: the lower edge sweeps up to meet the back)
    end = 2790
    for k in range(1, 9):
        t = k / 8
        x = 2700 + (end - 2700) * t
        top.append((X(x), Z(1480 + bend(x)) + 1.18 - .1 * t))
        low.append((X(x), Z(1480 + bend(x)) - 1.28 + 2.35 * t ** 1.7))
    blade(top, low, .5, 'Flat', 'Keen', .06, .58)


BONES = {
    'BladeStart': (X(1424), 0, Z(1480)),
    'BladeEnd': (X(2786), 0, Z(1480 + bend(2786)) + 1.0),
}
