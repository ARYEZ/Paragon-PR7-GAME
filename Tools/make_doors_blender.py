# Makes the mission door in Blender, as ordinary .obj models in Art/Doors: a heavy steel doorway with a roll-up
# shutter, a sign bar over it and a strip of light down each post. One model for each material, so each has one paint.
# Run from the project folder (Blender 4 or 5), then run Tools/import_doors.py to bring them into the game:
#   blender --background --python Tools/make_doors_blender.py
#
# Rules the game relies on: the door stands on the ground at 0,0,0 with its back to a wall, facing X. The opening is
# 180 wide (Y from -90 to 90) and 250 high. The shutter is made hanging down from 0,0,0, so the game can hang it under
# the lintel and squash it upwards to open it.
import os

import bmesh
import bpy

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'Art', 'Doors')
os.makedirs(OUT, exist_ok=True)

WIDE = 90.0     # half the opening
HIGH = 250.0    # the opening
POST = 32.0     # width of a post
TOP = 54.0      # height of the lintel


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


def both(bm, lo, hi, bevel=0.0):
    """The same box on both sides of the door."""
    box(bm, lo, hi, bevel)
    box(bm, (lo[0], -hi[1], lo[2]), (hi[0], -lo[1], hi[2]), bevel)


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
    print('PWDOORS %-8s %5d points %5d faces' % (name, len(mesh.vertices), len(mesh.polygons)))


bpy.ops.wm.read_factory_settings(use_empty=True)

# ---- the frame: dark steel ----
bm = bmesh.new()
both(bm, (-6, WIDE, 0), (26, WIDE + POST, HIGH), 2.0)                       # posts
box(bm, (-6, -(WIDE + POST), HIGH), (30, WIDE + POST, HIGH + TOP), 2.5)     # lintel
box(bm, (-8, -(WIDE + POST), 0), (-5, WIDE + POST, HIGH + TOP))             # back plate: nothing shows through
both(bm, (1, WIDE - 5, 0), (13, WIDE + 1, HIGH), 0.6)                       # the channels the shutter runs in
both(bm, (26, WIDE + 3, 24), (29, WIDE + POST - 3, HIGH - 14), 0.8)         # a raised face on each post...
box(bm, (30, -(WIDE + 4), HIGH + 6), (33, WIDE + 4, HIGH + TOP - 6), 0.8)   # ...and a box for the sign
box(bm, (6, -22, HIGH + TOP), (44, 22, HIGH + TOP + 10), 2.0)               # the lamp over the door
save(bm, 'Frame')

# ---- the trim: lighter steel, the parts that get knocked about ----
bm = bmesh.new()
both(bm, (-7, WIDE - 2, 0), (30, WIDE + POST + 3, 22), 1.5)                 # feet
both(bm, (-7, WIDE - 2, HIGH - 12), (28, WIDE + POST + 3, HIGH + 4), 1.2)   # collars
box(bm, (-6, -WIDE, 0), (70, WIDE, 4), 0.8)                                 # the step
for i in range(8):
    box(bm, (14 + i * 7, -WIDE + 8, 4), (17 + i * 7, WIDE - 8, 5.5), 0.3)  # grip ribs
for y in (-(WIDE + POST) + 6, -(WIDE + POST) + 18, WIDE + POST - 18, WIDE + POST - 6):
    for z in (HIGH + 10, HIGH + TOP - 10):
        box(bm, (30, y - 2.5, z - 2.5), (32, y + 2.5, z + 2.5), 0.7)        # bolts on the lintel
box(bm, (29, WIDE + 9, 118), (33, WIDE + POST - 9, 150), 0.8)               # the lock box, on the right-hand post
save(bm, 'Trim')

# ---- the shutter: slats, hanging from 0,0,0 ----
bm = bmesh.new()
SLATS = 20
PITCH = HIGH / SLATS
for i in range(SLATS - 1):
    z = -i * PITCH
    box(bm, (4, -WIDE + 1, z - PITCH + 1.2), (9, WIDE - 1, z - 0.2), 0.9)   # a slat...
    box(bm, (5.5, -WIDE + 1, z - PITCH), (7.5, WIDE - 1, z - PITCH + 1.4))  # ...and the hinge under it
box(bm, (2.5, -WIDE + 1, -HIGH), (11, WIDE - 1, -HIGH + PITCH - 0.2), 1.2)  # the bottom bar
for y in (-34, 34):
    box(bm, (11, y - 9, -HIGH + 3), (13.5, y + 9, -HIGH + 9), 0.8)          # handles
save(bm, 'Shutter')

# ---- the lights: everything that glows in the door's colour ----
bm = bmesh.new()
box(bm, (33, -WIDE, HIGH + 12), (34, WIDE, HIGH + TOP - 12))                # the sign bar
both(bm, (29, WIDE + 12, 34), (30, WIDE + POST - 12, HIGH - 24))            # a strip down each post
box(bm, (33, WIDE + 13, 138), (33.6, WIDE + POST - 13, 145))                # the lock's light
box(bm, (8, -18, HIGH + TOP - 1.5), (42, 18, HIGH + TOP))                   # under the lamp
save(bm, 'Lights')

# ---- the way through: a sheet of light behind the shutter, seen when it is up ----
bm = bmesh.new()
box(bm, (-5, -WIDE, 0), (-3, WIDE, HIGH))
save(bm, 'Portal')

# ---- the look of a passage going in: lit ribs growing smaller towards a far doorway, drawn on that sheet. (The door
# stands against a building's wall, so there is no real room behind it.) ----
bm = bmesh.new()
EYE = 150.0     # the height the passage runs away at
for t in (0.84, 0.66, 0.5, 0.37):
    w, lo, hi, th = WIDE * t, EYE - EYE * t, EYE + (HIGH - EYE) * t, 3.2 * t
    box(bm, (-2.8, -w, hi - th), (-2.2, w, hi))                             # a rib across the ceiling
    box(bm, (-2.8, -w, lo), (-2.8 + 0.6, -w + th, hi))                      # and down each wall
    box(bm, (-2.8, w - th, lo), (-2.2, w, hi))
t = 0.24
box(bm, (-2.8, -WIDE * t, EYE - EYE * t), (-2.2, WIDE * t, EYE + (HIGH - EYE) * t))   # the far doorway
for side in (-1, 1):                                                        # a line of light along the foot of each wall
    for i, t in enumerate((0.84, 0.66, 0.5, 0.37)):
        y = side * WIDE * t
        box(bm, (-2.8, min(y, y - side * 9 * t), EYE - EYE * t), (-2.2, max(y, y - side * 9 * t), EYE - EYE * t + 1.6))
save(bm, 'Depth')
