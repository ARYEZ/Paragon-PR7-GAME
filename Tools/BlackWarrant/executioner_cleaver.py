# 14 EXECUTIONER: the cleaver he leans on, as long as his leg. The owner's concept sheet shows its whole left side; only
# the end of the handle is under his hand. The numbers below are dots of that picture turned level, point to the left
# (14 to one of the sheet's own); 38.6 of them make a centimetre, taking him to stand two metres. The thickness of it all,
# the part of the handle under his hand and the other side (made the same) are our own.
import bmesh

import kit
from kit import add, box, lathe, screw, slab

DOT = 38.6
HAND = (4340, 881)
LIGHTER = (.60, .47, .42)
FINE = 2            # (the flames in the edge need a sharper picture of the light than a lamp does)


def X(px):
    return (HAND[0] - px) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def P(*points):
    return [(X(a), Z(b)) for a, b in points][::-1]


def sides(make):
    for s in (1, -1):
        make(s)


TIP, HEEL, TOP = (175, 445), (672, 1336), (2570, 1378)
kit.EDGES = [((X(a[0]), Z(a[1])), (X(b[0]), Z(b[1]))) for a, b in ((TOP, HEEL), (HEEL, TIP))]


def ground(outer, inner, half, keen, paint, name):
    """A plate as thick as 2 half inside the inner line and ground down to 2 keen at the outer one; where they meet it is square."""
    bm = bmesh.new()
    n = len(outer)
    rows = []
    for s in (1, -1):
        rows.append([bm.verts.new((X(a), s * half, Z(b))) for a, b in inner])
        rows.append([bm.verts.new((X(a), s * (half if (a, b) == q else keen), Z(b))) for (a, b), q in zip(outer, inner)])
    il, ol, ir, or_ = rows
    bm.faces.new(il)
    bm.faces.new(ir[::-1])
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((il[j], il[i], ol[i], ol[j]))
        bm.faces.new((ol[j], ol[i], or_[i], or_[j]))
        bm.faces.new((or_[j], or_[i], ir[i], ir[j]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return add(name, bm, paint, 'Root', 0)


def build():
    # ---- the blade: thick, ground to a hot edge below and across its slanting end ----
    back = [(682, 474), (706, 520), (735, 574), (1000, 574), (1200, 740), (1845, 740), (1955, 885), (2190, 880), (2318, 1070), (2424, 1070), (2452, 1135), (2664, 1130), (2694, 1182)]
    outer = [(192, 474)] + back + [TOP, HEEL]
    inner = [(330, 512), (686, 508)] + back[1:] + [(2590, 1262), (752, 1212)]
    ground(outer, inner, 1.0, .03, 'Seared', 'blade')
    slab(P(TIP, (668, 441), (682, 474), (192, 474)), .34, 'Arc', .04, name='backlight')
    slab(P((182, 449), (664, 446), (668, 460), (190, 460)), .40, 'Blaze', .02, name='backlight')
    # ---- the dark heart it is set in, seen in the gaps ----
    slab(P((960, 560), (2420, 640), (3180, 640), (3180, 1080), (3010, 1165), (2880, 1190), (2700, 1196), (2650, 1165), (2430, 1165), (2300, 1100), (2170, 915), (1950, 915), (1830, 800), (1180, 850)), 1.5, 'Black', .05, name='heart')
    slab(P((694, 470), (890, 462), (900, 578), (738, 574)), 1.5, 'Black', .08, name='stop')
    slab(P((726, 478), (742, 476), (760, 566), (744, 566)), 1.64, 'Gun', .03, name='stoprib')
    # ---- the two worn plates bolted over it on either side ----
    arm = P((886, 584), (898, 474), (926, 446), (1056, 446), (1082, 486), (1102, 562), (1216, 722), (1826, 710), (1880, 800), (1790, 852), (1180, 872), (1094, 858))
    body = P((1852, 706), (2306, 706), (2448, 880), (2872, 856), (2886, 652), (3172, 642), (3202, 690), (3202, 790), (3132, 900), (3112, 1092), (3062, 1138), (2802, 1164), (2784, 1042), (2404, 1052), (2222, 800), (1890, 802))
    for s in (1, -1):
        slab(arm, 1.06, 'Veteran', .09, s * 1.42, name='arm', steps=2)
        slab(body, 1.06, 'Veteran', .09, s * 1.42, name='plate', steps=2)
        for x, z, r, y in ((1000, 575, 1.30, 1.95), (1150, 818, .92, 1.95), (1770, 795, .78, 1.95), (3015, 1045, 1.18, 1.95), (3145, 690, .88, 1.95), (825, 625, 1.0, 1.0), (2455, 1180, .66, 1.0), (1915, 755, .52, 1.95), (1565, 755, .40, 1.95), (2292, 755, .40, 1.95), (3090, 935, .46, 1.95), (2920, 690, .38, 1.95), (2425, 1015, .34, 1.95)):
            if y < 1.5:         # (those in the blade itself are sunk in a bare ring)
                lathe([(-.05, r), (.07, r), (.07, 0)], (X(x), s * y, Z(z)), (0, s, 0), 'Black', 24, name='washer')
                lathe([(0, r * .88), (.13, r * .80), (.13, r * .5), (.09, r * .42), (.09, 0)], (X(x), s * y, Z(z)), (0, s, 0), 'Veteran', 24, name='pin')
                continue
            if r > .6:
                lathe([(-.05, r * 1.16), (.04, r * 1.16), (.07, r * 1.08), (.07, 0)], (X(x), s * y, Z(z)), (0, s, 0), 'Black', 24, name='washer')
            screw((X(x), s * (y + (.06 if r > .6 else 0)), Z(z)), (0, s, 0), r * .86, 'Slotted' if r > .6 else 'Gun')
        slab(P((1300, 760), (1510, 758), (1510, 764), (1300, 766)), .05, 'Black', 0, s * 1.95, name='seam')
        slab(P((2905, 880), (3125, 872), (3125, 879), (2905, 887)), .05, 'Black', 0, s * 1.95, name='seam')
        # three brass contacts let into the plate
        for a, b in ((2578, 2600), (2638, 2656), (2690, 2710)):
            slab(P((a - 7, 903), (b + 7, 903), (b + 7, 937), (a - 7, 937)), .08, 'Bore', .02, s * 1.95, name='contactbed')
            slab(P((a, 909), (b, 909), (b, 931), (a, 931)), .16, 'Brass', .04, s * 1.98, name='contact')
        # the light in its window
        slab(P((2408, 640), (2836, 640), (2836, 800), (2470, 800), (2408, 716)), .5, 'Gun', .06, s * .95, name='window')
        slab(P((2462, 664), (2822, 660), (2822, 772), (2484, 776), (2462, 746)), .10, 'Bore', .03, s * 1.20, name='windowbed')
        slab(P((2486, 690), (2796, 686), (2800, 712), (2796, 738), (2486, 744), (2480, 716)), .30, 'Arc', .06, s * 1.24, name='light')
        slab(P((2502, 709), (2782, 705), (2782, 720), (2502, 724)), .36, 'Blaze', .05, s * 1.25, name='light')
        # ribs down in the gap by the blade's heel
        for k in range(4):
            slab(P((2470 + k * 48, 1072), (2492 + k * 48, 1072), (2492 + k * 48, 1118), (2470 + k * 48, 1118)), .20, 'Gun', .03, s * .78, name='rib')
    # ---- the power line along its back ----
    c = 578

    def turn(profile, paint, z=c, y=0, name='tube', n=28):
        a = profile[0][0]
        lathe([((p - a) / DOT, r / DOT) for p, r in profile], (X(a), y, Z(z)), (-1, 0, 0), paint, n, .0, name=name)

    def collar(a, b, r, paint, soft=10, n=28):
        turn([(a, 0), (a, r - soft), (a + soft, r), (b - soft, r), (b, r - soft), (b, 0)], paint, name='collar', n=n)
    turn([(1070, 0), (1070, 66), (2420, 66), (2420, 0)], 'Black', name='core')
    turn([(2400, 0), (2400, 44), (2640, 44), (2640, 0)], 'Pale', 572)
    collar(1112, 1140, 98, 'Black')
    collar(1150, 1186, 124, 'Pale')
    collar(1186, 1296, 104, 'Plate')
    collar(1292, 1318, 118, 'Pale')
    collar(1346, 1510, 98, 'Gun')
    collar(1506, 1528, 106, 'Plate')
    collar(1528, 1700, 80, 'Gun')
    collar(1704, 1738, 96, 'Black')
    collar(1742, 1888, 106, 'Pale', 14)
    collar(1884, 1900, 92, 'Pale')
    collar(2050, 2082, 100, 'Black')
    collar(2078, 2238, 112, 'Pale', 14)
    collar(2232, 2252, 98, 'Pale')
    collar(2290, 2384, 74, 'Gun')
    collar(2380, 2408, 84, 'Plate')
    for a, b in ((1212, 1222), (1262, 1272), (1790, 1798), (1834, 1842), (2126, 2134), (2184, 2192)):
        turn([(a, 100), (a, 114.5), (b, 114.5), (b, 100)] if a > 2000 else [(a, 96), (a, 107.5), (b, 107.5), (b, 96)], 'Black', name='groove')
    for s in (1, -1):
        for z, y, r, a, b, paint in ((640, 1.10, 15, 1890, 2086, 'Brass'), (612, 1.72, 9, 1890, 2086, 'Steel'), (548, 1.55, 11, 1890, 2086, 'Gun'), (626, 1.10, 13, 2240, 2640, 'Steel'), (540, 1.15, 10, 2240, 2400, 'Gun')):
            turn([(a, 0), (a, r), (b, r), (b, 0)], paint, z, s * y, 'line', 12)
        for a, b, y in ((1368, 1474, 2.36), (1534, 1642, 1.90)):
            slab(P((a - 12, 598), (b + 12, 598), (b + 12, 646), (a - 12, 646)), .30, 'Bore', .04, s * (y - .06), name='lampbed')
            slab(P((a, 606), (b, 606), (b, 636), (a, 636)), .34, 'Arc', .06, s * y, name='lamp')
            slab(P((a + 8, 614), (b - 8, 614), (b - 8, 628), (a + 8, 628)), .38, 'Blaze', .03, s * (y + .01), name='lamp')
    for a, b in ((1100, 1360), (1690, 1760), (2080, 2230), (2290, 2400)):     # its feet
        slab(P((a, 600), (b, 600), (b, 730), (a, 730)), 2.0, 'Black', .06, name='foot')
    slab(P((2604, 512), (2640, 508), (2656, 552), (2704, 552), (2716, 516), (2738, 516), (2746, 580), (2740, 660), (2640, 660), (2616, 600)), 4.0, 'Pale', .12, name='clamp', steps=2)
    # ---- the head of it, where the handle comes in ----
    slab(P((2742, 560), (2800, 498), (2984, 466), (3146, 520), (3200, 602), (3200, 652), (2760, 652)), 4.3, 'Gun', .22, name='hood', steps=2)
    slab(P((2992, 460), (3150, 512), (3186, 576), (3164, 582), (3132, 532), (2990, 484)), 3.6, 'Pale', .08, name='hoodplate')
    slab(P((3110, 616), (3200, 602), (3286, 606), (3318, 640), (3338, 694), (3304, 790), (3300, 905), (3280, 1088), (3120, 1080)), 5.2, 'Plate', .16, name='collarblock', steps=2)
    for z0, z1 in ((690, 698), (788, 796), (902, 910), (1026, 1034)):
        sides(lambda s: slab(P((3205, z0), (3300, z0), (3300, z1), (3205, z1)), .06, 'Black', 0, s * 2.60, name='seam'))
    for a, b in ((3214, 3230), (3254, 3270)):
        slab(P((a, 612), (b, 612), (b, 668), (a, 668)), 4.2, 'Black', .03, name='slot')
    # ---- the handle: banded steel, one lit ring, and beyond it a narrower grip that a hand can close on ----
    low, high = (3300, 917), (4660, 870)
    long = ((X(high[0]) - X(low[0])) ** 2 + (Z(high[1]) - Z(low[1])) ** 2) ** .5
    way = ((X(high[0]) - X(low[0])) / long, 0, (Z(high[1]) - Z(low[1])) / long)

    def band(profile, paint, name='band', n=36):
        a = profile[0][0]
        t = (a - low[0]) / (high[0] - low[0])
        at = (X(a), 0, Z(low[1] + (high[1] - low[1]) * t))
        lathe([((p - a) / DOT, r / DOT) for p, r in profile], at, way, paint, n, 0, name=name)

    def hoop(a, b, r, paint, soft=8):
        band([(a, 0), (a, r - soft), (a + soft, r), (b - soft, r), (b, r - soft), (b, 0)], paint)
    hoop(3290, 3335, 150, 'Black')
    hoop(3330, 3364, 142, 'Pale')
    hoop(3360, 3440, 162, 'Black', 14)
    hoop(3436, 3520, 170, 'Slotted', 10)
    band([(3464, 160), (3464, 173), (3498, 173), (3498, 160)], 'Ember', 'litring')
    band([(3475, 160), (3475, 175), (3487, 175), (3487, 160)], 'Arc', 'litring')
    hoop(3518, 3566, 164, 'Black')
    hoop(3564, 3640, 160, 'Slotted')
    ribs = [(3636, 0)]
    for k in range(13):
        a = 3640 + k * 23
        ribs += [(a, 143), (a + 4, 150), (a + 16, 150), (a + 20, 143)]
    band(ribs + [(3940, 143), (3940, 0)], 'Gun', 'ribs')
    hoop(3812, 3830, 154, 'Black', 4)
    hoop(3936, 3966, 160, 'Slotted')
    hoop(3962, 3980, 150, 'Black', 4)
    hoop(3976, 4078, 162, 'Slotted', 12)
    hoop(4072, 4104, 140, 'Black')
    band([(4096, 0), (4096, 116), (4180, 112), (4340, 120), (4500, 112), (4560, 118), (4560, 0)], 'Grip', 'grip')
    for k in range(9):
        a = 4130 + k * 46
        band([(a, 105), (a + 3, 123), (a + 15, 123), (a + 18, 105)], 'Black', 'gripring', 28)
    hoop(4552, 4590, 136, 'Slotted')
    band([(4586, 0), (4586, 140), (4600, 148), (4632, 148), (4652, 130), (4660, 96), (4660, 0)], 'Gun', 'pommel')


# Where things are, for the game: the ends of the hot edge for a trail, the second hand for a swing with both, and the end
# of the handle, where his palm lies when he leans on it.
BONES = {
    'BladeStart': (X(TOP[0]), 0, Z(TOP[1])),
    'BladeEnd': (X(TIP[0]), 0, Z(TIP[1])),
    'LeftHand': (X(3790), 0, Z(900)),
    'Rest': (X(4660), 0, Z(870)),
}
