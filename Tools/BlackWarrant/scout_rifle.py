# 04 SCOUT: the slim suppressed rifle with the scope. Everything that shows on the owner's concept sheet is traced from it:
# the numbers below are dots of that picture turned level and enlarged (12 to one of the sheet's own), and DOT of them
# make a centimetre, which comes from her height. The painting bends the gun a little (its stock leans one way and its
# front the other), so each part was straightened before it was measured. What her hands hide (the grip, the trigger and
# its guard) is made to fit them, and so is the left side, which the sheet does not show.
import math

import kit
from kit import bar, box, cut, eight, lathe, loft, rail, ring, screw, slab

DOT = 36.9
HAND, BORE = (1505, 1925), 1697      # where the palm is, and the height of the barrel's middle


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
    # ---- the stock: a rounded comb over a ribbed flank, a strut, an open corner and a rubber butt ----
    comb = [(math.copysign(abs(math.cos(a)) ** .8, math.cos(a)) * 1.4, Z(1695) + math.sin(a) * 1.25) for a in [math.tau * k / 20 for k in range(20)]]
    bar(comb, X(655), X(1090), 'Matte', .1, name='comb', steps=2)
    flank = slab(P((655, 1712), (1092, 1712), (1092, 1786), (1056, 1816), (655, 1816)), 2.4, 'Matte', .1, name='flank', steps=2)
    cut(flank, *[box((X(690), s * 1.2 - .14, Z(y + 5)), (X(1050 - k * 12), s * 1.2 + .14, Z(y - 5)), 'Matte', 0) for k, y in enumerate((1746, 1770, 1794)) for s in (1, -1)])
    slab(P((840, 1806), (1010, 1806), (930, 1862), (830, 1926), (752, 1990), (706, 1996), (700, 1962), (770, 1900)), 1.6, 'Matte', .14, name='strut', steps=2)
    slab(P((650, 1806), (716, 1806), (724, 1900), (736, 1996), (680, 2002)), 2.0, 'Matte', .12, name='heel', steps=2)
    slab(P((612, 1668), (624, 1652), (668, 1652), (668, 1780), (684, 1900), (704, 2004), (674, 2010), (652, 1996), (630, 1850), (616, 1760)), 3.0, 'Black', .15, name='butt', steps=2)
    for k in range(8):
        t = k / 7
        box((X(611 + 44 * t ** 1.6) - .06, -1.15, Z(1696 + 276 * t)), (X(611 + 44 * t ** 1.6) + .2, 1.15, Z(1687 + 276 * t)), 'Black', .03, name='rib')
    slab(P((890, 1814), (990, 1814), (968, 1832), (902, 1832)), .9, 'Black', .05, name='catch')
    sides(lambda s: screw((X(688), s * 1.0, Z(1850)), (0, s, 0), .3))
    # ---- the tube it slides on, with the wide ring it stops against ----
    lathe([(0, 1.42), (.1, 1.54), (2.3, 1.54), (2.4, 1.42)], (X(1092), 0, Z(1706)), (1, 0, 0), 'Matte', 32, name='collar')
    lathe([(0, 1.56), (.06, 1.62), (.44, 1.62), (.5, 1.56)], (X(1102), 0, Z(1706)), (1, 0, 0), 'Black', 32, name='collarband')
    lathe([(0, 1.3), (6.2, 1.3), (6.2, 0)], (X(1170), 0, Z(1706)), (1, 0, 0), 'Black', 32, name='tube')
    lathe([(0, 1.36), (.08, 1.5), (.7, 1.5), (.78, 1.36)], (X(1356), 0, Z(1706)), (1, 0, 0), 'Black', 32, name='nut')
    # ---- the upper body: long, plain and pale-edged ----
    upper = bar(eight(2.7, Z(1770), Z(1638), .5), X(1384), X(2092), 'Gun', .09, name='upper', steps=2)
    cut(upper, box((X(1742), -1.8, Z(1746)), (X(1862), -.85, Z(1690)), 'Gun', 0))
    box((X(1748), -1.0, Z(1744)), (X(1862), -.72, Z(1692)), 'Bore', 0, name='port')
    slab(P((1756, 1740), (1852, 1740), (1852, 1698), (1756, 1698)), .3, 'Matte', .05, -.96, name='bolt')
    slab(P((1700, 1750), (1738, 1750), (1738, 1688), (1718, 1688), (1688, 1716)), .5, 'Gun', .07, -1.3, name='deflector')
    lathe([(0, .46), (.32, .46), (.42, .36), (.42, 0)], (X(1560), -1.35, Z(1690)), (-.3, -1, 0), 'Black', 20, name='assist')
    sides(lambda s: slab(P((1884, 1754), (2076, 1754), (2076, 1694), (1884, 1694)), .24, 'Gun', .06, s * 1.36, name='cover'))
    sides(lambda s: screw((X(1908), s * 1.48, Z(1724)), (0, s, 0), .2))
    sides(lambda s: screw((X(2050), s * 1.48, Z(1724)), (0, s, 0), .2))
    sides(lambda s: slab(P((1420, 1758), (1670, 1758), (1670, 1750), (1420, 1750)), .16, 'Black', .03, s * 1.36, name='line'))
    # the cocking handle at its back
    slab(P((1318, 1660), (1400, 1660), (1470, 1652), (1470, 1634), (1410, 1624), (1330, 1630)), 1.2, 'Black', .07, name='cocking')
    slab(P((1320, 1658), (1368, 1658), (1376, 1626), (1334, 1626)), 3.3, 'Black', .1, name='cockingwings', steps=2)
    # ---- the lower body, and the short magazine almost flush with it ----
    slab(P((1384, 1764), (2092, 1764), (2092, 1822), (1640, 1822), (1500, 1826), (1440, 1822), (1384, 1796)), 2.5, 'Gun', .1, name='lower', steps=2)
    slab(P((1878, 1790), (2070, 1790), (2070, 1836), (1878, 1836)), 2.9, 'Gun', .1, name='well', steps=2)
    slab(P((1900, 1826), (2050, 1826), (2050, 1900), (1900, 1900)), 2.1, 'Slotted', .1, bone='Magazine', name='mag', steps=2)
    slab(P((1892, 1892), (2058, 1892), (2060, 1908), (2052, 1916), (1898, 1916), (1890, 1908)), 2.45, 'Slotted', .08, bone='Magazine', name='magfoot', steps=2)
    sides(lambda s: slab(P((1918, 1884), (2032, 1884), (2032, 1846), (1918, 1846)), .1, 'Slotted', .04, s * 1.06, bone='Magazine', name='magpanel'))
    for px, py, r_ in ((1420, 1790, .2), (1610, 1800, .14), (1700, 1800, .14), (1850, 1800, .14), (2076, 1796, .18)):
        sides(lambda s: screw((X(px), s * 1.25, Z(py)), (0, s, 0), r_))
    sides(lambda s: lathe([(0, .29), (.13, .29), (.17, .24), (.17, 0)], (X(1560), s * 1.25, Z(1788)), (0, s, 0), 'Black', 20, name='switch'))
    sides(lambda s: slab(P((1550, 1780), (1570, 1796), (1514, 1808), (1508, 1794)), .18, 'Black', .05, s * 1.4, name='lever'))
    slab(P((1796, 1784), (1840, 1784), (1840, 1812), (1796, 1812)), .26, 'Black', .06, -1.3, name='magbutton')
    slab(P((1790, 1774), (1842, 1774), (1842, 1812), (1828, 1820), (1802, 1820), (1790, 1804)), .26, 'Black', .06, 1.3, name='boltcatch')
    # ---- the front: slim and eight-sided, with three rows of slots each side ----
    front = bar(eight(4.0, Z(1812), Z(1640), 1.35), X(2084), X(2876), 'Gun', .09, name='front', steps=2)
    tools = []
    for s in (1, -1):
        for k in range(8):
            x = 2218 + k * 82
            tools.append(slab(P((x, 1677), (x + 50, 1677), (x + 58, 1666), (x + 50, 1655), (x, 1655), (x - 8, 1666)), 1.1, 'Gun', 0, s * 1.65))
            box((X(x - 10), s * 1.05 - .05, Z(1681)), (X(x + 60), s * 1.05 + .05, Z(1651)), 'Bore', 0, name='dark')
            tools.append(slab(P((x, 1737), (x + 50, 1737), (x + 58, 1725), (x + 50, 1713), (x, 1713), (x - 8, 1725)), .8, 'Gun', 0, s * 2.0))
            box((X(x - 10), s * 1.62 - .05, Z(1741)), (X(x + 60), s * 1.62 + .05, Z(1709)), 'Bore', 0, name='dark')
            if k > 2:
                tools.append(slab(P((x, 1796), (x + 50, 1796), (x + 58, 1786), (x + 50, 1776), (x, 1776), (x - 8, 1786)), 1.1, 'Gun', 0, s * 1.65))
                box((X(x - 10), s * 1.05 - .05, Z(1800)), (X(x + 60), s * 1.05 + .05, Z(1772)), 'Bore', 0, name='dark')
        tools.append(slab(P((2170, 1699), (2866, 1699), (2866, 1692), (2170, 1692)), .2, 'Gun', 0, s * 2.0))
        tools.append(slab(P((2170, 1760), (2866, 1760), (2866, 1753), (2170, 1753)), .2, 'Gun', 0, s * 2.0))
    cut(front, *tools)
    sides(lambda s: slab(P((2088, 1758), (2150, 1758), (2150, 1694), (2088, 1694)), .24, 'Black', .06, s * 2.0, name='clamp'))
    sides(lambda s: screw((X(2119), s * 2.12, Z(1726)), (0, s, 0), .22))
    cap = bar(eight(3.8, Z(1816), Z(1634), 1.25), X(2870), X(2946), 'Black', .1, name='cap', steps=2)
    cut(cap, lathe([(0, 1.1), (3, 1.1)], (X(2866), 0, Z(BORE)), (1, 0, 0), 'Black', 28))
    lathe([(0, 1.09), (.05, 1.09), (.05, 0)], (X(2880), 0, Z(BORE)), (1, 0, 0), 'Bore', 28, name='inside')
    slab(P((2862, 1806), (2944, 1806), (2950, 1826), (2930, 1846), (2880, 1846), (2858, 1826)), 1.1, 'Black', .08, name='stud')
    # ---- the barrel, the ribbed joint, and the long suppressor ----
    lathe([(0, .74), (8.8, .74), (8.8, 0)], (X(2870), 0, Z(BORE)), (1, 0, 0), 'Black', 28, name='barrel')
    ribs = [(0, .8), (.1, 1.2)]
    for k in range(4):
        ribs += [(.15 + k * .8, 1.42), (.62 + k * .8, 1.42), (.68 + k * .8, 1.18), (.9 + k * .8, 1.18)]
    lathe(ribs + [(3.32, 1.0), (3.32, 0)], (X(2990), 0, Z(BORE)), (1, 0, 0), 'Black', 32, name='joint')
    lathe([(0, .95), (2.1, .95), (2.1, 0)], (X(3108), 0, Z(BORE)), (1, 0, 0), 'Black', 28, name='neck')
    lathe([(0, 1.0), (0, 1.62), (.35, 1.93), (.95, 1.93), (1.0, 1.86), (1.12, 1.86), (1.17, 1.95), (21.0, 1.95), (21.05, 1.86), (21.17, 1.86), (21.22, 1.95), (21.95, 1.95), (22.1, 1.8), (22.1, 1.2), (21.85, 1.05), (21.85, .42), (17.5, .42), (17.5, 0)],
          (X(3174), 0, Z(BORE)), (1, 0, 0), 'Matte', 44, name='can')
    lathe([(0, .415), (.02, .415), (.02, 0)], (X(3174) + 17.52, 0, Z(BORE)), (1, 0, 0), 'Bore', 20, name='bore')
    for k in range(6):
        a = math.tau * (k + .5) / 6
        lathe([(-.1, .17), (.03, .17), (.03, 0)], (X(3174) + 21.85, math.cos(a) * .78, Z(BORE) + math.sin(a) * .78), (1, 0, 0), 'Bore', 10, name='canhole')
    # ---- the rail along all of it, with a low folded sight at each end ----
    slab(P((1470, 1644), (2876, 1644), (2876, 1622), (1470, 1622)), 1.9, 'Gun', .05, name='railbed')
    rail(X(1474), X(2850), Z(1602), 'Black')
    slab(P((1478, 1614), (1560, 1614), (1556, 1580), (1530, 1564), (1490, 1566), (1476, 1586)), 1.8, 'Black', .09, name='backsight', steps=2)
    slab(P((2806, 1614), (2880, 1614), (2878, 1590), (2850, 1578), (2818, 1584)), 1.8, 'Black', .09, name='foresight', steps=2)
    sides(lambda s: screw((X(1504), s * .9, Z(1592)), (0, s, 0), .2))
    sides(lambda s: screw((X(2858), s * .9, Z(1598)), (0, s, 0), .2))
    # ---- the scope, its front glass lit pink ----
    c, x0 = Z(1465), X(1482)
    lathe([(0, 1.35), (.1, 1.6), (.5, 1.74), (1.5, 1.74), (1.6, 1.64), (1.75, 1.64), (1.85, 1.74), (3.0, 1.74), (4.1, 1.2), (7.2, 1.2), (8.3, 1.72), (11.4, 1.78), (11.6, 1.7), (11.75, 1.7), (11.85, 1.84), (12.55, 1.84), (12.65, 1.72), (12.65, 1.52), (12.15, 1.46), (12.15, 0)],
          (x0, 0, c), (1, 0, 0), 'Slotted', 40, name='scope')
    lathe([(0, 1.47), (.05, 1.47), (.24, .85), (.28, 0)], (x0 + 12.16, 0, c), (1, 0, 0), 'Pink', 32, name='lens')
    lathe([(0, 1.33), (.03, 1.33), (.03, 0)], (x0 - .02, 0, c), (-1, 0, 0), 'Glass', 32, name='eyeglass')
    bar(eight(2.9, c - 1.4, c + 1.4, .55), X(1668), X(1738), 'Slotted', .09, name='turretblock', steps=2)
    for way, off in (((0, 0, 1), 1.35), ((0, -1, 0), 1.4)):
        lathe([(0, .7), (.35, .7), (.4, .88), (1.35, .88), (1.45, .78), (1.45, 0)], (X(1703), way[1] * off, c + way[2] * off), way, 'Black', 24, name='turret')
        for k in range(12):
            a = math.tau * k / 12
            u, v = math.cos(a) * .87, math.sin(a) * .87
            at = (X(1703) + u, way[1] * (off + .88) if way[1] else v, c + v if way[1] else c + off + .88)
            lathe([(-.36, .07), (.36, .07), (.36, 0)], at, way, 'Black', 6, name='knurl')
    for x in (1628, 1744):      # its two rings, on one low block
        lathe([(0, 1.24), (.05, 1.46), (.85, 1.46), (.9, 1.24)], (X(x), 0, c), (1, 0, 0), 'Black', 32, name='scopering')
        slab(P((x, 1580), (x + 33, 1580), (x + 33, 1500), (x, 1500)), 1.5, 'Black', .08, name='scopeleg')
    slab(P((1610, 1630), (1796, 1630), (1796, 1586), (1778, 1566), (1628, 1566), (1610, 1586)), 2.3, 'Black', .1, name='scopefoot', steps=2)
    sides(lambda s: [screw((X(x), s * 1.15, Z(1604)), (0, s, 0), .25) for x in (1640, 1766)])
    # ---- hidden by her hand: guard, trigger, grip ----
    ring(P((1862, 1818), (1862, 1862), (1848, 1886), (1822, 1896), (1740, 1896), (1668, 1894), (1640, 1880), (1626, 1852), (1622, 1818)), 1.1, .28, 'Gun', .07, name='guard')
    slab(P((1718, 1814), (1752, 1814), (1750, 1834), (1738, 1856), (1740, 1878), (1724, 1878), (1716, 1856), (1720, 1834)), .66, 'Black', .08, bone='Trigger', name='trigger')
    rings = []
    for t, f, b, half in ((0, 1616, 1462, 1.2), (.07, 1604, 1456, 1.26), (.2, 1584, 1440, 1.32), (.4, 1556, 1408, 1.38), (.6, 1534, 1378, 1.38), (.8, 1516, 1350, 1.4), (.94, 1504, 1330, 1.4), (1, 1498, 1328, 1.32)):
        cx, a = (f + b) / 2, (f - b) / 2 / DOT
        rings.append([(X(cx) + math.copysign(abs(math.cos(u)) ** .68, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .68, math.sin(u)) * half, Z(1816 + 312 * t - (12 * math.cos(u) if t > .5 else 0))) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Grip', name='grip', bevel=.06)
    sides(lambda s: slab(P((1478, 1882), (1552, 1882), (1560, 1898), (1530, 1984), (1506, 2076), (1494, 2088), (1392, 2088), (1384, 2072), (1416, 1984), (1460, 1896)), .2, 'Grip', .06, s * 1.33, name='gripplate'))
    slab(P((1324, 2134), (1496, 2116), (1500, 2134), (1492, 2144), (1334, 2156), (1324, 2150)), 2.5, 'Black', .08, name='gripfoot')


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(1734), 0, Z(1820)),
    'Magazine': (X(1975), 0, Z(1836)),
    'Muzzle': (X(3174) + 22.12, 0, Z(BORE)),
    'Shell': (X(1800), -1.4, Z(1716)),
    'LeftHand': (X(2450), 0, Z(1812)),
}
