# Brings the Black Warrant's movements in Art/BlackWarrant/Motion into the game and fits them to a character on Unreal's
# own skeleton. All of it is our own work, made by Tools/BlackWarrantMotion/build.py.
# Run from the project folder, with the editor closed. -BWBody says whom to fit them to (any full-body skeletal model);
# all characters that share that model's skeleton can then use them:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_black_warrant_motion.py -EnablePlugins=PythonScriptPlugin -BWBody=/Game/Path/To/SK_Body
# The fitted movements go to Content/PW/Animations/BlackWarrant/Fitted. What it did is written to
# Saved/black_warrant_motion_report.txt; the last line says "DONE, all there" when nothing is missing.
import os
import re
import unreal as u

ROOT = u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
SRC = os.path.join(ROOT, 'Art', 'BlackWarrant', 'Motion')
REPORT = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()), 'black_warrant_motion_report.txt')
DST = '/Game/PW/Animations/BlackWarrant'
eal = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
bad = 0
open(REPORT, 'w').close()


def say(text, wrong=False):
    global bad
    bad += bool(wrong)
    text = ('PROBLEM: ' if wrong else '') + text
    (u.log_error if wrong else u.log_warning)('PWBWM ' + text)
    with open(REPORT, 'a') as report:
        report.write(text + '\n')


# (The older FBX importer takes its settings from a script. An engine that no longer has it is given the same through
# the newer one, Interchange.)
OLD = hasattr(u, 'FbxImportUI')
if OLD:
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX False')


def settings(skeleton=None):
    """How to read an .fbx: the body when there is no skeleton yet, a movement for that skeleton otherwise."""
    if OLD:
        ui = u.FbxImportUI()
        ui.import_mesh = skeleton is None
        ui.import_as_skeletal = True
        ui.import_animations = skeleton is not None
        ui.import_materials = False
        ui.import_textures = False
        ui.create_physics_asset = False
        ui.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION if skeleton else u.FBXImportType.FBXIT_SKELETAL_MESH
        if skeleton:
            ui.skeleton = skeleton
        return ui
    pipe = u.InterchangeGenericAssetsPipeline()
    both = pipe.get_editor_property('common_skeletal_meshes_and_animations_properties')
    both.set_editor_property('import_only_animations', skeleton is not None)
    if skeleton:
        both.set_editor_property('skeleton', skeleton)
    pipe.get_editor_property('material_pipeline').set_editor_property('import_materials', False)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipe)
    return stack


def bring(name, path, kind, options):
    """Imports a file and returns the thing of this kind that came out, under the file's own name."""
    task = u.AssetImportTask()
    task.filename = os.path.join(SRC, name + '.fbx')
    task.destination_path = path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    task.options = options
    tools.import_asset_tasks([task])
    for a in (u.load_asset(p) for p in task.get_editor_property('imported_object_paths')):
        if isinstance(a, kind):
            if a.get_name() != name:
                if eal.does_asset_exist(path + '/' + name):
                    eal.delete_asset(path + '/' + name)
                eal.rename_asset(a.get_path_name().split('.')[0], path + '/' + name)
            return u.load_asset(path + '/' + name)
    return None


def rig(name, mesh):
    """Which bones are the spine, the arms and the legs."""
    path = DST + '/Rigs/IK_' + name
    if eal.does_asset_exist(path):
        return u.load_asset(path)
    made = tools.create_asset('IK_' + name, DST + '/Rigs', u.IKRigDefinition, u.IKRigDefinitionFactory())
    c = u.IKRigController.get_controller(made)
    c.set_skeletal_mesh(mesh)
    c.apply_auto_generated_retarget_definition()
    c.apply_auto_fbik()
    chains = [str(x.get_editor_property('chain_name')) for x in c.get_retarget_chains()]
    say('rig %s: root %s, %d chains: %s' % (name, c.get_retarget_root(), len(chains), ', '.join(chains)), len(chains) < 5)
    eal.save_loaded_asset(made)
    return made


def fit(body, mesh, anims):
    """Copies the movements over to the character."""
    here, there = u.RetargetSourceOrTarget.SOURCE, u.RetargetSourceOrTarget.TARGET
    source, target = rig('BW_Dummy', body), rig(mesh.get_name(), mesh)
    name = 'RTG_BW_' + mesh.get_name()
    if eal.does_asset_exist(DST + '/Rigs/' + name):
        way = u.load_asset(DST + '/Rigs/' + name)
    else:
        way = tools.create_asset(name, DST + '/Rigs', u.IKRetargeter, u.IKRetargetFactory())
        c = u.IKRetargeterController.get_controller(way)
        c.set_ik_rig(here, source)
        c.set_ik_rig(there, target)
        c.set_preview_mesh(here, body)
        c.set_preview_mesh(there, mesh)
        c.add_default_ops()
        c.assign_ik_rig_to_all_ops(here, source)
        c.assign_ik_rig_to_all_ops(there, target)
        c.auto_map_chains(u.AutoMapChainType.FUZZY, True)
        # (The two bodies do not stand quite alike at rest: the limbs are lined up before the movement is copied.)
        c.auto_align_all_bones(there, u.RetargetAutoAlignMethod.CHAIN_TO_CHAIN)
        eal.save_loaded_asset(way)
    job = u.IKRetargetBatchOperationInputs()
    for k, v in (('assets_to_retarget', [u.AssetRegistryHelpers.create_asset_data(a) for a in anims]), ('source_mesh', body), ('target_mesh', mesh), ('ik_retarget_asset', way),
                 ('target_path', DST + '/Fitted'), ('use_source_path', False), ('include_referenced_assets', False), ('overwrite_existing_files', True)):
        job.set_editor_property(k, v)
    return [a for a in (u.load_asset(str(d.package_name)) for d in u.IKRetargetBatchOperation.run_batch_retarget(job)) if isinstance(a, u.AnimSequence)]


def main():
    say('engine %s, %s importer' % (u.SystemLibrary.get_engine_version(), 'older FBX' if OLD else 'Interchange'))
    body = bring('SK_BW_Dummy', DST + '/Source', u.SkeletalMesh, settings())
    skeleton = body.get_editor_property('skeleton') if body else None
    if not skeleton:
        return say('the body to copy from did not come in', True)
    tall = body.get_bounds().box_extent.z * 2
    say('the body to copy from is %.0f cm tall' % tall, not 170 < tall < 195)
    names = sorted(f[:-4] for f in os.listdir(SRC) if f.startswith('A_BW_') and f.endswith('.fbx'))
    anims = []
    for name in names:
        a = bring(name, DST + '/Source', u.AnimSequence, settings(skeleton))
        if a:
            anims.append(a)
            say('movement %s %.2f s' % (name, a.get_play_length()))
        else:
            say('no movement ' + name, True)
    eal.save_directory(DST, False)
    ask = re.search(r'-BWBody=(\S+)', u.SystemLibrary.get_command_line())
    if not ask:
        return say('no -BWBody was given, so the movements are in but fitted to nobody', True)
    mesh = u.load_asset(ask.group(1).strip('"'))
    if not isinstance(mesh, u.SkeletalMesh):
        return say('there is no skeletal model at ' + ask.group(1), True)
    made = fit(body, mesh, anims)
    for a in made:
        if '_Hit_' in a.get_name():
            # A flinch goes over whatever else he is doing, so it is kept as the difference from its own first picture.
            a.set_editor_property('additive_anim_type', u.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE)
            a.set_editor_property('ref_pose_type', u.AdditiveBasePoseType.ABPT_ANIM_FRAME)
            a.set_editor_property('ref_frame_index', 0)
            a.set_editor_property('ref_pose_seq', a)
        eal.save_loaded_asset(a, False)
        say('fitted ' + a.get_path_name())
    say('%d of %d movements fitted to %s' % (len(made), len(names), mesh.get_name()), len(made) != len(names))
    eal.save_directory(DST, False)


try:
    main()
except Exception as e:
    say('stopped: %s: %s' % (type(e).__name__, e), True)
say('DONE, all there' if not bad else 'DONE, with %d problems (see above)' % bad)
