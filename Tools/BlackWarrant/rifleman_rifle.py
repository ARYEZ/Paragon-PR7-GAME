# 02 RIFLEMAN: the short rifle with the small scope. Everything that shows on the owner's concept sheet is traced from it:
# the numbers below are dots of that picture turned level and enlarged (12 to one of the sheet's own), and DOT of them
# make a centimetre, which comes from the man's height. What his hands hide (the grip, the trigger and its guard, the
# underside of the front) is made to fit them.
import math

import kit
from kit import bar, box, cut, eight, lathe, loft, rail, ring, screw, slab

DOT = 35.3
HAND, BORE = (1240, 1060), 854      # where the palm is, and the height of the barrel's middle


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
    # ---- the stock: a rounded comb, a ribbed flank, an open strut down to the toe, and a rubber butt ----
    comb = [(math.copysign(abs(math.cos(a)) ** .8, math.cos(a)) * 1.55, Z(752) + math.sin(a) * 1.5) for a in [math.tau * k / 20 for k in range(20)]]
    bar(comb, X(462), X(1000), 'Stock', .1, name='comb', steps=2)
    lathe([(0, 1.66), (.7, 1.66), (.8, 1.56), (.8, 0)], (X(985), 0, Z(765)), (1, 0, 0), 'Stock', 32, name='combring')
    flank = slab(P((462, 780), (1002, 780), (1002, 852), (962, 884), (462, 884)), 2.7, 'Stock', .1, name='flank', steps=2)
    cut(flank, *[box((X(492), s * 1.35 - .16, Z(y + 7)), (X(965 - k * 14), s * 1.35 + .16, Z(y - 7)), 'Stock', 0) for k, y in enumerate((812, 838, 864)) for s in (1, -1)])
    slab(P((800, 874), (905, 874), (742, 962), (655, 1042), (600, 1092), (548, 1108), (520, 1072), (590, 1034), (660, 968)), 1.7, 'Stock', .14, name='strut', steps=2)
    slab(P((452, 868), (528, 868), (548, 960), (566, 1090), (548, 1116), (500, 1128)), 2.2, 'Stock', .12, name='heel', steps=2)
    slab(P((404, 712), (416, 698), (470, 698), (470, 830), (498, 1000), (520, 1128), (486, 1136), (462, 1120), (436, 960), (412, 820)), 3.3, 'Black', .16, name='butt', steps=2)
    for k in range(9):      # its grooves
        t = k / 8
        box((X(402 + 62 * t ** 1.5) - .05, -1.3, Z(752 + 330 * t)), (X(402 + 62 * t ** 1.5) + .22, 1.3, Z(742 + 330 * t)), 'Black', .03, name='rib')
    slab(P((700, 884), (840, 884), (812, 908), (716, 908)), 1.0, 'Black', .06, name='catch')
    sides(lambda s: lathe([(0, .42), (.12, .42), (.16, .36), (.16, .2), (.05, .18), (.05, 0)], (X(540), s * 1.02, Z(912)), (0, s, 0), 'Black', 20, name='slinghole'))
    # ---- the tube it slides on, with its nut ----
    r = 1.45
    lathe([(0, r), (5.4, r), (5.4, 0)], (X(1000), 0, Z(768)), (1, 0, 0), 'Black', 32, name='tube')
    lathe([(0, r + .05), (.06, r + .16), (.62, r + .16), (.68, r + .05)], (X(1150), 0, Z(768)), (1, 0, 0), 'Black', 32, name='nut')
    for k in range(8):
        a = math.tau * k / 8
        lathe([(-.1, .16), (.24, .16), (.24, 0)], (X(1161), math.cos(a) * (r - .02), Z(768) + math.sin(a) * (r - .02)), (0, math.cos(a), math.sin(a)), 'Black', 8, name='nuttooth')
    # ---- the upper body ----
    upper = bar(eight(3.0, Z(812), Z(664), .5), X(1186), X(1884), 'Gun', .09, name='upper', steps=2)
    s = -1      # (his right-hand side, the one in the picture)
    cut(upper, box((X(1476), -1.9, Z(792)), (X(1580), -.95, Z(704)), 'Gun', 0), box((X(1204), -1.9, Z(768)), (X(1440), -1.28, Z(738)), 'Gun', 0))
    box((X(1482), -1.1, Z(790)), (X(1580), -.8, Z(706)), 'Bore', 0, name='port')
    slab(P((1492, 784), (1572, 784), (1572, 730), (1492, 730)), .3, 'Black', .05, -1.05, name='bolt')
    lathe([(0, .36), (6.3, .36), (6.45, .22), (6.45, 0)], (X(1206), -1.38, Z(753)), (1, 0, 0), 'Alloy', 20, name='rod')
    slab(P((1436, 776), (1476, 776), (1476, 716), (1452, 716), (1420, 746)), .5, 'Alloy', .07, -1.45, name='deflector')
    lathe([(0, .5), (.35, .5), (.45, .4), (.45, 0)], (X(1262), -1.5, Z(706)), (-.3, -1, 0), 'Black', 20, name='assist')
    sides(lambda s: slab(P((1580, 798), (1872, 798), (1872, 742), (1580, 742)), .3, 'Alloy', .07, s * 1.52, name='cover'))
    sides(lambda s: slab(P((1580, 882), (1872, 882), (1872, 822), (1580, 822)), .26, 'Alloy', .06, s * 1.58, name='plate'))
    slab(P((1590, 751), (1860, 751), (1860, 745), (1590, 745)), .3, 'Black', 0, -1.62, name='hinge')
    sides(lambda s: screw((X(1716), s * 1.68, Z(768)), (0, s, 0), .3, 'Alloy'))
    sides(lambda s: screw((X(1716), s * 1.71, Z(850)), (0, s, 0), .3, 'Alloy'))
    sides(lambda s: screw((X(1612), s * 1.70, Z(864)), (0, s, 0), .15))
    sides(lambda s: screw((X(1846), s * 1.70, Z(838)), (0, s, 0), .15))
    # the cocking handle at its back
    slab(P((1070, 690), (1200, 690), (1260, 676), (1260, 656), (1190, 648), (1080, 656)), 1.3, 'Black', .07, name='cocking')
    slab(P((1074, 688), (1132, 688), (1140, 652), (1090, 652)), 3.6, 'Black', .1, name='cockingwings', steps=2)
    # ---- the lower body and the well the magazine goes up into ----
    slab(P((1180, 806), (1884, 806), (1884, 900), (1640, 904), (1330, 904), (1268, 916), (1206, 916), (1180, 880)), 2.9, 'Gun', .1, name='lower', steps=2)
    well = slab(P((1640, 896), (1886, 896), (1886, 1010), (1898, 1052), (1660, 1086), (1644, 1040)), 3.3, 'Gun', .1, name='well', steps=2)
    slab(P((1636, 1064), (1900, 1026), (1906, 1056), (1642, 1096)), 3.6, 'Gun', .1, name='lip', steps=2)
    sides(lambda s: slab(P((1662, 916), (1868, 916), (1868, 1008), (1672, 1036)), .14, 'Gun', .05, s * 1.68, name='wellpanel'))
    sides(lambda s: [slab(P((1752 + d, 984), (1768 + d, 984), (1790 + d, 930), (1774 + d, 930)), .05, 'Mark', 0, s * 1.76, name='mark') for d in (0, 28)])
    sides(lambda s: slab(P((1196, 820), (1300, 820), (1258, 880), (1196, 880)), .14, 'Gun', .05, s * 1.48, name='rearpanel'))
    for px, py, r_ in ((1228, 838, .24), (1330, 870, .15), (1430, 868, .15)):
        sides(lambda s: screw((X(px), s * (1.55 if px == 1228 else 1.45), Z(py)), (0, s, 0), r_))
    sides(lambda s: lathe([(0, .32), (.14, .32), (.18, .27), (.18, 0)], (X(1352), s * 1.45, Z(836)), (0, s, 0), 'Black', 20, name='switch'))
    sides(lambda s: slab(P((1340, 826), (1364, 846), (1304, 862), (1296, 846)), .2, 'Black', .05, s * 1.62, name='lever'))
    slab(P((1500, 846), (1556, 846), (1556, 880), (1500, 880)), .3, 'Black', .07, -1.5, name='magbutton')
    slab(P((1500, 822), (1556, 822), (1556, 880), (1540, 894), (1512, 894), (1500, 870)), .3, 'Black', .07, 1.5, name='boltcatch')
    # ---- the magazine: pale, curved, waffled ----
    front = [(1880, 1030), (1900, 1100), (1924, 1180), (1950, 1262), (1978, 1344), (1994, 1390)]
    back = [(1672, 1066), (1690, 1140), (1712, 1222), (1738, 1308), (1770, 1398), (1794, 1462)]
    slab(P(*(front + back[::-1])), 2.35, 'Mag', .16, bone='Magazine', name='mag', steps=2)

    def across(i, a, b):        # a spot a share of the way over (0 back, 1 front) and down (a step of the lists)
        k = min(int(i), 4)
        f = i - k
        q = [tuple(l[k][j] * (1 - f) + l[k + 1][j] * f for j in (0, 1)) for l in (back, front)]
        return (q[0][0] * (1 - a) + q[1][0] * a, q[0][1] * (1 - a) + q[1][1] * a + b)
    for s in (1, -1):
        for a in (.04, .36, .68):       # the raised fields between the ribs
            for j in range(4):
                i0, i1 = .85 + j * .98, .85 + j * .98 + .86
                slab(P(across(i0, a + .02, 0), across(i0, a + .27, 0), across(i1, a + .27, 0), across(i1, a + .02, 0)), .16, 'Mag', .05, s * 1.24, bone='Magazine', name='field')
    slab(P((1784, 1452), (1996, 1380), (2006, 1404), (1996, 1420), (1812, 1494), (1796, 1488)), 2.75, 'Mag', .1, bone='Magazine', name='magfoot', steps=2)
    # ---- the front: eight-sided, slotted, with the barrel out of its middle ----
    lathe([(0, 1.4), (.05, 1.5), (.95, 1.5), (1.0, 1.4)], (X(1880), 0, Z(BORE)), (1, 0, 0), 'Black', 24, name='barrelnut')
    guard = bar(eight(4.6, Z(908), Z(684), 1.25), X(1882), X(2616), 'Gun', .09, name='front', steps=2)
    tools = []
    for s in (1, -1):
        for k in range(7):
            x = 2006 + k * 86
            tools.append(slab(P((x, 760), (x + 58, 760), (x + 66, 746), (x + 58, 732), (x, 732), (x - 8, 746)), .8, 'Gun', 0, s * 2.3))
            box((X(x - 10), s * 1.95 - .05, Z(764)), (X(x + 68), s * 1.95 + .05, Z(728)), 'Bore', 0, name='dark')
            tools.append(slab(P((x, 846), (x + 52, 846), (x + 60, 834), (x + 52, 822), (x, 822), (x - 8, 834)), .8, 'Gun', 0, s * 2.3))
            box((X(x - 10), s * 1.95 - .05, Z(850)), (X(x + 62), s * 1.95 + .05, Z(818)), 'Bore', 0, name='dark')
        tools.append(slab(P((1960, 798), (2600, 798), (2600, 786), (1960, 786)), .24, 'Gun', 0, s * 2.3))
        for k in range(4):      # slots on the lower slope
            x = 2040 + k * 140
            tools.append(box((X(x), s * 1.7 - .3, Z(904)), (X(x + 84), s * 1.7 + .3, Z(886)), 'Gun', 0))
    cut(guard, *tools)
    sides(lambda s: slab(P((1902, 890), (1950, 890), (1950, 700), (1902, 700)), .3, 'Black', .06, s * 2.28, name='clamp'))
    for py in (736, 852):
        sides(lambda s: screw((X(1926), s * 2.42, Z(py)), (0, s, 0), .22))
    cap = bar(eight(4.3, Z(904), Z(690), 1.2), X(2612), X(2664), 'Black', .1, name='cap', steps=2)
    cut(cap, lathe([(0, 1.18), (3, 1.18)], (X(2600), 0, Z(BORE)), (1, 0, 0), 'Black', 32))
    lathe([(0, 1.17), (.05, 1.17), (.05, 0)], (X(2618), 0, Z(BORE)), (1, 0, 0), 'Bore', 32, name='inside')
    slab(P((2604, 896), (2700, 896), (2726, 918), (2716, 950), (2680, 962), (2640, 936), (2604, 930)), 1.2, 'Black', .09, name='stud')
    cut(kit.PARTS[-1], lathe([(-2, .24), (2, .24)], (X(2690), 0, Z(930)), (0, 1, 0), 'Black', 16))
    lathe([(0, 1.02), (8.6, 1.02), (8.6, 0)], (X(2620), 0, Z(BORE)), (1, 0, 0), 'Can', 32, name='barrel')
    # the stepped muzzle, with ports along it and a bore
    muzzle = lathe([(0, 1.1), (.08, 1.2), (1.1, 1.2), (1.2, 1.1), (1.35, 1.1), (1.45, 1.27), (5.6, 1.27), (5.7, 1.17), (5.85, 1.17), (5.95, 1.3), (6.7, 1.3), (6.82, 1.18), (6.82, .62), (6.7, .5), (6.7, .36), (4.6, .36), (4.6, 0)],
                   (X(2912), 0, Z(BORE)), (1, 0, 0), 'Black', 36, name='muzzle')
    cut(muzzle, *[slab([(X(2912) + 2.0 + k * 1.15, Z(BORE) - .2), (X(2912) + 2.75 + k * 1.15, Z(BORE) - .2), (X(2912) + 2.75 + k * 1.15, Z(BORE) + .2), (X(2912) + 2.0 + k * 1.15, Z(BORE) + .2)], .5, 'Black', 0, s * 1.27) for k in range(3) for s in (1, -1)])
    lathe([(0, .355), (.02, .355), (.02, 0)], (X(2912) + 4.62, 0, Z(BORE)), (1, 0, 0), 'Bore', 20, name='bore')
    # ---- the second tube, on the far side: a light, clamped to the front ----
    at = (X(2500), 2.45, Z(752))
    lathe([(0, .7), (.1, .84), (1.0, .84), (1.1, .76), (1.3, .76), (1.4, 1.0), (9.8, 1.0), (9.9, .92), (10.1, .92), (10.2, 1.1), (12.0, 1.1), (12.15, .98), (12.15, .8), (11.85, .74), (11.85, 0)], at, (1, 0, 0), 'Black', 32, name='lamp')
    lathe([(0, .745), (.04, .745), (.07, .4), (.07, 0)], (at[0] + 11.86, at[1], at[2]), (1, 0, 0), 'Glass', 24, name='lampglass')
    for x in (2550, 2600):
        lathe([(0, 1.08), (.05, 1.16), (.75, 1.16), (.8, 1.08)], (X(x), at[1], at[2]), (1, 0, 0), 'Black', 28, name='lampclamp')
    box((X(2550), 1.6, Z(772)), (X(2624), 2.4, Z(730)), 'Black', .08, name='lampfoot')
    # ---- the rail over all of it, and the folded sights ----
    slab(P((1238, 676), (2618, 696), (2618, 668), (1238, 660)), 2.0, 'Gun', .05, name='railbed')
    rail(X(1240), X(2560), Z(634), 'Black')
    slab(P((2562, 690), (2664, 690), (2672, 660), (2662, 616), (2640, 606), (2600, 612), (2562, 640)), 2.1, 'Black', .1, name='foresight', steps=2)
    cut(kit.PARTS[-1], box((X(2580), -.45, Z(640)), (X(2690), .45, Z(590)), 'Black', 0))
    slab(P((2608, 660), (2626, 660), (2622, 616), (2612, 616)), .24, 'Black', .03, name='forepost')
    slab(P((1880, 664), (1996, 664), (1990, 606), (1960, 582), (1900, 578), (1880, 600)), 1.9, 'Black', .09, name='backsight')
    sides(lambda s: screw((X(1908), s * .95, Z(616)), (0, s, 0), .22))
    # ---- the scope, its front glass lit pink ----
    c = Z(516)
    lathe([(0, 1.3), (.1, 1.52), (.5, 1.62), (1.6, 1.62), (1.7, 1.54), (1.8, 1.54), (1.9, 1.62), (2.6, 1.62), (4.2, 1.08), (8.2, 1.08), (9.6, 1.6), (12.6, 1.66), (12.8, 1.6), (12.95, 1.6), (13.05, 1.72), (13.35, 1.72), (13.45, 1.62), (13.45, 1.42), (13.0, 1.36), (13.0, 0)],
          (X(1272), 0, c), (1, 0, 0), 'Black', 32, name='scope')
    lathe([(0, 1.37), (.05, 1.37), (.2, .8), (.24, 0)], (X(1272) + 13.01, 0, c), (1, 0, 0), 'Pink', 32, name='lens')
    lathe([(0, 1.28), (.03, 1.28), (.03, 0)], (X(1272) - .02, 0, c), (-1, 0, 0), 'Glass', 32, name='eyeglass')
    bar(eight(2.7, c - 1.25, c + 1.25, .5), X(1486), X(1580), 'Black', .09, name='turretblock', steps=2)
    for way, off in (((0, 0, 1), 1.2), ((0, -1, 0), 1.3)):
        lathe([(0, .62), (.35, .62), (.4, .78), (1.15, .78), (1.25, .68), (1.25, 0)], (X(1534), way[1] * off, c + way[2] * off), way, 'Black', 24, name='turret')
        for k in range(12):
            a = math.tau * k / 12
            u, v = math.cos(a) * .77, math.sin(a) * .77
            at_ = (X(1534) + u, way[1] * (off + .78) if way[1] else v, c + v if way[1] else c + off + .78)
            lathe([(-.3, .07), (.3, .07), (.3, 0)], at_, way, 'Black', 6, name='knurl')
    for x in (1408, 1606):      # the two rings that hold it, and their feet on the rail
        lathe([(0, 1.12), (.05, 1.32), (1.15, 1.32), (1.2, 1.12)], (X(x), 0, c), (1, 0, 0), 'Black', 32, name='scopering')
        slab(P((x, 640), (x + 42, 640), (x + 42, 548), (x, 548)), 1.5, 'Black', .08, name='scopeleg')
        sides(lambda s: screw((X(x + 21), s * 1.18, Z(642)), (0, s, 0), .24))
        slab(P((x - 10, 668), (x + 52, 668), (x + 52, 628), (x - 10, 628)), 2.4, 'Black', .08, name='scopefoot')
    # ---- hidden by his hands: guard, trigger, grip ----
    ring(P((1640, 900), (1640, 940), (1622, 968), (1590, 978), (1480, 978), (1410, 976), (1378, 958), (1362, 926), (1358, 900)), 1.2, .3, 'Gun', .07, name='guard')
    slab(P((1466, 896), (1502, 896), (1500, 916), (1488, 938), (1488, 960), (1472, 960), (1464, 936), (1468, 916)), .7, 'Black', .08, bone='Trigger', name='trigger')
    rings = []
    for t, f, b, half in ((0, 1352, 1190, 1.3), (.07, 1340, 1184, 1.36), (.2, 1318, 1168, 1.42), (.4, 1290, 1134, 1.48), (.6, 1266, 1100, 1.48), (.8, 1246, 1068, 1.5), (.94, 1234, 1046, 1.5), (1, 1228, 1044, 1.42)):
        cx, a = (f + b) / 2, (f - b) / 2 / DOT
        rings.append([(X(cx) + math.copysign(abs(math.cos(u)) ** .68, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .68, math.sin(u)) * half, Z(900 + 350 * t - (12 * math.cos(u) if t > .5 else 0))) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Grip', name='grip', bevel=.06)
    sides(lambda s: slab(P((1214, 964), (1290, 964), (1300, 980), (1264, 1086), (1232, 1198), (1218, 1210), (1108, 1210), (1098, 1194), (1140, 1086), (1192, 980)), .2, 'Grip', .06, s * 1.43, name='gripplate'))
    slab(P((1040, 1260), (1226, 1240), (1230, 1258), (1222, 1268), (1050, 1280), (1040, 1274)), 2.7, 'Black', .08, name='gripfoot')


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(1484), 0, Z(902)),
    'Magazine': (X(1780), 0, Z(1040)),
    'Muzzle': (X(2912) + 6.85, 0, Z(BORE)),
    'Shell': (X(1530), -1.6, Z(748)),
    'Light': (X(2500) + 12.2, 2.45, Z(752)),
    'LeftHand': (X(2340), 0, Z(908)),
}
