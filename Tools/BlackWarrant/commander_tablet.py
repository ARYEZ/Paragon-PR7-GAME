# 13 TACTICAL COMMANDER: the tablet in his left hand. The owner's concept sheet shows its back, turned to one side and
# painted in perspective, so its true shape was solved from its edges there: 18.5 by 25.5 cm. The numbers given to D are
# dots of that picture (24 to one of the sheet's own), put back where they lie on it. His hand covers the lower right
# corner and the screen is against his body: those are our own.
# It faces x (its back), stands along z, with his left at +y; 0,0,0 is the edge his palm is against.
import math

from kit import bar, box, cut, lathe, screw

LIGHTER = (.60, .46, .37)
SIZE = 2048
DOT = 69.5
YAW, TILT, ROLL = (math.radians(a) for a in (35.17, 8.68, 12.56))
FAR, MIDDLE = 101.94, (1051.6, 1160.8)      # how far off the picture's eye is, and the dot at the tablet's middle
WIDE, HIGH = 9.27, 12.74                    # half its size
HOLD = (9.27, -4.1)                         # his palm, from the middle
DEEP = 2.6
SPARE = {'Root'}                            # (all of it may be thinned, but for what whole() keeps)


def D(px, py):
    """Where a dot of the picture falls on the back: (y, z)."""
    a, b = (px - MIDDLE[0]) / DOT, (MIDDLE[1] - py) / DOT
    u, v = a * math.cos(ROLL) - b * math.sin(ROLL), a * math.sin(ROLL) + b * math.cos(ROLL)
    right = (math.sin(YAW), math.cos(YAW), 0)
    up = (-math.sin(TILT) * math.cos(YAW), math.sin(TILT) * math.sin(YAW), math.cos(TILT))
    eye = (math.cos(TILT) * math.cos(YAW) * FAR, -math.cos(TILT) * math.sin(YAW) * FAR, math.sin(TILT) * FAR)
    ray = [right[k] * u + up[k] * v - eye[k] for k in range(3)]
    t = -eye[0] / ray[0]
    return eye[1] + ray[1] * t - HOLD[0], eye[2] + ray[2] * t - HOLD[1]


def shape(*dots):
    """An outline from dots given clockwise as the picture shows it."""
    return [D(*p) for p in dots][::-1]


def true(*points):
    return [(y - HOLD[0], z - HOLD[1]) for y, z in points][::-1]


OUTER = true((-WIDE, 5.0), (-3.1, HIGH), (WIDE - .5, HIGH), (WIDE, HIGH - .5), (WIDE, -HIGH + 1.7), (WIDE - 1.7, -HIGH), (-WIDE + 1.8, -HIGH), (-WIDE, -HIGH + 2.0))
# (for lines well inside it: its smallest corner would fold over itself)
INNER = true((-WIDE, 5.0), (-3.1, HIGH), (WIDE, HIGH), (WIDE, -HIGH + 1.7), (WIDE - 1.7, -HIGH), (-WIDE + 1.8, -HIGH), (-WIDE, -HIGH + 2.0))
PLATE = true((-6.05, 5.3), (-2.05, 10.6), (-1.3, 11.95), (WIDE - .85, 11.95), (WIDE - .75, 11.8), (WIDE - .75, -HIGH + 2.0), (WIDE - 2.0, -HIGH + .75), (-1.7, -HIGH + .75), (-2.3, -HIGH + 1.75), (-6.4, -HIGH + 1.75), (-6.4, 4.6))


def inset(points, by):
    """The same outline, so far in from its sides."""
    n = len(points)
    out = []
    for i in range(n):
        (ax, ay), (bx, by_), (cx, cy) = points[i - 1], points[i], points[(i + 1) % n]
        d0, d1 = math.hypot(bx - ax, by_ - ay), math.hypot(cx - bx, cy - by_)
        n0, n1 = (-(by_ - ay) / d0, (bx - ax) / d0), (-(cy - by_) / d1, (cx - bx) / d1)
        k = by / (1 + n0[0] * n1[0] + n0[1] * n1[1])
        out.append((bx + (n0[0] + n1[0]) * k, by_ + (n0[1] + n1[1]) * k))
    return out


def build():
    outer = OUTER
    # ---- the case: a pale metal frame, hollowed on both faces ----
    case = bar(outer, -DEEP, 0, 'Pale', .24, name='case', steps=2)
    cut(case, bar(inset(outer, .52), -.55, 1, 'Black', 0), bar(inset(INNER, .80), -5, -DEEP + .26, 'Black', 0))
    # ---- the back: a dull plate standing in a black channel, wide along the cut corner ----
    plate = bar(PLATE, -.6, -.06, 'Slate', .07, name='plate', steps=2)
    cut(plate, bar(shape((1262, 430), (1655, 505), (1620, 640), (1255, 575)), -.17, 1, 'Slate', 0))        # the shallow panel at the top
    bar(shape((1282, 452), (1632, 520), (1606, 618), (1276, 556)), -.19, -.10, 'Slate', .03, name='panel')
    # the ribbed rail down its left side, with a slanted joint near the top
    bar(shape((612, 772), (668, 742), (690, 800), (690, 830), (655, 1000), (583, 942)), -.6, -.02, 'Slate', .05, name='rail', steps=2)
    bar(shape((578, 965), (650, 1022), (548, 1560), (490, 1815), (402, 1815)), -.6, -.02, 'Slate', .05, name='rail', steps=2)
    bar(shape((565, 1060), (585, 1072), (465, 1700), (445, 1700)), -.1, .03, 'Black', .015, name='railgroove')
    bar(shape((612, 1085), (620, 1090), (510, 1640), (502, 1640)), -.1, .02, 'Slotted', .0, name='railline')
    # the lip along the bottom, between its two lights
    bar(shape((500, 1868), (782, 1872), (795, 1965), (490, 1962)), -.6, -.08, 'Slate', .05, name='lip')
    bar(shape((530, 1905), (715, 1908), (715, 1918), (530, 1915)), -.2, -.05, 'Slotted', .0, name='lipline')
    for px, py, r, hot in ((438, 1950, .27, True), (765, 1966, .24, False)):
        y, z = D(px, py)
        lathe([(-.5, r + .08), (.02, r + .08), (.05, r + .03), (.05, 0)], (-.02, y, z), (1, 0, 0), 'Black', 20, name='lightseat')
        lathe([(0, r), (.05, r * .9), (.08, r * .5), (.085, 0)], (.02, y, z), (1, 0, 0), 'Arc' if hot else 'Ember', 20, name='light')
        if hot:
            lathe([(0, r * .5), (.03, r * .4), (.035, 0)], (.095, y, z), (1, 0, 0), 'Blaze', 16, name='lighthot')
    # the company's mark
    for a in (0, 104):
        bar(shape((1192 + a, 800 + a * .1), (1238 + a, 800 + a * .1), (1110 + a, 1008 + a * .13), (1062 + a, 1006 + a * .13)), -.1, -.035, 'Mark', 0, name='mark')
    for px, py, r in ((1138, 380, .22), (698, 1212, .18), (596, 838, .15), (430, 1742, .20), (1600, 700, .16), (1420, 1700, .2)):
        y, z = D(px, py)
        screw((-.05 if px > 690 else -.01, y, z), (1, 0, 0), r)
    # ---- the edges: dark ends to the left one, buttons on the top, grips on the right ----
    m = -DEEP / 2
    left, right_, low, top = -WIDE - HOLD[0], WIDE - HOLD[0], -HIGH - HOLD[1], HIGH - HOLD[1]
    z0, z1 = low + 2.1, 4.9 - HOLD[1]
    box((m - .8, left - .035, z1 - 1.5), (m + .8, left + .3, z1), 'Matte', .03, name='edgeend')
    box((m - .8, left - .035, z0), (m + .8, left + .3, z0 + 1.4), 'Matte', .03, name='edgeend')
    box((m - .8, left - .05, z0 + 1.65), (m + .8, left + .3, z1 - 1.75), 'Pale', .04, name='edgeplate')
    box((m - .03, left - .06, z0 + 2.2), (m + .03, left, z1 - 2.3), 'Black', 0, name='edgeline')
    for a, b in ((-1.6, 1.6), (3.0, 4.3), (5.2, 6.5)):
        box((m - .45, a - HOLD[0], top - .2), (m + .45, b - HOLD[0], top + .07), 'Black', .04, name='button')
    for k in range(5):
        z = top - 1.3 - k * .62
        box((m - .95, right_ - .2, z - .2), (m + .95, right_ + .06, z + .2), 'Black', .04, name='edgegrip')
    # ---- the screen, on the side towards him: our own ----
    F = -DEEP
    glass = inset(INNER, 1.05)
    bar(inset(INNER, .82), F + .16, F + .4, 'Black', .0, name='bezel')
    bar(glass, F + .12, F + .35, 'Glass', .03, name='screen')
    ys, zs = [p[0] for p in glass], [p[1] for p in glass]
    y0, y1, z0, z1 = min(ys), max(ys), min(zs), max(zs)

    def lit(ya, za, yb, zb, paint='Ember'):
        box((F + .06, ya, za), (F + .13, yb, zb), paint, 0, name='lit')
    # a plan of streets, a marked spot on it, and lines of small print below
    cy, cz = (y0 + y1) / 2 + .4, z0 + (z1 - z0) * .60
    global TARGET
    TARGET = (cy + 1.5 + HOLD[0], cz + .1 + HOLD[1])
    for k, (a, b) in enumerate(((-5.2, 5.2), (-6.0, 6.0), (-6.0, 2.4), (-6.0, 6.0))):
        lit(cy + a, cz + 4.2 - k * 2.7 - .04, cy + b, cz + 4.2 - k * 2.7 + .04)
    for k, (a, b) in enumerate(((-3.9, 2.6), (-3.9, 4.2), (-3.9, 4.2), (-1.2, 4.2))):
        lit(cy - 4.5 + k * 3.0 - .04, cz + a, cy - 4.5 + k * 3.0 + .04, cz + b)

    def disc(r):
        return [(cy + 1.5 + r * math.cos(math.tau * k / 24), cz + .1 + r * math.sin(math.tau * k / 24)) for k in range(24)]
    for r in (.95, .52):
        cut(bar(disc(r), F + .025, F + .11, 'Arc', 0, name='ring'), bar(disc(r - .13), F - 1, F + 1, 'Arc', 0))
    bar(disc(.2), F + .025, F + .11, 'Blaze', 0, name='spot')
    for k, w in enumerate((8.4, 6.2, 7.4, 3.6)):
        lit(cy + 5.6 - w, z0 + 5.6 - k * .85, cy + 5.6, z0 + 5.84 - k * .85)
    lathe([(0, .16), (.03, .13), (.03, 0)], (F + .15, cy, z1 + .12), (-1, 0, 0), 'Bore', 14, name='lens')


BONES = {
    'Screen': (-DEEP, -HOLD[0], -HOLD[1]),
}


def whole(p):
    """The rings on the screen are small, and lose their shape if they are thinned."""
    y, z = [p[1] + HOLD[0], p[2] + HOLD[1]]
    return p[0] < -DEEP + .115 and math.hypot(y - TARGET[0], z - TARGET[1]) < 1.05


def coarser(p, level):
    """(Nothing here needs rounding off; build.py only looks at whole() when this is present.)"""
    return p
