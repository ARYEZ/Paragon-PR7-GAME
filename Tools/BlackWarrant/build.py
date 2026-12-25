# Makes one Black Warrant weapon ready for the game: the model with its bones and three lighter versions, and the three
# pictures it wears (colour, normals, and shade/roughness/metal). Run from the project folder, then Tools/import_black_warrant.py:
#   blender --background --python Tools/BlackWarrant/build.py -- contractor_pistol
# (Add models before the name to leave the pictures as they are: they take the time.)
import importlib
import math
import os
import sys

import bpy
import bmesh
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kit

NAME = sys.argv[-1]
PICTURES = 'models' not in sys.argv
OUT = os.path.join(os.path.dirname(os.path.dirname(HERE)), 'Art', 'BlackWarrant', NAME)
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
mod = importlib.import_module(NAME)
SIZE = getattr(mod, 'SIZE', 2048)      # (small things need less)
mod.build()
gun = kit.finish()
gun.name = gun.data.name = 'SK_BW_' + NAME

# ---- laid out flat: cut where it bends, and packed tight ----
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.0, area_weight=0.0, scale_to_bounds=False)
bpy.ops.uv.average_islands_scale()
clear = gun.data.materials.find('Clear')
if clear >= 0:      # (a clear pane is wide and has little on it: half the room will do)
    bm = bmesh.from_edit_mesh(gun.data)
    layer = bm.loops.layers.uv.active
    for f in bm.faces:
        if f.material_index == clear:
            for l in f.loops:
                l[layer].uv *= .5
    bmesh.update_edit_mesh(gun.data)
if hasattr(mod, 'region'):      # (a hollow frame would lie on the picture as a wide empty ring: it is cut into its sides)
    bm = bmesh.from_edit_mesh(gun.data)
    layer = bm.loops.layers.uv.active
    for f in bm.faces:
        if f.material_index != clear:
            for l in f.loops:
                l[layer].uv.x += 10 * (1 + mod.region(f.calc_center_median()))
    bmesh.update_edit_mesh(gun.data)
bpy.ops.uv.pack_islands(rotate=True, margin_method='FRACTION', margin=getattr(mod, 'GAP', .0016))
bpy.ops.object.mode_set(mode='OBJECT')

# ---- the pictures ----
s = bpy.context.scene
s.render.engine = 'CYCLES'
s.cycles.use_denoising = False
s.render.bake.margin = 6
USED = {m.name for m in gun.data.materials}
for m in USED:
    kit.paint(m)


def bake(what, kind='EMIT', samples=8):
    img = bpy.data.images.new(what, SIZE, SIZE, float_buffer=True, is_data=True)
    for m in gun.data.materials:
        nt = m.node_tree
        t = nt.nodes.new('ShaderNodeTexImage')
        t.image = img
        nt.nodes.active = t
        out = nt.nodes[m['out']]
        source = nt.nodes['bake' + what] if kind == 'EMIT' else next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        nt.links.new(source.outputs[0], out.inputs[0])
    s.cycles.samples = samples
    bpy.ops.object.bake(type=kind)
    a = np.empty(SIZE * SIZE * 4, np.float32)
    img.pixels.foreach_get(a)
    print('baked', what, flush=True)
    return a.reshape(SIZE, SIZE, 4)[:, :, :3]


def picture(name, a):
    size = len(a)
    img = bpy.data.images.new(name, size, size, is_data=True)
    b = np.ones((size, size, 4), np.float32)
    b[:, :, :3] = np.clip(a, 0, 1)
    img.pixels.foreach_set(b.ravel())
    img.filepath_raw = os.path.join(OUT, name + '.png')
    img.file_format = 'PNG'
    img.save()


if PICTURES:
    color = np.clip(bake('Color', samples=6), 0, 1)
    picture('Color', np.where(color <= .0031308, color * 12.92, 1.055 * color ** (1 / 2.4) - .055))
    if any(o in kit.GLOW for o in USED):     # (only a weapon that shines has this one; it needs no detail)
        k = getattr(mod, 'FINE', 4)
        g = np.clip(bake('Glow', samples=1), 0, 1).reshape(SIZE // k, k, SIZE // k, k, 3).mean((1, 3))
        picture('Glow', np.where(g <= .0031308, g * 12.92, 1.055 * g ** (1 / 2.4) - .055))
    orm = [bake(k, samples=n)[:, :, 0] for k, n in (('AO', 16), ('Rough', 6), ('Metal', 6))]
    picture('ORM', np.dstack(orm))
    normal = bake('Normal', 'NORMAL', 4)
    normal[:, :, 1] = 1 - normal[:, :, 1]       # (Unreal's green points the other way)
    picture('Normal', normal)

# ---- one paint for the whole of it (and a second for what is see-through), its bones, and lighter versions ----
glassy = [p.material_index == clear for p in gun.data.polygons]
gun.data.materials.clear()
gun.data.materials.append(bpy.data.materials.new('BW_' + NAME))
if clear >= 0:
    gun.data.materials.append(bpy.data.materials.new('BW_' + NAME + '_Clear'))
for p, g in zip(gun.data.polygons, glassy):
    p.material_index = int(g)
gun.scale = (.01, .01, .01)
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
arm = bpy.data.objects.new('Armature', bpy.data.armatures.new('Armature'))
s.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
root = arm.data.edit_bones.new('Root')
root.head, root.tail = (0, 0, 0), (0, .03, 0)
for name, at in mod.BONES.items():
    b = arm.data.edit_bones.new(name)
    b.head = [c * .01 for c in at]
    b.tail = (b.head[0], b.head[1] + .02, b.head[2])
    b.parent = arm.data.edit_bones[getattr(mod, 'PARENTS', {}).get(name, 'Root')]      # (made in order, so it is there)
bpy.ops.object.mode_set(mode='OBJECT')


def rigged(obj):
    obj.parent = arm
    m = obj.modifiers.new('Armature', 'ARMATURE')
    m.object = arm


def export(obj, name):
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + '.fbx'), use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False,
                             mesh_smooth_type='FACE', use_tspace=True, bake_anim=False, path_mode='STRIP')
    print('MADE', name, len(obj.data.polygons), 'triangles')


light = []
for i, share in enumerate(getattr(mod, 'LIGHTER', (.45, .20, .08)), 1):
    o = gun.copy()
    o.data = gun.data.copy()
    s.collection.objects.link(o)
    m = o.modifiers.new('fewer', 'DECIMATE')
    if i >= getattr(mod, 'FROM', 2) and hasattr(mod, 'coarser'):       # (round things lose every other side, evenly; only what is left is thinned)
        bm = bmesh.new()
        bm.from_mesh(o.data)
        for v in bm.verts:
            v.co = mod.coarser(v.co * 100, i) * .01
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
        if hasattr(mod, 'even'):        # (long flat strips need no steps along them once their light is in the picture)
            vs = [v for v in bm.verts if mod.even(v.co * 100)]
            inside = set(vs)
            bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(.4), use_dissolve_boundaries=False, verts=vs, edges=[e for e in bm.edges if e.verts[0] in inside and e.verts[1] in inside], delimit={'UV'})
            bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3])
        bm.to_mesh(o.data)
        bm.free()
        thin = o.vertex_groups.new(name='thin')
        spare = {g.index for g in o.vertex_groups if g.name in mod.SPARE}
        whole = getattr(mod, 'whole', lambda p: False)      # (places that are not thinned at all)
        thin.add([v.index for v in o.data.vertices if v.groups[0].group in spare and not whole(v.co * 100)], 1.0, 'REPLACE')
        m.vertex_group = 'thin'
    m.ratio = share
    m.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier='fewer')
    if 'thin' in o.vertex_groups:
        o.vertex_groups.remove(o.vertex_groups['thin'])
    # (Fewer corners leave the old lighting pointing anywhere: it is worked out afresh.)
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
    for p in o.data.polygons:
        p.use_smooth = True
    o.data.set_sharp_from_angle(angle=math.radians(38))
    m = o.modifiers.new('light', 'WEIGHTED_NORMAL')
    m.keep_sharp, m.weight = True, 80
    bpy.ops.object.modifier_apply(modifier='light')
    light.append(o)
for o in [gun] + light:
    rigged(o)
export(gun, 'SK_BW_' + NAME)
for i, o in enumerate(light, 1):
    export(o, 'SK_BW_%s_LOD%d' % (NAME, i))

# ---- what a game needs to be true of it ----
bm = bmesh.new()
bm.from_mesh(gun.data)
thin = sum(f.calc_area() < 1e-10 for f in bm.faces)
uv = bm.loops.layers.uv.active
outside = sum(not (-1e-4 <= c <= 1.0001) for f in bm.faces for l in f.loops for c in l[uv].uv)
used = sum(abs(sum(f.loops[i][uv].uv.cross(f.loops[(i + 1) % 3][uv].uv) for i in range(3))) / 2 for f in bm.faces)
area = sum(f.calc_area() for f in bm.faces) * 1e4
loose = sum(not v.groups for v in gun.data.vertices)
print('CHECK slivers %d, corners off the picture %d, picture used %.0f%%, %.0f dots to the cm, unweighted %d, size cm %s' %
      (thin, outside, used * 100, SIZE * math.sqrt(used / area), loose, [round(v * 100, 1) for v in gun.dimensions]))
