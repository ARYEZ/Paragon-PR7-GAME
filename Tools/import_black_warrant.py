# Brings the Black Warrant weapons in Art/BlackWarrant into the game, each to Content/PW/Weapons/BlackWarrant/<name>:
# the model (SK_BW_<name>, with its bones and three lighter versions), its pictures, and its material, made from
# one shared paint (M_BW_Weapon). All of it is our own work. Run from the project folder, with the editor closed, after
# Tools/BlackWarrant/build.py:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_black_warrant.py -EnablePlugins=PythonScriptPlugin
# What it did is written to Saved/black_warrant_report.txt; the last line says "DONE, all there" when nothing is missing.
import os
import unreal as u

ROOT = u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
SRC = os.path.join(ROOT, 'Art', 'BlackWarrant')
DST = '/Game/PW/Weapons/BlackWarrant'
eal, mel = u.EditorAssetLibrary, u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
lines, bad = [], 0


def say(text, wrong=False):
    global bad
    bad += bool(wrong)
    lines.append(('PROBLEM: ' if wrong else '') + text)
    (u.log_error if wrong else u.log_warning)('PWBW ' + text)


# (The older FBX importer takes its settings from a script. An engine that no longer has it is given the same through
# the newer one, Interchange.)
OLD = hasattr(u, 'FbxImportUI')
if OLD:
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX False')
say('engine %s, %s importer' % (u.SystemLibrary.get_engine_version(), 'older FBX' if OLD else 'Interchange'))


def model_settings():
    if OLD:
        ui = u.FbxImportUI()
        ui.import_mesh = True
        ui.import_as_skeletal = True
        ui.import_animations = False
        ui.import_materials = False
        ui.import_textures = False
        ui.create_physics_asset = False
        ui.mesh_type_to_import = u.FBXImportType.FBXIT_SKELETAL_MESH
        ui.skeletal_mesh_import_data.set_editor_property('normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
        return ui
    pipe = u.InterchangeGenericAssetsPipeline()
    pipe.get_editor_property('material_pipeline').set_editor_property('import_materials', False)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipe)
    return stack


def bring(file, path, name, kind, options=None):
    """Imports a file and gives it the name the game looks for."""
    task = u.AssetImportTask()
    task.filename = file
    task.destination_path = path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    if options:
        task.options = options
    tools.import_asset_tasks([task])
    for p in task.get_editor_property('imported_object_paths'):
        a = u.load_asset(p)
        if isinstance(a, kind):
            if a.get_name() != name:
                if eal.does_asset_exist(path + '/' + name):
                    eal.delete_asset(path + '/' + name)
                eal.rename_asset(a.get_path_name().split('.')[0], path + '/' + name)
            return u.load_asset(path + '/' + name)
    say('not imported: ' + os.path.basename(file), True)
    return None


def shared_paint(sample):
    """Colour times a tint, normals, and one picture holding shade, roughness and metal."""
    path = DST + '/M_BW_Weapon'
    mat = u.load_asset(path) if eal.does_asset_exist(path) else None
    if mat:
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_BW_Weapon', DST, u.Material, u.MaterialFactoryNew())
    kinds = {'Color': u.MaterialSamplerType.SAMPLERTYPE_COLOR, 'Normal': u.MaterialSamplerType.SAMPLERTYPE_NORMAL, 'ORM': u.MaterialSamplerType.SAMPLERTYPE_MASKS}
    node = {}
    for i, what in enumerate(kinds):
        n = mel.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -700, i * 300)
        n.set_editor_property('parameter_name', what)
        n.set_editor_property('texture', sample[what])
        n.set_editor_property('sampler_type', kinds[what])
        node[what] = n
    tint = mel.create_material_expression(mat, u.MaterialExpressionVectorParameter, -700, -250)
    tint.set_editor_property('parameter_name', 'Tint')
    tint.set_editor_property('default_value', u.LinearColor(1, 1, 1, 1))
    times = mel.create_material_expression(mat, u.MaterialExpressionMultiply, -300, -100)
    P = u.MaterialProperty
    ok = [mel.connect_material_expressions(node['Color'], 'RGB', times, 'A'), mel.connect_material_expressions(tint, '', times, 'B'),
          mel.connect_material_property(times, '', P.MP_BASE_COLOR), mel.connect_material_property(node['Normal'], 'RGB', P.MP_NORMAL),
          mel.connect_material_property(node['ORM'], 'R', P.MP_AMBIENT_OCCLUSION), mel.connect_material_property(node['ORM'], 'G', P.MP_ROUGHNESS),
          mel.connect_material_property(node['ORM'], 'B', P.MP_METALLIC)]
    # What shines, for the weapons that have such a picture; black, and so nothing, for the rest.
    black = u.load_asset('/Engine/EngineResources/Black')
    shine = mel.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -700, 900)
    shine.set_editor_property('parameter_name', 'Glow')
    shine.set_editor_property('texture', black)
    shine.set_editor_property('sampler_type', kinds['Color'])
    power = mel.create_material_expression(mat, u.MaterialExpressionScalarParameter, -700, 1200)
    power.set_editor_property('parameter_name', 'GlowStrength')
    power.set_editor_property('default_value', 8.0)
    lit = mel.create_material_expression(mat, u.MaterialExpressionMultiply, -300, 1000)
    ok += [bool(black), mel.connect_material_expressions(shine, 'RGB', lit, 'A'), mel.connect_material_expressions(power, '', lit, 'B'),
           mel.connect_material_property(lit, '', P.MP_EMISSIVE_COLOR)]
    mel.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    say('shared paint: %d of %d wires' % (sum(map(bool, ok)), len(ok)), not all(ok))
    return mat


def clear_paint(pictures):
    """The see-through one, for a shield's pane. Its 'metal' says how solid it is instead: clear, but whiter where scratched."""
    path = DST + '/M_BW_Clear'
    mat = u.load_asset(path) if eal.does_asset_exist(path) else None
    if mat:
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_BW_Clear', DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('translucency_lighting_mode', u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    P = u.MaterialProperty
    kinds = {'Color': u.MaterialSamplerType.SAMPLERTYPE_COLOR, 'Normal': u.MaterialSamplerType.SAMPLERTYPE_NORMAL, 'ORM': u.MaterialSamplerType.SAMPLERTYPE_MASKS}
    node = {}
    for i, what in enumerate(kinds):
        n = mel.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -700, i * 300)
        n.set_editor_property('parameter_name', what)
        n.set_editor_property('texture', pictures[what])
        n.set_editor_property('sampler_type', kinds[what])
        node[what] = n
    much = mel.create_material_expression(mat, u.MaterialExpressionScalarParameter, -700, 900)
    much.set_editor_property('parameter_name', 'Solidity')
    much.set_editor_property('default_value', 1.0)
    times = mel.create_material_expression(mat, u.MaterialExpressionMultiply, -300, 700)
    ok = [mel.connect_material_property(node['Color'], 'RGB', P.MP_BASE_COLOR), mel.connect_material_property(node['Normal'], 'RGB', P.MP_NORMAL),
          mel.connect_material_property(node['ORM'], 'G', P.MP_ROUGHNESS), mel.connect_material_expressions(node['ORM'], 'B', times, 'A'),
          mel.connect_material_expressions(much, '', times, 'B'), mel.connect_material_property(times, '', P.MP_OPACITY)]
    mel.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    say('see-through paint: %d of %d wires' % (sum(map(bool, ok)), len(ok)), not all(ok))
    return mat


def weapon(name, parent):
    src, path = os.path.join(SRC, name), DST + '/' + name
    press = {'Color': u.TextureCompressionSettings.TC_DEFAULT, 'Normal': u.TextureCompressionSettings.TC_NORMALMAP, 'ORM': u.TextureCompressionSettings.TC_MASKS}
    if os.path.exists(os.path.join(src, 'Glow.png')):
        press['Glow'] = u.TextureCompressionSettings.TC_DEFAULT
    pictures = {}
    for what in press:
        t = bring(os.path.join(src, what + '.png'), path, 'T_BW_%s_%s' % (name, what), u.Texture2D)
        if t:
            t.set_editor_property('srgb', what in ('Color', 'Glow'))
            t.set_editor_property('compression_settings', press[what])
            eal.save_loaded_asset(t, False)
            pictures[what] = t
    if len(pictures) < len(press):
        return parent
    parent = parent or shared_paint(pictures)
    mi = path + '/MI_BW_' + name
    m = u.load_asset(mi) if eal.does_asset_exist(mi) else tools.create_asset('MI_BW_' + name, path, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(m, parent)
    for what, t in pictures.items():
        mel.set_material_instance_texture_parameter_value(m, what, t)
    mel.update_material_instance(m)
    eal.save_loaded_asset(m, False)

    mesh = bring(os.path.join(src, 'SK_BW_%s.fbx' % name), path, 'SK_BW_' + name, u.SkeletalMesh, model_settings())
    if not mesh:
        return parent
    slots = list(mesh.get_editor_property('materials'))
    glassy = [str(slot.get_editor_property('material_slot_name')).endswith('_Clear') for slot in slots]
    pane = None
    if any(glassy):
        mi = path + '/MI_BW_' + name + '_Clear'
        pane = u.load_asset(mi) if eal.does_asset_exist(mi) else tools.create_asset('MI_BW_' + name + '_Clear', path, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(pane, clear_paint(pictures))
        for what in ('Color', 'Normal', 'ORM'):
            mel.set_material_instance_texture_parameter_value(pane, what, pictures[what])
        mel.update_material_instance(pane)
        eal.save_loaded_asset(pane, False)
    for slot, clear in zip(slots, glassy):
        slot.set_editor_property('material_interface', pane if clear else m)
    mesh.set_editor_property('materials', slots)
    levels = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    for i in (1, 2, 3):
        file = os.path.join(src, 'SK_BW_%s_LOD%d.fbx' % (name, i))
        try:
            if levels.import_lod(mesh, i, file) != i:
                say('%s: lighter version %d did not come in' % (name, i), True)
        except Exception as e:
            say('%s: lighter version %d: %s' % (name, i, e), True)
    eal.save_loaded_asset(mesh, False)
    half = mesh.get_bounds().box_extent
    shield = name.endswith('_shield')
    stands = shield or name.endswith('_tablet')     # (these face x and stand up; a drone is widest across its rotors; everything else points along x)
    size = 2 * (half.z if stands else half.x)
    right_way = half.z > half.y > half.x if stands else half.y > half.x if name == 'drone' else half.x > half.y
    say('%s: %.0f x %.0f x %.0f cm, %d versions, %d slots' % (name, half.x * 2, half.y * 2, half.z * 2, levels.get_lod_count(mesh), len(slots)),
        not (10 < size < 250 and right_way and (glassy == [False, True] if name.endswith('security_shield') else glassy == [False])))
    return parent


paint = None
try:
    names = sorted(n for n in os.listdir(SRC) if os.path.isdir(os.path.join(SRC, n)))
    for one in names:
        paint = weapon(one, paint)
    eal.save_directory(DST, False)
    say('%d weapons' % len(names), not names)
except Exception as e:
    say('stopped: %r' % e, True)
lines.append('DONE, all there' if not bad else 'NOT DONE: %d problems (see above)' % bad)
with open(os.path.join(ROOT, 'Saved', 'black_warrant_report.txt'), 'w') as out:
    out.write('\n'.join(lines) + '\n')
u.log_warning('PWBW ' + lines[-1])
