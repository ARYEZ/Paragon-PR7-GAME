# 11 DEMOLITIONIST: the six-barrelled launcher. The owner's concept sheet shows its right side and its front at once, so
# the angle it is painted from was worked out first, from the six round barrels and the long edges; every place below was
# then read off the picture in centimetres. He is taken to be two metres tall. x = 0 is the front face and the barrels'
# middle is y = z = 0; all is moved to his palm at the end. His hand hides the grip and the trigger, and the left side, the
# back and the inside of the barrels are not on the sheet: those are our own.
import math

import bmesh
from mathutils import Matrix, Vector

import kit
from kit import add, bar, box, cut, lathe, loft, rail, ring, screw, slab

HAND = (-61.0, 0, -9.5)
LIGHTER = (.60, .46, .37)
ACROSS, UP = 4.87, 8.32         # from the middle to the barrels' middles


def sides(make):
    for s in (1, -1):
        make(s)


def both(outline, middle, make):
    """The same mark on both sides, turned round on the left so that it leans the same way to whoever looks at it."""
    make(-1, outline)
    make(1, [(2 * middle - x, z) for x, z in outline][::-1])


def hoop(section, at, paint, n=36, name='hoop'):
    """A ring round a barrel: section is its cut face, (how far forward, radius)."""
    bm = bmesh.new()
    rows = [[bm.verts.new((at[0] + d, at[1] + math.cos(a) * r, at[2] + math.sin(a) * r)) for d, r in section] for a in [math.tau * k / n for k in range(n)]]
    m = len(section)
    for k in range(n):
        for i in range(m):
            bm.faces.new((rows[k][i], rows[(k + 1) % n][i], rows[(k + 1) % n][(i + 1) % m], rows[k][(i + 1) % m]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return add(name, bm, paint, 'Root', 0)


def shell(low, out=0.0):
    """The body's section: eight-sided at the top, straight down to low."""
    w, t = 10.4 + out, 7.1 + out * .5
    return [(-w, low), (w, low), (w, 10.0 + out * .5), (t, 13.3 + out), (-t, 13.3 + out), (-w, 10.0 + out * .5)]


def slant(s, a, b, deep):
    """A tool to cut the sloping edge of the body, from a to b of the way up it."""
    p, q = Vector((10.4, 10.0)), Vector((7.1, 13.3))
    n = Vector((.707, .707))
    k = [p.lerp(q, a) + n * .3, p.lerp(q, b) + n * .3, p.lerp(q, b) - n * deep, p.lerp(q, a) - n * deep]
    return [(s * v.x, v.y) for v in k][::s]


def build():
    fwd = (1, 0, 0)
    # ---- the front block, bored for six barrels ----
    w, t, h, k = 10.45, 7.1, 13.35, 10.0
    block = bar([(-w, -k), (-t, -h), (t, -h), (w, -k), (w, k), (t, h), (-t, h), (-w, k)], -6.6, 0, 'Frame', .14, name='block', steps=2)
    wells = [(y * ACROSS, z * UP) for z in (1, 0, -1) for y in (-1, 1)]
    cut(block, *[lathe([(0, 0), (0, 3.9), (9, 3.9), (9, 0)], (-8, y, z), fwd, 'Frame', 36) for y, z in wells])
    face = bar([(-w + .55, -k + .25), (-t + .25, -h + .5), (t - .25, -h + .5), (w - .55, -k + .25), (w - .55, k - .25), (t - .25, h - .5), (-t + .25, h - .5), (-w + .55, k - .25)], -.4, .12, 'Black', .06, name='face')
    cut(face, *[lathe([(0, 0), (0, 3.9), (3, 3.9), (3, 0)], (-1.5, y, z), fwd, 'Black', 36) for y, z in wells])
    for y, z in wells:
        d = 6.2 if z < 0 else 14.8      # (the lowest pair stops in the block: there is a dark gap behind it)
        lathe([(0, 0), (0, 3.50), (d + .1, 3.50), (d + .1, 3.96), (-.3, 3.96), (-.3, 0)], (-d, y, z), fwd, 'Gun', 36, name='barrel')
        lathe([(0, 3.49), (.03, 3.49), (.03, 0)], (-d, y, z), fwd, 'Bore', 24, name='dark')
        hoop([(.28, 3.44), (.46, 3.54), (.46, 3.88), (.28, 4.04), (.04, 4.04), (.04, 3.44)], (0, y, z), 'Rim', name='rim')
    for y, z in ((0, 4.2), (0, -4.2), (-9.0, 4.2), (9.0, 4.2), (-9.0, -4.2), (9.0, -4.2)):
        screw((.1, y, z), fwd, .34, 'Gun')
    sides(lambda s: [screw((-1.1, s * 10.42, z), (0, s, 0), .3, 'Black') for z in (1.0, -8.9)])
    # ---- the body: a deep box with its upper edges cut off ----
    body = bar(shell(-2.6), -41.6, -6.75, 'Frame', .14, name='body', steps=2)
    cut(body, *[box((-23.3, s * 10.4 - .9, -1.75), (-6.9, s * 10.4 + .9, .5), 'Frame', 0) for s in (1, -1)],
        *[bar(slant(s, .24, .66, 1.0), -33.4, -20.2, 'Frame', 0) for s in (1, -1)],
        *[box((x, s * 10.4 - .16, -2.0), (x + .16, s * 10.4 + .16, 9.6), 'Frame', 0) for x in (-26.6,) for s in (1, -1)])
    sides(lambda s: box((-23.2, s * 9.5 - .05, -1.7), (-7.0, s * 9.5 + .05, .45), 'Bore', 0, name='slotfloor'))
    sides(lambda s: slab([(-25.9, -2.5), (-23.6, -2.5), (-23.6, .3), (-25.9, .3)], .24, 'Slotted', .07, s * 10.42, name='slotblock'))
    sides(lambda s: slab([(-25.9, -3.0), (-6.8, -3.0), (-6.8, -1.95), (-25.9, -1.95)], .5, 'Slotted', .09, s * 10.25, name='lowstrip'))
    # behind it the body goes on, its underside climbing
    rows = []
    for x, low in ((-52.4, 4.4), (-41.4, .8)):
        rows.append([(x, y * .985, z if z > low else low) for y, z in shell(low)])
    back = loft(rows, 'Gun', name='back', bevel=.12)
    cut(back, *[bar(slant(s, .12, .80, 1.4), -50.6, -45.2, 'Gun', 0) for s in (1, -1)])
    bar(shell(4.2, .12), -54.6, -51.4, 'Slotted', .12, name='backframe', steps=2)
    sides(lambda s: slab([(-46.6, 1.2), (-42.6, -.2), (-41.0, 1.0), (-41.4, 3.0), (-45.4, 4.0)], .5, 'Slotted', .10, s * 10.3, name='corner'))
    for x, z in ((-39.8, -1.6), (-39.8, 11.0 - 2.2), (-28.2, -1.6), (-8.0, 9.0), (-8.0, 1.6), (-45.8, 8.6)):
        sides(lambda s: screw((x, s * (10.4 if x > -41 else 10.24), z), (0, s, 0), .28))
    # the warning stripes on their dark patch, and the company's mark
    def patch(s, o):
        slab(o, .06, 'Black', .0, s * 10.42, name='patch')
    both([(-45.0 + 4.0, 3.7), (-28.1, 3.7), (-28.1, 9.35), (-41.0, 9.35)], -34.6, patch)
    slab([(-45.3, 3.75), (-41.5, 3.75), (-41.5, 9.3), (-43.0, 9.3), (-45.3, 6.6)], .06, 'Black', 0, -10.26, name='patch')
    for o in ([(-40.3, 4.1), (-37.2, 4.1), (-34.6, 9.0), (-37.6, 9.0)], [(-35.7, 4.1), (-34.0, 4.1), (-31.4, 9.0), (-33.0, 9.0)], [(-32.4, 4.1), (-28.4, 4.1), (-28.4, 8.8), (-28.9, 9.0), (-29.6, 9.0)]):
        both(o, -34.6, lambda s, q: slab(q, .06, 'Hazard', 0, s * 10.46, name='stripe'))
    # (the right side's first stripe lies over the step between the two parts of the body)
    slab([(-45.0, 4.1), (-42.2, 4.1), (-41.75, 4.9), (-41.75, 9.0), (-42.6, 9.0), (-45.0, 6.4)], .06, 'Hazard', 0, -10.31, name='stripe')
    slab([(-40.95, 6.2), (-39.4, 9.0), (-40.95, 9.0)], .06, 'Hazard', 0, -10.46, name='stripe')
    for d in (0, 3.0):
        both([(-18.6 + d, 2.8), (-16.7 + d, 2.8), (-13.5 + d, 7.8), (-15.4 + d, 7.8)], -15.5, lambda s, q: slab(q, .06, 'Mark', 0, s * 10.42, name='mark'))
    # ---- under it: the dark works, the strut, the pump the left hand takes ----
    box((-41.0, -6.6, -8.6), (-6.5, 6.6, -2.4), 'Black', .3, name='works')
    sides(lambda s: lathe([(0, 0), (0, 1.35), (.3, 1.5), (15.4, 1.5), (15.7, 1.35), (15.7, 0)], (-23.0, s * 6.6, -6.1), fwd, 'Can', 20, name='rod'))
    sides(lambda s: [box((x, s * 7.3 - .9, -8.0), (x + 1.0, s * 7.3 + .9, -2.5), 'Gun', .1, name='rodclamp') for x in (-22.2, -10.6)])
    sides(lambda s: slab([(-34.4, -2.4), (-29.6, -2.4), (-29.0, -10.6), (-32.6, -11.6), (-33.6, -8.0)], 1.1, 'Slotted', .14, s * 4.0, name='strut', steps=2))
    lathe([(0, 0), (0, 1.55), (39.0, 1.55), (39.0, 0)], (-45.0, 0, -11.75), fwd, 'Can', 24, name='tube')
    pump = [(0, 0), (0, 2.5), (.4, 2.9)]
    for i in range(11):
        x = 1.0 + i * 1.32
        pump += [(x, 2.9), (x + .12, 2.64), (x + .5, 2.64), (x + .62, 2.9)]
    lathe(pump + [(16.0, 2.9), (16.4, 2.5), (16.4, 0)], (-33.4, 0, -11.75), fwd, 'Stock', 28, bone='Pump', name='pump')
    sides(lambda s: slab([(-30.5, -.55), (-19.5, -.55), (-19.5, .55), (-30.5, .55)], .5, 'Slotted', .1, 0, bone='Pump', name='pumprib').data.transform(Matrix.Translation((0, s * 2.8, -11.75))))
    # ---- the guard: a square post in front of the hand and a bar beneath it ----
    slab([(-47.6, -2.0), (-43.2, -2.0), (-43.2, -5.0), (-44.9, -17.0), (-49.2, -17.0), (-47.6, -5.0)], 7.8, 'Frame', .18, name='post', steps=2)
    slab([(-46.6, -5.6), (-44.6, -5.6), (-45.9, -15.6), (-47.8, -15.6)], 7.98, 'Gun', .10, name='postplate')
    sides(lambda s: [screw((x, s * 4.0, z), (0, s, 0), .32, 'Black') for x, z in ((-45.9, -4.0), (-47.2, -16.3))])
    slab([(-45.4, -15.3), (-49.4, -15.3), (-54.0, -16.9), (-57.0, -18.0), (-65.0, -21.0), (-69.6, -20.4), (-69.9, -21.4), (-65.0, -22.4), (-56.6, -19.7), (-53.8, -18.7), (-45.2, -17.2)], 5.4, 'Gun', .14, name='guard', steps=2)
    # hidden by his hand: the spine under the body, the grip, the trigger
    slab([(-66.0, 5.0), (-41.5, 5.0), (-41.5, -4.4), (-49.0, -4.4), (-56.0, -4.0), (-66.0, -2.0)], 6.4, 'Gun', .2, name='spine', steps=2)
    rows = []
    for z, back, front, half in ((-2.6, -64.4, -56.6, 2.35), (-4.4, -64.2, -57.4, 2.2), (-8.0, -65.0, -58.8, 2.3), (-13.0, -66.8, -60.6, 2.3), (-18.0, -68.4, -62.2, 2.35), (-21.0, -69.2, -62.8, 2.5)):
        m, r = (front + back) / 2, (front - back) / 2
        rows.append([(m + math.copysign(abs(math.cos(u)) ** .66, math.cos(u)) * r, math.copysign(abs(math.sin(u)) ** .66, math.sin(u)) * half, z) for u in [math.tau * k / 28 for k in range(28)]])
    loft(rows[::-1], 'Stock', name='grip', bevel=.1)
    sides(lambda s: slab([(-63.6, -5.6), (-59.0, -5.6), (-59.4, -8.2), (-62.4, -18.2), (-67.6, -18.2), (-65.2, -9.6)], .3, 'Grip', .10, s * 2.24, name='gripplate'))
    slab([(-54.6, -3.8), (-52.9, -3.8), (-53.0, -5.4), (-53.9, -7.2), (-53.5, -9.0), (-54.3, -9.2), (-55.2, -7.4), (-54.9, -5.6)], 1.1, 'Black', .12, bone='Trigger', name='trigger', steps=2)
    # ---- the stock: two beams and a leaning butt plate ----
    slab([(-81.6, 13.3), (-54.0, 13.3), (-54.0, 10.2), (-76.4, 10.2), (-79.0, 7.4), (-83.8, 7.4), (-83.8, 10.0)], 6.6, 'Slotted', .18, name='topbeam', steps=2)
    sides(lambda s: slab([(-74.0, 12.4), (-57.4, 12.4), (-57.4, 11.2), (-74.0, 11.2)], .3, 'Black', .06, s * 3.28, name='beamline'))
    bar([(-2.4, 13.2), (2.4, 13.2), (2.1, 13.75), (-2.1, 13.75)], -75.0, -55.0, 'Plate', .08, name='beamtop')
    slab([(-78.6, 6.6), (-54.0, 6.6), (-54.0, 2.9), (-60.0, 2.7), (-78.6, 2.7)], 6.0, 'Slotted', .18, name='lowbeam', steps=2)
    slab([(-66.4, 7.0), (-54.0, 7.0), (-54.0, 2.4), (-66.4, 2.4)], 6.6, 'Gun', .14, name='lowsleeve', steps=2)
    sides(lambda s: [screw((x, s * 3.32, 4.7), (0, s, 0), .34, 'Black') for x in (-64.6, -56.0)])
    slab([(-77.6, 3.0), (-74.4, 3.0), (-75.2, -1.0), (-79.5, -4.4), (-84.8, -4.4), (-84.8, -1.6), (-79.6, -1.2)], 4.6, 'Gun', .16, name='brace', steps=2)
    slab([(-85.6, 13.6), (-81.0, 13.6), (-81.0, 10.4), (-84.0, 8.0), (-85.3, 0), (-85.3, -8.4), (-88.6, -8.4), (-89.1, 0), (-87.8, 8.4)], 7.4, 'Frame', .2, name='butt', steps=2)
    slab([(-88.0, 8.0), (-87.4, 8.0), (-88.6, 0), (-88.1, -8.0), (-89.7, -8.0), (-90.1, 0), (-89.3, 7.0)], 6.6, 'Grip', .2, name='pad', steps=2)
    sides(lambda s: slab([(-88.2, 9.3), (-83.0, 9.3), (-84.0, 7.9), (-88.1, 7.9)], .5, 'Plate', .08, s * 3.7, name='buttband'))
    # ---- on top: the carrying handle, a little to his right as painted, and a short rail ----
    slab([(-37.6, 13.2), (-35.2, 13.2), (-32.0, 17.0), (-31.0, 17.0), (-31.0, 19.0), (-33.6, 19.0)], 4.4, 'Slotted', .16, -4.2, name='handleback', steps=2)
    slab([(-21.8, 13.2), (-19.0, 13.2), (-17.0, 19.0), (-19.8, 19.0)], 4.4, 'Slotted', .16, -4.2, name='handlefront', steps=2)
    bar([(-5.6, 17.0), (-2.8, 17.0), (-2.1, 17.6), (-2.1, 18.6), (-2.8, 19.2), (-5.6, 19.2), (-6.3, 18.6), (-6.3, 17.6)], -31.4, -19.0, 'Hazard', .12, name='handlebar', steps=2)
    for x in (-28.8, -26.0, -23.2):
        bar([(-5.7, 16.9), (-2.7, 16.9), (-2.0, 17.5), (-2.0, 18.7), (-2.7, 19.3), (-5.7, 19.3), (-6.4, 18.7), (-6.4, 17.5)], x, x + .5, 'Black', .05, name='handleband')
    rail(-51.0, -39.0, 14.9, 'Black', 1.5, .8)
    box((-51.3, -1.1, 13.1), (-38.7, 1.1, 14.05), 'Gun', .1, name='railfoot')
    bar([(4.2, 13.2), (5.6, 13.2), (5.4, 14.0), (4.4, 14.0)], -23.0, -5.0, 'Plate', .08, name='ridge')
    sides(lambda s: screw((-9.0, s * 5.8, 13.28), (0, 0, 1), .32))
    for o in kit.PARTS:
        o.data.transform(Matrix.Translation([-c for c in HAND]))


def at(x, y, z):
    return (x - HAND[0], y - HAND[1], z - HAND[2])


# Where things are, for the game: what moves, the mouth of each barrel (so the six can go off one by one), the left hand.
BONES = {
    'Trigger': at(-53.8, 0, -3.8),
    'Pump': at(-25.2, 0, -11.75),
    'Muzzle': at(.5, -ACROSS, UP),
    'Muzzle2': at(.5, ACROSS, UP),
    'Muzzle3': at(.5, -ACROSS, 0),
    'Muzzle4': at(.5, ACROSS, 0),
    'Muzzle5': at(.5, -ACROSS, -UP),
    'Muzzle6': at(.5, ACROSS, -UP),
    'LeftHand': at(-25.2, 0, -11.75),
}
