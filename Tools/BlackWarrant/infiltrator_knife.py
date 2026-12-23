# 05 INFILTRATOR: the curved knife with the lit blade. What shows on the owner's concept sheet is traced from it: the
# numbers below are dots of that picture turned level and enlarged (20 to one of the sheet's own), and DOT of them make a
# centimetre, which comes from her height. Her fingers hide the middle of the handle, which is made to fit them.
import math

from kit import blade, curve, lathe, loft, rounded, screw, slab

DOT = 59.0
HAND = (1030, 1665)
SIZE = 1024
LIGHTER = (.60, .42, .30)


def X(px):
    return (px - HAND[0]) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def P(*points):
    return [(X(a), Z(b)) for a, b in points]


def sides(make):
    for s in (1, -1):
        make(s)


def build():
    # ---- the blade: pale along both edges, deeper pink between ----
    blade(curve(P((1476, 1530), (1640, 1530), (1800, 1514), (1950, 1482), (2100, 1436), (2250, 1370), (2385, 1284), (2502, 1172)), 30),
          curve(P((1580, 1748), (1700, 1722), (1830, 1688), (1960, 1642), (2100, 1578), (2235, 1492), (2368, 1372), (2506, 1168)), 30), .52, 'Core', 'Edge', .13, .74)
    # ---- the hilt, with its two horns and the tongue that runs out along the blade ----
    slab(P((1284, 1602), (1340, 1606), (1392, 1582), (1412, 1532), (1412, 1486), (1438, 1476), (1472, 1522), (1510, 1562), (1600, 1572), (1750, 1594), (1884, 1610), (1898, 1626), (1830, 1676), (1700, 1712), (1622, 1738), (1592, 1768), (1582, 1800), (1542, 1808), (1510, 1782), (1478, 1754), (1420, 1744), (1284, 1744)),
         1.25, 'Gun', .12, name='hilt', steps=2)
    sides(lambda s: slab(P((1330, 1630), (1400, 1618), (1470, 1600), (1590, 1600), (1740, 1622), (1800, 1636), (1690, 1684), (1600, 1706), (1500, 1722), (1330, 1720)), .16, 'Black', .05, s * .66, name='hiltpanel'))
    for k in range(5):      # the cut pattern on it
        sides(lambda s: slab(P((1344 + k * 26, 1708), (1354 + k * 26, 1708), (1376 + k * 26, 1640), (1366 + k * 26, 1640)), .08, 'Gun', .02, s * .76, name='cutmark'))
    sides(lambda s: lathe([(0, .42), (.1, .42), (.14, .34), (.14, 0)], (X(1556), s * .72, Z(1666)), (0, s, 0), 'Slotted', 20, name='studring'))
    sides(lambda s: lathe([(0, .27), (.05, .25), (.1, .12), (.11, 0)], (X(1556), s * .85, Z(1666)), (0, s, 0), 'Pink', 16, name='stud'))
    sides(lambda s: slab(P((1604, 1668), (1632, 1652), (1690, 1650), (1666, 1668), (1628, 1680)), .1, 'Pink', .02, s * .76, name='inlay'))
    # ---- the handle: a soft grip between two metal bands ----
    rings = []
    for k in range(29):
        t = k / 28
        x = 742 + 548 * t
        swell = .09 * math.cos(math.tau * (t * 4 - .5)) * (1 if .06 < t < .94 else .3)
        rings.append([(X(x), y, z) for y, z in rounded(Z(1594 + 6 * t) + .05, Z(1742) - .08 + swell, 1.02 + .05 * math.sin(math.pi * t), .75, 24)])
    loft(rings, 'Grip', name='grip')
    for a, b in ((736, 770), (1266, 1300)):
        loft([[(X(x), y, z) for y, z in rounded(Z(1590) + g, Z(1748) - g, 1.1 + g, .75, 24)] for x, g in ((a, 0), (a + 4, .07), (b - 4, .07), (b, 0))], 'Slotted', name='band', bevel=.02)
    # ---- the flared end ----
    slab(P((716, 1488), (640, 1508), (585, 1560), (556, 1640), (580, 1712), (634, 1786), (664, 1778), (700, 1744), (752, 1738), (752, 1594), (704, 1586), (676, 1554), (726, 1512)), 1.9, 'Gun', .16, name='pommel', steps=2)
    sides(lambda s: slab(P((650, 1540), (610, 1580), (590, 1640), (606, 1694), (640, 1736), (664, 1712), (712, 1706), (712, 1626), (672, 1608), (648, 1574)), .14, 'Black', .05, s * .97, name='pommelpanel'))
    sides(lambda s: screw((X(668), s * 1.04, Z(1662)), (0, s, 0), .28, 'Slotted'))


# Where things are, for the game: the two ends of the blade, for a trail when it swings.
BONES = {
    'BladeStart': (X(1600), 0, Z(1640)),
    'BladeEnd': (X(2500), 0, Z(1176)),
}
