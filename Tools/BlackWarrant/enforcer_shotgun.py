# 19 CORPORATE ENFORCER: her heavy shotgun, a second barrel under the first. The owner's concept sheet shows its whole
# right side; the angle it is painted from (23 degrees round, 22 over) was worked out from the round muzzles and the slant
# of the teeth on top, and every place below was read off the picture turned square. She is taken to be 180 cm tall in her
# heels. Her hands hide the grip, the trigger and the underside of the pump, and the left side does not show: those are our
# own. Centimetres; heights are from the middle of the big barrel until all is moved to the palm (0,0,0) at the end.
import math

from mathutils import Matrix

import kit
from kit import bar, box, cut, lathe, loft, ring, screw, slab

LIGHTER = (.60, .46, .37)
B = 8.0                         # the big barrel's height above the palm
LOW = -4.6                      # the second barrel's, below the first


def sides(make):
    for s in (1, -1):
        make(s)


def cross(half, low, high, top, under):
    """A section seen from the front with its corners taken off, more or less above and below."""
    return [(-half + under, low), (half - under, low), (half, low + under), (half, high - top), (half - top, high), (-half + top, high), (-half, high - top), (-half, low + under)]


def build():
    along = (1, 0, 0)
    # ---- the stock: a tube that drops a little towards the shoulder, an open frame under it, a rubber pad ----
    at = lambda x: (x + 24.0) * .083
    loft([[(x, y, z) for y, z in cross(1.6 - e, -2.85 + at(x) + e, .02 + at(x) - e, .85, .4)] for x, e in ((-25.2, .25), (-24.9, 0), (-23.25, 0))], 'Black', name='tubeend', bevel=.05)
    loft([[(x, y, z) for y, z in cross(1.6, -2.85 + at(x), .02 + at(x), .85, .4)] for x in (-23.1, -4.9)], 'Veteran', name='tube', bevel=.06)
    loft([[(x, y, z) for y, z in cross(1.5, -2.75 + at(x), -.08 + at(x), .85, .4)] for x in (-23.4, -4.7)], 'Black', name='tubecore')
    sides(lambda s: slab([(-22.4, -1.60), (-6.0, -.24), (-6.0, -.36), (-22.4, -1.72)], .06, 'Black', 0, s * 1.6, name='tubeline'))
    frame = slab([(-23.3, -2.2), (-5.0, -.8), (-1.0, -.8), (-1.0, -4.1), (-3.8, -4.6), (-11.7, -7.7), (-19.8, -12.0), (-21.4, -12.2)], 2.1, 'Black', .14, name='frame', steps=2)
    cut(frame,
        slab([(-18.7, -3.35), (-13.4, -3.0), (-14.1, -5.2), (-18.95, -5.35)], 5, 'Black', 0),
        slab([(-19.1, -5.95), (-15.3, -5.8), (-15.7, -7.1), (-19.55, -8.9)], 5, 'Black', 0),
        slab([(-21.9, -3.5), (-20.5, -3.4), (-20.95, -8.4)], 5, 'Black', 0))
    sides(lambda s: slab([(-12.9, -3.9), (-11.6, -6.9), (-4.4, -4.1), (-4.0, -2.6), (-9.4, -3.3)], .16, 'Gun', .06, s * 1.08, name='webplate'))
    sides(lambda s: slab([(-19.0, -9.4), (-12.5, -6.1), (-12.7, -7.0), (-19.2, -10.4)], .12, 'Slotted', .04, s * 1.07, name='armplate'))
    sides(lambda s: slab([(-19.0, -5.52), (-14.6, -5.36), (-14.6, -5.50), (-19.0, -5.68)], .1, 'Plate', .02, s * 1.06, name='barline'))
    sides(lambda s: screw((-14.55, s * 1.05, -5.9), (0, s, 0), .32, 'Plate'))
    sides(lambda s: slab([(-12.55, -3.0), (-12.3, -2.25), (-10.2, -2.05), (-10.05, -2.75)], .2, 'Core', .05, s * 1.12, name='stocklight'))
    sides(lambda s: slab([(-12.7, -3.42), (-12.6, -3.14), (-9.5, -2.86), (-9.4, -3.12)], .16, 'Arc', .03, s * 1.12, name='stockstrip'))
    slab([(-25.45, -2.0), (-24.9, -1.6), (-23.3, -1.9), (-20.6, -12.0), (-21.3, -12.35), (-22.35, -12.1)], 2.9, 'Grip', .2, name='pad', steps=2)
    for k in range(9):
        z = -3.0 - k * 1.02
        x = -25.42 + (-2.0 - z) * .307
        slab([(x - .06, z), (x + .5, z - .12), (x + .5, z - .42), (x - .02, z - .30)], 2.3, 'Black', .04, name='padrib')
    # ---- the receiver: a collar, a pale upper with a plate that comes down over the grip, dark works below ----
    bar(cross(1.95, -1.6, 2.45, 1.0, .4), -4.8, -2.35, 'Slotted', .1, name='collar', steps=2)
    for x in (-4.9, -2.4):
        bar(cross(1.88, -1.5, 2.36, 1.0, .4), x, x + .2, 'Bore', 0, name='collargap')
    upper = bar(cross(2.05, -1.0, 2.95, 1.25, .3), -2.2, 12.2, 'Veteran', .1, name='upper', steps=2)
    cut(upper, *[slab([(4.6, -1.5), (4.6, .62), (11.6, .62), (11.6, -1.5)], .9, 'Black', 0, s * 2.05) for s in (1, -1)],
        *[box((8.4, s * 1.6 - .45, 2.0), (9.3, s * 1.6 + .45, 2.4), 'Black', 0) for s in (1, -1)])
    slab([(-2.6, .4), (12.2, .4), (12.2, -5.2), (11.0, -5.4), (4.0, -4.9), (-1.6, -4.4), (-2.6, -3.6)], 3.2, 'Black', .12, name='works', steps=2)
    for s in (1, -1):
        slab([(-2.1, .70), (4.4, .82), (4.3, .3), (2.1, -2.2), (-.9, -2.25), (-2.1, -.9)], .3, 'Slotted', .1, s * 2.0, name='cheek', steps=2)
        screw((-1.0, s * 2.15, -.05), (0, s, 0), .36, 'Black')
        screw((2.9, s * 2.15, .15), (0, s, 0), .24, 'Black')
        # the works that show through behind her finger: the bolt and two rods
        slab([(4.9, -.55), (10.9, -.55), (11.2, -.2), (10.9, .30), (4.9, .30)], .3, 'Plate', .08, s * 1.66, name='bolt', steps=2)
        for x in (5.5, 7.6, 9.7):
            slab([(x, -.5), (x + .3, -.5), (x + .3, .25), (x, .25)], .1, 'Black', 0, s * 1.83, name='boltline')
        lathe([(0, 0), (0, .22), (6.6, .22), (6.6, 0)], (4.8, s * 1.66, -1.15), along, 'Can', 14, name='rod')
        slab([(3.6, -1.75), (11.4, -1.75), (11.4, -2.2), (3.2, -2.2)], .3, 'Slotted', .06, s * 1.68, name='rodrail')
        slab([(3.4, -2.7), (10.8, -2.75), (10.8, -4.4), (4.2, -4.2)], .16, 'Gun', .06, s * 1.64, name='lowplate')
        # the pale upright in front of the trigger, and the block with the long light
        slab([(11.9, .98), (15.0, .98), (15.0, -5.7), (13.2, -6.3), (11.3, -6.3), (11.1, -5.2), (11.9, -2.4)], .5, 'Slotted', .12, s * 1.85, name='upright', steps=2)
        screw((13.2, s * 2.1, -3.6), (0, s, 0), .34, 'Black')
        slab([(15.15, .80), (23.7, .55), (25.9, -1.35), (23.3, -2.4), (22.7, -5.3), (15.15, -5.4)], .5, 'Gun', .12, s * 1.85, name='block', steps=2)
        slab([(15.75, -3.30), (21.45, -3.30), (21.75, -3.0), (21.75, -2.35), (21.45, -2.05), (15.75, -2.05), (15.45, -2.35), (15.45, -3.0)], .10, 'Bore', .03, s * 2.09, name='lightbed')
        slab([(15.8, -3.08), (21.35, -3.08), (21.55, -2.85), (21.55, -2.5), (21.35, -2.27), (15.8, -2.27), (15.6, -2.5), (15.6, -2.85)], .22, 'Core', .06, s * 2.08, name='light', steps=2)
        slab([(16.1, -2.8), (21.05, -2.8), (21.15, -2.68), (21.05, -2.56), (16.1, -2.56), (16.0, -2.68)], .05, 'Blaze', .02, s * 2.20, name='lightcore')
        for x, z in ((18.2, .05), (22.7, .0), (22.0, -4.8), (15.9, -4.8)):
            screw((x, s * 2.1, z), (0, s, 0), .22, 'Black')
        slab([(16.6, -1.10), (22.6, -1.10), (22.6, -.92), (16.6, -.92)], .10, 'Slotted', 0, s * 2.12, name='blockline')
    slab([(12.0, .6), (23.4, .4), (25.3, -1.35), (22.9, -2.4), (22.5, -5.6), (12.0, -5.8)], 3.4, 'Black', .08, name='blockcore')
    slab([(12.2, -5.3), (22.6, -5.2), (26.2, -6.2), (26.2, -7.4), (25.2, -7.8), (13.8, -7.8), (12.6, -7.0)], 2.7, 'Black', .16, name='belly', steps=2)
    sides(lambda s: slab([(14.6, -6.6), (19.6, -6.6), (19.6, -6.9), (14.6, -6.9)], .1, 'Slotted', .03, s * 1.36, name='bellyline'))
    sides(lambda s: [slab([(x, -6.5), (x + .7, -6.5), (x + .7, -7.2), (x, -7.2)], .16, 'Slotted', .05, s * 1.36, name='bellytab') for x in (21.6, 22.9, 24.2)])
    # ---- on top: a fat lamp tube with a magenta lens, on its mount ----
    T = 5.0
    lathe([(0, .55), (.5, .95), (1.5, 1.22), (10.2, 1.22), (10.2, 1.1), (10.45, 1.1), (10.45, 1.24), (17.3, 1.24), (17.3, 0)], (-1.2, 0, T), along, 'Veteran', 32, name='lamp')
    lathe([(0, .55), (0, 0), (.01, 0)][::-1], (-1.2, 0, T), along, 'Black', 32, name='lampback')
    lathe([(0, 1.2), (0, 1.32), (1.35, 1.32), (1.45, 1.2), (1.45, .98), (1.0, .95), (1.0, 0)], (16.2, 0, T), along, 'Black', 32, name='bezel')
    lathe([(0, .94), (.12, .92), (.30, .62), (.36, 0)], (17.2, 0, T), along, 'Core', 28, name='lens')
    lathe([(0, .5), (.05, .42), (.06, 0)], (17.51, 0, T), along, 'Blaze', 20, name='lenscore')
    slab([(-3.5, 2.8), (9.2, 2.8), (9.2, 4.4), (0, 4.4), (-.6, 3.7), (-3.3, 3.5)], 2.5, 'Slotted', .12, name='mount', steps=2)
    sides(lambda s: slab([(.4, 3.25), (8.6, 3.25), (8.6, 3.5), (.4, 3.5)], .12, 'Black', 0, s * 1.24, name='mountline'))
    slab([(9.0, 2.6), (17.6, 2.2), (17.6, 3.25), (9.0, 3.25)], 2.4, 'Slotted', .1, name='mountfront', steps=2)
    slab([(9.1, 3.2), (17.1, 3.2), (17.1, 4.2), (9.1, 4.2)], 1.3, 'Black', 0, name='mountgap')
    sides(lambda s: screw((9.6, s * 1.2, 2.95), (0, s, 0), .3, 'Plate'))
    # ---- the rail of teeth ----
    slab([(17.4, 1.7), (44.0, 1.7), (44.0, 2.75), (43.6, 2.95), (17.4, 3.0)], 1.9, 'Black', .06, name='railbase')
    slab([(17.9, 2.9), (44.6, 2.9), (44.6, 3.3), (44.2, 3.45), (17.9, 3.5)], 2.3, 'Slotted', .05, name='railtop')
    for k in range(20):
        x = 18.2 + k * 1.325
        bar([(-1.2, 3.4), (1.2, 3.4), (1.2, 3.75), (.95, 4.1), (-.95, 4.1), (-1.2, 3.75)], x, x + .72, 'Plate', .05, name='tooth')
    # ---- the big barrel in its eight-sided jacket, its sleeve and its brass mouth ----
    jacket = bar(cross(1.95, -1.95, 1.95, 1.14, 1.14), 12.0, 44.0, 'Veteran', .07, name='jacket', steps=2)
    cut(jacket, *[box((x, s * 1.95 - .22, .16), (x + 2.3, s * 1.95 + .22, .52), 'Black', 0) for s in (1, -1) for x in (32.3, 37.4)])
    for s in (1, -1):
        n = (0, s * .7071, .7071)
        for x in (23.4, 28.7):
            screw((x, s * 1.38, 1.38), n, .30, 'Black')
        lathe([(-.1, .42), (.06, .42), (.06, 0)], (38.6, s * 1.38, 1.38), n, 'Black', 4, name='stud')
        lathe([(-.1, .2), (.10, .2), (.10, 0)], (38.6, s * 1.38, 1.38), n, 'Plate', 10, name='studpin')
    hole = lambda r, x, z: lathe([(0, 0), (0, r), (8, r), (8, 0)], (x, 0, z), along, 'Bore', 32)
    lathe([(0, 0), (0, 2.02), (.3, 2.02), (.3, 0)], (43.9, 0, 0), along, 'Bore', 36, name='sleevegap')
    cut(lathe([(0, 0), (0, 2.1), (.12, 2.2), (4.2, 2.2), (4.2, 0)], (44.15, 0, 0), along, 'Veteran', 36, .04, name='sleeve'), hole(1.8, 44.8, 0))
    cut(lathe([(0, 0), (0, 2.24), (.1, 2.36), (.72, 2.36), (.84, 2.26), (.84, 0)], (48.3, 0, 0), along, 'Slotted', 36, name='mouth'), hole(2.12, 48.0, 0))
    cut(lathe([(0, 0), (0, 2.13), (.62, 2.13), (.62, 0)], (48.32, 0, 0), along, 'Brass', 36, name='mouthring'), hole(1.84, 48.0, 0))
    slab([(45.2, 2.1), (48.4, 2.1), (48.4, 2.75), (48.1, 2.9), (45.7, 2.9)], .9, 'Plate', .08, name='frontsight', steps=2)
    # ---- the second barrel, and the small light between the two ----
    cut(lathe([(0, 0), (0, 1.62), (.12, 1.72), (4.3, 1.72), (4.3, 0)], (44.0, 0, LOW), along, 'Gun', 32, .04, name='second'), hole(1.42, 45.0, LOW))
    lathe([(0, 1.45), (16.6, 1.45), (16.6, 0)], (27.5, 0, LOW), along, 'Can', 24, name='secondtube')
    cut(lathe([(0, 0), (0, 1.80), (.1, 1.92), (.8, 1.92), (.92, 1.82), (.92, 0)], (48.3, 0, LOW), along, 'Black', 32, name='secondmouth'), hole(1.48, 48.0, LOW))
    box((44.2, -1.25, LOW + 1.4), (47.7, 1.25, -1.88), 'Black', .08, name='bridge')
    sides(lambda s: slab([(44.5, -2.45), (47.3, -2.45), (47.4, -2.33), (47.4, -1.93), (47.3, -1.81), (44.5, -1.81), (44.4, -1.93), (44.4, -2.33)], .3, 'Core', .05, s * 1.28, name='bridgelight', steps=2))
    sides(lambda s: slab([(44.75, -2.21), (47.05, -2.21), (47.05, -2.05), (44.75, -2.05)], .05, 'Blaze', .02, s * 1.44, name='bridgecore'))
    slab([(24.0, -1.6), (44.2, -1.6), (44.2, -3.1), (24.0, -3.1)], 1.5, 'Black', .05, name='rib')
    sides(lambda s: [slab([(x, -2.0), (x + w, -2.0), (x + w, -2.5), (x, -2.5)], .3, 'Slotted', .06, s * .78, name='ribtab') for x, w in ((28.2, .5), (30.2, 1.6), (33.6, .6), (35.6, 1.2), (39.0, .6), (41.0, 1.4))])
    # ---- the pump, which runs back over the pale block behind it ----
    bar(cross(1.8, -5.35, -2.80, .5, .5), 22.6, 28.3, 'Slotted', .08, name='pumpblock', steps=2)
    P = 'Pump'
    grip = bar(cross(2.05, -7.0, -2.62, .7, 1.2), 28.0, 40.6, 'Gun', .12, bone=P, name='pump', steps=2)
    cut(grip, *[bar([(s * 1.95, -6.2), (s * 1.95, -3.9), (s * 2.4, -3.9), (s * 2.4, -6.2)][::s], 29.6 + k * 1.15, 30.1 + k * 1.15, 'Black', 0) for s in (1, -1) for k in range(9)])
    slab([(27.95, -2.75), (28.7, -2.7), (28.7, -7.3), (28.2, -7.1), (27.95, -6.4)], 4.3, 'Slotted', .1, bone=P, name='pumplip', steps=2)
    slab([(40.4, -2.95), (44.0, -3.05), (44.0, -6.0), (43.5, -6.75), (40.9, -6.85), (40.4, -7.1)], 3.95, 'Black', .16, bone=P, name='pumpend', steps=2)
    sides(lambda s: slab([(28.9, -3.05), (43.6, -3.38), (43.6, -3.52), (28.9, -3.2)], .06, 'Slotted', 0, s * 2.03, bone=P, name='pumpline'))
    sides(lambda s: screw((42.2, s * 1.97, -5.0), (0, s, 0), .3, 'Slotted', bone=P))
    # ---- the guard and the trigger ----
    ring([(11.6, -5.6), (11.5, -6.4), (10.9, -6.9), (5.6, -6.85), (4.3, -6.5), (3.5, -5.6), (3.3, -4.6)], 1.15, .40, 'Frame', .08, name='guard')
    sides(lambda s: screw((11.35, s * .6, -6.55), (0, s, 0), .4, 'Plate'))
    slab([(6.6, -4.5), (7.6, -4.6), (7.5, -5.2), (7.15, -5.75), (7.25, -6.35), (6.85, -6.45), (6.5, -5.8), (6.55, -5.1)], .8, 'Black', .08, bone='Trigger', name='trigger', steps=2)
    # ---- the grip, under her hand ----
    rings = []
    for z, back, face, half in ((-3.9, -2.2, 4.0, 1.35), (-4.8, -2.3, 3.6, 1.45), (-6.2, -2.4, 2.9, 1.52), (-8.2, -2.9, 2.2, 1.58), (-10.2, -3.6, 1.5, 1.58), (-12.2, -4.3, .9, 1.58), (-13.6, -4.8, .6, 1.62), (-14.1, -4.9, .45, 1.5)):
        c, a = (face + back) / 2, (face - back) / 2
        rings.append([(c + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * a, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, z) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rings[::-1], 'Stock', name='grip', bevel=.05)
    sides(lambda s: slab([(-1.5, -6.0), (2.0, -6.0), (2.1, -6.2), (.4, -12.4), (.2, -12.9), (-3.5, -12.9), (-3.7, -12.5), (-2.1, -8.2), (-1.7, -6.3)], .22, 'Grip', .08, s * 1.56, name='gripplate'))
    for k in range(6):
        z = -7.0 - k * 1.0
        x = .1 + (z + 7.0) * .36
        sides(lambda s: slab([(x - 1.35, z), (x + 1.35, z + .3), (x + 1.35, z + .54), (x - 1.35, z + .24)], .1, 'Black', .03, s * 1.68, name='griprib'))
    slab([(-4.95, -14.0), (.5, -14.0), (.45, -14.5), (-4.95, -14.5)], 2.7, 'Black', .14, name='gripfoot', steps=2)
    for o in kit.PARTS:
        o.data.transform(Matrix.Translation((0, 0, B)))


# Where things are, for the game: bones the pieces turn about or slide on, and points it asks for.
BONES = {
    'Pump': (34.0, 0, B + LOW),
    'Trigger': (7.1, 0, B - 4.6),
    'Muzzle': (49.4, 0, B),
    'Muzzle2': (49.4, 0, B + LOW),
    'Shell': (8.0, -2.4, B - .1),
    'LeftHand': (34.5, 0, B - 6.6),
}
