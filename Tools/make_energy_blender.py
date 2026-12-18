# Makes the heavier shapes of the energy powers (the Arclight set) in Blender, as ordinary .obj models in Art/Energy:
# jagged arcs of lightning, comic-book impact stars, crackle dots, a ragged beam, a shock dome, a ground crown and
# chunks of broken street. Tools/make_energy_shapes.py makes the plain ones (tube, ring, ball...).
# Run from the project folder (Blender 4 or 5), then run Tools/import_energy.py to bring them into the game:
#   blender --background --python Tools/make_energy_blender.py
#
# Rules the game relies on, as for the plain shapes: every shape lies along X. The first picture coordinate (U) runs
# 0..1 from its start to its end (or from its middle to its edge), the second (V) runs round it. Long shapes are 100
# long; flat ones face X and are 100 across.
import math
import os
import random

import bmesh
import bpy
from mathutils import Vector, noise

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Art', 'Energy')
os.makedirs(OUT, exist_ok=True)


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def save(obj, name, flat=False):
    """Writes obj as Art/Energy/<name>.obj with the coordinates exactly as they are here."""
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    obj.name = name
    obj.data.name = name
    for poly in obj.data.polygons:
        poly.use_smooth = not flat
    path = os.path.join(OUT, name + '.obj')
    bpy.ops.wm.obj_export(filepath=path, export_selected_objects=True, forward_axis='Y', up_axis='Z', export_materials=False,
                          export_uv=True, export_normals=True, export_triangulated_mesh=True, apply_modifiers=True)
    print('PWBLENDER %-9s %5d points %5d faces' % (name, len(obj.data.vertices), len(obj.data.polygons)))


def from_bmesh(bm, name):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


# ---------------------------------------------------------------------------
# Lightning: a jagged trunk from (0,0,0) to (100,0,0) with a few forks, as tapering tubes
# ---------------------------------------------------------------------------
def jagged(a, b, rough, depth, rnd):
    """Midpoint displacement: each half is broken again, a little less each time."""
    if depth == 0:
        return [a]
    mid = (a + b) / 2
    span = (b - a).length
    side = Vector((0, rnd.uniform(-1, 1), rnd.uniform(-1, 1)))
    mid = mid + side * span * rough
    return jagged(a, mid, rough * 0.82, depth - 1, rnd) + jagged(mid, b, rough * 0.82, depth - 1, rnd)


def tube(bm, path, radius_at, sides=5):
    """A tube round the points of path. U is the x of each point (0..1 over the whole shape), V runs round it."""
    uv = bm.loops.layers.uv.verify()
    rings = []
    for i, p in enumerate(path):
        ahead = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
        up = Vector((0, 0, 1)) if abs(ahead.z) < 0.9 else Vector((0, 1, 0))
        right = ahead.cross(up).normalized()
        up = right.cross(ahead).normalized()
        r = radius_at(i / (len(path) - 1))
        rings.append([bm.verts.new(p + (right * math.cos(2 * math.pi * s / sides) + up * math.sin(2 * math.pi * s / sides)) * r) for s in range(sides)])
    for i in range(len(rings) - 1):
        for s in range(sides):
            quad = (rings[i][s], rings[i][(s + 1) % sides], rings[i + 1][(s + 1) % sides], rings[i + 1][s])
            face = bm.faces.new(quad)
            for loop, (ring, turn) in zip(face.loops, ((i, s), (i, s + 1), (i + 1, s + 1), (i + 1, s))):
                loop[uv].uv = (min(1.0, max(0.0, path[ring].x / 100.0)), turn / sides)


def arc(name, seed, forks):
    rnd = random.Random(seed)
    bm = bmesh.new()
    trunk = jagged(Vector((0, 0, 0)), Vector((100, 0, 0)), 0.2, 5, rnd) + [Vector((100, 0, 0))]
    tube(bm, trunk, lambda t: 2.4 * (0.35 + 0.65 * math.sin(math.pi * min(1.0, t * 1.15 + 0.05)) ** 0.6))
    for _ in range(forks):
        start = rnd.randrange(4, len(trunk) - 8)
        way = Vector((rnd.uniform(0.5, 1.0), rnd.uniform(-1, 1), rnd.uniform(-1, 1))).normalized()
        end = trunk[start] + way * rnd.uniform(18, 38)
        branch = jagged(trunk[start], end, 0.24, 3, rnd) + [end]
        tube(bm, branch, lambda t: 1.5 * (1.0 - t) + 0.12, sides=4)
    save(from_bmesh(bm, name), name, flat=True)


# ---------------------------------------------------------------------------
# Flat shapes that face X: the impact star and the crackle dots
# ---------------------------------------------------------------------------
def star(name, seed, spikes, inner, ragged):
    """A burst of sharp unequal spikes, as inked round a comic-book impact. U: middle to edge, V: round."""
    rnd = random.Random(seed)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.verify()
    middle = bm.verts.new((0, 0, 0))
    rim = []
    for i in range(spikes):
        a0 = 2 * math.pi * (i + rnd.uniform(-0.18, 0.18)) / spikes
        a1 = a0 + math.pi / spikes
        long = 50.0 * (rnd.uniform(0.55, 1.0) if i % 2 else rnd.uniform(0.3, 0.62)) * (1.0 if rnd.random() > ragged else 0.6)
        dent = inner * rnd.uniform(0.75, 1.2)
        rim.append((a0, long))
        rim.append((a1, dent))
    points = [bm.verts.new((0, math.cos(a) * r, math.sin(a) * r)) for a, r in rim]
    for i in range(len(points)):
        j = (i + 1) % len(points)
        face = bm.faces.new((middle, points[i], points[j]))
        for loop, (r, a) in zip(face.loops, ((0.0, rim[i][0]), (rim[i][1], rim[i][0]), (rim[j][1], rim[j][0]))):
            loop[uv].uv = (r / 50.0, (a / (2 * math.pi)) % 1.0)
    save(from_bmesh(bm, name), name, flat=True)


def crackle(name, seed, count):
    """Crackle dots: a loose swarm of small angular dots, the bigger ones near the middle and specks at the edge."""
    rnd = random.Random(seed)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.verify()
    placed = []
    tries = 0
    while len(placed) < count and tries < 20000:
        tries += 1
        a = rnd.uniform(0, 2 * math.pi)
        d = 50.0 * rnd.uniform(0.05, 1.0) ** 0.8
        r = max(0.45, 3.6 * (1.0 - d / 50.0) ** 1.2 * rnd.uniform(0.4, 1.25))
        y, z = math.cos(a) * d, math.sin(a) * d * rnd.uniform(0.6, 1.0)
        if any((y - py) ** 2 + (z - pz) ** 2 < (r + pr) ** 2 * 0.8 for py, pz, pr in placed):
            continue
        placed.append((y, z, r))
        hub = bm.verts.new((0, y, z))
        sides = 7 if r > 1.2 else 5
        turn = rnd.uniform(0, 6.28)
        ring = [bm.verts.new((0, y + math.cos(turn + 2 * math.pi * s / sides) * r * rnd.uniform(0.8, 1.15), z + math.sin(turn + 2 * math.pi * s / sides) * r * rnd.uniform(0.8, 1.15))) for s in range(sides)]
        for s in range(sides):
            face = bm.faces.new((hub, ring[s], ring[(s + 1) % sides]))
            for loop in face.loops:
                loop[uv].uv = (d / 50.0, (a / (2 * math.pi)) % 1.0)
    save(from_bmesh(bm, name), name, flat=True)


# ---------------------------------------------------------------------------
# Shapes turned round X, roughened with Blender's own noise
# ---------------------------------------------------------------------------
def lathe(name, profile, sides, shape, flat=True):
    bm = bmesh.new()
    uv = bm.loops.layers.uv.verify()
    rings = []
    for i, (x, r) in enumerate(profile):
        u = i / (len(profile) - 1)
        rings.append([bm.verts.new((x, math.cos(2 * math.pi * s / sides) * r * shape(u, s / sides), math.sin(2 * math.pi * s / sides) * r * shape(u, s / sides))) for s in range(sides)])
    for i in range(len(rings) - 1):
        for s in range(sides):
            face = bm.faces.new((rings[i][s], rings[i][(s + 1) % sides], rings[i + 1][(s + 1) % sides], rings[i + 1][s]))
            for loop, (ring, turn) in zip(face.loops, ((i, s), (i, s + 1), (i + 1, s + 1), (i + 1, s))):
                loop[uv].uv = (ring / (len(profile) - 1), turn / sides)
    save(from_bmesh(bm, name), name, flat=flat)


def ragged_beam():
    """A beam with a torn, flame-like edge: blades of unequal height that lean back along it."""
    def edge(u, v):
        n = noise.noise(Vector((u * 9.0, math.cos(2 * math.pi * v) * 2.2, math.sin(2 * math.pi * v) * 2.2)))
        blades = abs(math.sin(math.pi * (v * 7.0 + u * 3.0))) ** 0.6
        return 0.55 + 0.45 * blades + 0.3 * n
    lathe('Ragged', [(100.0 * i / 40, 50.0) for i in range(41)], 28, edge)


def dome():
    """Half a ball, open towards -X: a shock front. U runs from its top (0) to its rim (1)."""
    def rough(u, v):
        return 1.0 + 0.05 * noise.noise(Vector((u * 5.0, math.cos(2 * math.pi * v) * 3.0, math.sin(2 * math.pi * v) * 3.0)))
    lathe('Dome', [(50.0 * math.cos(math.pi / 2 * i / 16), max(0.01, 50.0 * math.sin(math.pi / 2 * i / 16))) for i in range(17)], 40, rough, flat=False)


def crown():
    """A ring of tall splashes round X, as thrown up from the street by a blow. U: foot (0) to tip (1)."""
    rnd = random.Random(11)
    heights = [rnd.uniform(0.35, 1.0) for _ in range(22)]

    def tall(v):
        k = v * len(heights)
        i = int(k) % len(heights)
        return heights[i] * (1.0 - abs((k - int(k)) * 2.0 - 1.0) ** 1.5)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.verify()
    sides, steps = 132, 6
    rings = []
    for i in range(steps + 1):
        u = i / steps
        ring = []
        for s in range(sides):
            v = s / sides
            r = 50.0 * (0.72 + 0.28 * u ** 0.6)
            ring.append(bm.verts.new((100.0 * u * tall(v), math.cos(2 * math.pi * v) * r, math.sin(2 * math.pi * v) * r)))
        rings.append(ring)
    for i in range(steps):
        for s in range(sides):
            face = bm.faces.new((rings[i][s], rings[i][(s + 1) % sides], rings[i + 1][(s + 1) % sides], rings[i + 1][s]))
            for loop, (ring, turn) in zip(face.loops, ((i, s), (i, s + 1), (i + 1, s + 1), (i + 1, s))):
                loop[uv].uv = (ring / steps, turn / sides)
    save(from_bmesh(bm, 'Crown'), 'Crown', flat=False)


# ---------------------------------------------------------------------------
# Broken street: a ball pushed about by noise and cut down to a few hard faces
# ---------------------------------------------------------------------------
def chunk(name, seed, squash):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=10.0)
    obj = bpy.context.active_object
    for v in obj.data.vertices:
        p = v.co.normalized()
        n = noise.noise(p * 1.7 + Vector((seed * 3.1, seed * 1.3, seed * 0.7)))
        v.co = Vector((p.x, p.y * squash[0], p.z * squash[1])) * 10.0 * (0.75 + 0.55 * n)
    cut = obj.modifiers.new('Cut', 'DECIMATE')
    cut.ratio = 0.07
    bpy.ops.object.modifier_apply(modifier='Cut')
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project()
    bpy.ops.object.mode_set(mode='OBJECT')
    save(obj, name, flat=True)


clear()
for index, (seed, forks) in enumerate(((3, 2), (8, 3), (15, 1), (21, 4))):
    arc('Arc%d' % (index + 1), seed, forks)
star('Star1', 5, 16, 13.0, 0.2)
star('Star2', 9, 22, 9.0, 0.35)
crackle('Crackle1', 2, 130)
crackle('Crackle2', 6, 90)
ragged_beam()
dome()
crown()
for index, squash in enumerate(((1.0, 0.55), (0.7, 0.8), (1.25, 0.4))):
    chunk('Chunk%d' % (index + 1), index + 1, squash)
print('PWBLENDER done')
