# 09 MEDIC: the short white rifle that carries three vials of medicine where its magazine would be. Everything that shows on
# the owner's concept sheet is traced from it: the numbers below are dots of that picture turned level and enlarged (16 to
# one of the sheet's own), and 48.3 of them make a centimetre, which comes from her height (178 cm). Her hands hide the
# grip, the trigger and the underside of the front, and the sheet does not show the left side: those are our own.
import math

from kit import PARTS, bar, box, cut, eight, lathe, loft, rail, ring, screw, slab

DOT = 48.3
HAND, BORE = (1130, 810), 480       # where the palm is, and the height of the barrel's middle
LIGHTER = (.60, .47, .40)
SPARE = ('Root', 'Magazine', 'Trigger')       # (from afar the vials stay whole: thinned, their light broke up)
VIALS = (1697, 1857, 2015)


def X(px):
    return (px - HAND[0]) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def P(*points):
    return [(X(a), Z(b)) for a, b in points]


def sides(make):
    for s in (1, -1):
        make(s)


def stand(x, z):
    """Turns the last piece, made lying along x from 0, to stand up at x and z."""
    for v in PARTS[-1].data.vertices:
        a, y, b = v.co
        v.co = (x + b, y, z + a)
    PARTS[-1].data.flip_normals()


def build():
    along, up = (1, 0, 0), (0, 0, 1)
    # ---- the stock: a white comb, an open frame down to the toe, a thick black butt ----
    slab(P((26, 408), (38, 396), (112, 396), (112, 520), (136, 640), (170, 920), (92, 928), (76, 910), (52, 640), (28, 500)), 3.3, 'Black', .16, name='butt', steps=2)
    for k in range(9):
        t = k / 8
        sides(lambda s: slab(P((44 + 46 * t, 452 + 420 * t), (106 + 40 * t, 452 + 420 * t), (106 + 40 * t, 438 + 420 * t), (44 + 46 * t, 438 + 420 * t)), .12, 'Matte', .03, s * 1.65, name='rib'))
    comb = bar(eight(2.9, Z(542), Z(384), .62), X(110), X(690), 'White', .1, name='comb', steps=2)
    cut(comb, *[box((X(205), s * 1.45 - .1, Z(505)), (X(625), s * 1.45 + .1, Z(492)), 'White', 0) for s in (1, -1)],
        slab(P((622, 560), (700, 560), (700, 486)), 5, 'White', 0))
    frame = slab(P((116, 520), (452, 520), (462, 570), (464, 776), (440, 786), (318, 806), (250, 838), (232, 868), (228, 926), (170, 930), (150, 760), (136, 640)), 1.9, 'White', .12, name='frame', steps=2)
    cut(frame, slab(P((268, 588), (414, 584), (434, 602), (436, 690), (424, 722), (398, 736), (262, 748), (246, 730), (246, 610)), 4, 'White', 0),
        slab(P((206, 764), (246, 786), (244, 800), (206, 846)), 4, 'White', 0))
    slab(P((126, 548), (180, 548), (216, 900), (180, 926), (166, 900)), 2.4, 'White', .1, name='heel', steps=2)
    sides(lambda s: screw((X(182), s * 1.18, Z(578)), (0, s, 0), .24))
    sides(lambda s: screw((X(428), s * .93, Z(742)), (0, s, 0), .2))
    # ---- the black sleeve and tube it slides on ----
    tube = [(math.cos(a) * 1.18, Z(480) + math.sin(a) * 1.35) for a in [math.tau * k / 28 for k in range(28)]]
    bar(tube, X(660), X(940), 'Black', .05, name='tube')
    bar(eight(2.7, Z(500), Z(392), .5), X(676), X(708), 'Black', .06, name='collar')
    slab(P((464, 536), (700, 536), (700, 580), (640, 580), (480, 562)), 1.5, 'Black', .1, name='release', steps=2)
    # ---- the back of the body: a white block round the tube, square hole and groove as painted ----
    rear = bar(eight(2.9, Z(576), Z(400), .45), X(706), X(930), 'White', .09, name='rear', steps=2)
    cut(rear, *[box((X(700), s * 1.45 - .08, Z(496)), (X(912), s * 1.45 + .08, Z(484)), 'White', 0) for s in (1, -1)],
        *[box((X(846), s * 1.45 - .22, Z(490)), (X(896), s * 1.45 + .22, Z(444)), 'White', 0) for s in (1, -1)])
    sides(lambda s: box((X(847), s * 1.25 - .03, Z(489)), (X(895), s * 1.25 + .03, Z(445)), 'Bore', 0, name='hole'))
    # ---- the upper body ----
    upper = slab(P((904, 332), (1052, 322), (1066, 306), (1532, 306), (1532, 516), (904, 520)), 3.3, 'White', .11, name='upper', steps=2)
    cut(upper, *[slab(P((1176, 402), (1306, 402), (1266, 490), (1140, 490)), .7, 'White', 0, s * 1.65) for s in (1, -1)])
    sides(lambda s: slab(P((1064, 367), (1526, 367), (1526, 362), (1064, 362)), .04, 'Slotted', 0, s * 1.65, name='line'))
    sides(lambda s: slab(P((1008, 500), (1016, 500), (984, 440), (976, 440)), .04, 'Slotted', 0, s * 1.65, name='line'))
    slab(P((1178, 404), (1300, 404), (1262, 488), (1142, 488)), 2.68, 'Bore', 0, name='window')
    slab(P((1206, 470), (1262, 470), (1282, 424), (1226, 424)), .1, 'Black', .03, -1.36, name='bolt')
    sides(lambda s: lathe([(0, .44), (.05, .44), (.05, 0)], (X(1012), s * 1.65, Z(354)), (0, s, 0), 'Black', 20, name='pin'))
    sides(lambda s: slab(P((982, 436), (1062, 436), (1062, 428), (982, 428)), .06, 'Black', 0, s * 1.65, name='line'))
    sides(lambda s: slab(P((978, 500), (988, 500), (988, 446), (978, 446)), .06, 'Black', 0, s * 1.65, name='line'))
    slab(P((1012, 550), (1522, 550), (1522, 508), (1012, 508)), 2.9, 'Slotted', .05, name='band')
    # the white riser on top of it
    slab(P((1066, 312), (1328, 312), (1332, 280), (1306, 252), (1090, 250), (1066, 268)), 1.9, 'White', .1, name='riser', steps=2)
    sides(lambda s: lathe([(0, .33), (.04, .33), (.04, 0)], (X(1098), s * .95, Z(284)), (0, s, 0), 'Black', 18, name='pin'))
    sides(lambda s: screw((X(1262), s * .95, Z(282)), (0, s, 0), .2))
    # ---- the lower body, its corner cut away over the hand ----
    slab(P((906, 516), (1520, 516), (1540, 664), (1524, 676), (1142, 686), (1092, 612), (1040, 566), (930, 580), (906, 566)), 3.0, 'White', .11, name='lower', steps=2)
    sides(lambda s: slab(P((1204, 660), (1516, 652), (1504, 562), (1204, 562)), .12, 'White', .05, s * 1.52, name='panel'))
    for x, y, r in ((1150, 600, .36), (1318, 606, .30), (1376, 606, .52)):
        sides(lambda s: lathe([(0, r), (.05, r), (.05, r * .72), (.0, r * .66), (0, 0)], (X(x), s * (1.5 if x == 1150 else 1.58), Z(y)), (0, s, 0), 'Black', 22, name='pin'))
    slab(P((1420, 620), (1470, 620), (1470, 590), (1420, 590)), .2, 'Black', .05, 1.6, name='catch')
    # ---- the white front, eight-sided, with a deep block at its nose ----
    guard = bar(eight(3.9, Z(560), Z(300), 1.15), X(1536), X(2546), 'White', .11, name='front', steps=2)
    tools = [box((X(1500), -3, Z(620)), (X(2300), 3, Z(474)), 'White', 0)]
    for s in (1, -1):
        for a, b in ((2328, 2386), (2396, 2438), (2458, 2514)):
            tools.append(slab(P((a + 8, 522), (b - 8, 522), (b, 512), (b, 488), (b - 8, 478), (a + 8, 478), (a, 488), (a, 512)), 1.0, 'White', 0, s * 1.95))
    cut(guard, *tools)
    slab(P((2320, 526), (2522, 526), (2522, 474), (2320, 474)), 3.1, 'Bore', 0, name='dark')
    nose = slab(P((2300, 470), (2546, 470), (2546, 562), (2534, 574), (2312, 574), (2300, 562)), 3.55, 'White', .1, name='nose', steps=2)
    cut(nose, *[t for t in [slab(P((a, 522), (b, 522), (b, 478), (a, 478)), 9, 'White', 0) for a, b in ((2328, 2386), (2396, 2438), (2458, 2514))]])
    # its seam, the slots on its upper slope, and the marks: strokes, not words
    slope = 1.95 - .575
    for a, b in ((2362, 2388), (2424, 2446), (2454, 2476), (2482, 2502)):
        sides(lambda s: slab(P((a, 350), (b, 350), (b, 336), (a, 336)), .1, 'Bore', 0, s * (1.95 - 1.15 + 1.15 * (343 - 300) / 55.5), name='slot'))
    for a, b, lo, hi in ((1800, 1812, 428, 388), (1816, 1834, 396, 388), (1816, 1830, 428, 420), (1866, 1874, 424, 392), (1936, 1950, 428, 408), (1956, 1968, 428, 392), (1984, 2014, 396, 388), (1984, 1994, 426, 404), (2006, 2014, 426, 404), (2244, 2256, 428, 404)):
        sides(lambda s: box((X(a), s * 1.95 - .02, Z(lo)), (X(b), s * 1.95 + .02, Z(hi)), 'Slotted', 0, name='stroke'))
    for x in (2394, 2446):      # the company's two strokes, grey on white
        sides(lambda s: slab(P((x, 444), (x + 16, 444), (x + 34, 388), (x + 18, 388)), .05, 'Slotted', 0, s * 1.95, name='mark'))
    sides(lambda s: slab(P((1626, 392), (1638, 392), (1658, 432), (1646, 432)), .05, 'Slotted', 0, s * 1.95, name='nick'))
    for x, y in ((1568, 440), (2280, 440), (2530, 400)):
        sides(lambda s: screw((X(x), s * 1.95, Z(y)), (0, s, 0), .17))
    # ---- the rail on top, dark and then pale over the nose ----
    slab(P((1336, 312), (2550, 312), (2550, 292), (1336, 292)), 1.8, 'Matte', .05, name='railbed')
    rail(X(1372), X(2280), Z(268), 'Black', 1.0, .55)
    rail(X(2296), X(2548), Z(254), 'Slotted', 1.0, .55)
    slab(P((2292, 300), (2550, 300), (2550, 278), (2292, 278)), 1.7, 'Slotted', .05, name='railbed2')
    slab(P((2552, 388), (2616, 388), (2620, 330), (2604, 306), (2560, 306), (2552, 320)), 1.7, 'Black', .1, name='foresight', steps=2)
    # ---- the black frame under it ----
    keel = slab(P((1524, 552), (1540, 474), (2304, 466), (2304, 566), (2110, 580), (1524, 580)), 3.2, 'Matte', .1, name='keel', steps=2)
    cut(keel, *[slab(P((2112, 552), (2292, 544), (2292, 500), (2112, 506)), .5, 'Matte', 0, s * 1.6) for s in (1, -1)])
    sides(lambda s: slab(P((1552, 490), (2290, 482), (2290, 474), (1552, 482)), .1, 'Black', .02, s * 1.62, name='keelline'))
    sides(lambda s: screw((X(2090), s * 1.6, Z(528)), (0, s, 0), .22))
    slab(P((2190, 566), (2588, 566), (2588, 718), (2560, 734), (2500, 720), (2440, 672), (2230, 664), (2190, 640)), 3.0, 'Black', .16, name='handstop', steps=2)
    for k in range(5):
        sides(lambda s: slab(P((2236 + k * 40, 648), (2252 + k * 40, 648), (2252 + k * 40, 590), (2236 + k * 40, 590)), .1, 'Matte', .03, s * 1.5, name='stopline'))
    # ---- the barrel with its thick ported muzzle, and the rod under it ----
    lathe([(0, 1.3), (1.9, 1.3), (1.9, 0)], (X(2530), 0, Z(BORE)), along, 'Can', 32, name='barrel')
    r = 1.94
    muzzle = lathe([(0, 1.3), (.1, r - .12), (.35, r), (.9, r), (1.0, r - .1), (1.25, r - .1), (1.35, r), (6.35, r), (6.45, r - .1), (6.6, r - .1), (6.7, r + .02), (7.25, r + .02), (7.42, r - .16), (7.42, 1.42), (7.2, 1.3), (6.2, 1.2), (6.2, 0)], (X(2562), 0, Z(BORE)), along, 'Can', 44, name='muzzle')
    slots = []
    for a in (.25, .5, .75, 1.25, 1.5):
        for k in range(4):
            y, z = math.cos(a * math.pi) * r, math.sin(a * math.pi) * r
            x = X(2562) + 1.75 + k * 1.12
            slots.append(lathe([(-.5, .2), (.5, .2)], (x, y, Z(BORE) + z), (0, y, z), 'Can', 12))
            slots.append(lathe([(-.5, .2), (.5, .2)], (x + .3, y, Z(BORE) + z), (0, y, z), 'Can', 12))
    for t in slots:
        cut(muzzle, t)
    lathe([(0, .62), (.03, .62), (.03, 0)], (X(2562) + 6.2, 0, Z(BORE)), along, 'Bore', 24, name='bore')
    lathe([(0, .42), (2.8, .42), (2.88, .34), (2.88, 0)], (X(2586), 0, Z(615)), along, 'Black', 18, name='rod')
    # ---- the rack of three vials: all of it drops out, and each one can be drawn from it ----
    B = dict(bone='Magazine')
    slab(P((1562, 566), (2128, 566), (2136, 600), (2136, 1010), (2118, 1042), (2084, 1056), (1624, 1066), (1590, 1050), (1572, 1010)), .7, 'Black', .1, .75, name='rackback', steps=2, **B)
    slab(P((1560, 560), (2130, 560), (2130, 604), (1560, 604)), 2.7, 'Black', .1, name='racktop', steps=2, **B)
    slab(P((1590, 1012), (2122, 1006), (2112, 1040), (2084, 1056), (1624, 1066), (1596, 1048)), 2.7, 'Black', .14, name='rackfoot', steps=2, **B)
    for a, b in ((1564, 1622), (2092, 2138)):
        slab(P((a, 580), (b, 580), (b, 1030), (a + (18 if a < 1600 else 0), 1030)), 2.5, 'Black', .12, name='rackend', steps=2, **B)
    for x in (1777, 1936):
        slab(P((x - 13, 590), (x + 13, 590), (x + 13, 1030), (x - 13, 1030)), 1.3, 'Black', .08, .1, name='rackbar', **B)
    for k, x in enumerate(VIALS):
        V, at = dict(bone=f'Vial{k + 1}'), (X(x), -.42, 0)
        c = lambda z: (at[0], at[1], Z(z))
        lathe([(0, 0), (0, .82), (.06, .92), (.42, .92), (.5, .84), (.5, 0)], c(1012), up, 'Steel', 18, name='vialfoot', **V)
        lathe([(0, 0), (0, .98), (.12, 1.06), (5.42, 1.06), (5.62, .92), (5.75, .66), (5.75, 0)], c(990), up, 'Teal', 24, name='vial', **V)
        for a, w, lo, hi in ((-116, 13, .35, 5.2), (-62, 4, .5, 4.6), (64, 13, .35, 5.2)):      # the light standing in the glass
            arc = [math.radians(a + w * (i / 4 - .5) * 2) for i in range(5)]
            bar([(at[1] + math.sin(q) * 1.075, math.cos(q) * 1.075) for q in arc] + [(at[1] + math.sin(q) * 1.02, math.cos(q) * 1.02) for q in arc[::-1]], 0, hi - lo, 'Gleam', 0, name='gleam', **V)
            stand(at[0], Z(990) + lo)
        lathe([(0, 1.05), (.02, 1.10), (.22, 1.10), (.24, 1.05)], c(978), up, 'Steel', 24, name='vialband', **V)
        lathe([(0, .9), (.05, 1.0), (.30, 1.0), (.36, .74), (1.3, .7), (1.36, .84), (1.95, .84), (2.02, .74), (2.02, 0)], c(716), up, 'Steel', 18, name='vialneck', **V)
        lathe([(0, .76), (.04, .9), (.62, .9), (.66, .76)], c(652), up, 'Black', 18, name='vialring', **V)
        lathe([(0, .62), (.02, .68), (.66, .68), (.74, .58), (.74, 0)], c(618), up, 'Plate', 14, name='vialcap', **V)
    # ---- the short sight, dark, on its own foot ----
    c = Z(148)
    lathe([(0, 1.12), (.08, 1.26), (.7, 1.3), (.8, 1.22), (1.0, 1.22), (1.1, 1.3), (4.6, 1.3), (4.7, 1.22), (4.9, 1.22), (5.0, 1.32), (5.75, 1.32), (5.88, 1.2), (5.88, 1.05), (5.5, 1.0), (5.5, 0)], (X(1162), 0, c), along, 'Black', 36, name='sight')
    lathe([(0, 1.1), (.03, 1.1), (.03, 0)], (X(1162) + .02, 0, c), (-1, 0, 0), 'Glass', 30, name='eyeglass')
    lathe([(0, .98), (.02, .98), (.10, .5), (.12, 0)], (X(1162) + 5.5, 0, c), along, 'Glass', 30, name='lens')
    slab(P((1196, 262), (1400, 262), (1392, 232), (1372, 190), (1222, 190), (1204, 232)), 1.5, 'Black', .1, name='sightfoot', steps=2)
    sides(lambda s: screw((X(1300), s * .75, Z(232)), (0, s, 0), .26, 'Steel'))
    lathe([(0, .5), (.35, .5), (.42, .42), (.42, 0)], (X(1300), 0, c + 1.25), up, 'Black', 22, name='dial')
    slab(P((1330, 300), (1400, 300), (1400, 256), (1330, 256)), 1.5, 'Black', .06, name='sightstep')
    # ---- the slim tube with its yellow label: on the far side of the rail, clear of the sight ----
    at = (X(1640), 1.75, Z(203))
    lathe([(0, .5), (.1, .62), (.75, .72), (.85, .98), (3.55, .98), (3.62, 1.06), (3.66, 1.06), (3.66, 0)], at, along, 'Black', 30, name='lamp')
    lathe([(0, 1.12), (.05, 1.17), (4.85, 1.17), (4.9, 1.12)], (at[0] + 3.64, at[1], at[2]), along, 'Amber', 34, name='label')
    for k, (a, w) in enumerate(((.5, .12), (.8, .12), (4.2, .16))):       # what is printed on it
        lathe([(0, 1.172), (.01, 1.182), (w - .01, 1.182), (w, 1.172)], (at[0] + 3.64 + a, at[1], at[2]), along, 'Matte', 34, name='print')
    lathe([(0, 1.1), (.05, 1.2), (.8, 1.2), (.86, 1.12), (1.05, 1.12), (1.12, 1.22), (2.95, 1.22), (3.05, 1.1), (3.1, .84), (3.85, .84), (3.92, .74), (3.7, .62), (3.7, 0)], (at[0] + 8.54, at[1], at[2]), along, 'Black', 34, name='lamphead')
    lathe([(0, .63), (.02, .63), (.06, 0)], (at[0] + 8.54 + 3.7, at[1], at[2]), along, 'Glass', 22, name='lampglass')
    for x in (1730, 2110):
        lathe([(0, 1.02), (.05, 1.3), (.75, 1.3), (.8, 1.02)], (X(x), at[1], at[2]), along, 'Black', 30, name='lampclamp')
        box((X(x) + .02, .1, Z(300)), (X(x) + .78, 1.9, Z(236)), 'Black', .08, name='lampfoot')
    # ---- hidden by her hands: the guard (its front corner shows), the trigger, the grip ----
    ring(P((1532, 676), (1546, 730), (1558, 800), (1552, 838), (1528, 850), (1400, 856), (1300, 850), (1262, 826), (1250, 780), (1246, 682)), 1.15, .32, 'White', .08, name='guard')
    slab(P((1376, 676), (1420, 676), (1416, 706), (1400, 740), (1404, 778), (1384, 784), (1370, 742), (1374, 706)), .7, 'Black', .08, bone='Trigger', name='trigger', steps=2)
    rings = []
    for z, b, f, half in ((680, 1092, 1262, 1.2), (712, 1086, 1262, 1.3), (780, 1064, 1246, 1.38), (870, 1030, 1216, 1.44), (960, 994, 1186, 1.44), (1050, 966, 1164, 1.46), (1110, 950, 1158, 1.5), (1140, 946, 1158, 1.42)):
        cx, a = X((f + b) / 2), (f - b) / 2 / DOT
        rings.append([(cx + math.copysign(abs(math.cos(u)) ** .68, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .68, math.sin(u)) * half, Z(z)) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Stock', name='grip', bevel=.06)
    sides(lambda s: slab(P((1106, 750), (1212, 750), (1220, 764), (1176, 936), (1146, 1070), (1132, 1082), (1000, 1082), (990, 1068), (1024, 936), (1092, 764)), .2, 'Grip', .07, s * 1.40, name='gripplate'))
    slab(P((938, 1136), (1160, 1136), (1168, 1156), (1158, 1166), (946, 1166), (936, 1156)), 2.8, 'Black', .09, name='gripfoot')


def coarser(p, level):
    return p


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(1396), 0, Z(680)),
    'Magazine': (X(1850), 0, Z(566)),
    'Vial1': (X(VIALS[0]), -.42, Z(850)),
    'Vial2': (X(VIALS[1]), -.42, Z(850)),
    'Vial3': (X(VIALS[2]), -.42, Z(850)),
    'Muzzle': (X(2562) + 7.5, 0, Z(BORE)),
    'Shell': (X(1222), -1.7, Z(446)),
    'Light': (X(1640) + 12.6, 1.75, Z(203)),
    'LeftHand': (X(2330), 0, Z(668)),
}
PARENTS = {'Vial1': 'Magazine', 'Vial2': 'Magazine', 'Vial3': 'Magazine'}
