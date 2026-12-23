# 03 SUPPRESSOR: the belt-fed machine gun with the drum. Everything that shows on the owner's concept sheet is traced from
# it: the numbers below are dots of that picture turned level and enlarged (12 to one of the sheet's own), and DOT of them
# make a centimetre, which comes from the man's height. What his right hand hides (the grip, the trigger and its guard,
# the back of the body) is made to fit it, and so is the left side, which the sheet does not show.
import math

import kit
from kit import bar, box, cut, eight, lathe, loft, rail, ring, screw, slab

DOT = 33.7
HAND, BORE = (1215, 2150), 1888      # where the palm is, and the height of the barrel's middle
DRUM = 2545                          # the height of the drum's middle


def X(px):
    return (px - HAND[0]) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def P(*points):
    return [(X(a), Z(b)) for a, b in points]


def sides(make):
    for s in (1, -1):
        make(s)


def cartridge(at, tilt, bone):
    """One round of the belt with its link, at the middle of its length, its nose tilted up."""
    d = (math.cos(tilt), 0, math.sin(tilt))
    a = tuple(at[i] - d[i] * 4.4 for i in range(3))
    lathe([(0, .64), (.06, .72), (.24, .72), (.30, .60), (.44, .60), (.54, .71), (5.4, .67), (6.0, .47), (6.6, .46), (7.5, .39), (8.2, .25), (8.6, .10), (8.66, 0)],
          a, d, 'Brass', 14, bone=bone, name='round')
    m = tuple(a[i] + d[i] * 2.7 for i in range(3))
    lathe([(0, .7), (.02, .82), (2.0, .81), (2.02, .62)], m, d, 'Black', 14, bone=bone, name='link')


def upper_belt(k):      # the middle of round k of those that hang from the gun up to his chest
    t = k / 10
    return (X(1812 - 96 * t), .3 + 4.6 * t ** 1.7, Z(1806 - 562 * t))


def build():
    # ---- the stock: an open frame ----
    slab(P((482, 1918), (600, 1918), (640, 1932), (1010, 1905), (1010, 2050), (482, 2050)), 3.0, 'Gun', .14, name='stocktop', steps=2)
    slab(P((464, 2036), (574, 2036), (574, 2122), (500, 2126), (464, 2100)), 3.4, 'Black', .14, name='stockblock', steps=2)
    slab(P((560, 2048), (1010, 2048), (1010, 2106), (560, 2106)), 2.4, 'Gun', .14, name='stockbar', steps=2)
    slab(P((510, 2110), (592, 2110), (592, 2262), (596, 2304), (532, 2304), (512, 2280)), 2.6, 'Gun', .14, name='stockback', steps=2)
    slab(P((560, 2258), (850, 2258), (850, 2300), (560, 2304)), 2.0, 'Gun', .14, name='stockfoot', steps=2)
    slab(P((696, 2096), (800, 2096), (880, 2240), (850, 2280), (786, 2270)), 1.8, 'Gun', .14, name='stockbrace', steps=2)
    lathe([(0, 1.35), (.12, 1.5), (2.68, 1.5), (2.8, 1.35)], (X(880), -1.4, Z(2272)), (0, 1, 0), 'Black', 28, name='stockheel')
    sides(lambda s: screw((X(520), s * 1.7, Z(2078)), (0, s, 0), .32))
    sides(lambda s: screw((X(886), s * 1.4, Z(2272)), (0, s, 0), .5))
    sides(lambda s: slab(P((640, 1966), (960, 1950), (960, 2016), (640, 2016)), .16, 'Black', .05, s * 1.5, name='stockpanel'))
    for k in range(5):
        box((X(480) - .1, -1.2, Z(2028 - k * 22)), (X(480) + .15, 1.2, Z(2018 - k * 22)), 'Black', .02, name='stockrib')
    # ---- the body: a long plain box, its front half under a pale drilled plate ----
    body = bar(eight(4.8, Z(2060), Z(1862), .28), X(985), X(1905), 'Gun', .1, name='body', steps=2)
    bar(eight(4.8, Z(2018), Z(1846), .28), X(1895), X(2384), 'Gun', .1, name='bodyfront', steps=2)
    cut(body, box((X(1400), -2.7, Z(1905)), (X(1840), -2.22, Z(1889)), 'Gun', 0), box((X(1400), 2.22, Z(1905)), (X(1840), 2.7, Z(1889)), 'Gun', 0))
    sides(lambda s: slab(P((1404, 2046), (1868, 2046), (1868, 1990), (1690, 1990), (1650, 1950), (1404, 1950)), .2, 'Gun', .06, s * 2.42, name='bodypanel'))
    sides(lambda s: slab(P((1868, 2004), (2350, 2004), (2350, 1852), (1868, 1852)), .36, 'Plate', .08, s * 2.46, name='plate', steps=2))
    for px, py, r in ((1896, 1978, .24), (1896, 1880, .24), (1966, 1884, .17), (2026, 1948, .24), (2120, 1978, .17), (2216, 1916, .27), (2210, 1978, .17), (2132, 1880, .17), (2320, 1978, .24), (2320, 1880, .24)):
        sides(lambda s: screw((X(px), s * 2.63, Z(py)), (0, s, 0), r))
    for px, py, r in ((1530, 1952, .3), (1660, 1966, .24), (1790, 2020, .2), (1430, 2024, .2), (1080, 2020, .24), (1100, 1900, .2)):
        sides(lambda s: screw((X(px), s * 2.5, Z(py)), (0, s, 0), r))
    slab(P((1486, 1962), (1552, 1962), (1552, 1942), (1486, 1942)), .5, 'Alloy', .06, -2.55, name='catch')
    slab(P((1290, 2018), (1370, 1990), (1376, 2008), (1300, 2040)), .3, 'Black', .06, -2.55, name='safety')
    # the cocking handle in its slot, on the far side
    box((X(1500), 2.3, Z(1908)), (X(1530), 4.4, Z(1886)), 'Black', .08, name='cocking')
    lathe([(0, .45), (.08, .55), (1.3, .55), (1.38, .45)], (X(1515), 4.2, Z(1897)), (0, 1, 0), 'Black', 20, name='cockingknob')
    # ---- the lid over the feed, with its rail ----
    bar(eight(4.3, Z(1866), Z(1738), 1.15), X(1130), X(1640), 'Upper', .12, name='lid', steps=2)
    sides(lambda s: box((X(1260), s * 2.15 - .12, Z(1846)), (X(1610), s * 2.15 + .12, Z(1830)), 'Black', .04, name='lidrib'))
    slab(P((1080, 1862), (1140, 1862), (1140, 1760), (1108, 1780), (1080, 1820)), 3.4, 'Black', .12, name='lidlatch', steps=2)
    sides(lambda s: screw((X(1172), s * 2.13, Z(1822)), (0, s, 0), .28))
    rail(X(1165), X(1630), Z(1704), 'Black')
    # ---- the open feed the belt goes through ----
    box((X(1636), -2.1, Z(1866)), (X(1965), 2.1, Z(1838)), 'Black', .06, name='tray')
    sides(lambda s: slab(P((1636, 1866), (1672, 1866), (1664, 1800), (1636, 1790)), .5, 'Black', .06, s * 1.9, name='feedlip'))
    box((X(1660), -1.7, Z(1840)), (X(1945), 1.7, Z(1834)), 'Bore', 0, name='feeddark')
    # ---- the top of the front: a bright tube under a rail, above a dark block ----
    bar(eight(3.4, Z(1852), Z(1764), .5), X(1958), X(2360), 'Black', .1, name='block', steps=2)
    lathe([(0, .9), (.08, 1.02), (39.2, 1.02), (39.3, .9)], (X(1952), 0, Z(1732)), (1, 0, 0), 'Steel', 32, name='tube')
    rail(X(1975), X(3230), Z(1674), 'Black')
    for x in (2060, 2560, 2820, 3080):
        lathe([(0, 1.04), (.06, 1.16), (.7, 1.16), (.76, 1.04)], (X(x), 0, Z(1732)), (1, 0, 0), 'Black', 32, name='tubeband')
    slab(P((2346, 1802), (2396, 1802), (2396, 1690), (2380, 1676), (2330, 1676), (2330, 1700), (2346, 1720)), 3.2, 'Black', .1, name='clamp', steps=2)
    ring(P((2318, 1684), (2318, 1644), (2338, 1622), (2374, 1622), (2394, 1644), (2394, 1684)), .7, .28, 'Alloy', .06, name='slingloop')
    slab(P((3226, 1786), (3336, 1786), (3336, 1690), (3318, 1664), (3262, 1660), (3226, 1690)), 2.8, 'Black', .12, name='foresight', steps=2)
    cut(kit.PARTS[-1], box((X(3250), -.45, Z(1690)), (X(3360), .45, Z(1640)), 'Black', 0))
    slab(P((3282, 1700), (3300, 1700), (3296, 1662), (3286, 1662)), .24, 'Black', .03, name='forepost')
    # ---- the slotted front ----
    front = bar(eight(5.0, Z(1972), Z(1784), 1.75), X(2372), X(3292), 'Slotted', .1, name='front', steps=2)
    tools = []
    for s in (1, -1):
        for k in range(6):
            x = 2548 + k * 122
            tools.append(slab(P((x - 40, 1838), (x + 40, 1838), (x + 50, 1825), (x + 40, 1812), (x - 40, 1812), (x - 50, 1825)), 1.4, 'Gun', 0, s * 2.1))
            box((X(x - 54), s * 1.34 - .05, Z(1842)), (X(x + 54), s * 1.34 + .05, Z(1808)), 'Bore', 0, name='dark')
            tools.append(slab(P((x - 36, 1924), (x + 36, 1924), (x + 48, 1904), (x + 36, 1884), (x - 36, 1884), (x - 48, 1904)), .9, 'Gun', 0, s * 2.5))
            box((X(x - 52), s * 2.08 - .05, Z(1928)), (X(x + 52), s * 2.08 + .05, Z(1880)), 'Bore', 0, name='dark')
        tools.append(slab(P((2470, 1864), (3270, 1864), (3270, 1856), (2470, 1856)), .24, 'Gun', 0, s * 2.5))
    cut(front, *tools)
    sides(lambda s: slab(P((2372, 1962), (2432, 1962), (2432, 1846), (2372, 1846)), .3, 'Plate', .06, s * 2.5, name='frontclamp'))
    for py in (1872, 1940):
        sides(lambda s: screw((X(2402), s * 2.64, Z(py)), (0, s, 0), .24))
    # ---- the barrel, its collar and its ported muzzle ----
    lathe([(0, 1.95), (.1, 2.1), (1.5, 2.1), (1.6, 1.95), (2.0, 1.95), (2.1, 2.05), (3.1, 2.05), (3.25, 1.85), (3.25, 0)], (X(3288), 0, Z(BORE)), (1, 0, 0), 'Black', 36, name='collar')
    lathe([(0, 1.66), (9.4, 1.6), (9.4, 0)], (X(3380), 0, Z(BORE)), (1, 0, 0), 'Slotted', 36, name='barrel')
    muzzle = lathe([(0, 1.75), (.12, 1.95), (1.2, 1.95), (1.3, 1.8), (1.6, 1.8), (1.75, 2.12), (8.9, 2.12), (9.0, 2.0), (9.2, 2.0), (9.3, 2.2), (10.2, 2.2), (10.36, 2.05), (10.36, .95), (10.2, .8), (10.2, .55), (7.6, .55), (7.6, 0)],
                   (X(3681), 0, Z(BORE)), (1, 0, 0), 'Slotted', 40, name='muzzle')
    ports = []
    for k in range(3):
        for s in (1, -1):
            x, z = X(3681) + 3.1 + k * 2.0, Z(1846)
            ports.append(slab([(x, z - .26), (x + 1.25, z - .26), (x + 1.45, z), (x + 1.25, z + .26), (x, z + .26), (x - .2, z)], 1.0, 'Black', 0, s * 1.85))
    cut(muzzle, *ports)
    lathe([(0, .545), (.02, .545), (.02, 0)], (X(3681) + 7.62, 0, Z(BORE)), (1, 0, 0), 'Bore', 24, name='bore')
    # the stud that hangs below the collar
    slab(P((3316, 1950), (3392, 1950), (3404, 2010), (3400, 2076), (3376, 2092), (3336, 2084), (3318, 2030)), 1.5, 'Black', .12, name='stud', steps=2)
    sides(lambda s: screw((X(3362), s * .75, Z(2044)), (0, s, 0), .32))
    # ---- the bipod, folded forward along the underside; it turns at its back end ----
    bar(eight(2.4, Z(2024), Z(1966), .3), X(2366), X(3282), 'Black', .08, name='underrail')
    slab(P((2300, 2030), (2400, 2010), (2400, 2140), (2330, 2160), (2300, 2140)), 3.6, 'Black', .12, name='hinge', steps=2)
    for s in (1, -1):
        y, z = s * 1.75, Z(2118 if s < 0 else 2096)
        lathe([(0, .9), (.1, 1.0), (15.0, 1.0), (15.1, .82), (24.6, .82)], (X(2330), y, z), (1, 0, 0), 'Slotted', 24, bone='Bipod', name='leg')
        lathe([(0, .95), (.1, 1.18), (.9, 1.18), (1.0, .95)], (X(2826), y, z), (1, 0, 0), 'Black', 24, bone='Bipod', name='legring')
        lathe([(0, 1.0), (.15, 1.35), (1.0, 1.35), (1.2, 1.55), (3.1, 1.72), (3.4, 1.6), (3.4, 0)], (X(3168), y, z), (1, 0, 0), 'Black', 28, bone='Bipod', name='foot')
        for k in range(6):
            kit.PARTS and lathe([(0, .19), (.04, .19), (.04, 0)], (X(2420 + k * 66), y + s * .985, z), (0, s, 0), 'Bore', 10, bone='Bipod', name='legdot')
    # ---- the hangers and the drum ----
    for a, b, y1 in ((1500, 1572, 2206), (1724, 1814, 2212), (2236, 2310, 2236)):
        slab(P((a, 2050 if a < 2000 else 2010), (b, 2050 if a < 2000 else 2010), (b - 6, y1), (a - 6, y1)), 2.6, 'Alloy', .1, name='hanger', steps=2)
        sides(lambda s: screw((X((a + b) / 2 - 2), s * 1.3, Z(2096)), (0, s, 0), .26))
    slab(P((1490, 2190), (1800, 2190), (1800, 2222), (1490, 2222)), 2.6, 'Black', .1, name='hangerbar', steps=2)
    slab(P((1790, 2196), (2270, 2196), (2270, 2250), (1790, 2250)), 5.4, 'Black', .14, bone='Drum', name='mouth', steps=2)
    box((X(1840), -2.0, Z(2198)), (X(2110), 2.0, Z(2190)), 'Bore', 0, bone='Drum', name='mouthdark')
    r = 10.5
    lathe([(-.35, 0), (-.35, 2.6), (-.25, 2.8), (.1, 2.9), (.1, r - 1.6), (0, r - 1.4), (0, r - .9), (.12, r - .5), (.5, r - .06), (.62, r), (1.7, r), (1.8, r - .16), (2.1, r - .16), (2.2, r), (13.2, r), (13.3, r - .3), (13.75, r - .3), (13.85, r + .06), (16.9, r + .06), (17.25, r - .15), (17.36, r - .5), (17.36, r - 1.0), (17.0, r - 1.2), (17.0, 1.9), (17.25, 1.7), (17.7, 1.5), (17.7, 0)],
          (X(1740), 0, Z(DRUM)), (1, 0, 0), 'Steel', 64, bone='Drum', name='drum')
    lathe([(0, .7), (.3, .7), (.4, .55), (.4, 0)], (X(1740) + 17.7, 0, Z(DRUM)), (1, 0, 0), 'Alloy', 20, bone='Drum', name='drumpin')
    for k in range(20):         # rivets round both ends
        a = math.tau * (k + .5) / 20
        for x in (1.15, 12.6):
            n = (0, math.cos(a), math.sin(a))
            lathe([(-.1, .2), (.06, .2), (.12, .12), (.12, 0)], (X(1740) + x, n[1] * r, Z(DRUM) + n[2] * r), n, 'Black', 8, bone='Drum', name='rivet')
    for k in range(8):          # and on its lid
        a = math.tau * (k + .5) / 8
        lathe([(-.1, .3), (.14, .3), (.22, .2), (.22, 0)], (X(1740) + 17.0, math.cos(a) * 7.9, Z(DRUM) + math.sin(a) * 7.9), (1, 0, 0), 'Black', 12, bone='Drum', name='lidbolt')
        lathe([(-.2, .3), (.14, .3), (.22, .2), (.22, 0)], (X(1740) + .08, math.cos(a) * 6.4, Z(DRUM) + math.sin(a) * 6.4), (-1, 0, 0), 'Black', 12, bone='Drum', name='backbolt')
    # ---- the belt: up out of the drum, and on from the feed towards his chest ----
    for k in range(3):
        cartridge((X(1964 - k * 8), .2, Z(2182 - k * 52)), math.radians(14 - k * 2), 'Drum')
    for k in range(11):
        cartridge(upper_belt(k), math.radians(9 + k * .7), 'Belt%d' % (1 + min(k // 3, 3)))
    # ---- the plain round sight over the lid ----
    c = Z(1638)
    lathe([(0, 1.15), (.1, 1.35), (1.8, 1.35), (1.95, 1.2), (3.2, 1.2), (3.3, 1.3), (8.2, 1.3), (8.3, 1.2), (9.6, 1.2), (9.75, 1.38), (11.7, 1.38), (11.85, 1.25), (11.85, 1.1), (11.4, 1.05), (11.4, 0)], (X(1112), 0, c), (1, 0, 0), 'Black', 36, name='sight')
    lathe([(0, 1.06), (.04, 1.06), (.12, .6), (.14, 0)], (X(1112) + 11.41, 0, c), (1, 0, 0), 'Glass', 28, name='sightglass')
    lathe([(0, 1.05), (.03, 1.05), (.03, 0)], (X(1112) - .02, 0, c), (-1, 0, 0), 'Glass', 28, name='sighteye')
    slab(P((1236, 1734), (1400, 1734), (1390, 1668), (1246, 1668)), 2.3, 'Black', .1, name='sightfoot', steps=2)
    sides(lambda s: [screw((X(x), s * 1.15, Z(1704)), (0, s, 0), .24) for x in (1276, 1360)])
    # ---- hidden by his hand: guard, trigger, grip ----
    ring(P((1500, 2056), (1500, 2110), (1484, 2136), (1456, 2146), (1380, 2146), (1346, 2132), (1330, 2100), (1326, 2056)), 1.4, .32, 'Gun', .07, name='guard')
    slab(P((1402, 2050), (1440, 2050), (1438, 2074), (1426, 2100), (1428, 2126), (1410, 2126), (1400, 2100), (1404, 2074)), .8, 'Black', .08, bone='Trigger', name='trigger')
    rings = []
    for t, f, b, half in ((0, 1326, 1168, 1.45), (.08, 1316, 1160, 1.5), (.2, 1296, 1146, 1.56), (.4, 1272, 1116, 1.62), (.6, 1250, 1086, 1.62), (.8, 1232, 1058, 1.64), (.94, 1220, 1038, 1.64), (1, 1214, 1036, 1.55)):
        cx, a = (f + b) / 2, (f - b) / 2 / DOT
        rings.append([(X(cx) + math.copysign(abs(math.cos(u)) ** .68, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .68, math.sin(u)) * half, Z(2040 + 318 * t - (12 * math.cos(u) if t > .5 else 0))) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Grip', name='grip', bevel=.06)
    sides(lambda s: slab(P((1184, 2104), (1262, 2104), (1270, 2120), (1240, 2210), (1214, 2310), (1202, 2320), (1096, 2320), (1086, 2306), (1120, 2210), (1164, 2118)), .2, 'Grip', .06, s * 1.57, name='gripplate'))
    slab(P((1032, 2362), (1212, 2342), (1216, 2358), (1208, 2370), (1042, 2382), (1032, 2376)), 2.9, 'Black', .08, name='gripfoot')


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(1420), 0, Z(2056)),
    'Drum': (X(1960), 0, Z(2200)),
    'Bipod': (X(2340), 0, Z(2080)),
    **{'Belt%d' % (i + 1): upper_belt(i * 3) for i in range(4)},
    'Muzzle': (X(3681) + 10.4, 0, Z(BORE)),
    'Shell': (X(1800), -2.6, Z(2040)),
    'Sling': (X(2356), 0, Z(1622)),
    'LeftHand': (X(3080), 1.0, Z(1700)),
}
PARENTS = {'Belt2': 'Belt1', 'Belt3': 'Belt2', 'Belt4': 'Belt3'}      # (the rest hang from Root) so the belt can swing
