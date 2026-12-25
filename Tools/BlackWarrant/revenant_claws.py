# 22 REVENANT: the three lit claws on the back of her hand. The rig they run from, on her forearm, is a model of its own
# (revenant_bracer.py), so that her wrist can bend between the two. The owner's concept sheet shows her right hand from its
# thumb side, turned some 40 degrees towards its back; the claws' curve, length and spread are read off that, taking her to
# stand 178 cm in her boots. Both sides are made alike, so the one model serves for either hand. The strap round her palm
# is our own.
# x runs out along the claws, z is up off the back of the hand; 0,0,0 is the middle of the palm of her closed hand.
import math

import bmesh

import kit
from kit import add, bar, box, curve, lathe, loft, screw, slab

LIGHTER = (.62, .48, .38)
kit.WEAR = .14
APART = 4.0
DROP = .45                                      # the outer two sit a little lower, round the hand
ROOT = .9
FINGERS = ((0, 0, 26.6), (-1, DROP, 24.8), (1, DROP, 24.8))     # side, how much lower, where it ends


def claw(side, low, end, bone):
    """A curved blade, bowed away from the hand; its points carry how hot it shines there."""
    bm = bmesh.new()
    layer = bm.verts.layers.float.new('heat')
    n, rows = 40, []
    for i in range(n + 1):
        t = i / n
        x = ROOT + (end - ROOT) * t
        z = 6.0 - low + 5.0 * t * (1 - t) - .3 * t ** 3
        y = side * (APART + .5 * math.sin(math.pi * t) - .5 * t)
        deep = 1.12 * (1 - t ** 2.3) ** .75 * min(1, .74 + 1.6 * t) + .03
        wide = .36 * (1 - t ** 2.0) ** .8 + .02
        tip = max(0, (t - .42) / .58)
        ring = []
        # (over the outside edge, down one side, round the inside edge and back)
        for up, out, heat in ((1, 0, .80), (.62, .55, .46), (.12, 1, .30), (-.45, .72, .22), (-1, 0, .62), (-.45, -.72, .22), (.12, -1, .30), (.62, -.55, .46)):
            flick = .085 * (math.sin(t * 17 + up * 3 + side) + math.sin(t * 41 - up * 5 + 2 * side)) * (1 - tip)
            v = bm.verts.new((x, y + out * wide, z + up * deep))
            v[layer] = max(.27, min(1, (heat + flick) * (.55 + .45 * min(1, t * 4)) + (1 - heat) * tip ** 1.3 * .95))
            ring.append(v)
        rows.append(ring)
    for a, b in zip(rows, rows[1:]):
        for k in range(8):
            bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
    bm.faces.new(rows[0][::-1])
    bm.faces.new(rows[-1])
    add('claw', bm, 'Kindled', bone, 0)


def build():
    for k, (side, low, end) in enumerate(FINGERS):
        y, bone = side * APART, 'Claw%d' % (k + 1)
        at = lambda points: [(x, z - low) for x, z in points]
        claw(side, low, end, bone)
        # ---- the socket the claw stands in: a pale block, cut on the slant, with a lit throat ----
        slab(at([(-1.5, 4.5), (1.1, 4.5), (1.75, 5.2), (1.35, 7.1), (.7, 7.45), (-1.1, 7.2), (-1.5, 6.8)]), 2.0, 'Veteran', .16, y, name='socket', steps=2)
        slab(at([(1.0, 4.85), (1.85, 4.85), (2.1, 5.3), (1.75, 6.95), (1.0, 7.0)]), 1.36, 'Slotted', .08, y, name='lip')
        slab(at([(1.6, 5.1), (2.2, 5.1), (2.32, 5.4), (2.05, 6.75), (1.6, 6.8)]), 1.02, 'Core', .05, y, name='throat')
        slab(at([(-.9, 5.3), (.5, 5.3), (.3, 6.5), (-.9, 6.4)]), 2.24, 'Slotted', .06, y, name='cheek')
        for s in (1, -1):
            screw((-.35, y + s * 1.12, 5.85 - low), (0, s, 0), .30, 'Steel')
        # ---- a dark joint, then the pale link that runs back to the wrist ----
        slab(at([(-2.6, 4.7), (-1.3, 4.7), (-1.3, 6.5), (-2.6, 6.4)]), 1.3, 'Black', .08, y, name='joint')
        lathe([(-1.0, .0), (-1.0, .52), (1.0, .52), (1.0, 0)], (-2.0, y, 5.75 - low), (0, 1, 0), 'Steel', 20, .05, name='pin')
        slab(at([(-6.6, 4.5), (-2.4, 4.6), (-2.4, 6.75), (-3.0, 7.15), (-5.4, 7.0), (-6.6, 6.1)]), 1.7, 'Veteran' if side else 'Pale', .16, y, name='link', steps=2)
        slab(at([(-5.6, 6.6), (-3.1, 6.7), (-3.1, 7.32), (-5.0, 7.2)]), .74, 'Slotted', .06, y, name='link channel')
        slab(at([(-4.95, 6.9), (-3.4, 6.95), (-3.4, 7.4), (-4.75, 7.3)]), .34, 'Core', .03, y, name='link light')
        for s in (1, -1):
            slab(at([(-5.9, 5.1), (-3.2, 5.2), (-3.2, 6.2), (-5.3, 6.1)]), .16, 'Slotted', .05, y + s * .86, name='link side')
            screw((-3.7, y + s * .93, 5.7 - low), (0, s, 0), .24, 'Black')
    # ---- between the links: dark ribs, with a line of light in each valley ----
    for s in (1, -1):
        y = s * APART / 2
        box((-6.2, y - 1.1, 4.0), (.4, y + 1.1, 4.75), 'Black', .1, name='valley')
        slab([(-5.4, 4.6), (-.9, 4.6), (-1.3, 5.15), (-5.0, 5.15)], .62, 'Slotted', .06, y, name='valley rib')
        slab([(-4.7, 5.0), (-1.7, 5.0), (-1.9, 5.32), (-4.5, 5.32)], .30, 'Core', .03, y, name='valley light')
        for x in (-5.6, -.4):
            lathe([(0, .42), (.35, .42), (.5, .3), (.5, 0)], (x, y, 4.7), (0, 0, 1), 'Steel', 16, .04, name='stud')
    # ---- the plate on the back of her hand that all of it is built on ----
    def saddle(x, out, lo, hi):
        ys = [-(5.0 + out), -4.0, -2, 0, 2, 4.0, 5.0 + out]
        top = [(q, hi - .030 * q * q) for q in ys]
        return [(x, q, z) for q, z in top] + [(x, q, lo - .030 * q * q) for q in ys[::-1]]
    loft([saddle(x, o, 3.75, 4.45) for x, o in ((-6.9, -1.1), (-6.2, -.4), (-1.0, .2), (1.2, 0), (1.9, -.8))], 'Matte', name='saddle', bevel=.12)
    # ---- the strap round her palm, behind the thumb ----
    ring = [(5.15 * math.cos(a), .75 + 3.1 * math.sin(a)) for a in (math.radians(d) for d in range(0, 360, 15))]
    inner = [(q * .93, .75 + (z - .75) * .90) for q, z in ring]
    bm = bmesh.new()
    n = len(ring)
    rows = [[bm.verts.new((x, *p)) for p in loop] for x, loop in ((-5.3, ring), (-3.1, ring), (-3.1, inner), (-5.3, inner))]
    for a, b in zip(rows, rows[1:] + rows[:1]):
        for k in range(n):
            bm.faces.new((a[k], b[k], b[(k + 1) % n], a[(k + 1) % n]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    add('strap', bm, 'Grip', 'Root', .08)
    for s in (1, -1):
        box((-5.5, s * 5.0 - .25, .5), (-2.9, s * 5.0 + .25, 3.2), 'Black', .12, name='buckle')
        screw((-4.2, s * 5.26, 1.8), (0, s, 0), .34, 'Steel')


# Where things are, for the game: each claw's root (shrink it evenly and the claw draws in), and the ends for a swing's trail.
BONES = {
    'Claw1': (ROOT, 0, 6.0), 'Claw2': (ROOT, -APART, 6.0 - DROP), 'Claw3': (ROOT, APART, 6.0 - DROP),
    'BladeStart': (2.5, 0, 6.3), 'BladeEnd': (26.5, 0, 5.5),
}
