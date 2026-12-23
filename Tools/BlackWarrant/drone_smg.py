# 10 DRONE OPERATOR: the stubby submachine gun, with a pink star lit on its sight. Everything that shows on the owner's
# concept sheet is traced from it: the numbers below are dots of that picture turned level and enlarged (16 to one of the
# sheet's own), and 46.4 of them make a centimetre, which comes from his height (183 cm). His hand hides the grip and the
# trigger, no magazine shows (so it goes up inside the grip), and the left side is not on the sheet: those are our own.
import math

from kit import bar, box, cut, eight, lathe, loft, rail, ring, screw, slab

DOT = 46.4
HAND, BORE = (1420, 1100), 843      # where the palm is, and the height of the barrel's middle
LIGHTER = (.55, .42, .33)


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
    along = (1, 0, 0)
    # ---- the butt: a flat dark plate across the end ----
    slab(P((466, 716), (480, 696), (560, 696), (576, 712), (578, 972), (566, 990), (500, 992), (482, 976)), 3.6, 'Black', .14, name='butt', steps=2)
    slab(P((458, 860), (474, 860), (490, 970), (478, 970)), 2.6, 'Matte', .05, name='pad')
    for k in range(5):
        sides(lambda s: box((X(496), s * 1.8 - .05, Z(746 + k * 48)), (X(556), s * 1.8 + .05, Z(732 + k * 48)), 'Matte', .03, name='rib'))
    # ---- the stock: a deep dark beam, two long grooves, a small light near its end ----
    stock = bar(eight(2.9, Z(902), Z(704), .55), X(570), X(1122), 'Gun', .1, name='stock', steps=2)
    cut(stock, *[box((X(600), s * 1.45 - .12, Z(y + 9)), (X(1010), s * 1.45 + .12, Z(y - 9)), 'Gun', 0) for y in (812, 846) for s in (1, -1)],
        slab(P((600, 930), (640, 890), (820, 886), (900, 930)), 5, 'Gun', 0))
    sides(lambda s: slab(P((622, 766), (680, 766), (680, 734), (622, 734)), .1, 'Black', .03, s * 1.45, name='lightbed'))
    sides(lambda s: slab(P((632, 759), (670, 759), (670, 741), (632, 741)), .1, 'Lamp', .02, s * 1.48, name='stocklight'))
    sides(lambda s: slab(P((586, 888), (620, 888), (650, 880), (1010, 880), (1010, 862), (586, 862)), .14, 'Plate', .04, s * 1.45, name='stockstripe'))
    slab(P((1012, 906), (1126, 912), (1126, 826), (1012, 826)), 3.15, 'Slotted', .1, name='latch', steps=2)
    sides(lambda s: screw((X(1052), s * 1.57, Z(872)), (0, s, 0), .26, 'Steel'))
    sides(lambda s: slab(P((730, 792), (1100, 792), (1100, 786), (730, 786)), .06, 'Slotted', 0, s * 1.45, name='line'))
    bar(eight(2.6, Z(906), Z(676), .6), X(1116), X(1152), 'Black', .06, name='gap')
    # ---- the back of the body: pale, much handled ----
    rear = bar(eight(3.4, Z(906), Z(664), .7), X(1146), X(1330), 'Plate', .12, name='rear', steps=2)
    cut(rear, *[slab(P((1188, 850), (1282, 850), (1282, 832), (1188, 832)), .24, 'Plate', 0, s * 1.7) for s in (1, -1)])
    sides(lambda s: screw((X(1178), s * 1.7, Z(784)), (0, s, 0), .24))
    sides(lambda s: slab(P((1200, 800), (1300, 800), (1300, 762), (1216, 762)), .12, 'Slotted', .04, s * 1.72, name='plate'))
    # ---- the body ----
    slab(P((1310, 912), (1726, 908), (1726, 772), (1664, 796), (1310, 796)), 3.2, 'Slotted', .12, name='body', steps=2)
    sides(lambda s: slab(P((1200, 910), (1710, 906), (1710, 866), (1200, 872)), .16, 'Plate', .06, s * 1.66, name='edge'))
    sides(lambda s: slab(P((1330, 846), (1700, 842), (1700, 830), (1330, 834)), .08, 'Black', .02, s * 1.60, name='line'))
    slab(P((1452, 828), (1602, 826), (1602, 806), (1452, 808)), .14, 'Bore', 0, -1.58, name='port')
    slab(P((1460, 826), (1560, 824), (1560, 809), (1460, 811)), .12, 'Steel', .03, -1.62, name='bolt')
    slab(P((1180, 980), (1212, 906), (1760, 900), (1990, 906), (1990, 942), (1850, 958), (1836, 984), (1300, 990), (1200, 1004)), 2.8, 'Gun', .12, name='lower', steps=2)
    sides(lambda s: slab(P((1470, 972), (1806, 966), (1806, 926), (1470, 930)), .12, 'Gun', .05, s * 1.42, name='lowerplate'))
    for x, y, r in ((1236, 950, .26), (1500, 950, .18), (1780, 946, .18), (1690, 886, .16), (1350, 890, .16)):
        sides(lambda s: screw((X(x), s * (1.73 if y < 900 else 1.4 if x == 1236 else 1.47), Z(y)), (0, s, 0), r))
    sides(lambda s: lathe([(0, .36), (.16, .36), (.22, .3), (.22, 0)], (X(1330), s * 1.38, Z(950)), (0, s, 0), 'Black', 20, name='switch'))
    sides(lambda s: slab(P((1318, 944), (1334, 962), (1396, 950), (1390, 934)), .16, 'Black', .05, s * 1.60, name='lever'))
    # ---- the front: two pale bands with a dark channel between them ----
    slab(P((1700, 962), (1700, 796), (2482, 796), (2482, 962)), 2.7, 'Black', .08, name='core')
    slab(P((1690, 858), (1690, 790), (1740, 768), (2004, 766), (2016, 798), (2474, 798), (2474, 852)), 3.5, 'Slotted', .13, name='upperband', steps=2)
    low = slab(P((1722, 948), (1734, 898), (2474, 898), (2474, 948)), 3.5, 'Plate', .13, name='lowerband', steps=2)
    cut(low, *[slab(P((x, 960), (x + 18, 960), (x + 10, 928), (x + 4, 928)), .6, 'Plate', 0, s * 1.75) for x in (1960, 2030, 2140, 2290, 2380) for s in (1, -1)])
    sides(lambda s: slab(P((1748, 890), (2464, 890), (2464, 862), (1748, 862)), .1, 'Bore', 0, s * 1.36, name='channel'))
    slab(P((1990, 984), (2010, 940), (2480, 940), (2480, 984), (2466, 992), (2006, 992)), 2.7, 'Gun', .1, name='under', steps=2)
    for x in (1762, 2446):
        sides(lambda s: screw((X(x), s * 1.75, Z(826)), (0, s, 0), .2))
    # the light bar in its dark housing
    slab(P((1712, 776), (1740, 704), (1984, 704), (2004, 776)), 2.5, 'Black', .12, name='lighthouse', steps=2)
    sides(lambda s: slab(P((1754, 750), (1962, 750), (1968, 736), (1962, 722), (1754, 722), (1748, 736)), .14, 'Lamp', .03, s * 1.27, name='lightbar'))
    # the black block along the top of the front, slotted, with a short rail on it
    block = slab(P((1996, 806), (1996, 728), (2486, 728), (2486, 806)), 2.5, 'Black', .1, name='block', steps=2)
    cut(block, *[slab(P((x, 788), (x + 34, 788), (x + 40, 776), (x + 34, 764), (x, 764), (x - 6, 776)), .5, 'Black', 0, s * 1.25) for x in (2030, 2100, 2170, 2240, 2310, 2380, 2440) for s in (1, -1)])
    rail(X(2002), X(2478), Z(701), 'Black', 1.0, .55)
    # the thick dark cap, and the muzzle
    bar(eight(3.7, Z(990), Z(700), .95), X(2470), X(2518), 'Black', .16, name='cap', steps=2)
    c = Z(BORE)
    lathe([(0, 1.35), (.3, 1.3), (1.2, 1.02), (1.5, 1.02), (1.5, 0)], (X(2514), 0, c), along, 'Can', 32, name='neck')
    muzzle = lathe([(0, 1.0), (.1, 1.2), (.45, 1.56), (4.5, 1.56), (4.6, 1.46), (4.75, 1.40), (6.6, 1.40), (6.72, 1.28), (6.72, .78), (6.55, .68), (6.55, .44), (5.0, .44), (5.0, 0)], (X(2576), 0, c), along, 'Can', 36, name='muzzle')
    cut(muzzle, *[box((X(2576) + 1.0 + k * 1.15, s * 1.56 - .16, c - .16), (X(2576) + 1.75 + k * 1.15, s * 1.56 + .16, c + .16), 'Can', 0) for k in range(3) for s in (1, -1)])
    lathe([(0, .435), (.02, .435), (.02, 0)], (X(2576) + 5.02, 0, c), along, 'Bore', 20, name='bore')
    # ---- the angled stub under the front that his left hand would take ----
    slab(P((2098, 984), (2262, 984), (2338, 1106), (2200, 1106), (2186, 1096)), 2.5, 'Plate', .14, name='stub', steps=2)
    slab(P((2230, 984), (2376, 984), (2362, 1096), (2348, 1106), (2314, 1106)), 2.36, 'Black', .12, name='stubfront', steps=2)
    # ---- the sight: a dark foot, a pale step, and the box with the star lit on it ----
    slab(P((1312, 800), (1350, 722), (1400, 742), (1424, 690), (1572, 690), (1604, 716), (1648, 800)), 2.4, 'Black', .12, name='sightfoot', steps=2)
    sides(lambda s: slab(P((1412, 740), (1440, 696), (1570, 696), (1594, 736), (1628, 792), (1604, 792), (1572, 736)), .16, 'Slotted', .05, s * 1.22, name='sightstep'))
    sides(lambda s: screw((X(1494), s * 1.2, Z(766)), (0, s, 0), .3, 'Steel'))
    house = slab(P((1412, 700), (1412, 560), (1426, 546), (1570, 546), (1584, 560), (1584, 700)), 2.7, 'Slotted', .12, name='sight', steps=2)
    cut(house, box((X(1380), -.95, Z(676)), (X(1620), .95, Z(566)), 'Black', 0))
    for x in (1432, 1560):
        box((X(x), -.96, Z(677)), (X(x + 5), .96, Z(565)), 'Glass', 0, name='sightglass')
    sides(lambda s: slab(P((1428, 672), (1568, 672), (1568, 562), (1428, 562)), .1, 'Black', .04, s * 1.35, name='starbed'))
    a, b, c = 19, 47, 7
    star = [(-c, -b), (c, -b), (a, -a), (b, -c), (b, c), (a, a), (c, b), (-c, b), (-a, a), (-b, c), (-b, -c), (-a, -a)]
    sides(lambda s: slab(P(*[(1498 + u * 1.12, 616 + v) for u, v in star][::-1]), .1, 'Lamp', 0, s * 1.40, name='star'))
    # ---- hidden by his hand: the guard, the trigger, the grip with the magazine inside it ----
    ring(P((1836, 976), (1832, 1040), (1812, 1078), (1776, 1092), (1630, 1094), (1566, 1080), (1540, 1040), (1536, 980)), 1.15, .3, 'Gun', .07, name='guard')
    slab(P((1650, 982), (1692, 982), (1688, 1008), (1672, 1036), (1676, 1068), (1658, 1072), (1644, 1036), (1648, 1008)), .7, 'Black', .08, bone='Trigger', name='trigger', steps=2)
    rings = []
    for z, back, front, half in ((982, 1302, 1532, 1.28), (1010, 1298, 1526, 1.38), (1070, 1284, 1508, 1.46), (1160, 1254, 1480, 1.5), (1250, 1218, 1446, 1.5), (1330, 1190, 1420, 1.52), (1384, 1172, 1406, 1.55), (1410, 1166, 1402, 1.48)):
        m, r = X((front + back) / 2), (front - back) / 2 / DOT
        rings.append([(m + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * r, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, Z(z)) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Stock', name='grip', bevel=.06)
    sides(lambda s: slab(P((1334, 1046), (1462, 1046), (1470, 1060), (1436, 1220), (1402, 1346), (1390, 1358), (1234, 1358), (1226, 1344), (1264, 1220), (1320, 1060)), .2, 'Grip', .07, s * 1.46, name='gripplate'))
    slab(P((1212, 1406), (1262, 1220), (1332, 1000), (1492, 1000), (1420, 1230), (1364, 1406)), 1.7, 'Slotted', .1, bone='Magazine', name='mag')
    slab(P((1344, 1000), (1486, 1000), (1498, 984), (1484, 974), (1350, 984)), .9, 'Brass', .1, bone='Magazine', name='round')
    slab(P((1186, 1409), (1380, 1409), (1380, 1411.5), (1186, 1411.5)), 2.1, 'Bore', 0, name='well')
    slab(P((1158, 1408), (1404, 1408), (1414, 1428), (1404, 1444), (1162, 1444), (1150, 1428)), 2.8, 'Black', .11, bone='Magazine', name='magfoot', steps=2)
    sides(lambda s: lathe([(0, .3), (.12, .3), (.17, .24), (.17, 0)], (X(1530), s * 1.30, Z(1006)), (0, s, 0), 'Black', 18, name='magcatch'))


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(1670), 0, Z(984)),
    'Magazine': (X(1410), 0, Z(1000)),
    'Muzzle': (X(2576) + 6.8, 0, Z(BORE)),
    'Shell': (X(1528), -1.7, Z(816)),
    'LeftHand': (X(2262), 0, Z(1050)),
}
