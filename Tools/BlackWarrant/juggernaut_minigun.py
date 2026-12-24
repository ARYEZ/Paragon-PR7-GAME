# 17 JUGGERNAUT: the eight-barrelled minigun with its hanging belt. The owner's concept sheet shows its right side and its
# front at once, so the angle it is painted from was worked out first, from the round bands and the eight mouths; every
# place below was then read off the picture in centimetres. He is taken to be 220 cm tall in his armour. x = 0 is the
# front of the barrels and their middle is y = z = 0; all is moved to his palm on the carrying handle at the end. His fist
# hides the grip, and the left side and the back are not on the sheet: those are our own.
import math

from mathutils import Matrix, Vector

import kit
from kit import bar, box, cut, lathe, loft, slab
from disruptor_cannon import arc, hoop, on, tube

HAND = (-81.5, 0, 27.3)
LIGHTER = (.62, .48, .40)
GAP = .0009                     # (between the pieces of its picture)


def region(p):
    """The great rings are cut in six for the picture: whole, each would lie on it round a wide empty middle."""
    x, y, z = p.x + HAND[0], p.y + HAND[1], p.z + HAND[2]
    r = math.hypot(y, z)
    return 1 + int((math.degrees(math.atan2(z, y)) + 180) / 60.001) if 7.9 < r < 13.6 else 0

# the belt, round by round, from where it leaves the back to where it goes in below: the middle of each, and where it points
BELT = [
    ((-99.2, -12.0, 0.1), (0.94, -0.29, 0.15)),
    ((-99.8, -11.7, -4.0), (0.97, -0.22, 0.14)),
    ((-100.6, -11.5, -7.7), (0.98, -0.13, 0.13)),
    ((-101.0, -11.2, -11.4), (0.99, -0.06, 0.16)),
    ((-101.0, -11.0, -15.0), (0.98, 0.05, 0.17)),
    ((-100.9, -10.8, -18.5), (0.98, 0.08, 0.18)),
    ((-100.5, -10.5, -21.9), (0.98, 0.08, 0.21)),
    ((-99.5, -10.2, -25.1), (0.95, 0.16, 0.27)),
    ((-98.4, -10.0, -28.2), (0.95, 0.04, 0.32)),
    ((-97.1, -9.8, -31.1), (0.94, -0.01, 0.34)),
    ((-95.0, -9.5, -33.8), (0.94, 0.04, 0.33)),
    ((-92.7, -9.2, -36.6), (0.92, -0.05, 0.38)),
    ((-90.1, -9.0, -39.0), (0.88, -0.12, 0.45)),
    ((-87.0, -9.0, -40.6), (0.79, -0.29, 0.53)),
    ((-83.6, -9.0, -41.0), (0.69, -0.47, 0.56)),
    ((-80.4, -9.0, -40.1), (0.82, -0.55, 0.19)),
    ((-77.8, -9.0, -38.3), (0.85, -0.5, -0.16)),
    ((-75.8, -9.0, -37.3), (0.91, -0.23, -0.34)),
    ((-73.5, -8.8, -34.3), (0.95, -0.1, -0.31)),
    ((-71.4, -8.5, -31.6), (0.94, 0.1, -0.32)),
    ((-69.3, -8.3, -28.3), (0.92, 0.24, -0.31)),
    ((-67.6, -8.1, -25.2), (0.94, 0.19, -0.27)),
    ((-65.9, -7.9, -21.9), (0.93, 0.26, -0.25)),
    ((-64.5, -7.6, -18.9), (0.95, 0.21, -0.21)),
    ((-62.7, -7.4, -15.9), (0.99, -0.1, -0.1)),
    ((-62.2, -6.6, -12.9), (0.995, 0.0, -0.06)),
]


def sides(make):
    for s in (1, -1):
        make(s)


def drum(profile, paint, n=48, bevel=.08, bone='Root', name='drum'):
    """A round part on the barrels' axis: profile is (x, radius)."""
    x = profile[0][0]
    return lathe([(a - x, r) for a, r in profile], (x, 0, 0), (1, 0, 0), paint, n, bevel, bone, name)


def band(x0, x1, inner, outer, paint, n=48, bone='Root', name='band'):
    o = hoop([(x0, inner), (x0, outer - .15), (x0 + .15, outer), (x1 - .15, outer), (x1, outer - .15), (x1, inner)], paint, n, name)
    o['bone'], o['bevel'] = bone, 0
    return o


def screw(at, along, r, paint='Black', slot=True, bone='Root'):
    """A plain bolt head: there are too many here for each to be a fine one."""
    n = 10 if r > .36 else 8
    dip = [(.09, r * .55), (.0, r * .45), (.0, 0)] if slot and r > .36 else [(.09, 0)]
    lathe([(-.12, r), (.04, r), (.09, r * .8)] + dip, at, along, paint, n, name='bolt', bone=bone)


def ringed(x, r, count, first, size, paint, slot=False, bone='Root'):
    for k in range(count):
        y, z = on(first + 360 * k / count, 1)
        screw((x, y * r, z * r), (0, y, z), size, paint, slot, bone)


def bone_of(i):
    """The belt hangs from both ends and meets at the bottom: four bones down from the back, two down from the feed."""
    return 'BeltA%d' % (1 + min(3, i // 4)) if i < 17 else 'BeltB%d' % (1 if i > 20 else 2)


def cartridge(i):
    at, d = Vector(BELT[i][0]), Vector(BELT[i][1]).normalized()
    a, bone = at - d * 4.9, bone_of(i)
    lathe([(0, 1.2), (.10, 1.38), (.45, 1.38), (.55, 1.16), (.75, 1.16), (.9, 1.46), (3.4, 1.46)], a, d, 'Straw', 12, bone=bone, name='round')
    lathe([(3.7, 1.46), (6.5, 1.42), (7.0, 1.10), (7.6, 1.08)], a, d, 'Straw', 12, bone=bone, name='round')
    lathe([(3.35, 1.2), (3.35, 1.57), (3.75, 1.57), (3.75, 1.2)], a, d, 'Black', 12, bone=bone, name='link')
    lathe([(7.55, .6), (7.55, 1.18), (8.0, 1.2), (9.0, .98), (9.6, .62), (9.8, .3), (9.8, 0)], a, d, 'Gun', 12, bone=bone, name='nose')
    if i + 1 < len(BELT):       # the link that holds it to the next one, and the tab that sticks out at the back
        b, e = Vector(BELT[i + 1][0]), Vector(BELT[i + 1][1]).normalized()
        for k, wide in ((-1.35, .3), (2.3, .5), (-5.0, .45)):
            p, q, w = at + d * k, b + e * k, (d + e).normalized() * wide
            up = (q - p).cross(w).normalized() * .42
            loft([[tuple(c + v) for v in (w + up, w - up, -w - up, -w + up)] for c in (p, q)], 'Black', bone=bone, name='linkplate')


def build():
    fwd = (1, 0, 0)
    # ---- what spins: eight barrels, a little closer together at the front, the bands round them and the front disc ----
    B = 'Barrels'
    disc = drum([(-3.2, 0), (-3.2, 8.9), (-3.0, 9.2), (-.3, 9.3), (0, 9.05), (0, 0)], 'Slotted', 48, .06, B, 'disc')
    wide = lambda x: 6.62 - x * .026
    turn = [12 + 45 * k for k in range(8)]
    cut(disc, *[lathe([(0, 0), (0, 1.38), (6, 1.38), (6, 0)], (-4.5, *on(a, 6.62)), fwd, 'Slotted', 18) for a in turn],
        lathe([(0, 0), (0, 1.6), (6, 1.6), (6, 0)], (-4.5, 0, 0), fwd, 'Slotted', 18))
    for a in turn:
        p, q = Vector((-52.0, *on(a, wide(-52)))), Vector((-2.4, *on(a, wide(-2.4))))
        d, n = (q - p).normalized(), (q - p).length
        lathe([(0, 1.95), (n, 1.80), (n, 1.36), (n - 1.2, 1.36), (n - 1.2, 0)], p, d, 'Steel', 18, bone=B, name='barrel')
        lathe([(0, 1.35), (.02, 1.35), (.02, 0)], q - d * 1.18, d, 'Bore', 14, bone=B, name='bore')
        for x in (-5.0,):
            c = Vector((x, *on(a, wide(x))))
            lathe([(-.5, 1.8), (-.4, 2.04), (.4, 2.04), (.5, 1.8)], c, d, 'Black', 18, bone=B, name='barrelring')
    lathe([(0, 4.3), (46.0, 4.0), (48.0, 1.6), (48.0, 0)], (-51.5, 0, 0), fwd, 'Black', 18, bone=B, name='spindle')
    lathe([(0, 1.59), (.02, 1.59), (.02, 0)], (-3.4, 0, 0), fwd, 'Bore', 14, bone=B, name='bore')
    for x0, x1, r in ((-8.4, -5.4, 9.9), (-14.6, -11.3, 10.05), (-35.2, -31.0, 10.9)):
        m = (x0 + x1) / 2
        drum([(m - .7, 1.0), (m - .7, r - .8), (m + .7, r - .8), (m + .7, 1.0)], 'Black', 32, 0, B, 'spacer')
        band(x0, x1, r - 1.1, r, 'Slotted', 48, B)
        ringed(m, r, 8, 34.5, .42 if r < 10.5 else .55, 'Black', r > 10.5, B)
    band(-1.9, -1.5, 9.2, 9.42, 'Black', 48, B, 'discline')
    drum([(-50.5, 0), (-50.5, 10.6), (-46.4, 10.6), (-46.0, 10.2), (-46.0, 0)], 'Black', 40, .1, B, 'rotor')
    band(-46.2, -45.6, 9.6, 10.35, 'Plate', 40, B, 'rotorlip')
    # ---- the collar they turn in, and the housing behind it ----
    band(-51.8, -47.8, 11.0, 12.8, 'Plate', 48, name='collar')
    band(-51.0, -48.2, 12.0, 12.95, 'Slotted', 48, name='collarline')
    ringed(-49.7, 12.93, 12, 12, .5, 'Black', True)
    drum([(-60.0, 0), (-60.0, 11.4), (-51.4, 11.4), (-51.4, 0)], 'Black', 48, .1, name='jacket')
    for k in range(10):
        a = 18 + 36 * k
        arc([(-51.7, 11.3), (-51.7, 12.1), (-57.6, 12.3), (-57.6, 11.3)], a - 12, a + 12, 'Slotted', 2, .1, 'pad')
        y, z = on(a, 1)
        screw((-56.4, y * 12.2, z * 12.2), (0, y, z), .34, 'Black', False)
    drum([(-106.0, 0), (-106.0, 9.6), (-104.6, 10.8), (-60.0, 10.8), (-60.0, 0)], 'Dull', 40, .12, name='body')
    # the hoop in front of the side plate steps back towards the top, as the plate does
    band(-63.0, -59.4, 11.0, 12.7, 'Slotted', 48, name='hoop')
    band(-59.3, -58.4, 11.0, 12.0, 'Black', 48, name='hoopgap')
    ringed(-61.2, 12.7, 10, 0, .4, 'Black', True)
    # ---- the side plates: one tall flat, bent in above and below, with the company's mark ----
    def bent(angles, x0, x1, inner, outer, paint, bevel=.14, name='shell'):
        """A plate bent at the given angles, flat between."""
        rows = []
        for a in angles:
            rows.append([(x, *on(a, r)) for x, r in ((x0, inner), (x0, outer - .25), (x0 + .25, outer), (x1 - .25, outer), (x1, outer - .25), (x1, inner))])
        loft(rows, paint, name=name, bevel=bevel)
    for m in (1, -1):
        turned = lambda *a: [v if m > 0 else 180 - v for v in a]
        bent(turned(-23, 31, 48), -83.0, -63.6, 10.2, 12.9, 'Veteran', name='sideplate')
        bent(turned(-50, -25), -82.0, -65.0, 10.2, 12.6, 'Slotted', name='lowplate')
        bent(turned(49.5, 68), -82.0, -78.8, 10.0, 12.7, 'Slotted', name='slotend')
        bent(turned(49.5, 68), -67.4, -63.0, 10.0, 12.9, 'Veteran', name='slotend')
        bent(turned(50.5, 67), -79.0, -67.2, 10.0, 11.3, 'Bore', 0, name='slotfloor')
        bent(turned(54, 58), -78.4, -69.8, 11.2, 11.9, 'Plate', .06, name='slotbar')
        bent(turned(54, 58), -69.6, -68.0, 11.2, 11.9, 'Core', .03, name='slotlight')
        bent(turned(61, 64), -78.4, -68.0, 11.2, 11.7, 'Black', .06, name='slotbar')
        bent(turned(70, 88), -82.0, -63.2, 10.2, 12.5, 'Gun', name='topplate')
        for a, x in ((27, -81.6), (27, -65.2), (-19, -81.6), (-19, -65.2), (-37, -80.4), (-37, -66.6), (45, -81.6)):
            y, z = on(a if m > 0 else 180 - a, 1)
            r = 12.9 if a != -37 else 12.45
            r *= math.cos(math.radians(27 - abs(a - 4))) if -24 < a < 31 else 1
            screw((x, y * r, z * r), (0, y, z), .34, 'Black', True)
        # the mark lies on the tall flat, which leans back a little
        flat = 12.9 * math.cos(math.radians(27)) + .03
        lean = Matrix.Rotation(math.radians(-4 * m), 4, 'X')
        for d in (0, 3.0):
            o = [(-74.5 + d, -1.4), (-72.8 + d, -1.4), (-69.4 + d, 3.4), (-71.1 + d, 3.4)]
            o = o if m > 0 else [(-143.0 - x, z) for x, z in o][::-1]
            slab(o, .08, 'Mark', 0, -flat * m, name='mark').data.transform(lean)
        o = [(-80.9, -4.9), (-65.6, -4.9), (-65.6, -4.7), (-80.9, -4.7)]
        slab(o, .06, 'Black', 0, -flat * m, name='plateline').data.transform(lean)
    # ---- the back: a pale ring, then the cage the belt climbs through ----
    band(-88.6, -83.6, 10.4, 12.7, 'Slotted', 48, name='backring')
    band(-83.8, -83.0, 10.4, 12.1, 'Black', 48, name='backgap')
    ringed(-86.0, 12.7, 8, 22, .5, 'Brass')
    ringed(-86.0, 12.7, 8, 0, .38, 'Black', True)
    for x, w, r, paint in ((-92.4, 1.3, .55, 'Brass'), (-90.4, .7, .5, 'Can'), (-95.2, .8, .6, 'Can'), (-97.6, .8, .6, 'Can'), (-101.2, 1.3, .55, 'Brass'), (-103.6, .7, .5, 'Can')):
        arc([(x - w, 11.0), (x - w, 11.9 + r - .2), (x - w + .2, 11.9 + r), (x + w - .2, 11.9 + r), (x + w, 11.9 + r - .2), (x + w, 11.0)], 4, 176, paint if paint != 'Brass' else 'Slotted', 16, 0, 'cage')
        if paint == 'Brass':
            arc([(x - .6, 12.0), (x - .6, 12.62), (x + .6, 12.62), (x + .6, 12.0)], 6, 174, 'Brass', 16, 0, 'cagestrip')
    for m in (0, 1):
        arc([(-104.6, 10.6), (-104.6, 13.0), (-89.6, 13.0), (-89.6, 10.6)], *((1, 5) if m == 0 else (175, 179)), 'Black', 1, .1, 'cagefoot')
        arc([(-105.0, 10.4), (-105.0, 12.3), (-89.2, 12.3), (-89.2, 10.4)], *((-60, -8) if m == 0 else (188, 240)), 'Gun', 6, .12, 'cagelow')
    drum([(-108.4, 0), (-108.4, 6.0), (-107.8, 6.8), (-105.6, 8.4), (-105.6, 0)], 'Gun', 32, .1, name='motor')
    for k in range(6):
        y, z = on(60 * k, 7.0)
        screw((-107.6, y, z), (-1, 0, 0), .5, 'Black', True)
    tube([(-103.0, 0, 11.4), (-106.0, 0, 15.2), (-111.0, 0, 16.0), (-115.8, 0, 12.8), (-117.8, 0, 7.4), (-117.0, 0, 2.6), (-113.4, 0, -.6), (-107.6, 0, -1.4)], 1.5, 'Can', 14, 26, name='backloop')
    for p, d in (((-104.2, 0, 13.3), (-.6, 0, .75)), ((-109.2, 0, -1.3), (-1, 0, .1))):
        lathe([(-.7, 0), (-.7, 1.9), (.7, 1.9), (.7, 0)], p, d, 'Gun', 18, .1, name='loopfoot')
    # ---- below: the feed the belt goes up into ----
    slab([(-82.0, -9.0), (-69.4, -9.0), (-69.4, -13.4), (-70.4, -14.2), (-81.0, -14.8), (-82.0, -13.8)], 13.0, 'Gun', .16, name='belly', steps=2)
    slab([(-80.4, -11.4), (-71.0, -11.0), (-71.0, -13.0), (-80.4, -13.6)], 13.4, 'Black', .08, name='bellyplate')
    slab([(-67.8, -8.6), (-55.8, -8.6), (-55.8, -12.0), (-57.0, -13.2), (-67.8, -13.2)], 15.6, 'Slotted', .16, name='feed', steps=2)
    box((-67.0, -7.0, -13.6), (-57.4, 7.0, -13.1), 'Bore', 0, name='feedmouth')
    sides(lambda s: slab([(-66.4, -9.6), (-57.4, -9.6), (-57.4, -11.8), (-66.4, -11.8)], .3, 'Black', .06, s * 7.85, name='feedplate'))
    sides(lambda s: [screw((x, s * 7.8, -12.5), (0, s, 0), .3, 'Black', False) for x in (-66.6, -57.2)])
    # ---- on top: the deck, its clamp, the arm that reaches forward with its light ----
    slab([(-71.0, 15.9), (-54.6, 16.0), (-52.8, 17.6), (-52.8, 19.4), (-71.0, 19.6), (-72.2, 18.6), (-72.2, 16.8)], 11.6, 'Plate', .16, name='deck', steps=2)
    sides(lambda s: slab([(-69.8, 17.0), (-61.6, 17.0), (-60.8, 18.6), (-69.8, 18.6)], .3, 'Slotted', .08, s * 5.85, name='deckplate'))
    sides(lambda s: [screw((x, s * 5.8, z), (0, s, 0), .32, 'Black', True) for x, z in ((-55.6, 17.0), (-58.6, 17.2), (-70.8, 17.8))])
    for x0, x1 in ((-70.0, -64.6), (-59.4, -54.8)):
        slab([(x0, 16.4), (x1, 16.4), (x1 - .8, 11.0), (x0 + .8, 11.0)], 8.4, 'Gun', .14, name='deckpost', steps=2)
    slab([(-69.8, 19.2), (-55.6, 19.2), (-56.6, 21.6), (-68.8, 21.6)], 8.4, 'Slotted', .14, name='deckstep', steps=2)
    slab([(-66.4, 21.4), (-55.6, 21.4), (-55.6, 24.2), (-57.0, 25.4), (-65.4, 25.8), (-66.4, 24.8)], 6.6, 'Plate', .16, name='clamp', steps=2)
    box((-60.4, -3.8, 21.0), (-55.0, 3.8, 24.4), 'Black', .14, name='clampblock')
    sides(lambda s: [screw((x, s * 3.8, 22.6), (0, s, 0), .4, 'Slotted', True) for x in (-59.0, -56.4)])
    slab([(-53.4, 17.2), (-38.8, 17.2), (-37.0, 18.0), (-37.0, 19.8), (-40.0, 21.2), (-53.4, 21.2)], 8.6, 'Gun', .16, name='arm', steps=2)
    slab([(-54.0, 20.9), (-39.6, 20.9), (-37.2, 19.7), (-36.4, 20.0), (-39.4, 21.8), (-54.0, 21.8)], 9.4, 'Plate', .1, name='armtop')
    sides(lambda s: slab([(-49.0, 18.1), (-39.4, 18.1), (-39.4, 20.3), (-49.0, 20.3)], .1, 'Bore', 0, s * 4.32, name='armslot'))
    sides(lambda s: slab([(-45.0, 18.9), (-40.6, 18.9), (-40.6, 19.9), (-45.0, 19.9)], .3, 'Core', .04, s * 4.36, name='armlight'))
    sides(lambda s: slab([(-44.6, 19.2), (-41.0, 19.2), (-41.0, 19.6), (-44.6, 19.6)], .34, 'Blaze', .03, s * 4.40, name='armlightcore'))
    sides(lambda s: screw((-50.6, s * 4.3, 19.2), (0, s, 0), .38, 'Black', True))
    slab([(-52.4, 13.2), (-38.6, 14.6), (-38.6, 16.2), (-52.4, 15.4)], 7.0, 'Slotted', .12, name='armlow', steps=2)
    sides(lambda s: slab([(-40.4, 18.0), (-36.8, 18.8), (-35.4, 12.0), (-37.6, 11.6), (-39.4, 14.8)], 1.3, 'Slotted', .14, s * 3.6, name='armend', steps=2))
    slab([(-37.4, 13.2), (-35.7, 13.2), (-35.4, 12.0), (-37.6, 11.6)], 7.0, 'Gun', .12, name='armbar')
    for a in (74, 106):
        y, z = on(a, 1)
        box((-51.6, y * 12.4 - .9, 12.0), (-49.0, y * 12.4 + .9, 14.6), 'Black', .1, name='armfoot')
    # a guard hoop on the far side of the arm
    tube([(-58.0, 4.4, 21.0), (-57.4, 4.6, 25.2), (-54.6, 4.6, 26.8), (-50.4, 4.6, 25.6), (-46.4, 4.6, 22.2), (-45.4, 4.4, 20.6)], .8, 'Slotted', 10, 16, name='guardhoop')
    # ---- the carrying handle: a sloping grip, and the bright tube that bends from it down to the clamp ----
    path = [(-73.4, 0, 33.2), (-70.4, 0, 36.2), (-66.4, 0, 37.6), (-60.4, 0, 36.7), (-56.0, 0, 34.9), (-53.4, 0, 32.4), (-54.2, 0, 29.4), (-58.2, 0, 25.0)]
    tube(path, 1.5, 'Can', 16, 30, name='tube')
    tube([(-58.0, 0, 35.9), (-55.6, 0, 34.6), (-53.4, 0, 32.4), (-54.2, 0, 29.4), (-57.6, 0, 25.7)], 1.62, 'Steel', 16, 16, name='tubesleeve')
    tube([(-89.6, 0, 21.4), (-90.8, 0, 18.4), (-90.6, 0, 12.0)], 1.6, 'Can', 16, 8, name='tubeback')
    p, d = Vector((-90.0, 0, 21.2)), Vector((17.0, 0, 12.4)).normalized()
    ribs = [(0, 1.6), (.2, 2.1), (1.0, 2.1), (1.2, 1.85)]
    for k in range(8):
        x = 1.9 + k * 2.1
        ribs += [(x, 1.85), (x + .15, 2.0), (x + 1.4, 2.0), (x + 1.55, 1.85)]
    lathe(ribs + [(19.4, 1.85), (19.6, 2.2), (20.6, 2.2), (20.8, 1.6)], p, d, 'Grip', 20, name='grip')
    lathe([(-1.0, 0), (-1.0, 2.2), (1.4, 2.2), (1.4, 0)], (-90.6, 0, 13.4), (0, 0, 1), 'Gun', 20, .1, name='backfoot')
    lathe([(-.9, 0), (-.9, 2.1), (.9, 2.1), (.9, 0)], (-57.4, 0, 25.9), (.66, 0, .75), 'Gun', 20, .1, name='tubefoot')
    q = p + d * 15.6
    slab([(q.x - 3.4, q.z - 5.0), (q.x + 2.6, q.z - .8), (q.x + 3.0, q.z - 1.9), (q.x - .6, q.z - 4.6), (q.x - 2.8, q.z - 6.2)], 1.5, 'Black', .12, bone='Trigger', name='trigger', steps=2)
    slab([(q.x - .2, q.z - .4), (q.x + 3.0, q.z + 1.8), (q.x + 3.4, q.z - 1.8), (q.x + 1.4, q.z - 3.4)], 2.4, 'Gun', .12, name='triggerblock', steps=2)
    for i in range(len(BELT)):
        cartridge(i)
    for o in kit.PARTS:
        o.data.transform(Matrix.Translation([-c for c in HAND]))


def at(x, y, z):
    return (x - HAND[0], y - HAND[1], z - HAND[2])


# Where things are, for the game: the barrels (they turn about the forward axis), the trigger, the belt, where shots and
# empty cases come from, and the loop at the back for a second hand.
BONES = {
    'Barrels': at(-49.0, 0, 0),
    'Trigger': at(-75.2, 0, 31.0),
    **{'BeltA%d' % (k + 1): at(*BELT[k * 4][0]) for k in range(4)},
    'BeltB1': at(*BELT[25][0]),
    'BeltB2': at(*BELT[20][0]),
    'Muzzle': at(.5, 0, 0),
    'Shell': at(-62.0, -8.2, -11.0),
    'LeftHand': at(-117.0, 0, 7.4),
}
PARENTS = {'BeltA2': 'BeltA1', 'BeltA3': 'BeltA2', 'BeltA4': 'BeltA3', 'BeltB2': 'BeltB1'}
