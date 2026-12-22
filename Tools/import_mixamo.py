# Brings Mixamo animations into the game and fits them to our own characters.
# The .fbx files are downloaded by the owner from mixamo.com into MixamoDownloads/ in the project folder: YBot.fbx
# (the body, "with skin") and one file per animation ("without skin"). Neither they nor what this script makes
# (Content/Mixamo) are kept in git. The game runs without them: every use is a setting that may be empty.
# Run from the project folder:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_mixamo.py -EnablePlugins=PythonScriptPlugin
import os
import unreal as u

SRC = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), 'MixamoDownloads')
DST = '/Game/Mixamo'
# Who the animations are fitted to: a name for the folder, and a full-body model on that character's skeleton.
TARGETS = [
    ('Linhi', '/Game/Linhi/Meshes/LinhiCharacters/Combines/SK_LinhiA'),
    ('Ariana', '/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_A'),
    # (The First Nation's women: Tools/make_first_nation.py gives these copies the pack maker's hands.)
    ('N5F', '/Game/QuangPhan/N5_FemaleWildlandVanguard/Meshes/Combines/SK_Linhi_A'),
    ('N5M', '/Game/QuangPhan/N5_MWV/Meshes/Combines/SK_Kasqir_A'),
]
eal = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()


REPORT = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()), 'mixamo_report.txt')
open(REPORT, 'w').close()


def say(text):
    u.log('PWMIX ' + text)
    with open(REPORT, 'a') as report:
        report.write(text + '\n')


def fbx_task(file, path, name, options):
    task = u.AssetImportTask()
    task.filename = os.path.join(SRC, file)
    task.destination_path = path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    task.options = options
    tools.import_asset_tasks([task])
    return [u.load_asset(p) for p in task.get_editor_property('imported_object_paths')]


# (The older FBX importer takes its settings from a script; the newer one would ask.)
u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX False')

# ---- the body ----
body = u.load_asset(DST + '/Body/SK_YBot')
if not body:
    ui = u.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = True
    ui.import_animations = False
    ui.import_materials = True
    ui.import_textures = False
    ui.create_physics_asset = False
    ui.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
    for got in fbx_task('YBot.fbx', DST + '/Body', 'SK_YBot', ui):
        if isinstance(got, u.SkeletalMesh):
            body = got
if not body:
    raise RuntimeError('PWMIX the body (MixamoDownloads/YBot.fbx) did not import')
skeleton = body.get_editor_property('skeleton')
if not skeleton:
    raise RuntimeError('PWMIX the body has no skeleton: delete Content/Mixamo and run again')
eal.save_directory(DST)  # (the skeleton made with the body is a file of its own)
say('body %s on %s' % (body.get_path_name(), skeleton.get_path_name()))

# ---- the animations, on the body's own skeleton ----
anims = []
for file in sorted(os.listdir(SRC)):
    if not file.lower().endswith('.fbx') or file == 'YBot.fbx':
        continue
    name = 'A_' + file[:-4]
    have = u.load_asset(DST + '/Source/' + name)
    if not have:
        ui = u.FbxImportUI()
        ui.import_mesh = False
        ui.import_as_skeletal = True
        ui.import_animations = True
        ui.import_materials = False
        ui.import_textures = False
        ui.skeleton = skeleton
        ui.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION
        ui.anim_sequence_import_data.set_editor_property('import_bone_tracks', True)
        ui.anim_sequence_import_data.set_editor_property('remove_redundant_keys', False)
        for got in fbx_task(file, DST + '/Source', name, ui):
            if isinstance(got, u.AnimSequence):
                have = got
    if have:
        anims.append(have)
        say('animation %s %.2fs' % (have.get_name(), have.get_play_length()))
    else:
        u.log_error('PWMIX not imported: ' + file)


# ---- a rig for each skeleton: which bones are the spine, the arms, the legs ----
def make_rig(name, mesh):
    path = DST + '/Rigs/IK_' + name
    if eal.does_asset_exist(path):
        # (A rig that others already point at cannot be thrown away and made again: it is used as it is.)
        return u.load_asset(path)
    rig = tools.create_asset('IK_' + name, DST + '/Rigs', u.IKRigDefinition, u.IKRigDefinitionFactory())
    ctrl = u.IKRigController.get_controller(rig)
    ctrl.set_skeletal_mesh(mesh)
    ctrl.apply_auto_generated_retarget_definition()
    ctrl.apply_auto_fbik()
    chains = ctrl.get_retarget_chains()
    say('rig %s: root %s, %d chains: %s' % (name, ctrl.get_retarget_root(), len(chains), ', '.join(str(c.get_editor_property('chain_name')) for c in chains)))
    eal.save_loaded_asset(rig)
    return rig


source_rig = make_rig('YBot', body)
for who, mesh_path in TARGETS:
    mesh = u.load_asset(mesh_path)
    if not mesh:
        say('no %s on this PC: skipped' % who)
        continue
    rig = make_rig(who, mesh)
    path = DST + '/Rigs/RTG_YBot_' + who
    fresh = not eal.does_asset_exist(path)
    retargeter = tools.create_asset('RTG_YBot_' + who, DST + '/Rigs', u.IKRetargeter, u.IKRetargetFactory()) if fresh else u.load_asset(path)
    ctrl = u.IKRetargeterController.get_controller(retargeter)
    if fresh:
        ctrl.set_ik_rig(u.RetargetSourceOrTarget.SOURCE, source_rig)
        ctrl.set_ik_rig(u.RetargetSourceOrTarget.TARGET, rig)
        ctrl.set_preview_mesh(u.RetargetSourceOrTarget.SOURCE, body)
        ctrl.set_preview_mesh(u.RetargetSourceOrTarget.TARGET, mesh)
        ctrl.add_default_ops()
        ctrl.assign_ik_rig_to_all_ops(u.RetargetSourceOrTarget.SOURCE, source_rig)
        ctrl.assign_ik_rig_to_all_ops(u.RetargetSourceOrTarget.TARGET, rig)
        ctrl.auto_map_chains(u.AutoMapChainType.FUZZY, True)
        # (The two bodies stand differently at rest: line the limbs up before copying the movement over.)
        ctrl.auto_align_all_bones(u.RetargetSourceOrTarget.TARGET, u.RetargetAutoAlignMethod.CHAIN_TO_CHAIN)
        eal.save_loaded_asset(retargeter)

    inputs = u.IKRetargetBatchOperationInputs()
    inputs.set_editor_property('assets_to_retarget', [u.AssetRegistryHelpers.create_asset_data(a) for a in anims])
    inputs.set_editor_property('source_mesh', body)
    inputs.set_editor_property('target_mesh', mesh)
    inputs.set_editor_property('ik_retarget_asset', retargeter)
    inputs.set_editor_property('suffix', '_' + who)
    inputs.set_editor_property('target_path', DST + '/' + who)
    inputs.set_editor_property('use_source_path', False)
    inputs.set_editor_property('include_referenced_assets', False)
    inputs.set_editor_property('overwrite_existing_files', True)
    made = u.IKRetargetBatchOperation.run_batch_retarget(inputs)
    for data in made:
        say('  ' + str(data.package_name))
    say('%s: %d animations fitted' % (who, len(made)))

eal.save_directory(DST)
say('done')
