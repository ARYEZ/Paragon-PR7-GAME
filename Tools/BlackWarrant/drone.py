# 10 DRONE OPERATOR: his small flying drone. The owner's concept sheet shows it once, from below and to one side, so the
# angle it is painted from and its sizes were worked out together from the two rings and the body's corners, and the depth
# of the legs and the eyes from their left and right ones (it is taken to be the same on both sides). Centimetres, taking
# it to hover level with him: x is forward, y its left, and z = 0 the plane of the two lit rings. What its body hides
# (the back and the top) is our own.
import math

import bmesh
from mathutils import Vector

from kit import add, bar, box, curve, lathe, loft, screw, slab

LIGHTER = (.55, .57, .47)        # (from the second on, how much is kept after coarser has had its turn)
SPARE = ('Root', 'RotorL', 'RotorR', 'Camera')
PARENTS = {'Eyes': 'Camera'}
SPAN, NEAR = 12.2, math.radians(-28)        # from the middle to each ring's middle, and which way the painter looks from




def ringed(p):
    """Whether a point is on one of the two rings, and its place among the ring's 56 sides."""
    y = p.y - math.copysign(SPAN, p.y)
    k = math.atan2(y, p.x) / math.tau * 56
    return 5.8 < math.hypot(p.x, y) < 8 and p.z > -.2 and abs(p.y) > 4.22 and abs(k - round(k)) < 1e-3, round(k)


def coarser(p, level):
    """From afar the rings lose every other side, evenly: thinned like the rest, their light went wavy."""
    on, k = ringed(p)
    if on and k % 2:
        y = math.copysign(SPAN, p.y)
        a, r = math.tau * (k + 1) / 56, math.hypot(p.x, p.y - y)
        return Vector((r * math.cos(a), y + r * math.sin(a), p.z))
    return p


def whole(p):
    """The rings and the eyes keep their round shape."""
    return ringed(p)[0] or p.x > -.6 and math.hypot(abs(p.y) - 1, p.z + 8.98) < .95

def region(p):
    """The two rings are cut into eighths on the picture: whole, they would lie on it round a wide empty middle."""
    y = p.y - math.copysign(SPAN, p.y)
    return 1 + int((math.atan2(y, p.x) / math.tau % 1) * 8) + (8 if p.y > 0 else 0) if math.hypot(p.x, y) > 5.8 and p.z > -.2 and abs(p.y) > 4.25 else 0

def sides(make):
    for s in (1, -1):
        make(s)


def hoop(section, at, paint, n=56, bevel=0.0, name='hoop'):
    """A ring lying flat: section is its cut face, (radius, height) all the way round."""
    bm = bmesh.new()
    rows = [[bm.verts.new((at[0] + math.cos(a) * r, at[1] + math.sin(a) * r, at[2] + z)) for r, z in section] for a in [math.tau * k / n for k in range(n)]]
    m = len(section)
    for k in range(n):
        a, b = rows[k], rows[(k + 1) % n]
        for i in range(m):
            bm.faces.new((a[i], b[i], b[(i + 1) % m], a[(i + 1) % m]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return add(name, bm, paint, 'Root', bevel)


def limb(points, paint, n=8, bone='Root', name='limb', flat=1.0):
    """A strut through points of (x, y, z, radius); flat below one makes it thinner from side to side."""
    ps = [Vector(p[:3]) for p in points]
    rings = []
    for i, p in enumerate(ps):
        d = (ps[min(i + 1, len(ps) - 1)] - ps[max(i - 1, 0)]).normalized()
        u = d.cross(Vector((0, 1, 0)) if abs(d.y) < .8 else Vector((0, 0, 1))).normalized()
        v = d.cross(u)
        rings.append([p + (u * math.cos(a) + v * math.sin(a) * flat) * points[i][3] for a in [math.tau * (k + .5) / n for k in range(n)]])
    return loft(rings, paint, bone=bone, name=name)


def rotor(s):
    at, up, bone = (0, s * SPAN, 0), (0, 0, 1), 'RotorL' if s > 0 else 'RotorR'
    # the ring: a dark bowl, bright along its top edge, with the light round the outside of its foot
    hoop([(5.86, .02), (6.0, -.10), (6.08, -.04), (6.10, .50), (6.34, .56), (7.10, 1.18), (7.60, 1.70), (7.62, 1.98), (7.34, 2.00), (6.95, 1.72), (6.45, 1.36), (6.08, .92), (5.90, .50)], at, 'Matte', name='duct')
    hoop([(7.52, 1.60), (7.90, 1.78), (7.95, 1.86), (7.95, 2.14), (7.86, 2.22), (7.34, 2.18), (7.30, 1.94), (7.5, 1.9)], at, 'Steel', name='lip')
    hoop([(6.05, -.06), (6.18, -.02), (6.24, .12), (6.27, .52), (6.05, .54)], at, 'Lamp', name='light')
    for k in range(3):      # clamps over the bright edge
        a = NEAR + math.radians(20 + 120 * k)
        limb([(7.20 * math.cos(a) + at[0], at[1] + 7.20 * math.sin(a), 2.08, .30), (8.0 * math.cos(a) + at[0], at[1] + 8.0 * math.sin(a), 2.02, .30), (7.62 * math.cos(a) + at[0], at[1] + 7.62 * math.sin(a), 1.45, .24)], 'Black', 6, name='clamp')
    # what holds the motor in the middle of it: two pairs of thin struts
    for a in (-16, 16, 164, 196):
        a = NEAR + math.radians(a)
        limb([(at[0] + math.cos(a) * r, at[1] + math.sin(a) * r, z, w) for r, z, w in ((.8, .55, .22), (3.2, .78, .16), (6.35, .92, .20))], 'Black', 6, name='strut')
    lathe([(0, .55), (.12, .72), (.62, .72), (.70, 1.30), (1.55, 1.36), (1.62, 1.22), (1.72, 0)], (0, s * SPAN, -3.0), up, 'Black', 28, name='motor')
    lathe([(0, 1.12), (.08, 1.16), (.42, 1.16), (.50, 1.04), (.92, .74), (1.02, .56), (1.02, 0)], (0, s * SPAN, .05), up, 'Black', 28, name='cap')
    # what turns: the hub and two broad blades
    lathe([(0, 0), (0, 1.22), (.08, 1.30), (1.02, 1.30), (1.10, 1.22), (1.10, 0)], (0, s * SPAN, -1.20), up, 'Gun', 28, bone=bone, name='hub')
    for half in (0, math.pi):
        a = NEAR + math.pi / 2 + half
        out, side = Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0)) * s
        rings = []
        for r, chord, pitch in ((.9, 1.3, 34), (1.7, 1.9, 32), (2.8, 2.5, 27), (4.0, 2.45, 22), (5.0, 2.0, 18), (5.5, 1.4, 16), (5.66, .8, 16)):
            t = math.radians(pitch)
            c, n = side * math.cos(t) + Vector((0, 0, math.sin(t))), Vector((0, 0, math.cos(t))) - side * math.sin(t)
            m = Vector((0, s * SPAN, -.68)) + out * r
            rings.append([m + c * chord * u + n * v for u, v in ((-.5, 0), (-.3, .09), (.1, .13), (.42, .08), (.5, 0), (.42, -.05), (.1, -.05), (-.3, -.04))])
        loft(rings, 'Black', bone=bone, name='blade')
    # the arm under it, and the bracket that ties the ring to the body
    limb([(-1.2, s * 3.9, -2.45, .74), (-1.2, s * 5.4, -2.45, .66), (-.35, s * 10.9, -2.62, .50), (0, s * 12.2, -2.62, .56)], 'Black', 8, name='arm')
    limb([(-.7, s * 5.2, -1.92, .20), (0, s * 11.0, -2.10, .16)], 'Slotted', 6, name='armline')
    box((-2.5, min(s * 2.2, s * 4.7), -.75), (-.1, max(s * 2.2, s * 4.7), .75), 'Black', .16, name='bracket')
    screw((-1.3, s * 3.6, .72), up, .32, 'Steel')


def leg(s):
    # the pale plate at the hip, on a stub from the body
    limb([(-2.6, s * 3.9, -5.6, .85), (-2.6, s * 7.0, -5.3, .70)], 'Black', 8, name='hipstub')
    slab([(-3.7, -6.35), (-2.5, -6.55), (-1.75, -5.7), (-1.15, -4.0), (-1.3, -3.35), (-2.0, -3.25), (-2.9, -4.4), (-3.85, -5.6)], .75, 'Steel', .14, s * 7.35, name='hip', steps=2)
    screw((-2.55, s * 7.72, -5.5), (0, s, 0), .40, 'Black')
    screw((-1.75, s * 7.72, -3.95), (0, s, 0), .24, 'Black')
    # the back leg reaches out level and ends in an upright foot; the middle one goes down to a small flat one
    limb([(-2.9, s * 6.6, -5.95, .62), (-5.0, s * 7.2, -5.75, .52), (-9.9, s * 8.4, -5.45, .36)], 'Black', 8, name='backleg')
    limb([(-3.6, s * 6.86, -5.30, .17), (-9.3, s * 8.24, -5.02, .13)], 'Plate', 6, name='legline')
    slab([(-10.7, -4.2), (-10.45, -3.95), (-9.95, -3.95), (-9.75, -4.3), (-9.75, -6.5), (-9.45, -6.75), (-9.5, -7.0), (-10.9, -7.0), (-10.95, -6.75), (-10.7, -6.5)], .85, 'Black', .12, s * 8.48, name='backfoot', steps=2)
    lathe([(-.60, .42), (.60, .42), (.66, .34), (.66, 0)], (-10.2, s * 8.48, -5.4), (0, s, 0), 'Slotted', 16, name='ankle')
    limb([(-4.0, s * 3.4, -7.2, .62), (-4.7, s * 5.0, -7.9, .56), (-6.1, s * 6.15, -10.3, .36)], 'Black', 8, name='midleg')
    lathe([(-.55, .55), (.55, .55), (.62, .46), (.62, 0)], (-4.7, s * 5.0, -7.9), (0, s, 0), 'Slotted', 18, name='knee')
    slab([(-7.0, -10.5), (-6.7, -10.2), (-5.5, -10.2), (-5.1, -10.5), (-5.1, -10.85), (-7.0, -10.85)], 1.1, 'Black', .12, s * 6.2, name='midfoot', steps=2)


def build():
    # ---- the body: a dark box with a plain grey face, a light down each front corner ----
    slab([(1.55, -1.95), (1.55, -6.85), (-5.9, -7.0), (-7.2, -5.9), (-7.2, -3.0), (-6.2, -1.87)], 8.0, 'Gun', .30, name='body', steps=2)
    bar([(-3.62, -6.80), (3.62, -6.80), (3.62, -1.92), (-3.62, -1.92)], 1.30, 1.82, 'Frame', .12, name='face', steps=2)
    sides(lambda s: bar([(s * y, z) for y, z in ((3.70, -6.85), (4.12, -6.85), (4.30, -6.65), (4.30, -2.15), (4.12, -1.92), (3.70, -1.92))][::s], .92, 1.90, 'Lamp', .06, name='cornerlight'))
    sides(lambda s: slab([(.75, -2.4), (.75, -6.5), (-1.0, -6.5), (-5.6, -6.3), (-6.5, -5.5), (-6.5, -3.3), (-5.8, -2.5)], .22, 'Black', .08, s * 4.03, name='sideplate'))
    sides(lambda s: [box((x, s * 4.14 - .08, -3.1), (x + .32, s * 4.14 + .08, -4.5), 'Bore', 0, name='vent') for x in (-6.0, -5.4, -4.8, -4.2)])
    for y, z, x in ((-3.2, -2.3, 1.82), (3.2, -2.3, 1.82), (-3.2, -6.4, 1.82), (3.2, -6.4, 1.82)):
        screw((x, y, z), (1, 0, 0), .18)
    for k in (0, 1):        # the company's mark
        y = -1.55 + k * 1.52
        bar([(y, -5.42), (y + .74, -5.42), (y + 1.96, -3.08), (y + 1.22, -3.08)], 1.76, 1.86, 'Mark', 0, name='mark')
    # the battery on top, with its strap, and the back
    slab([(0, 1.05), (-.25, 1.32), (-6.0, 1.32), (-6.5, .9), (-6.5, -2.0), (0, -2.0)], 4.8, 'Matte', .22, name='battery', steps=2)
    bar([(-1.75, -.75), (1.75, -.75), (1.75, .85), (-1.75, .85)], -.12, .08, 'Black', .08, name='batteryface')
    sides(lambda s: slab([(-.4, 1.40), (-1.1, 1.40), (-1.1, -1.95), (-.4, -1.95)], .3, 'Slotted', .06, s * 2.42, name='strap'))
    box((-1.1, -2.5, 1.26), (-.4, 2.5, 1.44), 'Slotted', .06, name='straptop')
    bar([(-2.6, -5.6), (2.6, -5.6), (2.6, -3.2), (-2.6, -3.2)], -7.42, -7.1, 'Black', .12, name='backplate')
    for k in range(4):
        box((-7.50, -2.1, -3.75 - k * .5), (-7.38, 2.1, -3.52 - k * .5), 'Bore', 0, name='grille')
    # the dark belly the legs and the camera hang from
    slab([(2.0, -6.75), (2.0, -7.25), (1.2, -7.75), (-5.2, -8.1), (-6.4, -7.3), (-6.6, -6.7)], 8.3, 'Black', .22, name='belly', steps=2)
    sides(rotor)
    sides(leg)
    # ---- the camera, which turns: a round-faced pod with two lit eyes ----
    lathe([(0, 1.35), (.25, 1.55), (.8, 1.55), (.9, 1.3), (.9, 0)], (-2.9, 0, -8.6), (0, 0, 1), 'Slotted', 28, bone='Camera', name='turntable')
    pod = []
    for x, w, h in ((-5.7, .9, .7), (-5.3, 1.55, 1.15), (-4.2, 2.05, 1.5), (-1.4, 2.28, 1.68), (-.85, 2.28, 1.68), (-.62, 2.14, 1.54)):
        pod.append([(x, math.cos(a) * w, -9.15 + math.sin(a) * h) for a in [math.tau * k / 32 for k in range(32)]])
    loft(pod, 'Gun', bone='Camera', name='pod', bevel=.05)
    loft([[(x, math.cos(a) * w, -9.15 + math.sin(a) * h) for a in [math.tau * k / 32 for k in range(32)]] for x, w, h in ((-.70, 1.98, 1.38), (-.54, 1.98, 1.38), (-.48, 1.90, 1.30))], 'Glass', bone='Camera', name='podglass')
    for s in (1, -1):
        eye = (-.56, s * 1.0, -8.98)
        lathe([(0, .92), (.22, .92), (.30, .85), (.30, .76), (.16, .74), (.16, 0)], eye, (1, 0, 0), 'Black', 28, bone='Camera', name='socket')
        lathe([(.10, .75), (.19, .73), (.23, .40), (.23, 0)], eye, (1, 0, 0), 'Cord', 28, bone='Camera', name='iris')
        lathe([(.12, .42), (.28, .40), (.36, .26), (.39, 0)], eye, (1, 0, 0), 'Lamp', 24, bone='Camera', name='eye')
        lathe([(0, .62), (.24, .62), (.32, .52), (.32, 0)], (-3.2, s * 2.02, -9.15), (0, s, 0), 'Plate', 22, bone='Camera', name='podpivot')
    # under it a neck, a second small dome, and a short thin mast
    lathe([(0, .95), (.9, .8), (1.3, .95), (1.3, 0)], (-3.0, 0, -11.6), (0, 0, 1), 'Black', 24, bone='Camera', name='neck')
    lathe([(0, 0), (0, .9), (.22, 1.4), (.55, 1.72), (.95, 1.78), (1.05, 1.68), (1.35, 1.45), (1.55, 1.0), (1.55, 0)], (-3.0, 0, -12.85), (0, 0, 1), 'Black', 32, bone='Camera', name='dome')
    lathe([(0, .62), (.55, .62), (.63, .52), (.63, .44), (.50, .40), (.50, 0)], (-1.75, 0, -11.85), (1, 0, 0), 'Slotted', 24, bone='Camera', name='lowlens')
    lathe([(0, .39), (.54, .36), (.60, .2), (.61, 0)], (-1.75, 0, -11.85), (1, 0, 0), 'Glass', 20, bone='Camera', name='lowglass')
    lathe([(0, 0), (0, .26), (.08, .32), (2.7, .32), (2.8, .42), (3.4, .42), (3.4, 0)], (-1.42, 0, -15.9), (0, 0, 1), 'Matte', 14, bone='Camera', name='mast')
    # and the thin wire that trails from its right middle foot
    limb(curve([(-6.2, -6.2, -10.8, .10), (-6.6, -6.2, -11.9, .09), (-7.6, -6.2, -13.4, .08), (-9.6, -6.2, -14.9, .07)], 9), 'Black', 5, name='wire')


# Where things are, for the game: the rotors spin about their own height, the camera turns, and a beam would leave the eyes.
BONES = {
    'RotorL': (0, SPAN, -.65),
    'RotorR': (0, -SPAN, -.65),
    'Camera': (-2.9, 0, -8.0),
    'Eyes': (-.15, 0, -8.98),
}
