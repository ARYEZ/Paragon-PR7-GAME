"""Editor-only importer for the private cast sheet and a single local FBX folder.
Run only in an isolated checkout, with a fresh Content/Mixamo/PsiCasts destination.
No changes to the ordinary NPC importer, existing sequences or Phase assets.
"""
import csv
import os
from pathlib import Path
import re

ROOT = '/Game/Mixamo/PsiCasts'


def plan(folder, sheet):
    files = {}
    for p in folder.iterdir():
        if p.is_file() and p.suffix.lower() == '.fbx':
            name = p.name.casefold()
            if name in files:
                raise ValueError('Ambiguous file name: ' + p.name)
            files[name] = p
    bodies = [files[n] for n in ('y bot.fbx', 'ybot.fbx') if n in files]
    if len(bodies) != 1:
        raise ValueError('Choose the folder containing one Y Bot.fbx or YBot.fbx and the animation FBXs.')
    with sheet.open(encoding='utf-8-sig', newline='') as fh:
        rows = list(csv.DictReader(fh))
    cuts = {}
    for row in rows:
        key = row['MontageKey']
        file = files.get(row['Mixamo source FBX'].casefold())
        if not re.fullmatch('[A-Za-z][A-Za-z0-9]{0,48}', key) or key in cuts:
            raise ValueError('Invalid or duplicate power key')
        if not file or file == bodies[0]:
            raise ValueError('Missing animation for ' + key)
        start = int(row['Start frame (0-based)'])
        beat = int(row['Visual accent frame (0-based)'])
        end = int(row['End frame (inclusive)'])
        if int(row['FPS']) != 30 or not 0 <= start < beat < end <= start + 35:
            raise ValueError('Invalid sample window for ' + key)
        cuts[key] = (file, start, beat, end)
    if len(cuts) != 18:
        raise ValueError('Expected all 18 powers')
    return bodies[0], cuts


def run():
    import unreal as u
    body_file, cuts = plan(Path(os.environ['PW_PSI_FOLDER']), Path(os.environ['PW_PSI_MAP']))
    project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
    output = project / 'Content' / ROOT[6:]
    if output.exists() or os.path.lexists(output):
        raise RuntimeError('Destination already exists. Use a fresh preview for another import.')
    config = (project / 'Config' / 'DefaultGame.ini').read_text(encoding='utf-8-sig')
    target = re.search(r'^Player=\(Mesh="([^"]+)"', config, re.M)
    if not target:
        raise RuntimeError('Player mesh setting is missing')
    for key, (file, first, beat, last) in cuts.items():
        asset = ROOT + '/Phase/A_' + key + '_Phase.A_' + key + '_Phase'
        entry = '("%s",(Sequence="%s",AccentFrame=%d,bOneHand=%s))' % (
            key, asset, beat - first, '1h' in file.name.lower())
        if entry not in config:
            raise ValueError('Sheet does not match the configured cast for ' + key)
    mesh = u.load_asset(target.group(1))
    if not isinstance(mesh, u.SkeletalMesh):
        raise RuntimeError('The Phase player mesh is required')
    eal = u.EditorAssetLibrary
    tools = u.AssetToolsHelpers.get_asset_tools()
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX False')

    def load_fbx(file, name, path, skeleton=None, start=0, end=0):
        opts = u.FbxImportUI()
        opts.automated_import_should_detect_type = False
        opts.import_as_skeletal = True
        opts.import_animations = skeleton is not None
        opts.import_mesh = skeleton is None
        opts.import_materials = False
        opts.import_textures = False
        opts.create_physics_asset = False
        opts.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
        expected = u.SkeletalMesh
        if skeleton is not None:
            opts.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION
            opts.skeleton = skeleton
            data = opts.anim_sequence_import_data
            data.set_editor_property('import_bone_tracks', True)
            data.set_editor_property('remove_redundant_keys', False)
            data.set_editor_property('use_default_sample_rate', True)
            data.set_editor_property('animation_length', u.FBXAnimationLengthImportType.FBXALIT_SET_RANGE)
            data.set_editor_property('frame_import_range', u.Int32Interval(min=start, max=end))
            expected = u.AnimSequence
        task = u.AssetImportTask()
        task.filename = str(file)
        task.destination_path = ROOT + path
        task.destination_name = name
        task.automated = True
        task.replace_existing = False
        task.save = True
        task.options = opts
        tools.import_asset_tasks([task])
        got = [u.load_asset(p) for p in task.get_editor_property('imported_object_paths')]
        matches = [obj for obj in got if isinstance(obj, expected)]
        if len(matches) != 1 or matches[0].get_name() != name:
            raise RuntimeError('Unexpected FBX import result for ' + name)
        return matches[0]

    def verify(clip, skel, key):
        _, first, _, last = cuts[key]
        if not isinstance(clip, u.AnimSequence) or clip.get_editor_property('skeleton') != skel:
            raise RuntimeError('Wrong skeleton or missing clip for ' + key)
        if abs(clip.get_play_length() * 30 - (last - first)) > 0.51:
            raise RuntimeError('Frame range changed for ' + key)

    body = load_fbx(body_file, 'SK_CastSource', '/Body')
    skeleton = body.get_editor_property('skeleton')
    if not skeleton:
        raise RuntimeError('No source skeleton')
    clips = []
    for key, (file, first, _, last) in cuts.items():
        clip = load_fbx(file, 'A_' + key, '/Source', skeleton, first, last)
        verify(clip, skeleton, key)
        clips.append(clip)

    def rig(name, model):
        obj = tools.create_asset('IK_' + name, ROOT + '/Rigs', u.IKRigDefinition, u.IKRigDefinitionFactory())
        ctrl = u.IKRigController.get_controller(obj)
        ctrl.set_skeletal_mesh(model)
        ctrl.apply_auto_generated_retarget_definition()
        ctrl.apply_auto_fbik()
        chains = [str(c.get_editor_property('chain_name')).lower() for c in ctrl.get_retarget_chains()]
        if str(ctrl.get_retarget_root()) in ('', 'None') or sum('arm' in n for n in chains) < 2:
            raise RuntimeError(name + ' needs a retarget root and two arm chains')
        eal.save_loaded_asset(obj)
        return obj

    source, goal = rig('CastSource', body), rig('Phase', mesh)
    rt = tools.create_asset('RTG_Casts', ROOT + '/Rigs', u.IKRetargeter, u.IKRetargetFactory())
    ctrl = u.IKRetargeterController.get_controller(rt)
    pairs = [(u.RetargetSourceOrTarget.SOURCE, source, body), (u.RetargetSourceOrTarget.TARGET, goal, mesh)]
    for side, definition, model in pairs:
        ctrl.set_ik_rig(side, definition)
        ctrl.set_preview_mesh(side, model)
    ctrl.add_default_ops()
    for side, definition, model in pairs:
        ctrl.assign_ik_rig_to_all_ops(side, definition)
    ctrl.auto_map_chains(u.AutoMapChainType.FUZZY, True)
    ctrl.auto_align_all_bones(u.RetargetSourceOrTarget.TARGET, u.RetargetAutoAlignMethod.CHAIN_TO_CHAIN)
    eal.save_loaded_asset(rt)
    inputs = u.IKRetargetBatchOperationInputs()
    inputs.set_editor_property('assets_to_retarget', [u.AssetRegistryHelpers.create_asset_data(a) for a in clips])
    inputs.set_editor_property('source_mesh', body)
    inputs.set_editor_property('target_mesh', mesh)
    inputs.set_editor_property('ik_retarget_asset', rt)
    inputs.set_editor_property('suffix', '_Phase')
    inputs.set_editor_property('target_path', ROOT + '/Phase')
    inputs.set_editor_property('use_source_path', False)
    inputs.set_editor_property('include_referenced_assets', False)
    inputs.set_editor_property('overwrite_existing_files', False)
    u.IKRetargetBatchOperation.run_batch_retarget(inputs)
    for key in cuts:
        result = u.load_asset(ROOT + '/Phase/A_' + key + '_Phase')
        verify(result, mesh.get_editor_property('skeleton'), key)
        result.set_editor_property('enable_root_motion', False)
        result.set_editor_property('force_root_lock', True)
        if not eal.save_loaded_asset(result, False):
            raise RuntimeError('Could not save ' + key)
    if not eal.save_directory(ROOT):
        raise RuntimeError('Could not save the retarget workspace')
    (project / 'Saved' / 'PsiCasts.ready').write_text('18', encoding='ascii')
    u.log('Psionics: 18 Phase clips saved. Test the visible hero in game.')


if __name__ == '__main__':
    run()
