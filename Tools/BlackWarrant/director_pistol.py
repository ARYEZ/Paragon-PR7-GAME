# 24 THE DIRECTOR: her long gold pistol. The owner's concept sheet shows its top, its left shoulder and its left side at
# once, turned some 45 degrees; lengths and the place of each fitting are read off that, taking her to stand 178 cm in her
# heels. Her hand hides the grip, the trigger and the back of the frame: those are our own, as is the far side, taken to
# be the same. Nothing on it shines.
# Centimetres: x runs out along the barrel, z is up; 0,0,0 is the middle of her palm.
import math

from kit import bar, box, cut, lathe, loft, ring, screw, slab

import kit

SIZE = 2048
LIGHTER = (.60, .46, .37)
kit.WEAR = .08
B = 5.45                        # the height of the barrel
TOP, SHOULDER, SEAM, LOW = 7.15, 6.10, 4.95, 3.50
RISE = .34                      # how much taller the front half of the slide is
FLAT, W = 1.0, 1.82             # half the width of the flat top, and of the slide


def X(px):
    """From dots of the sheet's picture, turned level and enlarged 20 times: the muzzle points left there."""
    return (1310 - px) / 59.9


def sides(make):
    for s in (1, -1):
        make(s)


def cross(out=0.0, low=SEAM, rise=0.0):
    """The slide seen from the front: a flat top, broad slanted shoulders, upright sides."""
    return [(-W - out, low), (W + out, low), (W + out, SHOULDER + out * .4 + rise), (FLAT + out * .4, TOP + out + rise), (-FLAT - out * .4, TOP + out + rise), (-W - out, SHOULDER + out * .4 + rise)]


def shoulder(s, x0, x1, up0, up1, lift, thick, paint, bevel=.04, bone='Slide', name='panel', rise=0.0):
    """A plate lying on a slanted shoulder, from up0 to up1 of the way to the top."""
    n = math.hypot(TOP - SHOULDER, W - FLAT)
    ny, nz = (TOP - SHOULDER) / n, (W - FLAT) / n
    at = lambda u, o: (s * (W + (FLAT - W) * u + ny * o), SHOULDER + (TOP - SHOULDER) * u + nz * o + rise)
    face = [at(up0, lift), at(up1, lift), at(up1, lift - thick), at(up0, lift - thick)]
    bar(face[::-s], x0, x1, paint, bevel, bone=bone, name=name)


def slide():
    S, along = 'Slide', (1, 0, 0)
    f0, f1, m1, r0 = X(410), X(245), X(872), X(1545)
    # ---- the heavy front block, a little prouder than the rest, with a round window in its top ----
    block = bar(cross(.13, SEAM + .02, .50), f0, f1, 'Gold', .10, bone=S, name='front block', steps=2)
    cut(block, lathe([(-1, 1.02), (4, 1.02)], (f0, 0, B), along, 'Bore', 32), lathe([(0, .42), (2, .42)], (X(350), 0, TOP + .20), (0, 0, 1), 'Bore', 24))
    lathe([(0, .54), (.10, .54), (.14, .50), (.14, .42), (0, .42)], (X(350), 0, TOP + .58), (0, 0, 1), 'Straw', 24, name='window rim', bone=S)
    cut(kit.PARTS[-1], lathe([(-1, .42), (1, .42)], (X(350), 0, TOP + .5), (0, 0, 1), 'Bore', 24))
    sides(lambda s: slab([(f0 + .35, SEAM + .35), (f1 - .45, SEAM + .35), (f1 - .45, SHOULDER - .12), (f0 + .35, SHOULDER - .12)], .10, 'Umber', .03, s * (W + .13), bone=S, name='cheek'))
    # ---- the long middle: a gold top, a black panel let into each shoulder, ribs along each side ----
    middle = bar(cross(rise=RISE), m1, f0 + .1, 'Gold', .08, bone=S, name='middle', steps=2)
    cut(middle, lathe([(0, .27), (2, .27)], (X(495), 0, TOP + .12), (0, 0, 1), 'Bore', 20),
        box((m1 + .1, -.92, SEAM - .5), (f0 + .3, .92, B + .85), 'Bore', 0))
    for s in (1, -1):
        shoulder(s, m1 + .22, f0 - .12, .12, .90, .05, .2, 'Black', rise=RISE)
        shoulder(s, m1 + .22, f0 - .12, .90, 1.0, .07, .2, 'Straw', .02, name='panel edge', rise=RISE)
        shoulder(s, m1 + .5, f0 - .4, .44, .52, .07, .12, 'Slotted', .02, name='panel line', rise=RISE)
        slab([(m1 + .15, SEAM + .06), (f0 - .05, SEAM + .06), (f0 - .05, SHOULDER + .22), (m1 + .15, SHOULDER + .22)], .06, 'Black', 0, s * (W + .01), bone=S, name='rib ground')
        for k in range(3):
            z = SEAM + .16 + k * .42
            slab([(m1 + .2, z), (f0 - .1, z), (f0 - .1, z + .16), (m1 + .2, z + .16)], .16, 'Gold', .03, s * (W + .05), bone=S, name='rib')
    slab([(m1 + .3, TOP + .32), (f0 - .2, TOP + .32), (f0 - .3, TOP + .40), (m1 + .4, TOP + .40)], .50, 'Straw', .03, bone=S, name='top rib')
    cut(kit.PARTS[-1], lathe([(-1, .36), (1, .36)], (X(495), 0, TOP + RISE), (0, 0, 1), 'Straw', 20))
    # ---- behind the seam: the block with two sunk pins, then the port with the pale barrel in it ----
    a, b = X(1102), X(1215)
    waist = bar(cross(.05), r0, m1 - .07, 'Gold', .09, bone=S, name='waist', steps=2)
    cut(waist, box((b, -.80, TOP - .75), (a, .80, TOP + 1), 'Bore', 0), box((r0 - 1, -.42, TOP - .26), (X(1262), .42, TOP + 1), 'Umber', 0),
        *[lathe([(0, r), (2, r)], (X(x), 0, TOP - .2), (0, 0, 1), 'Bore', 20) for x, r in ((932, .30), (1026, .20))])
    for x, r in ((932, .20), (1026, .12)):
        lathe([(0, r), (.12, r), (.12, 0)], (X(x), 0, TOP - .24), (0, 0, 1), 'Straw', 18, name='pin', bone=S)
    lathe([(0, .85), (a - b + .3, .85), (a - b + .3, 0)], (b - .15, 0, TOP - .90), along, 'Pale', 28, name='chamber')
    box((b + .35, -.35, TOP - .12), (b + 1.0, .35, TOP - .02), 'Slotted', .03, name='chamber flat')
    for s in (1, -1):
        shoulder(s, X(1045), m1 - .3, .14, .84, .09, .14, 'Umber', name='olive panel')
        shoulder(s, r0 + .3, X(1235), .10, .30, .10, .10, 'Straw', .03, name='bright edge')
        for k in range(6):      # grips for the fingers, cut on the slant
            x = r0 + .45 + k * .46
            slab([(x, SEAM + .15), (x + .22, SEAM + .15), (x + .48, SHOULDER - .08), (x + .26, SHOULDER - .08)], .12, 'Umber', .02, s * (W + .05), bone=S, name='serration')
        slab([(X(1210), SEAM + .28), (m1 - .35, SEAM + .28), (m1 - .35, SHOULDER - .20), (X(1180), SHOULDER - .20)], .10, 'Umber', .03, s * (W + .05), bone=S, name='side panel')
        slab([(X(1150), SEAM + .52), (m1 - .8, SEAM + .52), (m1 - .8, SEAM + .60), (X(1150), SEAM + .60)], .08, 'Straw', .02, s * (W + .10), bone=S, name='side line')
    slab([(r0 - .16, SEAM + .15), (r0 + .1, SEAM + .05), (r0 + .1, TOP - .30), (r0 - .10, TOP - .45)], 2.7, 'Black', .07, bone=S, name='back plate')
    # ---- low sights ----
    sides(lambda s: slab([(r0 + .25, TOP), (r0 + 1.35, TOP), (r0 + 1.2, TOP + .78), (r0 + .35, TOP + .78)], .42, 'Black', .05, s * .66, bone=S, name='back sight'))
    slab([(f1 - .85, TOP + .60), (f1 - .12, TOP + .60), (f1 - .22, TOP + .90), (f1 - .62, TOP + .90)], .34, 'Black', .05, bone=S, name='fore sight')


def barrel():
    along = (1, 0, 0)
    lathe([(0, .98), (X(200) - 3, .98), (X(200) - 3, 0)], (3.0, 0, B), along, 'Slotted', 28, name='barrel')
    # the black muzzle stands out of the block: an upper mouth and the squared shoe under it
    lathe([(0, 1.30), (.1, 1.42), (1.05, 1.42), (1.25, 1.24), (1.25, 0)], (X(240), 0, B), along, 'Black', 36, name='muzzle')
    cut(kit.PARTS[-1], lathe([(-1.6, .55), (.05, .55), (.25, .74), (1, .74)], (X(240) + 1.1, 0, B), along, 'Bore', 32))
    lathe([(0, 1.44), (.16, 1.44), (.16, 0)], (X(240) + .45, 0, B), along, 'Umber', 36, .03, name='muzzle band')
    cut(kit.PARTS[-1], lathe([(-1, 1.36), (1, 1.36)], (X(240) + .45, 0, B), along, 'Black', 36))
    slab([(X(262), LOW + .06), (X(182), LOW + .22), (X(182), B - 1.25), (X(262), B - .9)], 2.4, 'Black', .14, name='shoe', steps=2)
    lathe([(-.6, .30), (.10, .34), (.14, .30), (.14, 0)], (X(182), 0, LOW + .50), along, 'Umber', 20, name='rod')


def frame():
    r0 = X(1545)
    f = slab([(r0 + .1, SEAM - .06), (X(262), SEAM - .06), (X(262), LOW + .10), (X(300), LOW), (2.1, LOW), (-2.4, LOW - .1), (r0 + .3, LOW + .5)], 3.1, 'Umber', .12, name='frame', steps=2)
    box((r0 + .15, -1.45, SEAM - .1), (X(262), 1.45, SEAM + .06), 'Bore', 0, name='seam')
    for s in (1, -1):
        y = s * 1.55
        # the front of it is black between two gold lines, the back brown gold
        slab([(X(872), LOW + .22), (X(300), LOW + .22), (X(300), SEAM - .22), (X(872), SEAM - .22)], .14, 'Black', .04, y, name='fore panel')
        for z in (LOW + .52, LOW + .92):
            slab([(X(850), z), (X(320), z), (X(320), z + .12), (X(850), z + .12)], .14, 'Gold', .03, s * 1.62, name='fore line')
        slab([(X(1180), LOW + .30), (X(900), LOW + .30), (X(900), SEAM - .20), (X(1180), SEAM - .20)], .16, 'Gold', .05, y, name='mid plate', steps=2)
        slab([(1.5, SEAM - .55), (2.6, SEAM - .55), (2.8, SEAM - .25), (2.6, SEAM + .10), (1.7, SEAM + .10), (1.5, SEAM - .15)], .24, 'Straw', .07, s * 1.68, name='lever', steps=2)
        slab([(-3.1, SEAM - .75), (.7, SEAM - .75), (1.0, SEAM - .20), (-3.3, SEAM - .20)], .16, 'Gold', .05, y, name='back plate')
        lathe([(0, .30), (.14, .30), (.20, .24), (.20, 0)], (-1.6, s * 1.62, SEAM - .47), (0, s, 0), 'Umber', 20, name='safety')
        screw((5.0, s * 1.63, LOW + .72), (0, s, 0), .22, 'Straw')
        screw((X(286), s * 1.55, LOW + .72), (0, s, 0), .22, 'Straw')
    slab([(-3.3, SEAM - .1), (-4.0, SEAM - .12), (-4.7, SEAM - .5), (-4.85, SEAM - .85), (-4.2, SEAM - 1.0), (-3.2, LOW - .5), (-2.3, LOW - .5), (-2.3, SEAM - .1)], 2.0, 'Umber', .16, name='tang', steps=2)
    ring([(6.35, LOW + .15), (6.3, LOW - 1.1), (6.0, LOW - 1.75), (5.3, LOW - 2.05), (3.6, LOW - 2.05), (2.8, LOW - 1.85), (2.4, LOW - 1.3), (2.3, LOW - .2)], 1.05, .34, 'Black', .08, name='guard')
    slab([(3.6, LOW + .1), (4.45, LOW + .1), (4.35, LOW - .5), (4.05, LOW - 1.0), (4.15, LOW - 1.55), (3.8, LOW - 1.65), (3.5, LOW - 1.1), (3.6, LOW - .5)], .7, 'Gold', .08, bone='Trigger', name='trigger', steps=2)


def grip():
    rings = []
    for z, back, face, half in ((LOW + .1, -2.8, 2.5, 1.18), (2.6, -2.65, 2.35, 1.26), (1.2, -2.5, 2.0, 1.34), (-.8, -2.65, 1.65, 1.38), (-2.8, -3.05, 1.2, 1.36), (-4.6, -3.55, .75, 1.34), (-5.5, -3.8, .5, 1.36)):
        c, a = (face + back) / 2, (face - back) / 2
        rings.append([(c + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, z) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Umber', name='grip', bevel=.05)
    for s in (1, -1):
        slab([(-1.75, 1.8), (1.35, 1.8), (1.45, 1.55), (.9, -1.5), (.1, -4.7), (-.15, -4.95), (-2.9, -4.95), (-3.1, -4.65), (-2.3, -1.6), (-1.95, 1.5)], .24, 'Black', .09, s * 1.34, name='grip plate', steps=2)
        for k in range(5):
            z = .95 - k * 1.05
            x = -.25 - (1.2 - z) * .22
            slab([(x - 1.15, z), (x + 1.15, z + .28), (x + 1.15, z + .42), (x - 1.15, z + .14)], .10, 'Slotted', .03, s * 1.46, name='grip rib')
        lathe([(0, .30), (.12, .30), (.18, .24), (.18, .12), (.10, .10), (.10, 0)], (1.9, s * 1.2, 2.75), (0, s, 0), 'Straw', 20, name='catch')
    # ---- the gold butt, the magazine inside it, and the dark well that leaves ----
    slab([(-4.0, -5.35), (.55, -5.35), (.70, -5.65), (.60, -5.95), (-4.05, -5.95), (-4.15, -5.65)], 2.8, 'Gold', .12, name='butt', steps=2)
    slab([(-3.6, -5.94), (.15, -5.94), (.15, -5.975), (-3.6, -5.975)], 2.05, 'Bore', 0, name='well')
    slab([(-3.95, -6.0), (.45, -6.0), (.62, -6.28), (.48, -6.55), (-4.05, -6.55), (-4.15, -6.28)], 2.4, 'Gold', .12, bone='Magazine', name='mag foot', steps=2)
    slab([(-3.35, -6.1), (-2.25, -1.8), (-1.75, 2.2), (1.2, 2.5), (.8, -1.8), (-.05, -6.1)], 1.75, 'Slotted', .1, bone='Magazine', name='mag')
    slab([(-1.6, 2.3), (1.05, 2.55), (1.3, 2.82), (.95, 2.98), (-1.6, 2.72)], .95, 'Brass', .12, bone='Magazine', name='round')


def build():
    slide()
    barrel()
    frame()
    grip()


# Where things are, for the game: bones the pieces turn about or slide on, and points it asks for.
BONES = {
    'Slide': (0, 0, B),
    'Trigger': (4.0, 0, LOW),
    'Magazine': (-.5, 0, 2.4),
    'Muzzle': (X(240) + 1.3, 0, B),
    'Shell': (2.6, 0, TOP + .3),
}
