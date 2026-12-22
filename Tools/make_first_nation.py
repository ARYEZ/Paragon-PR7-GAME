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


IDLES = {'F': 'Anim_MFIdle', 'M': 'Anim_MM_Idle'}
FINGER_WORDS = ('index', 'middle', 'ring', 'pinky', 'thumb')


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
# ---------------------------------------------------------------------------------------------------------------
# Hands. The pack's maker posed the hands round the weapons in two poses of his own (the spear stood in the right
# hand; the bow held in the right and drawn with the left) and hangs the weapon on the bone ik_hand_gun, which those
# poses carry to the hand. We use exactly that: the finger shapes of those poses, and the weapon where they put it in
# the hand. Animations fitted from other packs arrive with broken fingers, so every animation a warrior uses gets a
# copy whose hands are the maker's.
#
# The archer moves by the Mixamo longbow set (Tools/import_mixamo.py fits it to her body), which holds the bow in the
# LEFT hand and draws with the right: for her the maker's two hands are swapped over, each onto the other side.
# ---------------------------------------------------------------------------------------------------------------
MIXAMO = '/Game/Mixamo/N5%s/A_%s_N5%s'
SHAPES = {  # name: (the maker's pose, seconds into it, which hand of it)
    'bow': ('Anim_FWV_Pose_02', 0.6, 'r'),
    'string': ('Anim_FWV_Pose_02', 0.6, 'l'),
    'haft': ('Anim_FWV_Pose_01', 0.2, 'r'),
}
# The archer: (our name, the Mixamo animations it is made of one after another, stays on the spot)
ARCHER = [
    ('Anim_FN_Idle', ['BowIdle'], False), ('Anim_FN_Run', ['BowRun'], True),
    ('Anim_FN_BowShot', ['BowDraw', 'BowRecoil'], False),
    ('Anim_FN_BowHit1', ['BowHitFront'], False), ('Anim_FN_BowHit2', ['BowHitHead'], False),
    ('Anim_FN_BowFall1', ['BowDeathBack'], False), ('Anim_FN_BowFall2', ['BowDeathFront'], False),
]
# The axe fighter moves by the Mixamo melee axe set, axe in the right hand as the maker holds his spear. That set has
# no falls: those stay the older pack's. Its swings take a second to wind up and another to stand down; the game lands
# an axe blow HIT_AT seconds after the swing begins (HitDelay of UPWAbility_NationAxe), so each swing ('swing' below)
# is cut to begin that long before its fastest moment and to end AFTER_HIT seconds after it.
HIT_AT, AFTER_HIT = 0.5, 0.75
BREAKER = [
    ('Anim_FN_AxeIdle', ['AxeIdle'], False), ('Anim_FN_AxeRun', ['AxeRun'], True),
    ('Anim_FN_AxeDown', ['AxeDown'], 'swing'), ('Anim_FN_AxeSide', ['AxeSide'], 'swing'), ('Anim_FN_AxeBackhand', ['AxeBackhand'], 'swing'),
    ('Anim_FN_AxeSpin', ['AxeSpin'], 'swing'), ('Anim_FN_AxeCombo3', ['AxeCombo3'], 'swing'),
    ('Anim_FN_AxeHit1', ['AxeHitLeft'], False), ('Anim_FN_AxeHit2', ['AxeHitRight'], False),
    ('Anim_FN_AxeHit3', ['AxeHitGut'], False), ('Anim_FN_AxeHit4', ['AxeHitBlock'], False), ('Anim_FN_AxeCry', ['AxeCry'], False),
]
GRIPS = {
    # (The longbow set has only two flinches, and a villain has four: the other two are the older pack's, bow in the left hand.)
    'F': [(name, {'l': 'bow', 'r': 'rest'}) for name in ('Anim_DAxe_Dame1', 'Anim_DAxe_Dame2')],
    'M': [(name, {'r': 'haft', 'l': 'rest'}) for name in (
        'Anim_DAxe_Idle', 'Anim_DAxe_Run', 'Anim_DAxe_Attack1', 'Anim_DAxe_Attack3', 'Anim_DAxe_ShortAttack2',
        'Anim_DAxe_Dame1', 'Anim_DAxe_Dame2', 'Anim_SpearDame_01', 'Anim_SpearDame_02', 'Anim_SpearDeath', 'Anim_DP_Death')],
}


def keys_of(ctrl, bone, poses):
    ctrl.set_bone_track_keys(bone, [x.translation for x in poses], [x.rotation for x in poses], [x.scale3d for x in poses], False)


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
    """Each finger bone of a hand and where the maker put it. A shape of his other hand is swapped over: the bones of
    the two hands are made as mirror images, so the same turns on the other side give the mirrored hand."""
    resting = {b: u.AnimationLibrary.get_bone_pose_for_frame(rest, b, 0, False) for b in finger_bones(rest, side)}
    if shape == 'rest':
        return resting
    pose_name, seconds, pose_side = SHAPES[shape]
    pose = find(N5, pose_name, 'AnimSequence')
    if not pose:
        say('no pose %s: the %s hand stays at rest' % (pose_name, side))
        return resting
    frame = frame_at(pose, seconds)
    out = {}
    for bone in finger_bones(pose, pose_side):
        made = u.AnimationLibrary.get_bone_pose_for_frame(pose, bone, frame, False)
        mine = bone[:-1] + side
        if mine != bone and mine in resting:
            made = u.Transform(resting[mine].translation, made.rotation.rotator(), resting[mine].scale3d)
        out[mine] = made
    return out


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
        if shape != 'bow':
            continue
        # The same hold for the other hand. The bow is the same either way up and either way round, so its mirror
        # image is one of these turns of it: the studio's close-ups choose (-FNOnly=grip prints them all).
        o = held.translation
        for name, flip in (('same', u.Rotator(0, 0, 0)), ('roll', u.Rotator(roll=180.0, pitch=0.0, yaw=0.0)),
                           ('pitch', u.Rotator(roll=0.0, pitch=180.0, yaw=0.0)), ('yaw', u.Rotator(roll=0.0, pitch=0.0, yaw=180.0))):
            for order in ('before', 'after'):
                if name == 'same' and order == 'after':
                    continue
                q = (flip.quaternion() * held.rotation) if order == 'before' else (held.rotation * flip.quaternion())
                r = q.rotator()
                say('HOLDL %s-%s on hand_l: offset (%.2f, %.2f, %.2f) turn pitch %.2f yaw %.2f roll %.2f' % (name, order, -o.x, -o.y, -o.z, r.pitch, r.yaw, r.roll))


def set_hands(anim, shapes, keys=None):
    """Sets finger bones for the whole animation. shapes: bone -> one pose, or a list of poses, one per key."""
    keys = keys or (u.AnimationLibrary.get_num_frames(anim) + 1)
    ctrl = anim.controller
    ctrl.open_bracket(u.Text('hands'), False)
    done = 0
    for bone, pose in shapes.items():
        poses = pose if isinstance(pose, list) else [pose] * keys
        if ctrl.set_bone_track_keys(bone, [x.translation for x in poses], [x.rotation for x in poses], [x.scale3d for x in poses], False):
            done += 1
    ctrl.close_bracket(False)
    return done


def fresh_copy(source_path, out_path):
    if eal.does_asset_exist(out_path):
        eal.delete_asset(out_path)
    return eal.duplicate_asset(source_path, out_path)


def join(out, parts):
    """Makes out the given animations played one after another (out is a copy of the first, and keeps its pace).
    Returns the second at which each one starts."""
    rate = u.AnimationLibrary.get_num_frames(parts[0]) / max(parts[0].get_play_length(), 0.001)
    counts = [max(1, int(round(a.get_play_length() * rate))) for a in parts]
    ctrl = out.controller
    ctrl.open_bracket(u.Text('join'), False)
    ctrl.set_number_of_frames(u.FrameNumber(sum(counts)), False)
    for bone in [str(n) for n in u.AnimationLibrary.get_animation_track_names(out)]:
        poses = []
        for index, (anim, count) in enumerate(zip(parts, counts)):
            last = index == len(parts) - 1
            length = anim.get_play_length()
            poses += [u.AnimationLibrary.get_bone_pose_for_time(anim, bone, min(length, k / rate), False) for k in range(count + (1 if last else 0))]
        ctrl.set_bone_track_keys(bone, [x.translation for x in poses], [x.rotation for x in poses], [x.scale3d for x in poses], False)
    ctrl.close_bracket(False)
    say('  joined %s at %.1f frames a second: %s frames' % ('+'.join(a.get_name() for a in parts), rate, counts))
    return [sum(counts[:i]) / rate for i in range(len(parts))]


def cut_to_swing(out, anim):
    """Makes out the part of anim around its blow: the moment the weapon hand moves fastest. Returns that moment."""
    lib = u.AnimationLibrary
    frames = lib.get_num_frames(anim)
    rate = frames / max(anim.get_play_length(), 0.001)
    at = [in_body(anim, 'hand_r', k).translation for k in range(frames + 1)]
    blow = max(range(1, frames), key=lambda k: (at[k + 1] - at[k - 1]).length())
    first = max(0, blow - int(round(HIT_AT * rate)))
    last = min(frames, blow + int(round(AFTER_HIT * rate)))
    ctrl = out.controller
    ctrl.open_bracket(u.Text('swing'), False)
    for bone in [str(n) for n in lib.get_animation_track_names(anim)]:
        keys_of(ctrl, bone, [lib.get_bone_pose_for_frame(anim, bone, k, False) for k in range(first, last + 1)] + [lib.get_bone_pose_for_frame(anim, bone, last, False)] * (frames - (last - first)))
    ctrl.set_number_of_frames(u.FrameNumber(last - first), False)
    ctrl.close_bracket(False)
    return blow / rate, (blow - first) / rate


def on_the_spot(anim):
    """A run that travels is held where it starts: the game moves her, the animation only steps."""
    keys = u.AnimationLibrary.get_num_frames(anim) + 1
    poses = [u.AnimationLibrary.get_bone_pose_for_frame(anim, 'pelvis', k, False) for k in range(keys)]
    first = poses[0].translation
    drift = (poses[-1].translation - first).length()
    ctrl = anim.controller
    ctrl.open_bracket(u.Text('on the spot'), False)
    ctrl.set_bone_track_keys('pelvis', [u.Vector(first.x, first.y, x.translation.z) for x in poses], [x.rotation for x in poses], [x.scale3d for x in poses], False)
    ctrl.close_bracket(False)
    return drift


LOOSE_AT = {}


def smooth(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3 - 2 * x)


def make_mixamo(letter, roster):
    rest = find(N5, IDLES[letter], 'AnimSequence')
    if not rest:
        return
    if letter == 'F':
        bow_hand = hand_shape('bow', 'l', rest)
        string_hand = hand_shape('string', 'r', rest)
        open_hand = hand_shape('rest', 'r', rest)
    else:
        bow_hand, string_hand, open_hand = hand_shape('haft', 'r', rest), {}, hand_shape('rest', 'l', rest)
    for name, sources, still in roster:
        parts = [u.load_asset(MIXAMO % (letter, source, letter)) for source in sources]
        if not all(parts):
            say('no Mixamo %s on this PC (Tools/import_mixamo.py): %s not made' % ('+'.join(sources), name))
            continue
        out = fresh_copy(parts[0].get_path_name().split('.')[0], '%s/Animations/%s/%s_Grip_%s' % (ROOT, letter, name, letter))
        note = ''
        starts = [0.0]
        if len(parts) > 1:
            starts = join(out, parts)
        if still == 'swing':
            note += ', cut round its blow at %.2fs: the blow now lands at %.2fs' % cut_to_swing(out, parts[0])
        elif still:
            note += ', held on the spot (it travelled %.0f cm)' % on_the_spot(out)
        keys = u.AnimationLibrary.get_num_frames(out) + 1
        shapes = dict(bow_hand)
        if len(parts) > 1:
            # The string hand is closed on the string until the second animation (the release) begins, then opens.
            loose = int(round(starts[1] / out.get_play_length() * (keys - 1)))
            for bone, closed in string_hand.items():
                opened = open_hand.get(bone, closed)
                shapes[bone] = [closed if k <= loose else u.MathLibrary.t_lerp(closed, opened, min(1.0, (k - loose) / 3.0)) for k in range(keys)]
            note += ', arrow leaves at %.2fs' % starts[1]
            LOOSE_AT[name] = starts[1]
        else:
            shapes.update(open_hand)
        done = set_hands(out, shapes, keys)
        eal.save_loaded_asset(out)
        say('%s_Grip_%s: %.2fs from Mixamo %s, %d of %d finger bones set%s' % (name, letter, out.get_play_length(), '+'.join(sources), done, len(shapes), note))
    eal.save_directory(ROOT)


# The bow and the arrow during her shot. The bow has a skeleton of its own (its maker's: the string is the bone
# "bowrope", pulled straight back from the grip, and the limbs bend by b1..b8 as in his Anim_BowAim). Here the string
# is put where her string fingers are, frame by frame of her shot, from the moment they reach it until they open;
# the limbs bend as far as his do for that much pull. The arrow is a second thing in her string hand: from the moment
# the hand comes back from the quiver it lies from her fingers to the bow, as his blueprint lays it on the bow, and it
# is shrunk to nothing the rest of the time (the arrow that flies is the game's).
BOW_HOLD = ((-1.52, -5.20, -0.38), (2.14, -83.75, 0.22))  # on hand_l: BOW_GRIP of Tools/first_nation_shots.py
STRING_REST, STRING_FULL = -9.5, -65.0  # his bowrope, along the bow's Y, at rest and in Anim_BowAim
ARROW_ON_BOW = u.Vector(0.26, 0.0, 0.50)  # where his blueprint's arrow crosses the grip
TWANG = (9.0, -5.0, 3.0, -1.5, 0.5)  # the string after the fingers open: cm past rest, a frame each
GONE = 0.001


def make_bow_parts():
    shot = u.load_asset('%s/Animations/F/Anim_FN_BowShot_Grip_F' % ROOT)
    bow_idle, bow_aim = find(N5, 'Anim_BowIdle', 'AnimSequence'), find(N5, 'Anim_BowAim', 'AnimSequence')
    arrow = find(N5, 'SK_FWVArrow', 'SkeletalMesh')
    if not (shot and bow_idle and bow_aim and arrow and 'Anim_FN_BowShot' in LOOSE_AT):
        say('no bow shot, bow or arrow here: the string and the arrow in hand are not made')
        return
    lib = u.AnimationLibrary
    frames = lib.get_num_frames(shot)
    keys = frames + 1
    loose = int(round(LOOSE_AT['Anim_FN_BowShot'] / shot.get_play_length() * frames))
    hold = u.Transform(u.Vector(*BOW_HOLD[0]), u.Rotator(pitch=BOW_HOLD[1][0], yaw=BOW_HOLD[1][1], roll=BOW_HOLD[1][2]), u.Vector(1, 1, 1))
    rest = u.Vector(0.0, STRING_REST, 0.0)
    # Her string fingers and string hand as the bow sees them, each frame
    fingers, hands, height = [], [], []
    for k in range(keys):
        bow = hold * in_body(shot, 'hand_l', k)
        a, b = in_body(shot, 'index_02_r', k).translation, in_body(shot, 'middle_02_r', k).translation
        point = u.Transform(u.Vector((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2), u.Rotator(0, 0, 0), u.Vector(1, 1, 1))
        fingers.append(point.make_relative(bow).translation)
        hand = in_body(shot, 'hand_r', k)
        hands.append(hand.make_relative(bow))
        height.append(hand.translation.z)
    grab = min(range(1, loose), key=lambda k: (fingers[k] - rest).length())
    quiver = max(range(0, grab + 1), key=lambda k: height[k])
    say('her shot: %d frames, hand highest (at the quiver) at frame %d, fingers reach the string at frame %d (%.1f cm from it), open at frame %d; '
        'fullest pull %.1f cm (his: %.1f)' % (frames, quiver, grab, (fingers[grab] - rest).length(), loose,
        max(-fingers[k].y for k in range(grab, loose + 1)) + STRING_REST, STRING_REST - STRING_FULL))

    def string_at(k):
        if k < grab:
            return rest
        if k <= loose:
            w = smooth((k - grab) / 3.0)
            f = fingers[k]
            return u.Vector(rest.x + (f.x - rest.x) * w, rest.y + (f.y - rest.y) * w, rest.z + (f.z - rest.z) * w)
        after = k - loose - 1
        return u.Vector(0.0, STRING_REST + (TWANG[after] if after < len(TWANG) else 0.0), 0.0)

    # The bow
    held = ROOT + '/Animations/Held'
    out = fresh_copy(bow_idle.get_path_name().split('.')[0], held + '/Anim_FN_BowString')
    ctrl = out.controller
    ctrl.open_bracket(u.Text('string'), False)
    ctrl.set_number_of_frames(u.FrameNumber(frames), False)
    pulls = [max(-0.2, min(1.0, (string_at(k).y - STRING_REST) / (STRING_FULL - STRING_REST))) for k in range(keys)]
    for bone in [str(n) for n in lib.get_animation_track_names(bow_idle)]:
        at_rest, at_full = lib.get_bone_pose_for_frame(bow_idle, bone, 0, False), lib.get_bone_pose_for_frame(bow_aim, bone, 0, False)
        if bone.lower() == 'bowrope':
            keys_of(ctrl, bone, [u.Transform(string_at(k), at_rest.rotation.rotator(), at_rest.scale3d) for k in range(keys)])
        else:
            keys_of(ctrl, bone, [u.MathLibrary.t_lerp(at_rest, at_full, max(0.0, pulls[k])) for k in range(keys)])
    ctrl.close_bracket(False)
    eal.save_loaded_asset(out)
    say('Anim_FN_BowString: %.2fs at %.0f frames a second (her shot: %.2fs)' % (out.get_play_length(), frames / max(out.get_play_length(), 0.001), shot.get_play_length()))

    # The arrow, in her string hand
    def arrow_on_bow(k):
        nock = string_at(k)
        way = ARROW_ON_BOW - nock
        return u.Transform(nock, u.MathLibrary.make_rot_from_y(way), u.Vector(1, 1, 1))

    settled = min(loose, grab + 3)
    in_hand = arrow_on_bow(settled).make_relative(hands[settled])  # how she carries it from the quiver to the string
    shown, small = [], u.Vector(GONE, GONE, GONE)
    for k in range(keys):
        if k < quiver or k > loose:
            shown.append(u.Transform(in_hand.translation, in_hand.rotation.rotator(), small))
        elif k < settled:
            shown.append(in_hand)
        else:
            shown.append(arrow_on_bow(k).make_relative(hands[k]))
    for name, poses in (('Anim_FN_ArrowDrawn', shown), ('Anim_FN_ArrowAway', [u.Transform(in_hand.translation, in_hand.rotation.rotator(), small)] * 2)):
        path = held + '/' + name
        if eal.does_asset_exist(path):
            eal.delete_asset(path)
        factory = u.AnimSequenceFactory()
        factory.set_editor_property('target_skeleton', arrow.skeleton)
        made = tools.create_asset(name, held, u.AnimSequence, factory)
        ctrl = made.controller
        ctrl.open_bracket(u.Text('arrow'), False)
        ctrl.set_frame_rate(u.FrameRate(30, 1), False)
        ctrl.set_number_of_frames(u.FrameNumber(len(poses) - 1), False)
        ctrl.add_bone_curve('Weapon_root', False)
        keys_of(ctrl, 'Weapon_root', poses)
        ctrl.close_bracket(False)
        eal.save_loaded_asset(made)
        say('%s: %.2fs, %d keys, shown from frame %d to %d' % (name, made.get_play_length(), len(poses), quiver, loose))
    eal.save_directory(ROOT)


def make_grips():
    report_holds()
    make_mixamo('F', ARCHER)
    make_mixamo('M', BREAKER)
    make_bow_parts()
    for letter, target_name in TARGETS:
        rest = find(N5, IDLES[letter], 'AnimSequence')
        if not rest:
            continue
        for source_name, hands in GRIPS.get(letter, []):
            own = '%s/Animations/%s/%s_%s' % (ROOT, letter, source_name, letter)
            if not eal.does_asset_exist(own):
                say('no %s: no grip made' % source_name)
                continue
            out = fresh_copy(own, '%s/Animations/%s/%s_Grip_%s' % (ROOT, letter, source_name, letter))
            shapes = {}
            for side, shape in hands.items():
                shapes.update(hand_shape(shape, side, rest))
            done = set_hands(out, shapes)
            eal.save_loaded_asset(out)
            say('%s_Grip_%s: %d of %d finger bones set (%s)' % (source_name, letter, done, len(shapes), hands))
    eal.save_directory(ROOT)


SPARROW = '/Game/ParagonSparrow/Characters/Heroes/Sparrow/Animations/'
# The huntress (Paragon's Sparrow) has a draw and a release of her own, in two animations made for a held aim:
# the lively part of the draw, then the release, become one shot. (name, first second, last second) of each.
HUNTRESS = {
    'Anim_FN_HuntressShot': [('RMB_Drawback', 0.55, 1.75), ('RMB_Fire', 0.0, 0.8)],
    # Her own flinches are made to be laid over another pose and show nothing alone: the start of her stagger and of
    # her landings serve instead.
    'Anim_FN_HuntressHit1': [('Stunned_Start', 0.0, 0.5)],
    'Anim_FN_HuntressHit2': [('Jump_Land', 0.0, 0.35)],
    'Anim_FN_HuntressHit3': [('Jump_Recovery', 0.0, 0.4)],
    'Anim_FN_HuntressHit4': [('Stunned_Start', 0.08, 0.4)],
}


def make_huntress():
    for made, pieces in HUNTRESS.items():
        parts = [(u.load_asset(SPARROW + name), first, last) for name, first, last in pieces]
        if not all(anim for anim, _, _ in parts):
            say('no Sparrow on this PC: %s not made' % made)
            continue
        out = fresh_copy(SPARROW + pieces[0][0], '%s/Animations/Huntress/%s' % (ROOT, made))
        rate = u.AnimationLibrary.get_num_frames(out) / max(out.get_play_length(), 0.001)
        counts = [int(round((last - first) * rate)) for _, first, last in parts]
        ctrl = out.controller
        ctrl.open_bracket(u.Text('huntress'), False)
        ctrl.set_number_of_frames(u.FrameNumber(sum(counts)), False)
        for bone in [str(n) for n in u.AnimationLibrary.get_animation_track_names(out)]:
            poses = []
            for index, ((anim, first, last), count) in enumerate(zip(parts, counts)):
                poses += [u.AnimationLibrary.get_bone_pose_for_time(anim, bone, min(anim.get_play_length(), first + k / rate), False)
                          for k in range(count + (1 if index == len(parts) - 1 else 0))]
            keys_of(ctrl, bone, poses)
        ctrl.close_bracket(False)
        eal.save_loaded_asset(out)
        say('%s: %.2f s, its first part ends at %.2f s' % (made, out.get_play_length(), counts[0] / rate))


if ONLY in ('', 'materials'):
    make_materials()
if ONLY in ('', 'anims', 'grip'):
    make_grips()
if ONLY in ('', 'huntress'):
    make_huntress()
say('done')
