# Makes the shapes of the energy powers (the Arclight set) as ordinary .obj models in Art/Energy.
# They can be opened and reshaped in Blender: File > Import > Wavefront (.obj), change, then export over the same file
# with the same name and run Tools/import_energy.py to bring them back into the game. To go back to these, run:
#   python Tools/make_energy_shapes.py
#
# Rules the game relies on: every shape lies along X. The first picture coordinate (U) runs 0..1 from its start to its
# end (or from its middle to its edge), the second (V) runs round it. Long shapes are 100 long and 100 across.
import math
import os
import random

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Art', 'Energy')
os.makedirs(OUT, exist_ok=True)
random.seed(4)


def norm(v):
    n = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / n for c in v)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def write(name, points, uvs, faces, flat=False):
    """Smooth normals from the faces round each point (or one per face when flat)."""
    normals = [[0.0, 0.0, 0.0] for _ in points]
    lines = ['# %s: made by Tools/make_energy_shapes.py' % name, 'o ' + name]
    per_face = []
    for f in faces:
        n = norm(cross(sub(points[f[1]], points[f[0]]), sub(points[f[2]], points[f[0]])))
        per_face.append(n)
        for i in f:
            for k in range(3):
                normals[i][k] += n[k]
    lines += ['v %.4f %.4f %.4f' % p for p in points]
    lines += ['vt %.4f %.4f' % t for t in uvs]
    lines += ['vn %.4f %.4f %.4f' % n for n in (per_face if flat else [norm(n) for n in normals])]
    for k, f in enumerate(faces):
        lines.append('f ' + ' '.join('%d/%d/%d' % (i + 1, i + 1, (k if flat else i) + 1) for i in f))
    with open(os.path.join(OUT, name + '.obj'), 'w', newline='\n') as h:
        h.write('\n'.join(lines) + '\n')
    print('%-10s %4d points %4d faces' % (name, len(points), len(faces)))


def lathe(name, profile, sides=32, shape=lambda u, a: 1.0, twist=0.0):
    """A shape turned round X. profile: (x, radius) from start to end. shape: how far out at (u, angle)."""
    points, uvs, faces = [], [], []
    n = len(profile)
    for i, (x, r) in enumerate(profile):
        u = i / (n - 1)
        for s in range(sides + 1):
            a = 2 * math.pi * s / sides
            b = a + twist * u
            q = r * shape(u, a)
            points.append((x, q * math.cos(b), q * math.sin(b)))
            uvs.append((u, s / sides))
    w = sides + 1
    for i in range(n - 1):
        for s in range(sides):
            p = i * w + s
            faces += [(p, p + w, p + w + 1), (p, p + w + 1, p + 1)]
    write(name, points, uvs, faces)


# A beam's body, and the spreading cone of the wide blast.
lathe('Tube', [(100 * i / 12, 50) for i in range(13)])
lathe('Cone', [(100 * (i / 12), 2 + 48 * (i / 12)) for i in range(13)], 40)

# The bolt: a comet with five twisted fins, sharp at the tail and round at the head.
comet = []
for i in range(29):
    u = i / 28
    r = 50 * (0.16 * u + 0.84 * u ** 2.6)
    if u > 0.86:
        k = (u - 0.86) / 0.14
        r *= math.sqrt(max(0.0, 1 - k * k))
    comet.append((-100 + 112 * u, max(r, 0.2)))
lathe('Comet', comet, 40, lambda u, a: 1 + 0.14 * math.cos(5 * a) * math.sin(math.pi * min(1, u * 1.05)), twist=2.6)

# A ball.
lathe('Orb', [(-50 * math.cos(math.pi * i / 20), max(0.1, 50 * math.sin(math.pi * i / 20))) for i in range(21)], 32)

# A shockwave: a flat ring facing along X, thicker in the middle of its band.
lathe('Ring', [(5 * math.sin(math.pi * i / 10), 29 + 21 * i / 10) for i in range(11)], 64)

# Two ribbons winding round a beam, three turns in 100.
points, uvs, faces = [], [], []
STEPS = 96
for strand in range(2):
    first = len(points)
    for i in range(STEPS + 1):
        u = i / STEPS
        a = strand * math.pi + 2 * math.pi * 3 * u
        for k, r in enumerate((36.0, 50.0)):
            points.append((100 * u, r * math.cos(a + 0.25 * k), r * math.sin(a + 0.25 * k)))
            uvs.append((u, float(k)))
    for i in range(STEPS):
        p = first + i * 2
        faces += [(p, p + 2, p + 3), (p, p + 3, p + 1)]
write('Helix', points, uvs, faces)

# A splinter of light.
points = [(-50, 0, 0), (12, 7, 0), (12, 0, 7), (12, -7, 0), (12, 0, -7), (50, 0, 0)]
faces = [(0, 2, 1), (0, 3, 2), (0, 4, 3), (0, 1, 4), (5, 1, 2), (5, 2, 3), (5, 3, 4), (5, 4, 1)]
write('Shard', points, [((p[0] + 50) / 100, 0.5) for p in points], faces, flat=True)

# The burst where a blast lands: many thin spikes of different lengths, all from one middle.
points, uvs, faces = [], [], []
COUNT = 34
for i in range(COUNT):
    z = 1 - 2 * (i + 0.5) / COUNT
    a = i * 2.399963 + random.uniform(-0.2, 0.2)
    d = (math.sqrt(1 - z * z) * math.cos(a), math.sqrt(1 - z * z) * math.sin(a), z)
    e = norm(cross(d, (0.3, 0.5, 0.8)))
    f = cross(d, e)
    long, wide, first = random.uniform(22, 50), random.uniform(2.6, 5.0), len(points)
    for k in range(4):
        b = math.pi / 2 * k
        points.append(tuple(4 * d[c] + wide * (math.cos(b) * e[c] + math.sin(b) * f[c]) for c in range(3)))
        uvs.append((0.0, k / 4))
    points.append(tuple(long * d[c] for c in range(3)))
    uvs.append((1.0, 0.5))
    faces += [(first + k, first + (k + 1) % 4, first + 4) for k in range(4)]
write('Burst', points, uvs, faces)
