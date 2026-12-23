# 07 SNIPER: the long heavy rifle she leans on. Nearly all of it shows on the owner's concept sheet, so nearly all of it is
# traced: the numbers below are dots of that picture turned level and enlarged (12 to one of the sheet's own), and 35 of them
# make a centimetre, which comes from her height (178 cm). Her arm hides the muzzle and the sheet does not show the left
# side: those are our own, and so is how deep things are.
import math

from kit import bar, box, cut, eight, lathe, loft, rail, ring, screw, slab

DOT = 35.0
HAND, BORE = (1490, 900), 625       # where the palm is, and the height of the upper barrel's middle
LIGHTER = (.45, .27, .19)


def X(px):
    return (px - HAND[0]) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def P(*points):
    return [(X(a), Z(b)) for a, b in points]


def sides(make):
    for s in (1, -1):
        make(s)


def tube(x0, x1, y, r, paint, side=0.0, sides=28, bone='Root', name='tube', lip=.08):
    lathe([(0, r - lip), (lip, r), (X(x1) - X(x0) - lip, r), (X(x1) - X(x0), r - lip), (X(x1) - X(x0), 0)], (X(x0), side, Z(y)), (1, 0, 0), paint, sides, bone=bone, name=name)


def build():
    along = (1, 0, 0)
    # ---- the butt: a thick rubber plate, hollowed for the shoulder ----
    slab(P((292, 408), (292, 1040), (140, 1040), (128, 1000), (150, 860), (156, 720), (146, 580), (128, 470), (138, 408)), 4.4, 'Black', .22, name='butt', steps=2)
    slab(P((286, 420), (318, 420), (318, 1034), (286, 1034)), 3.7, 'Plate', .08, name='buttplate')
    for k in range(9):
        z = 470 + k * 62
        sides(lambda s: box((X(172), s * 2.2 - .05, Z(z + 26)), (X(272), s * 2.2 + .05, Z(z)), 'Matte', .03, name='rib'))
    # ---- the skeleton stock and its grip, one plate with openings ----
    stock = slab(P((312, 545), (1172, 545), (1190, 590), (1232, 638), (1430, 640), (1474, 612), (1496, 578), (1694, 578), (1694, 762), (1646, 800), (1604, 884), (1530, 1092), (1494, 1102), (1340, 1032), (312, 1032)), 2.7, 'Frame', .12, name='stock', steps=2)
    holes = [P((356, 592), (452, 592), (452, 642), (356, 642)),
             P((356, 692), (440, 692), (452, 706), (452, 954), (438, 970), (370, 970), (356, 954)),
             P((516, 692), (618, 692), (800, 868), (802, 958), (786, 974), (516, 974)),
             P((766, 700), (1440, 700), (1470, 726), (1472, 764), (1440, 832), (1334, 958), (884, 884), (764, 738)),
             P((866, 932), (1000, 940), (1012, 956), (1012, 996), (1000, 1008), (866, 1008), (852, 992), (852, 948)),
             P((1092, 964), (1190, 974), (1200, 984), (1200, 1000), (1192, 1008), (1092, 1008), (1082, 998), (1082, 974))]
    cut(stock, *[slab(h, 6, 'Frame', 0) for h in holes])
    sides(lambda s: slab(P((730, 556), (1120, 556), (1150, 600), (1150, 676), (800, 676), (730, 640)), .22, 'Frame', .06, s * 1.36, name='cheekplate'))
    sides(lambda s: slab(P((520, 576), (724, 576), (724, 634), (520, 634)), .24, 'Black', .06, s * 1.36, name='lampbed'))
    sides(lambda s: slab(P((552, 592), (698, 592), (698, 619), (552, 619)), .16, 'Lamp', .04, s * 1.47, name='lamp'))
    for x, y, r in ((1097, 636, .32), (1386, 668, .24), (330, 1010, .2), (486, 960, .24), (486, 672, .2), (842, 906, .2), (1370, 1030, .22), (335, 575, .18)):
        sides(lambda s: screw((X(x), s * (1.47 if x == 1097 else 1.35), Z(y)), (0, s, 0), r))
    # the grip: rounded, over the stock's front post
    rings = []
    for t, b, f, half in ((0, 1486, 1650, 1.35), (.12, 1470, 1634, 1.55), (.3, 1436, 1606, 1.7), (.5, 1406, 1580, 1.75), (.7, 1382, 1558, 1.72), (.88, 1362, 1538, 1.7), (1, 1356, 1526, 1.55)):
        c, a = (f + b) / 2, (f - b) / 2 / DOT + .12
        rings.append([(X(c) + math.copysign(abs(math.cos(u)) ** .7, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .7, math.sin(u)) * half, Z(782 + 262 * t + (24 * math.cos(u)) * t)) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Stock', name='grip', bevel=.06)
    sides(lambda s: slab(P((1470, 850), (1566, 850), (1560, 890), (1512, 1026), (1400, 990), (1424, 930)), .2, 'Stock', .07, s * 1.70, name='gripplate'))
    # ---- the toothed cheek rest along its top, and the dark rod under it that runs on into the body ----
    slab(P((300, 548), (1160, 548), (1160, 522), (300, 522)), 2.3, 'Black', .06, name='cheekbed')
    slab(P((338, 526), (1012, 526), (1012, 450), (990, 442), (350, 442), (338, 452)), 2.5, 'Matte', .1, name='cheek', steps=2)
    for k in range(16):
        x = 352 + k * 41.4
        box((X(x), -1.15, Z(450)), (X(x + 23), 1.15, Z(424)), 'Black', .06, name='tooth')
    tube(1140, 1720, 578, .82, 'Black', name='rod')
    slab(P((1146, 548), (1184, 548), (1184, 508), (1172, 500), (1146, 508)), 2.2, 'Plate', .1, name='stop')
    # ---- the body: one long pale block, a lighter edge above and below ----
    body = slab(P((1684, 588), (3346, 588), (3346, 752), (1702, 752), (1684, 736)), 3.6, 'Frame', .12, name='body', steps=2)
    cut(body, slab(P((2624, 650), (3086, 650), (3118, 668), (3120, 696), (3090, 716), (2624, 716), (2594, 698), (2594, 668)), 6, 'Frame', 0))
    tube(2560, 3360, 684, 1.1, 'Can', name='inside')
    sides(lambda s: slab(P((1704, 612), (3336, 612), (3336, 594), (1704, 594)), .12, 'Plate', .04, s * 1.82, name='topline'))
    sides(lambda s: slab(P((1704, 748), (3336, 748), (3336, 732), (1704, 732)), .12, 'Plate', .04, s * 1.82, name='lowline'))
    sides(lambda s: slab(P((1722, 726), (2280, 726), (2280, 620), (1722, 620)), .14, 'Frame', .05, s * 1.82, name='sideplate'))
    for x in (1980, 2050):      # the company's two strokes, on both sides
        sides(lambda s: slab(P((x, 728), (x + 32, 728), (x + 112, 628), (x + 80, 628)), .08, 'Mark', 0, s * 1.90, name='mark'))
    slab(P((2306, 716), (2532, 716), (2532, 640), (2306, 640)), .2, 'Bore', .03, -1.76, name='port')
    slab(P((2316, 700), (2524, 700), (2524, 650), (2316, 650)), .2, 'Frame', .06, -1.80, name='bolt')
    slab(P((2300, 712), (2540, 712), (2540, 700), (2300, 700)), .24, 'Black', .04, -1.86, name='portlip')
    slab(P((2278, 696), (2292, 696), (2292, 656), (2278, 656)), .3, 'Plate', .04, -1.88, name='catch')
    slab(P((2306, 706), (2532, 706), (2532, 640), (2306, 640)), .14, 'Frame', .05, 1.82, name='plate')
    for k in range(3):          # engraved lines on the front block
        sides(lambda s: box((X(3222 + k * 14), s * 1.80 - .03, Z(728 - 8 * k)), (X(3227 + k * 14), s * 1.80 + .03, Z(640 + 10 * k)), 'Black', 0, name='engraved'))
    for x, y, r in ((1712, 640, .14), (1716, 724, .2), (2568, 640, .2), (2568, 728, .2), (3158, 622, .2), (3158, 734, .24), (3318, 622, .18), (3318, 734, .18), (2360, 736, .16)):
        sides(lambda s: screw((X(x), s * 1.82, Z(y)), (0, s, 0), r))
    # the sprung pin behind it
    for k in range(5):
        lathe([(0, .3), (.06, .42), (.34, .42), (.4, .3)], (X(1584 + k * 20), -1.5, Z(662)), along, 'Steel', 16, name='spring')
    tube(1570, 1700, 662, .27, 'Black', side=-1.5, sides=16, name='pin')
    slab(P((1560, 684), (1690, 684), (1690, 640), (1560, 640)), .5, 'Black', .08, -1.3, name='pinbed')
    sides(lambda s: lathe([(0, .5), (.12, .5), (.18, .42), (.18, 0)], (X(1760), s * 1.86, Z(690)), (0, s, 0), 'Black', 20, name='switch'))
    sides(lambda s: slab(P((1744, 682), (1768, 698), (1826, 676), (1818, 660)), .2, 'Black', .05, s * 2.06, name='lever'))
    # ---- on top: the dark bed, the scope's long foot, and the rail ----
    slab(P((1690, 592), (3990, 592), (3990, 566), (1690, 566)), 2.5, 'Black', .05, name='bed')
    slab(P((1690, 572), (1920, 572), (1920, 548), (1690, 548)), 2.0, 'Black', .06, name='bedback')
    slab(P((1916, 572), (2706, 572), (2706, 506), (2690, 490), (1944, 484), (1916, 506)), 2.7, 'Matte', .1, name='foot', steps=2)
    for x in (1985, 2020, 2250, 2330, 2420, 2500, 2660):
        sides(lambda s: screw((X(x), s * 1.35, Z(536)), (0, s, 0), .22 if x != 2330 else .3))
    sides(lambda s: slab(P((2050, 556), (2560, 556), (2560, 546), (2050, 546)), .14, 'Black', .03, s * 1.36, name='footline'))
    slab(P((2700, 580), (4186, 580), (4186, 552), (2700, 552)), 1.8, 'Black', .05, name='railbed')
    rail(X(2712), X(4182), Z(526), 'Black', 1.25, .68)
    slab(P((3936, 540), (4040, 540), (4040, 516), (4010, 498), (3960, 498), (3936, 520)), 1.9, 'Black', .1, name='foresight', steps=2)
    # ---- the scope ----
    c, x0 = Z(368), X(1635)
    lathe([(.35, 2.6), (0, 2.9), (0, 3.05), (.12, 3.2), (1.35, 3.2), (1.42, 3.12), (1.72, 3.12), (1.8, 3.22), (6.6, 3.22), (7.0, 3.12), (11.6, 2.0), (30.6, 2.0), (39.6, 3.92), (40.4, 4.0), (46.7, 4.0), (47.15, 3.85), (47.3, 3.6), (46.7, 3.5), (46.3, 3.45), (46.3, 0)],
          (x0, 0, c), along, 'Can', 48, name='scope')
    lathe([(0, 3.1), (.02, 3.16), (.2, 3.16), (.22, 3.1)], (x0 + 1.46, 0, c), along, 'Cord', 48, name='scopeband')
    lathe([(0, 3.44), (.05, 3.44), (.45, 2.0), (.52, 0)], (x0 + 46.32, 0, c), along, 'Glass', 40, name='lens')
    lathe([(0, 2.62), (.03, 2.62), (.03, 0)], (x0 + .33, 0, c), (-1, 0, 0), 'Glass', 40, name='eyeglass')
    bar(eight(5.0, c - 2.75, c + 2.75, 1.1), X(2300), X(2476), 'Can', .16, name='turretblock', steps=2)
    lathe([(0, 1.5), (.3, 1.5), (.4, 1.75), (.9, 1.8), (1.0, 2.2), (2.9, 2.28), (3.15, 2.1), (3.15, 0)], (X(2386), 0, c + 2.7), (0, 0, 1), 'Black', 36, name='turret')
    lathe([(0, 1.9), (.5, 1.95), (.6, 2.1), (1.7, 2.1), (1.9, 1.95), (1.9, 1.5), (1.78, 1.4), (1.78, 0)], (X(2400), -2.4, c), (0, -1, 0), 'Frame', 36, name='sideknob')
    lathe([(0, 1.6), (.5, 1.6), (.65, 1.45), (.65, 0)], (X(2400), 2.4, c), (0, 1, 0), 'Black', 32, name='sidecap')
    for k in range(18):
        a = math.tau * k / 18
        lathe([(-.75, .14), (.75, .14), (.75, 0)], (X(2386) + math.cos(a) * 2.24, math.sin(a) * 2.24, c + 4.66), (0, 0, 1), 'Black', 6, name='knurl')
    for x in (2064, 2578):      # its two rings
        w = X(x + 116)
        lathe([(0, 2.1), (.08, 2.55), (3.2, 2.55), (3.3, 2.1)], (X(x), 0, c), along, 'Black', 40, name='scopering')
        slab(P((x + 6, 500), (x + 110, 500), (x + 110, 400), (x + 6, 400)), 3.2, 'Black', .12, name='scopeleg', steps=2)
        slab(P((x + 14, 300), (x + 100, 300), (x + 100, 268), (x + 88, 258), (x + 26, 258), (x + 14, 268)), 1.7, 'Black', .08, name='ringtop')
        sides(lambda s: slab(P((x + 10, 402), (x + 106, 402), (x + 106, 336), (x + 10, 336)), 1.0, 'Black', .12, s * 2.35, name='ringclamp'))
        sides(lambda s: screw((X(x + 58), s * 2.85, Z(368)), (0, s, 0), .62, 'Steel'))
    # ---- underneath: the magazine and its well, the guard and the trigger ----
    slab(P((1694, 778), (3260, 778), (3260, 748), (1694, 748)), 3.0, 'Black', .08, name='belly')
    slab(P((1980, 772), (2416, 772), (2424, 800), (2424, 856), (2404, 878), (1992, 878), (1980, 860)), 3.5, 'Gun', .12, name='well', steps=2)
    sides(lambda s: slab(P((2000, 836), (2400, 836), (2400, 826), (2000, 826)), .14, 'Black', .03, s * 1.76, name='wellline'))
    slab(P((2002, 860), (2398, 860), (2398, 1096), (2388, 1106), (2012, 1106), (2002, 1096)), 2.9, 'Gun', .12, bone='Magazine', name='mag', steps=2)
    for a, b in ((2052, 2216), (2240, 2334)):
        sides(lambda s: slab(P((a, 1056), (b, 1056), (b, 890), (a, 890)), .14, 'Gun', .05, s * 1.46, bone='Magazine', name='magpanel'))
    slab(P((2370, 1090), (2410, 1090), (2410, 880), (2370, 880)), 2.4, 'Plate', .1, bone='Magazine', name='magspine', steps=2)
    slab(P((1994, 1084), (2408, 1084), (2408, 1112), (1994, 1112)), 3.1, 'Gun', .08, bone='Magazine', name='magfoot')
    ring(P((1984, 772), (1984, 896), (1968, 922), (1936, 932), (1740, 928), (1690, 908), (1664, 868), (1648, 800)), 1.3, .4, 'Gun', .08, name='guard')
    slab(P((1908, 776), (1984, 776), (1984, 910), (1940, 910), (1908, 860)), 1.6, 'Black', .1, name='magcatch')
    slab(P((1786, 772), (1830, 772), (1826, 800), (1806, 836), (1812, 872), (1790, 876), (1776, 842), (1782, 806)), .8, 'Steel', .09, bone='Trigger', name='trigger', steps=2)
    sides(lambda s: lathe([(0, .30), (.12, .30), (.15, .2), (.15, 0)], (X(2435), s * 1.5, Z(760)), (0, s, 0), 'Lamp', 20, name='dot'))
    slab(P((2414, 778), (2460, 778), (2460, 744), (2414, 744)), 3.05, 'Black', .06, name='dotbed')
    # the pad for her left hand, then the lower rail
    slab(P((2466, 790), (2866, 790), (2872, 806), (2872, 858), (2860, 870), (2490, 870), (2466, 846)), 3.0, 'Matte', .14, name='handpad', steps=2)
    for k in range(3):
        sides(lambda s: slab(P((2500, 812 + k * 18), (2850, 812 + k * 18), (2850, 806 + k * 18), (2500, 806 + k * 18)), .12, 'Black', .02, s * 1.5, name='padline'))
    slab(P((2470, 800), (3250, 800), (3250, 774), (2470, 774)), 2.0, 'Black', .05, name='lowrail')
    for k in range(9):
        x = 2884 + k * 42
        box((X(x), -1.05, Z(816)), (X(x + 24), 1.05, Z(790)), 'Black', .06, name='lowtooth')
    # ---- the open front: a top beam, and what runs through it ----
    slab(P((3340, 640), (3976, 640), (3976, 598), (3340, 598)), 3.2, 'Frame', .12, name='beam', steps=2)
    slab(P((3340, 752), (3372, 752), (3372, 598), (3340, 598)), 3.4, 'Plate', .1, name='beamroot')
    slab(P((3936, 660), (3996, 660), (3996, 584), (3936, 584)), 3.3, 'Plate', .1, name='beamend', steps=2)
    sides(lambda s: tube(3360, 3990, 664, .5, 'Can', side=s * .95, sides=18, name='guiderod'))
    tube(3340, 4320, 712, .78, 'Steel', name='lowerbarrel')
    slab(P((3300, 782), (3836, 782), (3836, 740), (3300, 740)), 1.5, 'Black', .06, name='keel')
    for k in range(5):
        sides(lambda s: slab(P((3390 + k * 88, 768), (3440 + k * 88, 768), (3440 + k * 88, 754), (3390 + k * 88, 754)), .1, 'Plate', .03, s * .77, name='keelmark'))
    slab(P((3800, 746), (3850, 746), (3850, 676), (3800, 676)), 2.0, 'Plate', .1, name='bracket')
    # the bipod's legs, folded forward along it; each turns down about its own bone
    slab(P((3246, 838), (3318, 838), (3318, 776), (3246, 776)), 2.6, 'Black', .12, name='bipodblock', steps=2)
    for s, bone in ((1, 'BipodL'), (-1, 'BipodR')):
        y = s * 1.75
        lathe([(-.55, .62), (.55, .62), (.55, 0)], (X(3282), y, Z(808)), (0, 1, 0), 'Frame', 20, bone=bone, name='hinge')
        tube(3290, 3640, 808, .62, 'Matte', side=y, sides=20, bone=bone, name='leg')
        tube(3630, 3800, 808, .48, 'Steel', side=y, sides=20, bone=bone, name='legend')
        tube(3620, 3650, 808, .74, 'Black', side=y, sides=20, bone=bone, name='legnut')
        tube(3786, 3856, 808, .78, 'Black', side=y, sides=20, bone=bone, name='foot')
    # ---- the two barrels: the upper with its long suppressor, the lower a plain tube ----
    tube(3330, 4640, BORE - 6, .78, 'Can', name='barrel')
    sides(lambda s: tube(3990, 4610, 664, .42, 'Can', side=s * .8, sides=16, name='gasrod'))
    tube(3840, 4320, 772, .74, 'Can', name='understay')
    slab(P((4300, 800), (4372, 800), (4372, 672), (4358, 650), (4314, 650), (4300, 672)), 2.6, 'Black', .16, name='yoke', steps=2)
    sides(lambda s: screw((X(4336), s * 1.3, Z(716)), (0, s, 0), .4, 'Steel'))
    tube(4360, 5290, 730, 1.14, 'Can', sides=36, name='lowtube')
    lathe([(0, 1.0), (.1, 1.62), (.55, 1.86), (1.0, 1.86), (1.08, 1.76), (1.24, 1.76), (1.32, 1.84), (17.2, 1.84), (17.25, 1.74), (17.45, 1.74), (17.5, 1.84), (18.9, 1.84)], (X(4576), 0, Z(BORE)), along, 'Matte', 44, name='can')
    for k, w in enumerate((44, 14, 26, 14, 34, 22, 14, 30)):      # its white markings: strokes, not words
        x = 4632 + sum((44, 14, 26, 14, 34, 22, 14, 30)[:k]) + 12 * k
        sides(lambda s: box((X(x), s * 1.80 - .02, Z(616)), (X(x + w), s * 1.80 + .02, Z(604)), 'Mark', 0, name='stroke'))
    # her arm hides the end: one block holds both, and the muzzle opens in it
    end = slab(P((5236, 574), (5322, 574), (5334, 588), (5334, 756), (5322, 770), (5236, 770), (5226, 758), (5226, 588)), 3.7, 'Black', .2, name='muzzleblock', steps=2)
    cut(end, lathe([(0, 1.05), (2, 1.05)], (X(5290), 0, Z(BORE)), along, 'Black', 28))
    lathe([(0, 1.04), (.05, 1.04), (.05, 0)], (X(5296), 0, Z(BORE)), along, 'Bore', 28, name='muzzle')
    lathe([(0, .7), (.12, .7), (.18, .6), (.18, 0)], (X(5334) - .06, 0, Z(730)), along, 'Steel', 24, name='plug')
    sides(lambda s: screw((X(5280), s * 1.85, Z(684)), (0, s, 0), .3, 'Steel'))


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(1808), 0, Z(780)),
    'Magazine': (X(2200), 0, Z(878)),
    'BipodL': (X(3282), 1.75, Z(808)),
    'BipodR': (X(3282), -1.75, Z(808)),
    'Muzzle': (X(5336), 0, Z(BORE)),
    'Shell': (X(2420), -1.9, Z(676)),
    'LeftHand': (X(2668), 0, Z(866)),
    'Eye': (X(1635) - 8, 0, Z(368)),
}
