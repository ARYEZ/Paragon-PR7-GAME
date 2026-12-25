# 23 APEX: his heavy rifle, a glowing chamber behind its muzzle and a second, thinner barrel slung underneath. The owner's
# concept sheet shows it almost exactly from its right side, so nearly everything here is traced: the numbers are dots of
# that picture turned level and enlarged (14 to one of the sheet's own), and DOT of them make a centimetre, taking him to
# stand 195 cm in his armour. What his hands hide (grip, trigger, guard, the fore grip), the far side (taken to be the
# same) and all the thicknesses are our own.
# x runs out along the barrel, z is up; 0,0,0 is the middle of his right palm.
import math

import bmesh

import kit
from kit import add, bar, box, cut, eight, lathe, loft, rail, ring, screw, slab

DOT = 38.0
HAND, BORE, UNDER = (1330, 1070), 706, 925
LIGHTER = (.60, .46, .36)
kit.WEAR = .13


def X(px):
    return (px - HAND[0]) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def P(*points):
    return [(X(a), Z(b)) for a, b in points]


def sides(make):
    for s in (1, -1):
        make(s)


def glow(s, x0, x1, top, low, y, lean=0, n=14):
    """A strip of light on one side, hottest along its middle: its points carry how hot, as a blade's do."""
    bm = bmesh.new()
    layer = bm.verts.layers.float.new('heat')
    rows = []
    for i in range(n + 1):
        t = i / n
        row = []
        for j in range(7):
            q = j / 6
            v = bm.verts.new((X(x0 + (x1 - x0) * t + lean * (1 - q)), s * (y + .10 * math.sin(math.pi * q)), Z(top + (low - top) * q)))
            v[layer] = .34 + .66 * math.sin(math.pi * q) ** 2.2 * min(1, .25 + 6 * min(t, 1 - t)) * (.93 + .07 * math.sin(t * 23))
            row.append(v)
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for j in range(6):
            bm.faces.new((a[j], b[j], b[j + 1], a[j + 1])[::-s])
    add('glow', bm, 'Kindled', 'Root', 0)


def chamber():
    """The lit tube behind the muzzle: brightest down the middle of either side."""
    bm = bmesh.new()
    layer = bm.verts.layers.float.new('heat')
    n, m, r = 36, 48, 1.62
    rows = []
    for i in range(n + 1):
        x = 3092 + 624 * i / n
        ends = min(1, .35 + 9 * min(i / n, 1 - i / n))
        row = []
        for k in range(m):
            a = math.tau * k / m
            v = bm.verts.new((X(x), r * math.cos(a), Z(BORE) + r * math.sin(a)))
            pulse = .5 + .5 * math.sin(i * 1.05 + 1.5 * math.sin(i * .4))
            v[layer] = (.20 + .22 * abs(math.cos(a)) ** 2 + .58 * abs(math.cos(a)) ** 40 * (.8 + .2 * pulse)) * ends + .05 * pulse * abs(math.sin(a))
            row.append(v)
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for k in range(m):
            bm.faces.new((a[k], b[k], b[(k + 1) % m], a[(k + 1) % m])[::-1])
    add('chamber', bm, 'Kindled', 'Root', 0)


def stock():
    # ---- the tall butt plate, its brass-edged pad, and the brace behind the tube ----
    slab(P((214, 500), (232, 478), (262, 478), (290, 1112), (252, 1112), (240, 1096)), 3.5, 'Slotted', .16, name='pad', steps=2)
    slab(P((255, 478), (392, 478), (410, 494), (410, 580), (372, 650), (368, 760), (392, 1092), (376, 1112), (284, 1112)), 3.0, 'Frame', .14, name='butt', steps=2)
    sides(lambda s: slab(P((318, 500), (334, 500), (352, 1090), (336, 1090)), .12, 'Black', .03, s * 1.5, name='butt groove'))
    sides(lambda s: slab(P((262, 590), (300, 590), (304, 680), (266, 680)), .16, 'Brass', .05, s * 1.5, name='butt inset'))
    slab(P((396, 560), (420, 560), (500, 690), (500, 780), (366, 780), (366, 640)), 2.5, 'Frame', .1, name='brace', steps=2)
    slab(P((384, 990), (520, 925), (610, 880), (640, 920), (560, 980), (392, 1062)), 2.0, 'Frame', .1, name='toe strut', steps=2)
    # ---- the tube along its top ----
    lathe([(0, 1.28), (.05, 1.34), (17.75, 1.34), (17.8, 1.28)], (X(408), 0, Z(548)), (1, 0, 0), 'Can', 32, name='tube')
    for a, b, r, paint in ((636, 646, 1.40, 'Black'), (1082, 1132, 1.52, 'Slotted'), (408, 424, 1.48, 'Black')):
        lathe([(0, r - .1), (.06, r), ((b - a) / DOT - .06, r), ((b - a) / DOT, r - .1)], (X(a), 0, Z(548)), (1, 0, 0), paint, 32, name='collar')
    lathe([(0, 1.12), (3.3, 1.12), (3.3, 0)], (X(1125), 0, Z(556)), (1, 0, 0), 'Black', 28, name='tube end')
    # the dark works in the gap beneath it
    slab(P((440, 590), (1140, 590), (1140, 700), (470, 700)), 1.5, 'Black', .08, name='gap')
    for x in (520, 640, 730, 850, 980):
        sides(lambda s: slab(P((x, 626), (x + 58, 626), (x + 58, 650), (x, 650)), .2, 'Slotted', .05, s * .8, name='works'))
    # ---- its long body, with a panel let in below ----
    slab(P((452, 688), (1130, 676), (1160, 800), (1040, 800), (960, 830), (900, 936), (620, 936), (560, 900), (500, 800)), 2.7, 'Frame', .14, name='stock', steps=2)
    sides(lambda s: slab(P((470, 700), (1122, 690), (1126, 706), (478, 716)), .14, 'Pale', .04, s * 1.36, name='stock edge'))
    sides(lambda s: slab(P((566, 818), (934, 818), (884, 920), (634, 920), (584, 890)), .2, 'Gun', .07, s * 1.36, name='stock panel'))
    for x, y in ((540, 770), (1060, 768), (1010, 726)):
        sides(lambda s: screw((X(x), s * 1.36, Z(y)), (0, s, 0), .24))


def receiver():
    # ---- upper half: a sloped back, two pale panels and the brass port ----
    slab(P((1100, 650), (1200, 598), (1872, 598), (1872, 800), (1120, 800)), 3.7, 'Frame', .16, name='upper', steps=2)
    sides(lambda s: slab(P((1196, 650), (1236, 616), (1856, 616), (1856, 632), (1240, 634), (1210, 664)), .2, 'Pale', .05, s * 1.85, name='upper edge'))
    sides(lambda s: slab(P((1216, 652), (1244, 642), (1428, 642), (1428, 742), (1216, 742)), .3, 'Plate', .08, s * 1.85, name='panel'))
    sides(lambda s: slab(P((1448, 642), (1644, 642), (1644, 742), (1448, 742)), .3, 'Plate', .08, s * 1.85, name='panel'))
    sides(lambda s: slab(P((1654, 630), (1800, 630), (1800, 712), (1690, 712), (1654, 690)), .32, 'Pale', .06, s * 1.85, name='port frame'))
    sides(lambda s: slab(P((1674, 646), (1788, 646), (1788, 700), (1696, 700), (1674, 684)), .3, 'Bore', 0, s * 1.88, name='port'))
    for y in (656, 682):
        sides(lambda s: slab(P((1690, y - 9), (1784, y - 9), (1784, y + 9), (1690, y + 9)), .2, 'Brass', .05, s * 1.99, name='round'))
    sides(lambda s: slab(P((1230, 756), (1850, 756), (1850, 782), (1230, 782)), .16, 'Slotted', .05, s * 1.85, name='upper groove'))
    slab(P((1862, 590), (1908, 590), (1908, 890), (1862, 890)), 4.4, 'Black', .14, name='joint', steps=2)
    # ---- lower half ----
    slab(P((1128, 796), (1870, 796), (1870, 896), (1780, 902), (1300, 902), (1220, 880), (1150, 850)), 3.3, 'Gun', .14, name='lower', steps=2)
    sides(lambda s: slab(P((1590, 812), (1850, 812), (1850, 880), (1620, 880)), .18, 'Frame', .06, s * 1.65, name='lower panel'))
    sides(lambda s: slab(P((1250, 812), (1560, 812), (1580, 846), (1270, 846)), .14, 'Slotted', .05, s * 1.65, name='lower groove'))
    sides(lambda s: lathe([(0, .42), (.16, .42), (.22, .34), (.22, 0)], (X(1330), s * 1.65, Z(866)), (0, s, 0), 'Black', 20, name='switch'))
    sides(lambda s: slab(P((1326, 852), (1420, 858), (1420, 874), (1326, 880)), .16, 'Slotted', .05, s * 1.84, name='lever'))
    for x, y in ((1200, 822), (1530, 872), (1610, 864), (1838, 864)):
        sides(lambda s: screw((X(x), s * (1.65 if x < 1600 else 1.73), Z(y)), (0, s, 0), .2))
    # ---- the well, and a short magazine shod in brass ----
    slab(P((1790, 890), (2196, 890), (2160, 934), (2110, 1004), (1812, 1012), (1796, 960)), 3.4, 'Gun', .14, name='well', steps=2)
    sides(lambda s: slab(P((1880, 912), (2140, 912), (2090, 988), (1892, 992)), .18, 'Frame', .06, s * 1.7, name='well panel'))
    slab(P((1822, 940), (2090, 940), (2098, 1160), (1826, 1206)), 2.5, 'Gun', .12, bone='Magazine', name='magazine', steps=2)
    for x in (1880, 1950, 2020):
        sides(lambda s: slab(P((x, 1020), (x + 34, 1018), (x + 36, 1086), (x + 2, 1092)), .16, 'Slotted', .05, s * 1.25, bone='Magazine', name='mag rib'))
    slab(P((1802, 1142), (2100, 1094), (2104, 1124), (1806, 1174)), 2.95, 'Brass', .1, bone='Magazine', name='mag band', steps=2)
    slab(P((1812, 1170), (2098, 1120), (2098, 1142), (1814, 1192)), 2.7, 'Bore', .04, bone='Magazine', name='mag gap')
    slab(P((1802, 1188), (2104, 1138), (2106, 1168), (1806, 1218)), 2.95, 'Brass', .1, bone='Magazine', name='mag foot', steps=2)


def sight():
    slab(P((1196, 588), (1872, 588), (1872, 560), (1196, 560)), 2.3, 'Gun', .06, name='bed')
    rail(X(1196), X(1880), Z(508), 'Black')
    for x in (1270, 1700):
        slab(P((x, 560), (x + 110, 560), (x + 110, 480), (x, 480)), 2.7, 'Slotted', .1, name='sight foot')
        sides(lambda s: screw((X(x + 55), s * 1.35, Z(524)), (0, s, 0), .32))
    back = bar(eight(2.9, Z(496), Z(326), .5), X(1200), X(1434), 'Frame', .1, name='sight back', steps=2)
    body = bar(eight(2.6, Z(492), Z(332), .45), X(1430), X(1866), 'Frame', .1, name='sight')
    cut(body, *[slab(P((1462, 402), (1748, 396), (1748, 470), (1462, 474)), .6, 'Bore', 0, s * 1.35) for s in (1, -1)])
    cut(back, lathe([(-.5, 1.05), (.5, 1.05)], (X(1200), 0, Z(412)), (1, 0, 0), 'Bore', 28))
    lathe([(0, 1.04), (.06, .8), (.1, 0)], (X(1200) + .42, 0, Z(412)), (-1, 0, 0), 'Glass', 28, name='eyeglass')
    sides(lambda s: glow(s, 1552, 1734, 418, 458, 1.10))
    sides(lambda s: slab(P((1474, 420), (1540, 418), (1540, 462), (1474, 464)), .2, 'Ember', .04, s * 1.04, name='sight ember'))
    sides(lambda s: slab(P((1204, 346), (1862, 340), (1862, 362), (1204, 368)), .16, 'Pale', .04, s * 1.30, name='sight edge'))
    slab(P((1244, 306), (1860, 306), (1870, 334), (1216, 334)), 1.3, 'Slotted', .08, name='sight ridge')
    for x in range(1280, 1850, 60):
        slab(P((x, 300), (x + 30, 300), (x + 30, 312), (x, 312)), 1.1, 'Slotted', .03, name='ridge tooth')
    lathe([(0, 1.3), (.05, 1.42), (.3, 1.42), (.36, 1.3), (.5, 1.3), (.6, 1.52), (1.9, 1.52), (2.0, 1.4), (2.0, 0)], (X(1864), 0, Z(410)), (1, 0, 0), 'Gun', 32, name='hood')
    cut(kit.PARTS[-1], lathe([(0, 1.08), (1, 1.22)], (X(1864) + 1.4, 0, Z(410)), (1, 0, 0), 'Bore', 32))
    lathe([(0, 1.07), (.05, 1.07), (.15, .6), (.18, 0)], (X(1864) + 1.41, 0, Z(410)), (1, 0, 0), 'Glass', 28, name='lens')
    sides(lambda s: lathe([(0, .5), (.3, .5), (.38, .42), (.38, .2), (.25, .18), (.25, 0)], (X(1318), s * 1.42, Z(420)), (0, s, 0), 'Slotted', 24, name='knob'))
    sides(lambda s: slab(P((1790, 420), (1836, 420), (1836, 462), (1790, 462)), .2, 'Black', .05, s * 1.30, name='sight catch'))


def front():
    # ---- the long fore body: a dark core, a pale drilled rail above and a heavy shoe below, a lit groove between ----
    bar(eight(3.5, Z(884), Z(560), .8), X(1890), X(3090), 'Black', .08, name='core')
    sides(lambda s: [slab(P((a, 594), (b, 592), (b, 652), (a, 654)), .9, 'Veteran', .1, s * 2.0, name='upper rail', steps=2) for a, b in ((1908, 2616), (2630, 3090))])
    for x in list(range(1956, 2600, 74)) + [2690, 2764, 2850, 2936, 3022]:
        sides(lambda s: lathe([(0, .33), (.02, .33), (.02, 0)], (X(x), s * 2.452, Z(622)), (0, s, 0), 'Bore', 16, name='hole'))
        sides(lambda s: lathe([(-.05, .42), (.05, .42), (.05, .32), (0, .32)], (X(x), s * 2.45, Z(622)), (0, s, 0), 'Slotted', 16, name='hole rim'))
    sides(lambda s: slab(P((1908, 656), (3088, 654), (3088, 664), (1908, 666)), .7, 'Veteran', .05, s * 2.06, name='rail lip'))
    for a, b in ((1960, 2100), (2130, 2330), (2360, 2590), (2650, 2790), (2820, 3050)):
        sides(lambda s: slab(P((a, 682), (b, 682), (b - 16, 736), (a + 16, 736)), .26, 'Slotted', .06, s * 1.78, name='groove plate'))
    sides(lambda s: glow(s, 2026, 2222, 756, 796, 1.90, 12))
    sides(lambda s: glow(s, 2236, 2602, 750, 790, 1.90, 12, 20))
    sides(lambda s: slab(P((1962, 760), (2014, 758), (2014, 792), (1962, 794)), .2, 'Ember', .04, s * 1.84, name='front ember'))
    sides(lambda s: slab(P((2880, 752), (3060, 748), (3060, 776), (2880, 780)), .2, 'Ember', .04, s * 1.80, name='front ember'))
    shoe = bar(eight(5.0, Z(888), Z(798), .55), X(1904), X(3076), 'Frame', .12, name='shoe', steps=2)
    cut(shoe, *[slab(P((x, 852), (x + 66, 852), (x + 78, 840), (x + 66, 826), (x, 826), (x - 12, 840)), .7, 'Bore', 0, s * 2.5) for s in (1, -1) for x in range(1990, 3000, 150)])
    slab(P((2612, 588), (2632, 588), (2632, 890), (2612, 890)), 5.2, 'Black', .08, name='seam')
    sides(lambda s: screw((X(1930), s * 2.5, Z(842)), (0, s, 0), .26))
    # ---- the sight rail over it, with the rail bed's bright edge ----
    slab(P((1900, 574), (3084, 566), (3084, 520), (1900, 528)), 2.5, 'Gun', .08, name='rail bed', steps=2)
    sides(lambda s: slab(P((1910, 532), (3060, 524), (3060, 540), (1910, 548)), .16, 'Pale', .04, s * 1.25, name='bed edge'))
    slab(P((1900, 530), (3020, 522), (3020, 484), (1900, 492)), 1.7, 'Black', .05, name='rail stem')
    rail(X(1902), X(3010), Z(452), 'Slotted', 1.05, .6)
    slab(P((2996, 498), (3030, 498), (3048, 462), (3036, 448), (2996, 448)), 2.2, 'Black', .08, name='rail end')


def muzzle():
    # ---- the pale hood over the lit chamber: a toothed roof, a floor, and a block at either end ----
    hood = bar(eight(5.0, Z(806), Z(556), 1.0), X(3078), X(3782), 'Pale', .14, name='hood', steps=2)
    cut(hood, slab(P((3092, 626), (3112, 616), (3706, 616), (3716, 626), (3716, 782), (3092, 782)), 9, 'Bore', 0))
    chamber()
    for a, b in ((612, 662), (750, 786)):     # (dark above and below it, so that no daylight shows through)
        slab(P((3088, a), (3720, a), (3720, b), (3088, b)), 1.2, 'Bore', 0, name='dark')
    for x in (3092, 3300, 3508, 3706):       # (thin black hoops that hold the tube)
        lathe([(0, 1.6), (0, 1.80), (.22, 1.80), (.22, 1.6)], (X(x) - .11, 0, Z(BORE)), (1, 0, 0), 'Black', 32, name='hoop')
    slab(P((3080, 562), (3760, 562), (3732, 520), (3080, 520)), 2.7, 'Veteran', .1, name='roof', steps=2)
    for x in range(3090, 3710, 58):
        slab(P((x, 526), (x + 36, 526), (x + 36, 500), (x, 500)), 2.3, 'Veteran', .06, name='roof tooth')
    sides(lambda s: slab(P((3100, 572), (3740, 572), (3740, 588), (3100, 588)), .16, 'Slotted', .04, s * 1.86, name='roof groove'))
    sides(lambda s: slab(P((3728, 640), (3772, 640), (3772, 690), (3728, 690)), .2, 'Pale', .06, s * 2.5, name='cheek'))
    sides(lambda s: screw((X(3750), s * 2.5, Z(740)), (0, s, 0), .30))
    bar(eight(4.7, Z(800), Z(580), 1.1), X(3780), X(3806), 'Black', .08, name='collar', steps=2)
    c = Z(BORE)
    lathe([(0, 2.25), (.1, 2.36), (2.75, 2.36), (2.8, 2.28), (2.95, 2.28), (3.0, 2.44), (3.75, 2.44), (3.95, 2.26), (3.95, 0)], (X(3800), 0, c), (1, 0, 0), 'Gun', 40, name='muzzle')
    cut(kit.PARTS[-1], lathe([(0, 1.2), (2.5, 1.35), (2.75, 1.62), (4, 1.62)], (X(3800) + 1.2, 0, c), (1, 0, 0), 'Bore', 40))
    lathe([(0, 1.19), (.05, 1.19), (.05, 0)], (X(3800) + 1.21, 0, c), (1, 0, 0), 'Bore', 32, name='bore')
    lathe([(0, .62), (.06, .62), (.16, .3), (.18, 0)], (X(3800) + 1.27, 0, c), (1, 0, 0), 'Core', 24, name='bore light')
    lathe([(0, 2.45), (.02, 2.49), (.7, 2.49), (.72, 2.45)], (X(3800) + 3.03, 0, c), (1, 0, 0), 'Black', 40, name='muzzle ring')
    cut(kit.PARTS[-1], lathe([(-1, 2.3), (2, 2.3)], (X(3800) + 3.0, 0, c), (1, 0, 0), 'Black', 40))
    for k in range(6):
        a = math.tau * (k + .5) / 6
        slab([(X(3800) + .7, -.22), (X(3800) + 2.2, -.22), (X(3800) + 2.2, .22), (X(3800) + .7, .22)], .3, 'Bore', .04, 2.32, name='vent')
        o = kit.PARTS[-1]
        from mathutils import Matrix
        o.data.transform(Matrix.Translation((0, 0, c)) @ Matrix.Rotation(a, 4, 'X'))


def under():
    # ---- the second barrel, its brass-nosed end, and the toothed shoe his left hand holds ----
    u = Z(UNDER)
    lathe([(0, .92), (.05, .98), (18.0, .98), (18.0, 0)], (X(3010), 0, u), (1, 0, 0), 'Can', 28, name='second barrel')
    sides(lambda s: lathe([(0, .26), (9.6, .26), (9.6, 0)], (X(3320), s * .95, Z(900)), (1, 0, 0), 'Steel', 14, name='rod'))
    lathe([(0, 1.0), (.1, 1.2), (5.2, 1.2), (5.3, 1.08)], (X(3678), 0, Z(912)), (1, 0, 0), 'Brass', 32, name='nose')
    lathe([(0, 1.12), (.05, 1.32), (1.0, 1.32), (1.15, 1.18), (1.15, 0)], (X(3880), 0, Z(900)), (1, 0, 0), 'Black', 32, name='nose ring')
    cut(kit.PARTS[-1], lathe([(-.9, .56), (2, .56)], (X(3880) + 1.0, 0, Z(900)), (1, 0, 0), 'Bore', 28))
    slab(P((3060, 800), (3780, 800), (3780, 850), (3690, 876), (3340, 884), (3060, 884)), 2.6, 'Gun', .1, name='spine', steps=2)
    slab(P((3780, 800), (3880, 806), (3880, 862), (3780, 872)), 1.8, 'Black', .1, name='nose hanger')
    sides(lambda s: lathe([(0, .74), (.3, .74), (.4, .62), (.4, .34), (.25, .3), (.25, 0)], (X(3104), s * 1.42, Z(836)), (0, s, 0), 'Brass', 28, name='brass bolt'))
    sides(lambda s: slab(P((3150, 836), (3230, 836), (3230, 850), (3150, 850)), .16, 'Pale', .03, s * 1.3, name='spine mark'))
    sides(lambda s: screw((X(3440), s * 1.3, Z(842)), (0, s, 0), .22))
    slab(P((2180, 884), (3300, 884), (3334, 920), (3334, 986), (2960, 996), (2330, 990), (2200, 930)), 2.9, 'Slotted', .16, name='fore grip', steps=2)
    for k in range(22):     # (teeth along its underside, where the fingers go)
        x = 2350 + k * 44
        slab(P((x, 984), (x + 24, 984), (x + 24, 1012), (x, 1012)), 2.5, 'Black', .06, name='grip tooth')
    sides(lambda s: slab(P((2400, 910), (3240, 910), (3270, 936), (3240, 962), (2400, 962), (2370, 936)), .3, 'Grip', .08, s * 1.45, name='grip pad'))
    for x in (2300, 3300):
        sides(lambda s: screw((X(x), s * 1.45, Z(936)), (0, s, 0), .26))


def grip():
    ring(P((1800, 900), (1800, 950), (1782, 984), (1750, 996), (1590, 996), (1530, 990), (1498, 966), (1486, 930), (1482, 900)), 1.5, .34, 'Gun', .08, name='guard')
    slab(P((1606, 896), (1648, 896), (1646, 918), (1632, 942), (1632, 968), (1614, 968), (1604, 940), (1608, 918)), .8, 'Black', .09, bone='Trigger', name='trigger')
    rings = []
    for t, f, b, half in ((0, 1474, 1290, 1.45), (.07, 1462, 1282, 1.52), (.2, 1440, 1262, 1.6), (.4, 1408, 1226, 1.66), (.6, 1378, 1190, 1.66), (.8, 1352, 1156, 1.68), (.94, 1334, 1132, 1.68), (1, 1326, 1130, 1.58)):
        cx, a = (f + b) / 2, (f - b) / 2 / DOT
        rings.append([(X(cx) + math.copysign(abs(math.cos(u)) ** .68, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .68, math.sin(u)) * half, Z(896 + 400 * t - (14 * math.cos(u) if t > .5 else 0))) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Grip', name='grip', bevel=.07)
    sides(lambda s: slab(P((1320, 970), (1404, 970), (1412, 990), (1372, 1100), (1336, 1228), (1320, 1242), (1204, 1242), (1194, 1224), (1240, 1100), (1296, 990)), .22, 'Slotted', .07, s * 1.60, name='grip plate'))
    slab(P((1124, 1296), (1328, 1274), (1332, 1296), (1322, 1308), (1136, 1320), (1124, 1312)), 3.0, 'Gun', .1, name='grip foot')


def build():
    stock()
    receiver()
    sight()
    front()
    muzzle()
    under()
    grip()


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(1628), 0, Z(902)),
    'Magazine': (X(1960), 0, Z(1000)),
    'Muzzle': (X(3800) + 4.0, 0, Z(BORE)),
    'Muzzle2': (X(3880) + 1.2, 0, Z(900)),
    'Shell': (X(1735), -2.1, Z(670)),
    'LeftHand': (X(2720), 0, Z(1000)),
}
