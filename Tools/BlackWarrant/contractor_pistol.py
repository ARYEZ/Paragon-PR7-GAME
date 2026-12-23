# 01 CONTRACTOR: the suppressed machine pistol. Everything that shows on the owner's concept sheet is traced from it: the
# numbers below are dots of that picture turned level and enlarged (16 to one of the sheet's own), and DOT of them make
# a centimetre, which comes from the man's height. What his glove hides (the grip, the trigger, the magazine's foot) is
# made to fit a hand.
import math

import kit
from kit import bar, box, cut, lathe, loft, ring, screw, slab

DOT = 47.6
HAND, BORE = (528, 575), 322        # where the palm is, and the height of the barrel's middle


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
    bore = Z(BORE)
    # ---- the lower body: pale worn metal, stepped in at its rear, with a raised panel at the front ----
    lower = slab(P((384, 317), (1206, 317), (1206, 432), (1180, 446), (1012, 446), (975, 458), (700, 458), (640, 446), (400, 446), (384, 430)), 3.0, 'Alloy', .09, name='lower', steps=2)
    pockets = []
    for s in (1, -1):       # a long shallow pocket along the side, and the slots over the light
        pockets.append(slab(P((520, 380), (700, 380), (730, 410), (940, 410), (940, 432), (520, 432)), .3, 'Alloy', 0, s * 1.5))
        for x in (1032, 1100):
            pockets.append(slab(P((x, 424), (x + 52, 424), (x + 44, 440), (x - 8, 440)), .5, 'Alloy', 0, s * 1.5))
    cut(lower, *pockets)
    sides(lambda s: slab(P((905, 333), (1192, 333), (1192, 404), (1168, 416), (1010, 416), (975, 398), (905, 398)), .16, 'Alloy', .05, s * 1.53, name='panel'))
    sides(lambda s: slab(P((400, 330), (690, 330), (668, 366), (400, 366)), .12, 'Alloy', .045, s * 1.52, name='panel'))
    # the nose of the lower body, and the black collar the suppressor screws into
    slab(P((1206, 324), (1250, 330), (1250, 424), (1206, 432)), 2.7, 'Alloy', .08, name='nose')
    bar([(-1.35, Z(428)), (1.35, Z(428)), (1.62, Z(400)), (1.62, Z(205)), (1.25, Z(168)), (-1.25, Z(168)), (-1.62, Z(205)), (-1.62, Z(400))], X(1250), X(1292), 'Black', .1, name='collar', steps=2)
    # ---- the dark seam between the two halves ----
    box((X(392), -1.28, Z(326)), (X(1246), 1.28, Z(288)), 'Bore', 0, name='seam')
    # ---- the upper body ----
    w, c = 1.42, .34
    upper = bar([(-w, Z(299)), (w, Z(299)), (w, Z(238)), (w - c, Z(208)), (-w + c, Z(208)), (-w, Z(238))], X(428), X(1252), 'Upper', .07, name='upper', steps=2)
    tools = [box((X(548), .95, Z(290)), (X(700), 1.6, Z(236)), 'Upper', 0)]        # the port the empty cases leave by: on the left, since the picture shows the right side whole
    for s in (1, -1):
        for k in range(8):      # the ribs under the rail
            x = 850 + k * 36
            tools.append(slab(P((x, 212), (x + 17, 212), (x + 17, 240), (x, 240)), 1.1, 'Upper', 0, s * w))
    cut(upper, *tools)
    slab(P((552, 287), (696, 287), (696, 240), (552, 240)), .3, 'Can', .04, 1.08, name='bolt')
    slab(P((604, 280), (690, 280), (690, 270), (604, 270)), .1, 'Bore', 0, 1.24, name='boltline')
    # the block at the upper's front with its slot
    sides(lambda s: cut(slab(P((1140, 296), (1228, 296), (1228, 236), (1140, 236)), .3, 'Upper', .06, s * 1.45, name='block'),
                        slab(P((1156, 262), (1206, 262), (1206, 248), (1156, 248)), .3, 'Upper', 0, s * 1.6)))
    # ---- the rear: the cocking piece, the tang the web of the hand sits under ----
    rear = slab(P((228, 288), (228, 226), (246, 206), (405, 210), (430, 222), (430, 292)), 2.3, 'Black', .1, name='rear', steps=2)
    cut(rear, *[box((X(248 + k * 22), y - .2, Z(280)), (X(258 + k * 22), y + .2, Z(222)), 'Black', 0) for k in range(6) for y in (1.15, -1.15)])
    slab(P((222, 292), (396, 292), (396, 452), (372, 440), (330, 394), (286, 372), (232, 368), (212, 348), (212, 306)), 2.5, 'Alloy', .13, name='tang', steps=2)
    sides(lambda s: slab(P((248, 306), (372, 306), (372, 344), (262, 344), (248, 332)), .12, 'Black', .04, s * 1.26, name='tangplate'))
    # ---- the rail, one tooth and one gap to the centimetre ----
    y0, y1 = .78, 1.06
    bar([(-.72, Z(212)), (.72, Z(212)), (.72, Z(182)), (y0, Z(172)), (y0, Z(164)), (-y0, Z(164)), (-y0, Z(172)), (-.72, Z(182))], X(432), X(1254), 'Black', .03, name='rail', steps=1)
    x = 710        # (the sight stands on the rail behind this)
    while x < 1170:
        bar([(-.80, Z(182)), (.80, Z(182)), (y1, Z(170)), (y1, Z(155)), (.86, Z(143)), (-.86, Z(143)), (-y1, Z(155)), (-y1, Z(170))], X(x), X(x + 26), 'Black', .035, name='tooth', steps=1)
        x += 47.6
    # ---- the sights: a small closed red-dot, and a post between two ears ----
    slab(P((430, 206), (700, 206), (700, 178), (684, 166), (446, 166), (430, 180)), 2.3, 'Black', .07, name='sightfoot')
    low, high = Z(170), Z(99)
    hood = bar([(-1.1, low), (1.1, low), (1.2, low + .5), (1.05, high - .22), (.8, high), (-.8, high), (-1.05, high - .22), (-1.2, low + .5)], X(500), X(664), 'Black', .07, name='hood', steps=2)
    glass = [(-.82, low + .14), (.82, low + .14), (.92, low + .5), (.82, high - .32), (.62, high - .16), (-.62, high - .16), (-.82, high - .32), (-.92, low + .5)]
    cut(hood, bar(glass, X(480), X(690), 'Black', 0))
    for x in (514, 644):
        bar([(y * 1.02, z) for y, z in glass], X(x), X(x + 5), 'Glass', 0, name='lens')
    slab(P((452, 170), (502, 170), (502, 118), (478, 126), (456, 146)), 2.0, 'Black', .06, name='sightrear')
    cut(kit.PARTS[-1], box((X(440), -.72, Z(160)), (X(510), .72, Z(90)), 'Black', 0))
    lathe([(0, .3), (.24, .3), (.3, .24), (.3, 0)], (X(556), 1.16, Z(142)), (0, 1, 0), 'Black', 20, name='dial')
    lathe([(0, .24), (.18, .24), (.23, .19), (.23, 0)], (X(604), 1.16, Z(146)), (0, 1, 0), 'Black', 20, name='dial')
    sides(lambda s: screw((X(462), s * 1.15, Z(188)), (0, s, 0), .2))
    sides(lambda s: screw((X(676), s * 1.15, Z(188)), (0, s, 0), .2))
    slab(P((1178, 172), (1258, 172), (1252, 146), (1186, 146)), 1.9, 'Black', .06, name='postfoot')
    sides(lambda s: slab(P((1186, 150), (1250, 150), (1240, 106), (1200, 106)), .26, 'Black', .06, s * .74, name='ear'))
    slab(P((1206, 150), (1228, 150), (1222, 112), (1212, 112)), .22, 'Black', .03, name='post')
    # ---- the suppressor: a smooth can, ringed at the back and capped at the front ----
    r = 1.80
    lathe([(0, 1.25), (.35, 1.25), (.35, 1.52), (.42, 1.6), (.78, 1.6), (.85, 1.52), (.85, r - .06), (.91, r), (7.55, r), (7.61, r - .06), (7.61, r - .12), (7.70, r - .12), (7.70, r - .05), (7.76, r + .01),
           (8.36, r + .01), (8.48, r - .11), (8.48, .95), (8.36, .86), (8.36, .46), (6.4, .46), (6.4, 0)], (X(1290), 0, bore), (1, 0, 0), 'Can', 48, name='can')
    lathe([(0, .455), (.02, .455), (.02, 0)], (X(1290) + 6.42, 0, bore), (1, 0, 0), 'Bore', 24, name='bore')
    cut(kit.PARTS[-2], *[lathe([(0, .16), (.5, .16)], (X(1290) + 8.3, math.cos(a) * 1.34, bore + math.sin(a) * 1.34), (1, 0, 0), 'Can', 12) for a in [math.tau * k / 6 for k in range(6)]])
    # ---- the light under the front ----
    lamp = slab(P((1046, 452), (1204, 452), (1204, 548), (1186, 560), (1086, 560), (1066, 540)), 2.1, 'Alloy', .16, name='lamp', steps=2)
    cut(lamp, *[box((X(1100 + k * 24), y - .13, Z(536)), (X(1110 + k * 24), y + .13, Z(478)), 'Alloy', 0) for k in range(3) for y in (1.05, -1.05)])
    box((X(1040), -.72, Z(456)), (X(1196), .72, Z(438)), 'Black', .04, name='lampmount')
    lathe([(0, .9), (.1, 1.06), (.82, 1.06), (.92, .98), (.92, .82), (.74, .74), (.74, 0)], (X(1204), 0, Z(503)), (1, 0, 0), 'Black', 32, name='bezel')
    lathe([(0, .745), (.03, .745), (.06, .5), (.07, 0)], (X(1204) + .74, 0, Z(503)), (1, 0, 0), 'Glass', 32, name='lampglass')
    sides(lambda s: screw((X(1082), s * 1.05, Z(500)), (0, s, 0), .2))
    # ---- hidden by the glove: guard, trigger, grip and the foot of the magazine ----
    ring(P((996, 440), (1000, 470), (996, 520), (976, 552), (940, 566), (800, 568), (700, 568), (660, 556), (640, 530), (634, 490)), 1.15, .30, 'Alloy', .07, name='guard')
    slab(P((772, 440), (812, 440), (808, 470), (796, 500), (792, 530), (776, 530), (770, 500), (774, 470)), .75, 'Black', .08, bone='Trigger', name='trigger')
    rings = []
    for t, front, back, half in ((0, 650, 396, 1.36), (.06, 646, 392, 1.42), (.2, 632, 386, 1.50), (.4, 612, 372, 1.54), (.6, 598, 354, 1.52), (.8, 588, 338, 1.50), (.95, 582, 328, 1.52), (1, 580, 326, 1.50)):
        z = 440 + t * 330
        cx, a = (front + back) / 2, (front - back) / 2
        ring_ = []
        for k in range(28):
            u = math.tau * k / 28
            co, si = math.cos(u), math.sin(u)
            e = .62
            ring_.append((X(cx) + math.copysign(abs(co) ** e, co) * a / DOT, math.copysign(abs(si) ** e, si) * half, Z(z) - (0 if t in (0,) else 0)))
        rings.append(ring_)
    loft(rings[::-1], 'Grip', name='grip', bevel=.06)
    sides(lambda s: slab(P((456, 470), (570, 470), (586, 486), (560, 612), (532, 724), (516, 736), (402, 736), (388, 720), (410, 612), (440, 486)), .2, 'Grip', .06, s * 1.5, name='gripplate'))
    sides(lambda s: screw((X(466), s * 1.6, Z(704)), (0, s, 0), .24))
    slab(P((336, 768), (582, 768), (592, 800), (580, 812), (340, 812), (326, 800)), 2.7, 'Black', .1, bone='Magazine', name='magfoot')
    cut(kit.PARTS[-1], *[box((X(360), y - .1, Z(796)), (X(560), y + .1, Z(786)), 'Black', 0) for y in (1.35, -1.35)])
    # ---- pins, catches and switches, where the picture shows them ----
    for px, py, r in ((414, 348, .19), (720, 350, .2), (815, 432, .16), (1098, 362, .2)):
        sides(lambda s: screw((X(px), s * (1.6 if px in (414, 1098) else 1.5), Z(py)), (0, s, 0), r))
    sides(lambda s: screw((X(1176), s * 1.6, Z(374)), (0, s, 0), .27))
    sides(lambda s: lathe([(0, .4), (.16, .4), (.2, .34), (.2, 0)], (X(842), s * 1.48, Z(362)), (0, s, 0), 'Black', 24, name='switch'))
    sides(lambda s: slab(P((834, 340), (862, 340), (888, 392), (872, 398), (846, 380)), .2, 'Black', .06, s * 1.66, name='lever'))
    sides(lambda s: lathe([(0, .3), (.12, .3), (.17, .24), (.17, 0)], (X(676), s * 1.45, Z(430)), (0, s, 0), 'Black', 20, name='magcatch'))
    sides(lambda s: slab(P((756, 338), (806, 338), (806, 352), (756, 352)), .14, 'Black', .04, s * 1.54, name='boltcatch'))


# Where things are, for the game: bones the pieces turn about, and points it asks for.
BONES = {
    'Trigger': (X(790), 0, Z(446)),
    'Magazine': (X(500), 0, Z(446)),
    'Muzzle': (X(1290) + 8.5, 0, Z(BORE)),
    'Shell': (X(624), 1.5, Z(262)),
    'Light': (X(1204) + .95, 0, Z(503)),
}
