# Makes the Black Warrant's movements, our own work from nothing but these scripts: a plain jointed body to hang them on
# (dummy.py, never seen in the game) and one .fbx for each movement (rifle.py), into Art/BlackWarrant/Motion.
# Tools/import_black_warrant_motion.py then fits them to the characters. A few seconds. It needs Blender's Python:
#   pip install bpy scipy
#   python Tools/BlackWarrantMotion/build.py
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Matrix, Vector

import dummy
import rifle
import rig

ART = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Art', 'BlackWarrant', 'Motion')
SETS = {'Rifle': rifle}


def armature():
    a = bpy.data.armatures.new('Armature')
    o = bpy.data.objects.new('Armature', a)     # (Unreal leaves out a node of this name, so "root" is really the root)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode='EDIT')
    for name, parent, head, tail in rig.BONES:
        b = a.edit_bones.new(name)
        b.head, b.tail = head, tail
        b.roll = 0
        if parent:
            b.parent = a.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    return o


def action(arm, name, clip):
    """Writes a movement onto the skeleton, frame by frame."""
    seconds, at, _ = clip
    n = int(round(seconds * rig.FPS))
    act = bpy.data.actions.new(name)
    arm.animation_data_create()
    arm.animation_data.action = act
    if hasattr(act, 'slots') and not act.slots:
        arm.animation_data.action_slot = act.slots.new(id_type='OBJECT', name='Armature')
    rest = {b.name: b.matrix_local.copy() for b in arm.data.bones}
    prev = {}
    for f in range(n + 1):
        mats = {}
        for bone, (D, p) in rig.solve(at(seconds * f / n))[0].items():
            m = Matrix(D.tolist()).to_4x4() @ rest[bone].to_3x3().to_4x4()
            m.translation = Vector(p)
            mats[bone] = m
        for b, parent, _, _ in rig.BONES:
            base = mats[parent] @ rest[parent].inverted() @ rest[b] if parent else rest[b]
            loc = base.inverted() @ mats[b]
            pb = arm.pose.bones[b]
            q = loc.to_quaternion()
            if b in prev and prev[b].dot(q) < 0:
                q.negate()
            prev[b] = q
            pb.rotation_mode = 'QUATERNION'
            pb.rotation_quaternion = q
            pb.location = loc.translation
            pb.keyframe_insert('rotation_quaternion', frame=f)
            pb.keyframe_insert('location', frame=f)
    return n


def export(name, objects, anim):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=os.path.join(ART, name + '.fbx'), use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, mesh_smooth_type='FACE',
                             bake_anim=anim, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode='STRIP')


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.unit_settings.system = 'METRIC'
    s.unit_settings.scale_length = .01          # one unit is one centimetre, as in Unreal
    s.render.fps = rig.FPS
    os.makedirs(ART, exist_ok=True)
    arm = armature()
    body = dummy.mesh(arm)
    export('SK_BW_Dummy', [arm, body], False)
    for label, module in SETS.items():
        for name, clip in module.clips().items():
            n = action(arm, name, clip)
            s.frame_start, s.frame_end = 0, n
            export('A_BW_%s_%s' % (label, name), [arm], True)
            print('A_BW_%s_%s %.2f s' % (label, name, clip[0]))


if __name__ == '__main__':
    main()
