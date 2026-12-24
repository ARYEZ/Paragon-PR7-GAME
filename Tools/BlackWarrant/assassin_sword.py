# 12 CYBER ASSASSIN: her long curved sword. She carries two alike, one in each hand, and the owner's concept sheet shows
# both: turned level and laid one on the other they are the same, so this one model serves for either. The numbers below
# are dots of that picture (14 to one of the sheet's own); 40.7 of them make a centimetre, taking her to stand 182 cm in
# her boots. Her hand hides the back half of the handle: that and the thickness of it all are our own.
import math

from kit import curve, lathe, loft, rounded, screw, slab

DOT = 40.7
HAND = (330, 906)
LIGHTER = (.60, .46, .36)


def X(px):
    return (px - HAND[0]) / DOT


def Z(py):
    return (HAND[1] - py) / DOT


def P(*points):
    return [(X(a), Z(b)) for a, b in points]


def sides(make):
    for s in (1, -1):
        make(s)


def along(points, x):
    """The height of a smooth line through the points at x."""
    line = curve(points, 200)
    for (a, p), (b, q) in zip(line, line[1:]):
        if a <= x <= b:
            return p + (q - p) * (x - a) / max(b - a, 1e-6)
    return line[-1][1] if x > line[-1][0] else line[0][1]


BACK = ((900, 873), (1200, 877), (1600, 885), (2000, 888), (2400, 881), (2800, 861), (3080, 839), (3285, 820))
FRONT = ((900, 991), (1200, 991), (1600, 991), (2000, 987), (2400, 977), (2800, 950), (3080, 901), (3285, 822))
SPINE = ((60, 884), (200, 896), (330, 906), (480, 920), (620, 928))       # the middle of the handle


def build():
    # ---- the blade: a dark back; below it the lit part, which begins as a point on the plain steel edge ----
    xs = [905 + (3285 - 905) * (k / 44) for k in range(45)]
    rows = []
    for x in xs:
        a, b = Z(along(BACK, x)), Z(along(FRONT, x))
        full = min(1, max(0, (x - 1120) / 420))         # how far the light has spread up from the edge
        dark = .40 - .17 * min(1, max(0, (x - 1600) / 1300))
        lit = .985 - (.985 - dark) * (1 - (1 - full) ** 2)
        rows.append((X(x), a, b, dark, lit, min(1, (3285 - x) / 330 + .12)))

    def half(u):        # flat at the back, thickest a third of the way down, then ground to the edge
        return .20 + .10 * u / .36 if u < .36 else .30 - .285 * (u - .36) / .64

    def strip(top, low, paint):
        rings = []
        ends = [(top(r), low(r)) for r in rows]
        for i, (x, a, b, dark, lit, thin) in enumerate(rows):
            if not any(q - p > .012 for p, q in ends[max(i - 1, 0):i + 2]):
                continue        # (nothing of it here)
            p, q = ends[i]
            q = max(q, p + .003)
            zp, zq = a + (b - a) * p, a + (b - a) * q
            hp, hq = half(p) * thin + .004, half(q) * thin + .004
            rings.append([(x, hp, zp), (x, -hp, zp), (x, -hq, zq), (x, hq, zq)])
        loft(rings, paint, name='blade')

    def fade(share):    # how far from where the light begins to the edge
        return lambda r: r[4] + (1 - r[4]) * share
    strip(lambda r: 0, lambda r: min(r[3], .36), 'Can')
    strip(lambda r: min(r[3], .36), lambda r: max(min(r[4], .54), min(r[3], .36)), 'Can')
    strip(lambda r: min(r[4], .54), lambda r: r[4], 'Bright')
    for a, b, paint in ((0, .14, 'Lamp'), (.14, .36, 'Blush'), (.36, .60, 'Glare'), (.60, 1, 'Hot')):
        strip(fade(a), fade(b), paint)
    # ---- the lit block at its root, and the black sleeve that laps over it from behind ----
    slab(P((862, 938), (880, 928), (958, 922), (974, 934), (978, 984), (966, 997), (880, 1002), (864, 990)), .98, 'Hot', .10, name='collarlight', steps=2)
    slab(P((968, 924), (988, 930), (992, 990), (970, 1000)), .84, 'Slotted', .05, name='collarlip')
    # ---- the hilt: black and stepped along its back, ribbed metal beneath, a dark band before the light ----
    slab(P((606, 936), (606, 872), (622, 864), (690, 862), (704, 848), (748, 846), (768, 836), (872, 834), (900, 846), (918, 870), (962, 876), (968, 892), (968, 926), (860, 936)), 1.60, 'Black', .10, name='hiltback', steps=2)
    sides(lambda s: slab(P((716, 872), (742, 860), (856, 858), (884, 876), (884, 902), (840, 912), (716, 912)), .14, 'Gun', .05, s * .80, name='hiltplate'))
    sides(lambda s: slab(P((728, 888), (766, 888), (776, 898), (738, 898)), .08, 'Plate', .02, s * .88, name='hiltmark'))
    slab(P((612, 930), (800, 930), (800, 1028), (708, 1028), (694, 1006), (640, 1000), (612, 976)), 1.50, 'Slotted', .10, name='hiltlow', steps=2)
    for x in (640, 672):
        slab(P((x, 926), (x + 14, 926), (x + 26, 1004), (x + 8, 1002)), 1.62, 'Black', .04, name='hiltrib')
    sides(lambda s: slab(P((714, 948), (782, 948), (782, 1008), (724, 1008), (714, 994)), .12, 'Gun', .04, s * .76, name='hiltinset'))
    for k in range(3):
        sides(lambda s: slab(P((726 + k * 18, 1000), (733 + k * 18, 1000), (739 + k * 18, 956), (732 + k * 18, 956)), .08, 'Plate', .02, s * .83, name='hiltcut'))
    slab(P((790, 928), (824, 928), (832, 985), (850, 1012), (870, 1016), (864, 1032), (826, 1032), (804, 1006), (792, 970)), 1.74, 'Black', .08, name='band', steps=2)
    slab(P((822, 930), (868, 930), (868, 1012), (848, 1006), (832, 980)), 1.42, 'Plate', .06, name='seat')
    # ---- the handle: black, with a pink rib along each side and pink chevrons off it ----
    def grip(x, out):
        t = (x - 60) / 560
        c, h = Z(along(SPINE, x)), 1.36 + .10 * (2 * t - 1) ** 2
        return [(X(x), y, z) for y, z in rounded(c + h + out, c - h - out, .98 + out, .8, 28)]
    loft([grip(96 + 520 * k / 26, 0) for k in range(27)], 'Grip', name='grip')

    def skin(x, up):    # a point on the side of the handle, up from its middle
        c, h = Z(along(SPINE, x)), 1.36 + .10 * (2 * (x - 60) / 560 - 1) ** 2
        v = min(.999, abs(up) / h)
        return .98 * (1 - v ** 2.5) ** .4, c + up

    def ribbon(s, points, wide, high=.13):
        rings = []
        for i, (x, up) in enumerate(points):
            (x0, u0), (x1, u1) = points[max(i - 1, 0)], points[min(i + 1, len(points) - 1)]
            dx, du = (x1 - x0) / DOT, u1 - u0
            n = math.hypot(dx, du)
            ax, au = -du / n * wide / 2, dx / n * wide / 2
            ring = []
            for side, lift in ((1, -.12), (.72, high), (-.72, high), (-1, -.12)):
                px, pu = x + ax * side * DOT, up + au * side
                y, z = skin(px, pu)
                ring.append((X(px), s * (y + lift), z))
            rings.append(ring)
        loft(rings, 'Rim', name='braid')
    sides(lambda s: ribbon(s, [(150 + 450 * k / 14, 0) for k in range(15)], .34, .20))
    for k in range(9):
        x = 178 + k * 47
        for up in (1, -1):
            sides(lambda s: ribbon(s, [(x + 34 * j / 4, up * (.10 + .98 * j / 4)) for j in range(5)], .30))
    for a, b, paint in ((588, 616, 'Slotted'), (92, 124, 'Slotted')):
        loft([grip(a, .02), grip(a + 4, .12), grip(b - 4, .12), grip(b, .02)], paint, name='gripband')
    loft([grip(48, -.42), grip(54, -.14), grip(66, .10), grip(88, .10), grip(94, .02)], 'Black', name='pommel')
    sides(lambda s: screw((X(74), s * 1.06, Z(along(SPINE, 74))), (0, s, 0), .30, 'Slotted'))
    loft([grip(125, .03), grip(127, .07), grip(133, .07), grip(135, .03)], 'Rim', name='pommelring')


# Where things are, for the game: the two ends of the lit edge, for a trail when it swings.
BONES = {
    'BladeStart': (X(1000), 0, Z(935)),
    'BladeEnd': (X(3280), 0, Z(822)),
}
