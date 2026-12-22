# Makes the First Nation faction's own assets from packs the owner has bought: fights, flinches and falls fitted to
# the N5 skeleton (the N5 packs ship only an idle, a walk and a run), a standing bow shot, and the warriors' materials.
# Everything it makes goes under /Game/ParagonWorld/Factions/FirstNation, which is not kept in git; nothing in the
# packs themselves is changed. The game runs without any of it: every use is a setting that may be empty.
# Run with Unreal closed:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script="<full path>/Tools/make_first_nation.py" -unattended -nosplash
# Add -FNOnly=anims or -FNOnly=materials to do one part.
import os
import unreal as u

ROOT = '/Game/ParagonWorld/Factions/FirstNation'
N5 = '/Game/QuangPhan'
eal = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
reg = u.AssetRegistryHelpers.get_asset_registry()
OUT = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()), 'FirstNation')
os.makedirs(OUT, exist_ok=True)
REPORT = os.path.join(OUT, 'build_report.txt')
ONLY = ''
for word in u.SystemLibrary.get_command_line().split():
    if word.lower().startswith('-fnonly='):
        ONLY = word.split('=', 1)[1].lower()
open(REPORT, 'a').close()


def say(text):
    u.log('PWFN ' + text)
    with open(REPORT, 'a') as report:
        report.write(text + '\n')


def find(root, name, cls):
    """The asset of that name and kind anywhere under a folder, or None."""
    for data in reg.get_assets(u.ARFilter(package_paths=[root], recursive_paths=True)):
        if str(data.asset_name) == name and str(data.asset_class_path.asset_name) == cls:
            return data.get_asset()
    return None


# ---------------------------------------------------------------------------------------------------------------
# Animations
# ---------------------------------------------------------------------------------------------------------------
# Where the movement comes from: a pack, a whole-body model on its skeleton, and the animations wanted from it.
SOURCES = [
    ('LegacyLinhi', '/Game/Linhi', 'SK_LinhiA', [
        'Anim_DAxe_Idle', 'Anim_DAxe_Run', 'Anim_DAxe_Attack1', 'Anim_DAxe_Attack2', 'Anim_DAxe_Attack3', 'Anim_DAxe_Attack4',
        'Anim_DAxe_Attack5', 'Anim_DAxe_ShortAttack1', 'Anim_DAxe_ShortAttack2', 'Anim_DAxe_ShortAttack3', 'Anim_DAxe_ShortAttack4',
        'Anim_DAxe_ShortAttack5', 'Anim_DAxe_Dame1', 'Anim_DAxe_Dame2', 'Anim_DAxe_Block', 'Anim_DAxe_Equip',
        'Anim_Spear_Attack1', 'Anim_Spear_Attack2', 'Anim_Spear_Attack3', 'Anim_Spear_Attack4', 'Anim_Spear_ShortAttack1',
        'Anim_Spear_ShortAttack2', 'Anim_Spear_Throw', 'Anim_Spear_ThrowAim', 'Anim_Spear_QuickThrow', 'Anim_Spear_Ready2Attack',
        'Anim_SpearDame_01', 'Anim_SpearDame_02', 'Anim_SpearDeath', 'Anim_SpearTaunt', 'Anim_SpearBlock',
        'Anim_OH_BowAim', 'Anim_OH_BowShot', 'Anim_OH_Death',
    ]),
    ('Ariana', '/Game/ArianaCharacter', 'SK_Ariana_A', [
        'Anim_DP_Death', 'Anim_DP_Dame1', 'Anim_DP_Dame2', 'Anim_AS_Dame1', 'Anim_AS_Dame2', 'Anim_AS_Dame3',
    ]),
]
# Who they are fitted to: a letter for the folder, and a whole-body model on the N5 skeleton.
TARGETS = [('F', 'SK_Linhi_A'), ('M', 'SK_Kasqir_A')]


def make_rig(name, mesh):
    path = ROOT + '/Rigs/' + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    rig = tools.create_asset(name, ROOT + '/Rigs', u.IKRigDefinition, u.IKRigDefinitionFactory())
    ctrl = u.IKRigController.get_controller(rig)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.apply_auto_generated_retarget_definition()
    ctrl.apply_auto_fbik()
    chains = ctrl.get_retarget_chains()
    say('rig %s: root %s, %d chains: %s' % (name, ctrl.get_retarget_root(), len(chains), ', '.join(str(c.get_editor_property('chain_name')) for c in chains)))
    eal.save_loaded_asset(rig)
    return rig


def in_place(anim):
    """Ours are played by a walking character: the step forward in an attack must not drag the model off its feet."""
    anim.set_editor_property('enable_root_motion', True)
    anim.set_editor_property('force_root_lock', True)
    eal.save_loaded_asset(anim)


def fit_animations():
    made_all = {}
    for letter, target_name in TARGETS:
        target = find(N5, target_name, 'SkeletalMesh')
        if not target:
            say('no %s on this PC: nothing fitted for %s' % (target_name, letter))
            continue
        target_rig = make_rig('IK_FN_N5_' + letter, target)
        for source_name, root, body_name, names in SOURCES:
            body = find(root, body_name, 'SkeletalMesh')
            if not body:
                say('no %s on this PC: skipped' % source_name)
                continue
            source_rig = make_rig('IK_FN_' + source_name, body)
            rtg_name = 'RTG_FN_%s_N5_%s' % (source_name, letter)
            if eal.does_asset_exist(ROOT + '/Rigs/' + rtg_name):
                eal.delete_asset(ROOT + '/Rigs/' + rtg_name)
            retargeter = tools.create_asset(rtg_name, ROOT + '/Rigs', u.IKRetargeter, u.IKRetargetFactory())
            ctrl = u.IKRetargeterController.get_controller(retargeter)
            ctrl.set_ik_rig(u.RetargetSourceOrTarget.SOURCE, source_rig)
            ctrl.set_ik_rig(u.RetargetSourceOrTarget.TARGET, target_rig)
            ctrl.set_preview_mesh(u.RetargetSourceOrTarget.SOURCE, body)
            ctrl.set_preview_mesh(u.RetargetSourceOrTarget.TARGET, target)
            ctrl.add_default_ops()
            ctrl.assign_ik_rig_to_all_ops(u.RetargetSourceOrTarget.SOURCE, source_rig)
            ctrl.assign_ik_rig_to_all_ops(u.RetargetSourceOrTarget.TARGET, target_rig)
            ctrl.auto_map_chains(u.AutoMapChainType.FUZZY, True)
            # (The two bodies stand differently at rest: line the limbs up before copying the movement over.)
            ctrl.auto_align_all_bones(u.RetargetSourceOrTarget.TARGET, u.RetargetAutoAlignMethod.CHAIN_TO_CHAIN)
            eal.save_loaded_asset(retargeter)

            anims = []
            for name in names:
                anim = find(root, name, 'AnimSequence')
                if anim:
                    anims.append(anim)
                else:
                    say('  not in %s: %s' % (source_name, name))
            inputs = u.IKRetargetBatchOperationInputs()
            inputs.set_editor_property('assets_to_retarget', [u.AssetRegistryHelpers.create_asset_data(a) for a in anims])
            inputs.set_editor_property('source_mesh', body)
            inputs.set_editor_property('target_mesh', target)
            inputs.set_editor_property('ik_retarget_asset', retargeter)
            inputs.set_editor_property('suffix', '_' + letter)
            inputs.set_editor_property('target_path', ROOT + '/Animations/' + letter)
            inputs.set_editor_property('use_source_path', False)
            inputs.set_editor_property('include_referenced_assets', False)
            inputs.set_editor_property('overwrite_existing_files', True)
            made = u.IKRetargetBatchOperation.run_batch_retarget(inputs)
            for data in made:
                anim = data.get_asset()
                if isinstance(anim, u.AnimSequence):
                    in_place(anim)
                    made_all[str(data.asset_name)] = anim
                    say('  %s %.2fs' % (data.asset_name, anim.get_play_length()))
            say('%s -> N5 %s: %d of %d animations fitted' % (source_name, letter, len(made), len(anims)))
    eal.save_directory(ROOT)
    return made_all


# The bow shot is the pack maker's own drawn-bow pose. He made it in a leap, bent far over, so only his shoulders,
# arms, head and hands are kept: they sit on the legs, hips and upright back of the pack's own standing idle.
# He holds the bow in the RIGHT hand and draws with the left.
LEGS = ('pelvis', 'thigh', 'calf', 'foot', 'ball', 'ik_foot', 'knee', 'toe', 'spine')
STANDING = [('Anim_FWV_Pose_02', 'Anim_FN_BowShot'), ('Anim_FWV_Pose_02', 'Anim_FN_BowAim')]
IDLES = {'F': 'Anim_MFIdle', 'M': 'Anim_MM_Idle'}
# (name suffix, degrees the hips are turned). -FNTurns=try makes the four quarter turns side by side, to choose from.
TURNS = [('', 225.0)]


def make_standing():
    for letter, target_name in TARGETS:
        idle = find(N5, IDLES[letter], 'AnimSequence')
        target = find(N5, target_name, 'SkeletalMesh')
        if not idle or not target:
            continue
        skeleton = target.get_editor_property('skeleton')
        bones = [str(b) for b in skeleton.get_reference_pose().get_bone_names()]
        legs = [b for b in bones if any(part in b.lower() for part in LEGS)]
        for source_name, out_name, turn in [(a, b + t[0], t[1]) for a, b in STANDING for t in TURNS]:
            source = find(N5, source_name, 'AnimSequence')
            out_path = '%s/Animations/%s/%s_%s' % (ROOT, letter, out_name, letter)
            if not source:
                say('no %s: no standing version' % source_name)
                continue
            source_path = source.get_path_name().split('.')[0]
            if eal.does_asset_exist(out_path):
                eal.delete_asset(out_path)
            out = eal.duplicate_asset(source_path, out_path)
            keys = u.AnimationLibrary.get_num_keys(out) if hasattr(u.AnimationLibrary, 'get_num_keys') else u.AnimationLibrary.get_num_frames(out) + 1
            ctrl = out.controller
            ctrl.open_bracket(u.Text('standing legs'), False)
            done = 0
            for bone in legs:
                pose = u.AnimationLibrary.get_bone_pose_for_frame(idle, bone, 0, False)
                if bone == 'pelvis':
                    # (On an upright back his bow arm points between her right and her back: 225 degrees of the hips bring it to the front. Seen from above at 0, 90, 180 and 270.)
                    pose.rotation = u.Rotator(0.0, 0.0, turn).quaternion() * pose.rotation
                ok = ctrl.set_bone_track_keys(bone, [pose.translation] * keys, [pose.rotation] * keys, [pose.scale3d] * keys, False)
                if not ok:
                    try:
                        ctrl.add_bone_curve(bone, False)
                        ok = ctrl.set_bone_track_keys(bone, [pose.translation] * keys, [pose.rotation] * keys, [pose.scale3d] * keys, False)
                    except Exception as error:  # noqa
                        say('  %s: %s' % (bone, error))
                done += 1 if ok else 0
            ctrl.close_bracket(False)
            in_place(out)
            say('%s_%s: %d keys, %d of %d leg bones stood up, %.2fs' % (out_name, letter, keys, done, len(legs), out.get_play_length()))
    eal.save_directory(ROOT)


# ---------------------------------------------------------------------------------------------------------------
# Materials: each warrior's own colours, as small instances of the packs' materials (no texture is copied)
# ---------------------------------------------------------------------------------------------------------------
def color(r, g, b, a=1.0):
    return u.LinearColor(r, g, b, a)


# name: (parent's name, where the parent is, {scalars}, {colours}, parent of another kind to look in)
MATERIALS = {}
try:
    exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'first_nation_materials.py')).read())
except Exception as error:  # noqa
    say('no material list read: %s' % error)


def make_materials():
    mel = u.MaterialEditingLibrary
    for name, (parent_name, root, scalars, colors) in MATERIALS.items():
        parent = find(root, parent_name, 'MaterialInstanceConstant') or find(root, parent_name, 'Material')
        if not parent:
            say('no %s under %s: %s not made' % (parent_name, root, name))
            continue
        path = ROOT + '/Materials/' + name
        if eal.does_asset_exist(path):
            eal.delete_asset(path)
        made = tools.create_asset(name, ROOT + '/Materials', u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(made, parent)
        for key, value in scalars.items():
            if not mel.set_material_instance_scalar_parameter_value(made, key, value):
                say('  %s has no number "%s"' % (name, key))
        for key, value in colors.items():
            if not mel.set_material_instance_vector_parameter_value(made, key, color(*value)):
                say('  %s has no colour "%s"' % (name, key))
        mel.update_material_instance(made)
        eal.save_loaded_asset(made)
        say('material %s < %s' % (name, parent.get_name()))


if ONLY in ('', 'anims'):
    fit_animations()
if '-FNTurns=try' in u.SystemLibrary.get_command_line():
    TURNS = [('_T0', 0.0), ('_T90', 90.0), ('_T180', 180.0), ('_T270', 270.0)]
if ONLY in ('', 'anims', 'bow'):
    make_standing()
# ---------------------------------------------------------------------------------------------------------------
# Grips. The pack's maker posed the hands round the weapons in two poses of his own (the spear stood in the right
# hand, the bow drawn with both) and hangs the weapon on the bone ik_hand_gun, which those poses carry to the hand.
# We use exactly that: the finger shapes of those poses, and the weapon where they put it in the hand. Nothing here is
# shaped by us. (The animations fitted from the older pack arrive with broken fingers, so every animation a warrior
# uses gets a copy whose hands are the maker's.)
# ---------------------------------------------------------------------------------------------------------------
SHAPES = {  # name: (the maker's pose, seconds into it, which hand of it)
    'bow': ('Anim_FWV_Pose_02', 0.6, 'r'),
    'string': ('Anim_FWV_Pose_02', 0.6, 'l'),
    'haft': ('Anim_FWV_Pose_01', 0.2, 'r'),
}
# animation (ours, or one of the pack's to be copied first), and the shape of each hand ('rest' = the pack's idle)
GRIPS = {
    'F': [('Anim_MFIdle', 'Anim_FN_Idle', {'r': 'bow', 'l': 'rest'}), ('Anim_MF_RunFwd', 'Anim_FN_Run', {'r': 'bow', 'l': 'rest'}),
          ('Anim_FN_BowShot', None, {'r': 'bow', 'l': 'string'}), ('Anim_FN_BowAim', None, {'r': 'bow', 'l': 'string'})]
         + [(name, None, {'r': 'bow', 'l': 'rest'}) for name in (
             'Anim_DAxe_Dame1', 'Anim_DAxe_Dame2', 'Anim_SpearDame_01', 'Anim_SpearDame_02', 'Anim_SpearDeath', 'Anim_DP_Death')],
    'M': [(name, None, {'r': 'haft', 'l': 'rest'}) for name in (
        'Anim_DAxe_Idle', 'Anim_DAxe_Run', 'Anim_DAxe_Attack1', 'Anim_DAxe_Attack3', 'Anim_DAxe_ShortAttack2',
        'Anim_DAxe_Dame1', 'Anim_DAxe_Dame2', 'Anim_SpearDame_01', 'Anim_SpearDame_02', 'Anim_SpearDeath', 'Anim_DP_Death')],
}
FINGER_WORDS = ('index', 'middle', 'ring', 'pinky', 'thumb')


def frame_at(anim, seconds):
    frames = u.AnimationLibrary.get_num_frames(anim)
    return max(0, min(frames - 1, int(round(seconds / max(anim.get_play_length(), 0.001) * frames))))


def finger_bones(anim, side):
    names = [str(n) for n in u.AnimationLibrary.get_animation_track_names(anim)]
    return [n for n in names if n.endswith('_' + side) and any(w in n for w in FINGER_WORDS)]


def in_body(anim, bone, frame):
    """Where a bone is in the body's own space at one frame of an animation."""
    out = None
    for name in u.AnimationLibrary.find_bone_path_to_root(anim, bone):
        local = u.AnimationLibrary.get_bone_pose_for_frame(anim, name, frame, False)
        out = local if out is None else out * local
    return out


def hand_shape(shape, side, rest):
    """Each finger bone of a hand and where the maker put it. A shape taken from the other hand is not offered."""
    if shape == 'rest':
        return {b: u.AnimationLibrary.get_bone_pose_for_frame(rest, b, 0, False) for b in finger_bones(rest, side)}
    pose_name, seconds, pose_side = SHAPES[shape]
    pose = find(N5, pose_name, 'AnimSequence')
    if not pose or pose_side != side:
        say('no shape %s for the %s hand' % (shape, side))
        return {}
    frame = frame_at(pose, seconds)
    return {b: u.AnimationLibrary.get_bone_pose_for_frame(pose, b, frame, False) for b in finger_bones(pose, side)}


def report_holds():
    """Prints where the maker's poses put the weapon bone in the hand: Tools/first_nation_shots.py copies these numbers."""
    for shape, hand in (('bow', 'hand_r'), ('haft', 'hand_r')):
        pose_name, seconds, _ = SHAPES[shape]
        pose = find(N5, pose_name, 'AnimSequence')
        if not pose:
            continue
        frame = frame_at(pose, seconds)
        gun = in_body(pose, 'ik_hand_gun', frame)
        palm = in_body(pose, hand, frame)
        hung = u.Transform(u.Vector(0, 0, 0), u.Rotator(roll=-90.0, pitch=0.0, yaw=0.0), u.Vector(1, 1, 1))  # as his blueprints hang it
        held = (hung * gun).make_relative(palm)
        r = held.rotation.rotator()
        say('HOLD %s on %s: offset (%.2f, %.2f, %.2f) turn pitch %.2f yaw %.2f roll %.2f  [%s frame %d]' % (
            shape, hand, held.translation.x, held.translation.y, held.translation.z, r.pitch, r.yaw, r.roll, pose_name, frame))


def set_hands(anim, shapes):
    keys = u.AnimationLibrary.get_num_frames(anim) + 1
    ctrl = anim.controller
    ctrl.open_bracket(u.Text('hands'), False)
    done = 0
    for bone, pose in shapes.items():
        if ctrl.set_bone_track_keys(bone, [pose.translation] * keys, [pose.rotation] * keys, [pose.scale3d] * keys, False):
            done += 1
    ctrl.close_bracket(False)
    return done


def make_grips():
    report_holds()
    for letter, target_name in TARGETS:
        rest = find(N5, IDLES[letter], 'AnimSequence')
        if not rest:
            continue
        for source_name, copy_name, hands in GRIPS[letter]:
            own = '%s/Animations/%s/%s_%s' % (ROOT, letter, source_name, letter)
            if copy_name:
                source = find(N5, source_name, 'AnimSequence')
                source_path = source.get_path_name().split('.')[0] if source else None
            else:
                source_path = own if eal.does_asset_exist(own) else None
            if not source_path:
                say('no %s: no grip made' % source_name)
                continue
            out_path = '%s/Animations/%s/%s_Grip_%s' % (ROOT, letter, copy_name or source_name, letter)
            if eal.does_asset_exist(out_path):
                eal.delete_asset(out_path)
            out = eal.duplicate_asset(source_path, out_path)
            shapes = {}
            for side, shape in hands.items():
                shapes.update(hand_shape(shape, side, rest))
            done = set_hands(out, shapes)
            eal.save_loaded_asset(out)
            say('%s: %d of %d finger bones set (%s)' % (out_path.split('/')[-1], done, len(shapes), hands))
    eal.save_directory(ROOT)


if ONLY in ('', 'materials'):
    make_materials()
if ONLY in ('', 'anims', 'bow', 'grip'):
    make_grips()
say('done')
