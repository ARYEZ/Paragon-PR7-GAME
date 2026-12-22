# Makes the Wayfarer, a hero look of our own, from nothing but these scripts and the owner's design
# sheet: sculpt (body.py, outfit.py), game mesh (lowpoly.py), pictures (paint.py), skeleton and movements (rig.py). Writes
# the .fbx files and the pictures into Art/Characters/Wayfarer; Tools/import_wayfarer.py then brings them
# into the game. Takes about three minutes. It needs Blender's Python with two extra packages:
#   pip install bpy scipy scikit-image pillow
#   python Tools/Wayfarer/build.py              (all of it; first put the sheet, which is not in this public repository,
#                                                at Art/Characters/Wayfarer/design_sheet.webp)
#   python Tools/Wayfarer/match.py              (after a change to her face, before build.py: fits its colours to the sheet)
#   python Tools/Wayfarer/build.py moves        (only the movements, after a change to rig.py: a few seconds)
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np

import outfit
import rig
from paint import ART

MESH = 'SK_Wayfarer'


def empty_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.unit_settings.system = 'METRIC'
    s.unit_settings.scale_length = .01      # one unit is one centimetre, as in Unreal, so nothing is scaled on the way
    s.render.fps = rig.FPS
    return s


def one_mesh(parts, arm):
    from lowpoly import SETS
    for q in parts:                         # (points no triangle uses any more are left behind)
        used, t = np.unique(q['t'], return_inverse=True)
        q['p'], q['w'], q['t'] = q['p'][used], q['w'][used], t.reshape(-1, 3)
    pts = np.concatenate([q['p'] for q in parts])
    base = np.cumsum([0] + [len(q['p']) for q in parts])
    tri = np.concatenate([q['t'] + b for q, b in zip(parts, base)])
    m = bpy.data.meshes.new(MESH)
    m.from_pydata(pts.tolist(), [], tri.tolist())
    if len(m.polygons) != len(tri):
        raise RuntimeError('the mesh lost triangles')
    m.uv_layers.new(name='UVMap').data.foreach_set('uv', np.concatenate([q['uv'] for q in parts]).ravel())
    for s in SETS:
        m.materials.append(bpy.data.materials.new('Wayfarer_' + s))
    m.polygons.foreach_set('material_index', np.concatenate([np.full(len(q['t']), SETS.index(q['set'])) for q in parts]))
    m.shade_smooth()
    n = np.concatenate([outfit.hair_normals(q['p'])[q['t']].reshape(-1, 3) if q['kind'] == 'hair' else np.zeros((q['t'].size, 3)) for q in parts])
    m.normals_split_custom_set(n.tolist())      # (0 0 0: the smooth one it has already)
    o = bpy.data.objects.new(MESH, m)
    bpy.context.scene.collection.objects.link(o)
    w = np.concatenate([q['w'] for q in parts])
    for i, b in enumerate(rig.BONES):
        on = np.nonzero(w[:, i])[0]
        if len(on):
            g = o.vertex_groups.new(name=b[0])
            for v in on:
                g.add([int(v)], float(w[v, i]), 'REPLACE')
    o.parent = arm
    o.modifiers.new('Armature', 'ARMATURE').object = arm
    return o


def export(name, objects, anim):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=os.path.join(ART, name + '.fbx'), use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, mesh_smooth_type='FACE', use_tspace=not anim,
                             bake_anim=anim, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode='STRIP')


def moves(arm):
    s = bpy.context.scene
    for name, clip in rig.clips().items():
        _, n = rig.action(arm, name, clip)
        s.frame_start, s.frame_end = 0, n
        export('A_Wayfarer_' + name, [arm], True)
        print('A_Wayfarer_%s: %.2f s' % (name, clip[0]))


def main():
    if 'moves' not in sys.argv:
        import lowpoly
        import paint
        empty_scene()
        parts, fields, full = lowpoly.build()
        paint.dress(parts)
        paint.paint(parts, fields, {'Head': 2048, 'Body': 2048, 'Outfit': 2048})
        empty_scene()
        arm = rig.armature()
        rig.hang(parts, full, rig.skin_weights(arm, full))
        o = one_mesh(parts, arm)
        export(MESH, [arm, o], False)
        print('%s: %d triangles, %d bones' % (MESH, len(o.data.polygons), len(rig.BONES)))
    empty_scene()
    moves(rig.armature())


if __name__ == '__main__':
    main()
