# Makes the things a mission sends the hero to, in Blender, as ordinary .obj models in Art/Props: a hard case of
# evidence to search and a device to defuse. Each is two models, one for each paint: the steel of it and its lights.
# Run from the project folder (Blender 4 or 5), then run Tools/import_props.py to bring them into the game:
#   blender --background --python Tools/make_props_blender.py
#
# Rules the game relies on: each stands on the ground at 0,0,0 and is about a metre across, so it reads from across a
# street and a hero can stand over it.
import math
import os

import bmesh
import bpy

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Art', 'Props')
os.makedirs(OUT, exist_ok=True)


def box(bm, lo, hi, bevel=0.0):
    """A box from corner lo to corner hi, with its edges cut off by bevel."""
    made = bmesh.ops.create_cube(bm, size=1.0)
    verts = made['verts']
    for v in verts:
        v.co.x = lo[0] + (v.co.x + 0.5) * (hi[0] - lo[0])
        v.co.y = lo[1] + (v.co.y + 0.5) * (hi[1] - lo[1])
        v.co.z = lo[2] + (v.co.z + 0.5) * (hi[2] - lo[2])
    if bevel > 0:
        edges = list({e for v in verts for e in v.link_edges})
        bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=1, affect='EDGES', profile=0.5)


def four(bm, lo, hi, bevel=0.0):
    """The same box in all four corners."""
    for sx in (1, -1):
        for sy in (1, -1):
            x = sorted((sx * lo[0], sx * hi[0]))
            y = sorted((sy * lo[1], sy * hi[1]))
            box(bm, (x[0], y[0], lo[2]), (x[1], y[1], hi[2]), bevel)


def drum(bm, radius, low, high, sides=16):
    """An upright drum round the middle, from height low to height high."""
    made = bmesh.ops.create_cone(bm, cap_ends=True, segments=sides, radius1=radius, radius2=radius, depth=high - low)
    for v in made['verts']:
        v.co.z += (low + high) * 0.5


def save(bm, name):
    mesh = bpy.data.meshes.new(name)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.loops.layers.uv.verify()     # (the paints are plain colours, but a model without picture coordinates upsets the import)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    for poly in mesh.polygons:
        poly.use_smooth = False
    bpy.ops.wm.obj_export(filepath=os.path.join(OUT, name + '.obj'), export_selected_objects=True, forward_axis='Y', up_axis='Z',
                          export_materials=False, export_uv=True, export_normals=True, export_triangulated_mesh=True, apply_modifiers=True)
    print('PWPROPS %-10s %5d points %5d faces' % (name, len(mesh.vertices), len(mesh.polygons)))


bpy.ops.wm.read_factory_settings(use_empty=True)

# ---- the case: a hard shipping case, long side to the front ----
L, W = 58.0, 36.0   # half its length and half its width
bm = bmesh.new()
box(bm, (-L, -W, 6), (L, W, 42), 3.0)                               # the tub
box(bm, (-L, -W, 46), (L, W, 66), 3.0)                              # the lid
box(bm, (-L + 3, -W + 3, 42), (L - 3, W - 3, 46))                   # the dark gap between them (the light sits in it)
four(bm, (L - 14, W - 12, 0), (L - 4, W - 4, 7), 1.0)               # feet
four(bm, (L - 9, W - 9, 4), (L + 2, W + 2, 16), 1.5)                # corner guards, low...
four(bm, (L - 9, W - 9, 56), (L + 2, W + 2, 68), 1.5)               # ...and high
for x in (-L * 0.5, 0.0, L * 0.5):                                  # ribs across the lid and down both long sides
    box(bm, (x - 3, -W - 1.5, 8), (x + 3, W + 1.5, 67.5), 0.8)
for x in (-28.0, 28.0):                                             # two catches on the front
    box(bm, (x - 6, -W - 4, 36), (x + 6, -W - 1, 52), 1.0)
for x in (-13.0, 13.0):                                             # the handle on the lid
    box(bm, (x - 2, -3, 66), (x + 2, 3, 74), 0.6)
box(bm, (-15, -3, 72), (15, 3, 77), 1.2)
save(bm, 'Case')

bm = bmesh.new()
box(bm, (-L + 1.5, -W + 1.5, 42.6), (L - 1.5, W - 1.5, 45.4))       # a line of light all the way round, under the lid
box(bm, (-9, -W - 1.2, 20), (9, -W + 1, 28), 0.6)                   # and a plate on the front
save(bm, 'CaseGlow')

# ---- the device: a drum in a cage on a plate ----
bm = bmesh.new()
box(bm, (-38, -38, 0), (38, 38, 8), 2.0)                            # the plate
box(bm, (-32, -32, 84), (32, 32, 90), 2.0)                          # the cap
four(bm, (25, 25, 8), (32, 32, 84), 1.0)                            # the cage
drum(bm, 20.0, 8, 84)                                               # the drum
for z in (22.0, 46.0, 70.0):                                        # bands round it
    drum(bm, 23.0, z - 5, z - 2)
    drum(bm, 23.0, z + 2, z + 5)
box(bm, (-12, -37, 30), (12, -31, 62), 1.2)                         # the box with the clock on it
for step in range(4):                                               # cables from the box up to the cap
    a = math.radians(-70 + step * 12)
    x, y = 30 * math.sin(a), -30 * math.cos(a)
    box(bm, (x - 1.2, y - 1.2, 62), (x + 1.2, y + 1.2, 84))
save(bm, 'Device')

bm = bmesh.new()
for z in (22.0, 46.0, 70.0):
    drum(bm, 21.5, z - 2, z + 2)                                    # light between each pair of bands
box(bm, (-9, -38.2, 44), (9, -36.8, 58))                            # the clock face
box(bm, (-10, -10, 90), (10, 10, 93), 1.0)                          # a lamp on the cap
save(bm, 'DeviceGlow')

# ---- dressing for the walls of a bare place. Each is built against a wall that stands at x = 0 and reaches out along
# +x into the room, with the floor at z = 0. Nothing reaches further than 60 from the wall, so no path is crossed. ----
# The banner: a rod on two arms, high on the wall, with a long cloth hanging from it.
bm = bmesh.new()
box(bm, (0, -62, 486), (4, 62, 514), 1.0)                           # the plate on the wall
for y in (-52.0, 52.0):
    box(bm, (0, y - 3, 494), (26, y + 3, 500), 0.8)                 # the arms
drum_made = bmesh.ops.create_cone(bm, cap_ends=True, segments=10, radius1=3.2, radius2=3.2, depth=124)
for v in drum_made['verts']:                                        # the rod, lying along the wall
    v.co.x, v.co.y, v.co.z = v.co.x + 22, v.co.z, v.co.y + 497
box(bm, (19.5, -48, 196), (24.5, 48, 202), 0.8)                     # the weight in the hem
save(bm, 'BannerRod')

bm = bmesh.new()
box(bm, (21, -45, 200), (23, 45, 496))                              # the cloth
save(bm, 'BannerCloth')

bm = bmesh.new()                                                    # the mark on it: a risen sun over three bars
drum_made = bmesh.ops.create_cone(bm, cap_ends=True, segments=20, radius1=21, radius2=21, depth=3.4)
for v in drum_made['verts']:
    v.co.x, v.co.y, v.co.z = v.co.z + 22, v.co.y, v.co.x + 400
for step in range(7):
    a = math.radians(-90 + step * 30)
    y, z = 34 * math.sin(a), 400 + 34 * math.cos(a)
    box(bm, (20.3, y - 3, z - 3), (23.7, y + 3, z + 3))
for z in (336.0, 318.0, 300.0):
    half = 30 - (336.0 - z) * 0.45
    box(bm, (20.3, -half, z - 4), (23.7, half, z + 4))
box(bm, (20.3, -41, 208), (23.7, 41, 214))                          # and a line along the hem
box(bm, (20.3, -41, 478), (23.7, 41, 484))                          # and under the rod
save(bm, 'BannerMark')

# The wall lamp: a hooded box that throws its light down the wall.
bm = bmesh.new()
box(bm, (0, -26, 262), (5, 26, 300), 1.0)                           # the plate
box(bm, (4, -22, 284), (30, 22, 294), 1.5)                          # the hood
box(bm, (4, -22, 268), (9, 22, 286), 1.0)
for y in (-22.0, 19.0):
    box(bm, (4, y, 270), (28, y + 3, 286), 0.6)                     # its cheeks
save(bm, 'WallLamp')

bm = bmesh.new()
box(bm, (9.5, -18.5, 277), (26, 18.5, 283))                         # the lit glass under the hood
save(bm, 'WallLampGlow')

# The bench: a slab on two blocks, backed against the wall.
bm = bmesh.new()
box(bm, (4, -110, 40), (56, 110, 50), 2.0)                          # the seat
for y in (-84.0, 84.0):
    box(bm, (8, y - 12, 0), (52, y + 12, 40), 1.5)                  # the blocks
box(bm, (0, -110, 50), (8, 110, 92), 2.0)                           # the back
save(bm, 'Bench')

bm = bmesh.new()
box(bm, (10, -104, 36.5), (50, -90, 39.5))                          # a line of light under each end of the seat
box(bm, (10, 90, 36.5), (50, 104, 39.5))
save(bm, 'BenchGlow')
