# 24 THE DIRECTOR: the outer two of the four shards that float at her shoulders: one crystal with a wide lit window. The
# inner two are director_joint_shard.py. The owner's concept sheet shows both kinds; their outlines and fittings are
# traced from it, taking her to stand 178 cm in her heels. How thick they are is our own guess. The two faces are made
# alike, so a shard turned over is its own mirror twin, which is how the sheet pairs them.
# x runs along the shard to its upper tip, z is up in the traced picture, y is through it; 0,0,0 is the middle.
import math

import bmesh

import kit
from kit import add, bar, box, cut, lathe, slab

SIZE = 1024
LIGHTER = (.66, .52, .42)
kit.WEAR = .13
MID, LEVEL, DOT = 575, 500, 55.7                # dots of the picture, turned level: 55.7 to the centimetre


def X(px):
    return (px - MID) / DOT


def Z(px):
    return (LEVEL - px) / DOT


def hull(rows, paint, bevel=.05, bone='Root', name='hull'):
    """A long crystal of flat faces. A row: where along, its top edge, the ridge, its bottom edge, how far the ridge
    stands out to each side (cm), and half the width of the flat along the ridge (cm)."""
    bm = bmesh.new()
    rings = []
    for x, top, ridge, low, out, flat in rows:
        x, top, ridge, low = X(x), Z(top), Z(ridge), Z(low)
        rings.append([bm.verts.new((x, y, z)) for y, z in ((0, top), (out, ridge + flat), (out, ridge - flat), (0, low), (-out, ridge - flat), (-out, ridge + flat))])
    for a, b in zip(rings, rings[1:]):
        for k in range(6):
            bm.faces.new((a[k], a[(k + 1) % 6], b[(k + 1) % 6], b[k]))
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[-1])
    return add(name, bm, paint, bone, bevel)


def fin(points, half, paint, bone='Root', name='edge'):
    """A thin bright line let into an edge or a ridge: points along it, each with how far out it stands."""
    return hull([(x, z - half * DOT, z, z + half * DOT, out, half * .5) for x, z, out in points], paint, .012, bone, name)


def light(s, x0, x1, z0, z1, half0, half1, y, full, bone='Root', n=18):
    """A lens of light on one face, hottest along its middle: its points carry how hot. full 0 is a lens, 1 a bar."""
    bm = bmesh.new()
    layer = bm.verts.layers.float.new('heat')
    rows = []
    for i in range(n + 1):
        t = i / n
        half = (half0 + (half1 - half0) * t) * (full + (1 - full) * math.sin(math.pi * (.06 + .88 * t)) ** .8)
        row = []
        for j in range(13):
            q = j / 12 * 2 - 1
            v = bm.verts.new((X(x0 + (x1 - x0) * t), s * (y + .09 * (1 - q * q)), Z(z0 + (z1 - z0) * t) - q * half))
            ends = min(1, .15 + 5 * min(t, 1 - t))
            # (a lens is deep in colour, with one thin hot line down its middle)
            v[layer] = (.04 + .30 * (1 - q * q) ** 1.5 * ends + .66 * math.exp(-(q / .17) ** 2) * ends) if full < .5 else .30 + .70 * (1 - abs(q) ** 1.6) ** 1.5 * ends
            row.append(v)
        rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for j in range(12):
            bm.faces.new((a[j], b[j], b[j + 1], a[j + 1])[::-s])
    add('light', bm, 'Kindled', bone, 0)


def build():
    body = hull([(62, 496, 499, 502, .05, .01), (420, 434, 505, 622, .98, .30), (620, 392, 505, 618, 1.10, .62), (760, 420, 520, 604, 1.02, .34), (1086, 497, 500, 503, .05, .01)], 'Gun', name='crystal')
    pane = [(425, 505), (470, 452), (640, 440), (735, 512), (650, 566), (470, 572)]
    for s in (1, -1):
        cut(body, slab([(X(x), Z(z)) for x, z in pane], .5, 'Slotted', 0, s * 1.12))
        slab([(X(x), Z(z)) for x, z in pane], .10, 'Bore', 0, s * .84, name='window floor')
        light(s, 432, 728, 506, 510, .98, .98, .90, 0)
        # the one bright stud on the lower end
        lathe([(-.2, .10), (.05, .10), (.08, .07), (.08, 0)], (X(248), s * .52, Z(506)), (0, s, 0), 'Straw', 14, name='stud')
    fin([(745, 520, 1.09), (1000, 503, .37), (1080, 500, .11)], .07, 'Pale', name='ridge line')
    fin([(600, 616, .10), (760, 605, .10), (1070, 505, .08)], .06, 'Pale')
    fin([(270, 501, .62), (412, 503, 1.0)], .09, 'Umber', name='brown line')
    # the gold clasp along one edge
    clasp()


def clasp(x0=402, x1=596, z0=621, z1=619, bone='Root'):
    slab([(X(x0), Z(z0 - 22)), (X(x0 + 14), Z(z0 + 7)), (X(x1 - 10), Z(z1 + 7)), (X(x1), Z(z1 - 22))], .72, 'Straw', .06, bone=bone, name='clasp', steps=2)
    for x in (x0 + 45, x1 - 40):
        z = z0 + (z1 - z0) * (x - x0) / (x1 - x0)
        box((X(x), -.39, Z(z + 8)), (X(x) + .12, .39, Z(z - 16)), 'Umber', .02, bone=bone, name='clasp line')


# Where things are, for the game: the point it turns about is the root; a beam or a hit would leave from the tip.
BONES = {
    'Tip': (X(1086), 0, Z(500)),
}
