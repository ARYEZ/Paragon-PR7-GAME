# 16 DISRUPTOR: the energy cannon, a great ring with lightning caught in it. The owner's concept sheet shows its right side
# and its front at once, so the angle it is painted from was worked out first, from the eight lamps round the ring and the
# body's long edges; every place below was then read off the picture in centimetres. She is taken to be 178 cm tall in
# her boots. x = 0 is the lamps' face and the ring's middle is y = z = 0; all is moved to her palm at the end. The sheet
# shows clear air through the ring, so what holds it is on its right alone. Her hand and arm hide the grip, the trigger and
# where the cable ends, and the left side and the back are not on the sheet: those are our own.
import math

import bmesh
from mathutils import Matrix, Vector

import kit
from kit import add, bar, box, curve, lathe, loft, ring, screw, slab

HAND = (-46.0, 0, -4.0)
LIGHTER = (.62, .50, .42)


def on(a, r):
    """A place on the ring: a in degrees up from its right side, as whoever looks at that side sees it."""
    a = math.radians(a)
    return -math.cos(a) * r, math.sin(a) * r


def arc(section, a, b, paint, n=0, bevel=.08, name='arc'):
    """A piece of a ring, from a to b degrees: section is its cut face, (how far forward, radius)."""
    n = n or max(2, round(abs(b - a) / 7))
    loft([[(x, *on(a + (b - a) * k / n, r)) for x, r in section] for k in range(n + 1)], paint, name=name, bevel=bevel)


def hoop(section, paint, n=48, name='hoop'):
    bm = bmesh.new()
    rows = [[bm.verts.new((x, *on(360 * k / n, r))) for x, r in section] for k in range(n)]
    m = len(section)
    for k in range(n):
        for i in range(m):
            bm.faces.new((rows[k][i], rows[(k + 1) % n][i], rows[(k + 1) % n][(i + 1) % m], rows[k][(i + 1) % m]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return add(name, bm, paint, 'Root', .06)


def tube(points, r, paint, sides=12, steps=0, bone='Root', name='tube', fine=False):
    """A round line through the points."""
    pts = [Vector(p) for p in (curve(points, steps) if steps else points)]
    side, rows = None, []
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        side = d.cross(Vector((.1, .2, 1))) if side is None else side - d * side.dot(d)
        side.normalize()
        up = d.cross(side)
        k = r * (.35 if fine and i in (0, len(pts) - 1) else 1)
        rows.append([tuple(p + side * math.cos(t) * k + up * math.sin(t) * k) for t in [math.tau * j / sides for j in range(sides)]])
    loft(rows, paint, bone=bone, name=name)


def sides(make):
    for s in (1, -1):
        make(s)


def build():
    fwd = (1, 0, 0)
    # ---- the ring: its core, the eight lamps, and the wall behind them that they light ----
    hoop([(0, 13.25), (0, 14.9), (-.5, 15.4), (-.5, 16.4), (-8.4, 16.4), (-8.6, 16.0), (-8.6, 12.9), (-8.2, 12.6), (-1.2, 12.9)], 'Black', name='core')
    for k in range(8):
        a = 45 * k + (4 if k == 0 else -4 if k == 4 else 0)
        arc([(-.1, 13.40), (.16, 13.48), (.30, 13.66), (.30, 14.28), (.16, 14.46), (-.1, 14.54)], a - 11, a + 11, 'Core', 6, 0, 'lamp')
        arc([(.24, 13.72), (.36, 13.78), (.36, 14.14), (.24, 14.20)], a - 10.2, a + 10.2, 'Blaze', 6, 0, 'lampcore')
        for e in (a - 12.6, a + 12.6):
            arc([(-.1, 13.20), (.45, 13.35), (.45, 14.75), (-.1, 14.85)], e - 1.4, e + 1.4, 'Gun', 1, .05, 'lampend')
        arc([(-1.3, 12.92), (-5.0, 12.76), (-5.0, 12.62), (-1.3, 12.78)], a - 9.5, a + 9.5, 'Ember', 4, 0, 'litwall')
        b = 45 * k + 22.5
        arc([(-.7, 13.2), (-7.9, 12.9), (-7.7, 12.15), (-1.2, 12.45)], b - 6, b + 6, 'Gun', 2, .08, 'rib')
        arc([(-3.0, 12.5), (-4.0, 12.5), (-4.0, 12.24), (-3.0, 12.24)], b - 4, b + 4, 'Brass', 2, .03, 'contact')
        arc([(-5.6, 12.9), (-7.4, 12.9), (-7.4, 12.45), (-5.6, 12.45)], a - 8, a + 8, 'Slotted', 3, .05, 'innerplate')
    # ---- the armour round it: a smooth pale hood, blocks that clamp it, thinner rims on the far side ----
    hood = [(.25, 15.1), (-.15, 16.7), (-1.6, 17.8), (-5.2, 18.1), (-8.9, 17.1), (-8.9, 16.2)]
    arc(hood, 17, 72, 'Veteran', 12, .12, 'hood')
    arc(hood, -81, -43, 'Plate', 8, .12, 'lowhood')
    rim = [(.1, 15.1), (-.2, 16.6), (-1.0, 17.3), (-7.6, 17.3), (-8.4, 16.2)]
    for a, b in ((105, 147), (-159, -119)):
        arc(rim, a, b, 'Gun', 8, .1, 'rim')
        arc([(-2.4, 17.2), (-6.4, 17.2), (-6.0, 17.75), (-2.8, 17.75)], a + 6, b - 6, 'Slotted', 6, .08, 'rimplate')
    clamp = [(1.2, 14.95), (1.2, 17.3), (.4, 18.6), (-6.2, 19.0), (-7.2, 18.2), (-7.2, 16.2)]
    for a, b, n in ((83, 104, 2), (-28, -7, 2), (-105, -84, 2), (187, 206, 2)):
        arc(clamp, a, b, 'Plate', n, .16, 'clamp')
        m = (a + b) / 2
        arc([(-1.2, 18.6), (-5.2, 18.8), (-5.0, 19.15), (-1.4, 18.95)], m - 6, m + 6, 'Gun', 1, .06, 'clampplate')
        for e in (a + 3.4, b - 3.4):
            screw((1.2, *on(e, 16.4)), fwd, .3, 'Black', False)
    arc([(.9, 14.95), (.9, 17.0), (.2, 17.9), (-5.4, 18.0), (-6.0, 16.2)], 149, 164, 'Slotted', 2, .14, 'smallclamp')
    arc([(.2, 15.1), (0, 16.6), (-6.4, 17.0), (-6.4, 16.2)], 166, 185, 'Black', 3, .08, 'outerbed')
    arc([(-.9, 16.7), (-1.8, 16.9), (-1.8, 17.12), (-.9, 16.95)], 168, 183, 'Core', 4, 0, 'outerlight')
    arc([(.1, 15.1), (-.3, 16.9), (-7.0, 17.0), (-7.0, 16.2)], -117, -107, 'Black', 2, .08, 'outerbed')
    arc([(-1.0, 16.9), (-2.2, 16.95), (-2.2, 17.2), (-1.0, 17.15)], -116, -108, 'Edge', 2, 0, 'outerlight')
    arc([(.15, 15.1), (-.4, 16.6), (-8.4, 16.8), (-8.4, 16.2)], -41, -30, 'Black', 2, .08, 'gap')
    for a in (-38, -35.5, -33):
        arc([(-.9, 16.6), (-7.6, 16.7), (-7.4, 17.3), (-1.2, 17.2)], a - .7, a + .7, 'Gun', 1, .05, 'gaprib')
    arc([(.15, 15.1), (-.3, 16.5), (-8.4, 16.7), (-8.4, 16.2)], -5, 15, 'Gun', 3, .08, 'sideplate')
    arc([(-3.2, 16.6), (-4.4, 16.6), (-4.4, 17.0), (-3.2, 17.0)], -4, 14, 'Plate', 3, .06, 'sideedge')
    for a, r in ((24, 17.75), (45, 17.95), (66, 17.95), (-49, 17.95), (-75, 17.95)):
        y, z = on(a, 1)
        screw((-3.6, y * r, z * r), (0, y, z), .32, 'Black')
    for a in (75.5, 79.0):
        arc([(.3, 15.1), (.3, 16.3), (-6.0, 17.2), (-6.0, 16.2)], a - 1.0, a + 1.0, 'Brass' if a < 77 else 'Black', 1, .06, 'brassclip')
    # ---- the cradle behind it, on its right alone ----
    arc([(-8.4, 14.6), (-8.4, 16.5), (-18.0, 16.5), (-18.0, 14.6)], -72, -17, 'Gun', 9, .12, 'cradle')
    arc([(-8.4, 14.4), (-8.4, 16.4), (-10.0, 15.8), (-10.0, 14.0)], -17, 62, 'Gun', 12, .12, 'collar')
    arc([(-8.7, 15.6), (-8.9, 16.7), (-9.8, 16.4), (-9.8, 15.6)], -14, 58, 'Black', 10, .1, 'cradleband')
    arc([(-16.4, 16.4), (-16.4, 17.2), (-18.6, 17.2), (-18.6, 16.4)], -72, -17, 'Black', 8, .1, 'cradleback')
    arc([(-19.4, 4.0), (-19.4, 15.0), (-20.6, 15.0), (-20.6, 4.0)], -66, -20, 'Black', 7, .1, 'web')
    arc([(-8.5, 14.2), (-8.5, 17.9), (-16.8, 17.9), (-16.8, 14.2)], -18.4, -15.6, 'Slotted', 1, .12, 'shelf')
    arc([(-8.7, 16.4), (-8.7, 17.0), (-14.0, 17.0), (-14.0, 16.4)], -53, -20, 'Ember', 6, 0, 'lampbed')
    for a in (-19.6, -53.4):
        arc([(-8.7, 16.4), (-8.9, 17.5), (-14.6, 17.5), (-14.6, 16.4)], a - 1.3, a + 1.3, 'Slotted', 1, .08, 'bedend')
    arc([(-13.8, 16.4), (-13.9, 17.7), (-15.9, 17.7), (-16.2, 16.4)], -55, -18, 'Slotted', 7, .12, 'bedback')
    for k in range(6):
        a = -25.0 - 4.7 * k
        arc([(-9.3, 16.98), (-13.2, 16.98), (-13.2, 17.22), (-9.3, 17.22)], a - 1.05, a + 1.05, 'Blaze', 1, 0, 'bedlight')
    for a, x in ((-50, -15.4), (-62, -10.4), (-66, -13.0)):
        y, z = on(a, 1)
        r = 17.7 if a > -56 else 16.5
        screw((x, y * r, z * r), (0, y, z), .42, 'Brass')
    arc([(-9.0, 16.4), (-9.2, 17.0), (-16.6, 17.0), (-16.8, 16.4)], -71, -57, 'Black', 3, .08, 'lowplate')
    box((-12.7, -9.6, 3.6), (-8.4, -5.0, 10.8), 'Gun', .2, name='neck')
    for z in (4.6, 6.2, 7.8, 9.4):
        box((-12.95, -9.2, z), (-12.5, -7.6, z + .7), 'Black', .05, name='neckrib')
    # ---- the body: a dark core between two pale side plates ----
    bar([(-5.6, -1.0), (5.6, -1.0), (6.2, .4), (6.2, 5.0), (-6.2, 5.0), (-6.2, .4)], -46.0, -20.0, 'Black', .15, name='body')
    bar([(-6.1, 4.8), (6.1, 4.8), (6.1, 9.4), (4.6, 10.6), (-4.6, 10.6), (-6.1, 9.4)], -26.0, -19.6, 'Gun', .15, name='bodyfront', steps=2)
    plate = [(-26.2, 10.4), (-13.8, 10.0), (-14.8, 8.2), (-17.5, 3.2), (-26.0, 2.6), (-27.4, -.5), (-31.9, -.3), (-32.1, 1.8), (-39.5, 2.4), (-38.3, 5.4), (-27.8, 5.0), (-24.4, 8.3), (-26.2, 9.2)]
    slab(plate, 1.0, 'Plate', .13, -6.6, name='plate', steps=2)
    slab([(-26.2, 10.4), (-19.4, 10.2), (-19.4, 3.1)] + plate[4:], 1.0, 'Plate', .13, 6.6, name='plate', steps=2)
    sides(lambda s: slab([(-37.4, 3.2), (-32.0, 3.0), (-31.8, 3.9), (-37.2, 4.2)], .1, 'Bore', 0, s * 7.1, name='slot'))
    sides(lambda s: slab([(-36.7, 3.45), (-32.5, 3.25), (-32.4, 3.65), (-36.6, 3.88)], .16, 'Brass', .03, s * 7.12, name='slotbar'))
    slab([(-20.3, 4.7), (-19.3, 4.75), (-16.0, 8.4), (-17.1, 8.45)], .06, 'Core', 0, -7.1, name='slashbed')
    slab([(-19.75, 5.0), (-19.25, 5.02), (-16.6, 8.0), (-17.15, 8.02)], .18, 'Blaze', 0, -7.1, name='slash')
    slab([(-24.7, 4.9), (-24.2, 4.9), (-21.6, 7.9), (-22.1, 7.9)], .18, 'Blaze', 0, 7.1, name='slash')
    sides(lambda s: [screw((x, s * 7.1, z), (0, s, 0), r, 'Black', r > .32) for x, z, r in ((-22.2, 9.0, .34), (-22.0, 6.4, .3), (-31.0, .55, .28), (-28.3, .1, .28), (-38.2, 3.4, .24), (-27.2, 3.6, .24))])
    screw((-15.6, -7.1, 8.9), (0, -1, 0), .32, 'Black')
    lathe([(0, 0), (0, 3.3), (.4, 3.7), (2.0, 3.7), (2.4, 3.1), (3.4, 3.1), (3.8, 3.7), (5.4, 3.7), (5.8, 3.1), (6.8, 3.1), (7.2, 3.7), (10.0, 3.7), (10.0, 0)], (-20.0, -6.4, -1.4), fwd, 'Gun', 24, .08, name='turbine')
    for z in (-4.0, -1.4, 1.2):
        tube([(-19.6, -7.6, z * .6 - 1.2), (-15.0, -8.6, z - .4), (-9.6, -11.8, z - .2)], .5, 'Can', 10, 8, name='hose')
    box((-19.6, -4.4, 9.8), (-12.0, 1.6, 12.0), 'Gun', .2, name='top')
    box((-12.4, -7.5, 9.0), (-8.4, -1.6, 14.8), 'Black', .2, name='topneck')
    slab([(-19.0, 11.8), (-13.0, 11.8), (-13.6, 13.0), (-18.0, 13.0)], 2.6, 'Slotted', .12, -1.6, name='topfin')
    # the glowing coil and the copper rod between the rear housing and the plates
    for y in (-3.3, 3.3):
        coil = [(0, 0), (0, 1.3)]
        for k in range(9):
            coil += [(.15 + k * .75, 1.36), (.33 + k * .75, 1.56), (.6 + k * .75, 1.56), (.78 + k * .75, 1.36)]
        lathe(coil + [(7.2, 1.3), (7.2, 0)], (-39.2, y, 8.3), fwd, 'Core', 16, name='coil')
        lathe([(0, 0), (0, 1.8), (1.3, 1.8), (1.5, 1.6), (1.5, 0)], (-40.4, y, 8.3), fwd, 'Gun', 24, .06, name='coilend')
        lathe([(0, 0), (0, 1.4), (.6, 1.3), (.9, .8), (.9, 0)], (-32.1, y, 8.3), fwd, 'Gun', 24, .05, name='coilend')
        lathe([(0, .62), (8.0, .62)], (-33.0, y - math.copysign(-.6, y), 7.6), fwd, 'Brass', 14, name='copper')
        lathe([(0, .85), (1.0, .85)], (-29.6, y - math.copysign(-.6, y), 7.6), fwd, 'Black', 14, .05, name='copperband')
    # the rear housing, the post under it, and the leaning rest behind
    slab([(-56.8, 8.0), (-46.9, 7.9), (-44.4, 9.4), (-39.4, 9.4), (-39.4, 10.0), (-56.8, 10.0)], 11.0, 'Plate', .12, name='housing', steps=2)
    bar([(-5.5, 9.9), (5.5, 9.9), (3.5, 12.1), (-3.5, 12.1)], -56.8, -39.4, 'Veteran', .14, name='housingtop', steps=2)
    slab([(-56.6, 4.8), (-47.8, 4.1), (-46.6, 7.95), (-56.6, 8.05)], 11.0, 'Gun', .14, name='housinglow', steps=2)
    bar([(-3.0, 12.0), (3.0, 12.0), (2.6, 12.5), (-2.6, 12.5)], -53.6, -42.0, 'Slotted', .08, name='housinglid')
    sides(lambda s: screw((-54.8, s * 5.5, 6.6), (0, s, 0), .34, 'Black'))
    sides(lambda s: screw((-48.6, s * 5.5, 5.4), (0, s, 0), .28, 'Black'))
    bar([(-4.6, 5.4), (4.6, 5.4), (4.6, 9.8), (3.0, 11.3), (-3.0, 11.3), (-4.6, 9.8)], -47.5, -39.8, 'Black', .12, name='housingcore')
    slab([(-46.0, 1.4), (-41.8, 1.8), (-41.0, 7.8), (-46.0, 7.4)], 10.4, 'Slotted', .16, name='post', steps=2)
    slab([(-45.3, .6), (-42.4, .8), (-42.2, 2.6), (-45.3, 2.6)], 10.9, 'Black', .1, name='postfoot')
    loft([[(x, y * k, z0 + (z - 4.4) / 7.4 * (z1 - z0)) for y, z in ((-5, 4.4), (5, 4.4), (5.2, 9.6), (3.3, 11.8), (-3.3, 11.8), (-5.2, 9.6))] for x, k, z0, z1 in ((-56.7, 1, 4.6, 11.8), (-59.4, .98, 4.8, 11.9), (-63.8, .80, 6.4, 11.2))], 'Black', name='tail', bevel=.14)
    slab([(-59.4, 13.9), (-58.1, 12.7), (-59.0, 11.4), (-65.4, 7.2), (-67.4, 6.8), (-68.6, 8.4)], 9.6, 'Slotted', .2, name='rest', steps=2)
    slab([(-59.6, 14.4), (-58.9, 13.9), (-68.0, 8.3), (-68.8, 8.9)], 8.8, 'Grip', .16, name='pad', steps=2)
    # ---- below: the grip, the trigger, the block in front of it and the strut to the cradle ----
    slab([(-53.0, 4.8), (-38.0, 4.8), (-38.0, -1.4), (-50.6, -1.4), (-53.0, 1.0)], 7.4, 'Gun', .18, name='spine', steps=2)
    rows = []
    for z, back, front, half in ((-.6, -49.4, -42.6, 2.1), (-2.2, -49.0, -43.2, 1.85), (-6.0, -51.6, -45.8, 2.0), (-10.0, -54.4, -48.6, 2.05), (-13.0, -56.4, -50.2, 2.2)):
        m, r = (front + back) / 2, (front - back) / 2
        rows.append([(m + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * r, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, z) for u in [math.tau * k / 24 for k in range(24)]])
    loft(rows[::-1], 'Stock', name='grip', bevel=.1)
    sides(lambda s: slab([(-48.2, -2.8), (-44.6, -2.8), (-50.6, -11.6), (-54.6, -11.6)], .3, 'Grip', .1, s * 1.95, name='gripplate'))
    slab([(-56.9, -12.8), (-49.6, -12.8), (-49.6, -13.9), (-57.4, -13.9)], 4.8, 'Slotted', .14, name='gripfoot', steps=2)
    slab([(-40.8, -1.2), (-39.2, -1.2), (-39.4, -2.8), (-40.2, -4.4), (-39.8, -6.0), (-40.6, -6.1), (-41.5, -4.5), (-41.2, -2.8)], 1.0, 'Black', .1, bone='Trigger', name='trigger', steps=2)
    ring([(-44.6, -7.6), (-41.6, -8.3), (-37.4, -8.2), (-35.4, -7.2)], 1.8, .55, 'Gun', .08, name='guard')
    bar([(-4.6, -5.0), (4.6, -5.0), (5.4, -4.0), (5.4, -.8), (-5.4, -.8), (-5.4, -4.0)], -37.0, -20.4, 'Black', .15, name='works')
    slab([(-37.0, -5.2), (-31.4, -4.7), (-20.4, -4.3), (-20.4, -5.4), (-30.8, -5.8), (-32.2, -10.1), (-35.4, -10.6)], 9.4, 'Slotted', .14, name='block', steps=2)
    slab([(-34.8, -6.6), (-32.6, -6.4), (-33.0, -9.0), (-34.7, -9.3)], 9.7, 'Gun', .08, name='blockplate')
    slab([(-23.0, 2.6), (-20.4, 2.7), (-20.4, -5.8), (-23.0, -6.0)], 1.7, 'Plate', .14, -7.4, name='strut', steps=2)
    slab([(-23.0, -1.4), (-20.4, -1.3), (-20.4, -1.8), (-23.0, -1.9)], 1.9, 'Black', .05, -7.4, name='strutband')
    slab([(-25.0, -5.7), (-19.6, -5.5), (-19.6, -7.6), (-25.0, -7.8)], 4.2, 'Plate', .14, -8.4, name='strutfoot', steps=2)
    # the left hand's handle, out of sight on the sheet: it sticks out to the left
    lathe([(0, 2.4), (.8, 2.4), (1.0, 1.75), (1.6, 1.62), (3.4, 1.75), (5.4, 1.62), (7.4, 1.75), (9.4, 1.62), (10.4, 1.7), (10.6, 2.1), (11.4, 2.1), (11.6, 1.8), (11.6, 0)], (-30.0, 6.0, 1.6), (0, 1, 0), 'Grip', 24, name='sidehandle')
    # ---- the pipes over the top, and the cable that loops under her elbow ----
    tube([(-26.0, -5.0, 10.2), (-24.0, -6.2, 12.4), (-20.0, -7.4, 13.6), (-14.6, -8.0, 14.8), (-10.6, -8.0, 17.4), (-6.0, -7.0, 18.7), (-3.4, -5.0, 19.2), (-2.8, -2.4, 19.0)], .95, 'Can', 14, 30, name='pipe')
    tube([(-24.0, -2.0, 10.2), (-20.5, -4.0, 12.0), (-15.0, -6.0, 12.6), (-10.0, -9.0, 14.4), (-8.0, -9.6, 14.4)], 1.25, 'Black', 14, 20, name='pipe')
    for p, d in (((-14.8, -8.0, 14.75), (.8, 0, .5)), ((-21.2, -7.1, 13.3), (.96, -.2, .25)), ((-7.6, -7.4, 18.35), (.95, .2, .3))):
        lathe([(-.6, 0), (-.6, 1.3), (.6, 1.3), (.6, 0)], p, d, 'Plate', 16, .08, name='pipeband')
    box((-20.0, -7.8, 10.6), (-15.6, -3.4, 12.2), 'Gun', .16, name='pipebox')
    box((-26.0, -6.2, 10.4), (-22.6, -2.6, 11.4), 'Slotted', .12, name='pipefoot')
    lathe([(0, 0), (0, 1.0), (.2, 1.15), (4.0, 1.15), (4.2, 1.0), (4.2, 0)], (-5.6, -3.6, 19.0), fwd, 'Dull', 18, name='topcan')
    run = [(-22.0, -8.4, -6.8), (-25.5, -7.4, -8.4), (-30.0, -5.8, -11.3), (-35.8, -4.2, -14.6), (-42.8, -3.2, -15.9), (-49.6, -3, -14.9), (-55.4, -3, -14.0), (-60.6, -3, -15.0), (-66.8, -3, -15.7), (-71.6, -3, -14.0), (-74.6, -3, -10.4), (-74.4, -3, -6.2), (-71.6, -2.6, -1.6), (-67.0, -2.0, 3.2), (-62.4, -1.6, 6.4)]
    tube(run, 1.45, 'Dull', 16, 70, name='cable')
    tube([(-65.2, -3.6, -15.2), (-68.6, -3.8, -12.6), (-70.4, -3.9, -9.2), (-69.8, -3.8, -5.4), (-66.8, -3.4, -1.4), (-63.4, -3.0, 2.2), (-60.6, -2.8, 5.4)], 1.0, 'Can', 12, 34, name='cable2')
    fine = curve(run, 70)
    for k in (5, 14, 22, 32, 41, 58):
        p, d = Vector(fine[k]), (Vector(fine[k + 1]) - Vector(fine[k - 1])).normalized()
        lathe([(-.45, 0), (-.45, 1.72), (.45, 1.72), (.45, 0)], p, d, 'Gun', 18, .08, name='cableband')
    p, d = Vector((-55.4, -3, -14.0)), Vector((-1, 0, -.02))
    lathe([(-3.6, 0), (-3.6, 1.7), (-3.3, 1.95), (3.3, 1.95), (3.6, 1.7), (3.6, 0)], p, d, 'Black', 20, name='collar')
    lathe([(-2.4, 0), (-2.4, 1.98), (-2.2, 2.1), (2.2, 2.1), (2.4, 1.98), (2.4, 0)], p, d, 'Core', 20, name='collarlight')
    for t in (-1.1, 1.1):
        lathe([(-.28, 0), (-.28, 2.25), (.28, 2.25), (.28, 0)], p + d * t, d, 'Black', 20, .05, name='collarband')
    # (the outer bend of the cable carries a line of light)
    lit = []
    for k in range(46, 54):
        q, w = Vector(fine[k]), (Vector(fine[k + 1]) - Vector(fine[k - 1])).normalized()
        out = Vector((w.z, 0, -w.x))
        lit.append(q + (out if out.x < 0 or out.z < 0 else -out) * .62 + Vector((0, -.98, 0)))
    tube(lit, .60, 'Edge', 10, 0, name='cablelight')
    # ---- the lightning, on two bones so that the game can turn it, shake it or put it out (scale 0) ----
    def bolt(points, thick, bone):
        out = []
        for i, (y, z) in enumerate(points):
            r = math.hypot(y, z)
            k = min(1, 12.75 / r)
            out.append((-1.0 if y > 11.4 else -3.0 + (.5 if i % 2 else -.5) * (r < 11), y * k, z * k))
        tube(out, thick * 1.15, 'Blaze', 6, 0, bone, 'bolt', True)
    bolt([(-12.4, 3.3), (-9.5, 3.1), (-7.4, 3.2), (-6.0, 2.6), (-4.7, .8), (-2.9, -.7), (-1.6, -1.2), (.4, -2.4), (3.0, -2.0), (5.8, -2.3), (6.7, -.9), (8.1, 0), (10.6, .9), (11.6, .5), (13.2, .6)], .27, 'ArcA')
    bolt([(5.8, -2.3), (7.0, -2.9), (8.4, -3.7), (9.6, -3.5), (11.0, -4.0), (12.2, -5.4), (13.0, -6.0)], .25, 'ArcA')
    bolt([(-12.6, -.1), (-10.0, -.3), (-8.0, .1), (-6.5, -.6), (-4.6, -.2), (-2.9, -.7)], .17, 'ArcA')
    bolt([(.4, -2.4), (-.3, -3.8), (-1.2, -5.1), (-3.4, -5.0), (-5.1, -5.5), (-6.4, -6.5), (-7.9, -6.4), (-11.0, -7.0)], .20, 'ArcB')
    bolt([(-11.5, 5.6), (-7.9, 5.6), (-5.4, 4.9), (-2.9, 5.1), (-1.4, 6.0), (-.2, 6.4), (.5, 7.4), (2.6, 7.9), (3.4, 9.4), (4.3, 12.1)], .19, 'ArcB')
    bolt([(-6.5, -.6), (-7.6, -1.9), (-8.8, -3.1), (-9.4, -4.8)], .11, 'ArcB')
    bolt([(-1.2, -5.1), (-.7, -7.2), (.6, -9.0), (.2, -11.0), (.9, -12.7)], .11, 'ArcB')
    bolt([(8.4, -3.7), (7.8, -5.6), (8.3, -7.4), (7.6, -10.2)], .11, 'ArcA')
    for o in kit.PARTS:
        o.data.transform(Matrix.Translation([-c for c in HAND]))


def at(x, y, z):
    return (x - HAND[0], y - HAND[1], z - HAND[2])


# Where things are, for the game: the trigger, the lightning, the middle of the ring for the blast, and the left hand.
BONES = {
    'Trigger': at(-40.0, 0, -1.4),
    'ArcA': at(-3.0, 0, 0),
    'ArcB': at(-3.0, 0, 0),
    'Muzzle': at(1.5, 0, 0),
    'LeftHand': at(-30.0, 12.0, 1.6),
}
