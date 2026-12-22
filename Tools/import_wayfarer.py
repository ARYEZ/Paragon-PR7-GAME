# Brings the Wayfarer (a hero look of our own: body, clothes, skeleton and movements) from Art/Characters/Wayfarer into
# the game, as Content/PW/Characters/Wayfarer. The F6 costume "Wayfarer" in Config/DefaultGame.ini wears it. All of it is
# our own work, so it is kept in git. Run from the project folder, with the editor closed, after changing Tools/Wayfarer:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_wayfarer.py -EnablePlugins=PythonScriptPlugin
# What it did is written to Saved/wayfarer_report.txt; the last line says whether everything is there.
import os
import unreal as u

SRC = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), 'Art', 'Characters', 'Wayfarer')
DST = '/Game/PW/Characters/Wayfarer'
SETS = ('Head', 'Body', 'Outfit', 'Hair', 'Eye')
eal = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
REPORT = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()), 'wayfarer_report.txt')
os.makedirs(os.path.dirname(REPORT), exist_ok=True)
open(REPORT, 'w').close()
bad = []


def say(text, wrong=False):
    (u.log_error if wrong else u.log_warning)('PWWAY ' + text)
    if wrong:
        bad.append(text)
    with open(REPORT, 'a') as report:
        report.write(('PROBLEM: ' if wrong else '') + text + '\n')


# (The older FBX importer takes its settings from a script, as in Tools/import_mixamo.py. An engine that no longer has it
# is given the same settings through the newer one, Interchange.)
OLD = hasattr(u, 'FbxImportUI')
if OLD:
    u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX False')
say('engine %s, %s importer' % (u.SystemLibrary.get_engine_version(), 'older FBX' if OLD else 'Interchange'))


def bring(file, path, name, options=None):
    task = u.AssetImportTask()
    task.filename = os.path.join(SRC, file)
    task.destination_path = path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    if options:
        task.options = options
    tools.import_asset_tasks([task])
    return [a for a in (u.load_asset(p) for p in task.get_editor_property('imported_object_paths')) if a]


def settings(skeleton=None):
    """How to read an .fbx: the body when there is no skeleton yet, a movement for that skeleton otherwise."""
    if OLD:
        ui = u.FbxImportUI()
        ui.import_mesh = skeleton is None
        ui.import_as_skeletal = True
        ui.import_animations = skeleton is not None
        ui.import_materials = False
        ui.import_textures = False
        ui.create_physics_asset = skeleton is None
        ui.mesh_type_to_import = u.FBXImportType.FBXIT_ANIMATION if skeleton else u.FBXImportType.FBXIT_SKELETAL_MESH
        if skeleton:
            ui.skeleton = skeleton
        else:
            ui.skeletal_mesh_import_data.set_editor_property('normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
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


def named(got, kind, name, path):
    """The imported thing of this kind, under the name the game looks for."""
    for a in got:
        if isinstance(a, kind):
            if a.get_name() != name:
                if eal.does_asset_exist(path + '/' + name):
                    eal.delete_asset(path + '/' + name)
                eal.rename_asset(a.get_path_name().split('.')[0], path + '/' + name)
            return u.load_asset(path + '/' + name)
    return None


# ---- the pictures ----
pictures = {}
for s in SETS:
    for what, ext in (('Color', 'jpg'), ('Normal', 'png'), ('ORM', 'jpg')):
        name = 'T_Wayfarer_%s_%s' % (s, what)
        t = named(bring('%s_%s.%s' % (s, what, ext), DST + '/Textures', name), u.Texture2D, name, DST + '/Textures')
        if not t:
            say('no picture ' + name, True)
            continue
        t.set_editor_property('srgb', what == 'Color')
        t.set_editor_property('compression_settings', {'Color': u.TextureCompressionSettings.TC_DEFAULT, 'Normal': u.TextureCompressionSettings.TC_NORMALMAP, 'ORM': u.TextureCompressionSettings.TC_MASKS}[what])
        eal.save_loaded_asset(t, False)
        pictures[s, what] = t
say('%d of 15 pictures' % len(pictures))

# ---- two paints, worn in five versions; Tint lets a costume recolour a part ----
def paint(name, sample, hair):
    """The hair's strips are cut to strands by the blue of its ORM picture and let some light through; the rest is solid."""
    path = DST + '/' + name
    mat = u.load_asset(path) if eal.does_asset_exist(path) else None
    if mat:
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)          # (hair and the hem of the skirt are seen from behind)
    if hair:
        mat.set_editor_property('blend_mode', u.BlendMode.BLEND_MASKED)
        mat.set_editor_property('opacity_mask_clip_value', 0.35)
        mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    node = {}
    for i, (what, kind) in enumerate((('Color', u.MaterialSamplerType.SAMPLERTYPE_COLOR), ('Normal', u.MaterialSamplerType.SAMPLERTYPE_NORMAL), ('ORM', u.MaterialSamplerType.SAMPLERTYPE_MASKS))):
        n = mel.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -700, i * 300)
        n.set_editor_property('parameter_name', what)
        n.set_editor_property('texture', pictures.get((sample, what)))
        n.set_editor_property('sampler_type', kind)
        node[what] = n
    tint = mel.create_material_expression(mat, u.MaterialExpressionVectorParameter, -700, -250)
    tint.set_editor_property('parameter_name', 'Tint')
    tint.set_editor_property('default_value', u.LinearColor(1, 1, 1, 1))
    times = mel.create_material_expression(mat, u.MaterialExpressionMultiply, -300, -100)
    P = u.MaterialProperty
    ok = [mel.connect_material_expressions(node['Color'], 'RGB', times, 'A'), mel.connect_material_expressions(tint, '', times, 'B'),
          mel.connect_material_property(times, '', P.MP_BASE_COLOR), mel.connect_material_property(node['Normal'], 'RGB', P.MP_NORMAL),
          mel.connect_material_property(node['ORM'], 'R', P.MP_AMBIENT_OCCLUSION), mel.connect_material_property(node['ORM'], 'G', P.MP_ROUGHNESS),
          mel.connect_material_property(node['ORM'], 'B', P.MP_OPACITY_MASK if hair else P.MP_METALLIC)]
    if hair:
        through = mel.create_material_expression(mat, u.MaterialExpressionMultiply, -100, 100)
        through.set_editor_property('const_b', 0.5)
        ok += [mel.connect_material_expressions(times, '', through, 'A'), mel.connect_material_property(through, '', P.MP_SUBSURFACE_COLOR)]
    mel.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    say('%s: %d of %d wires' % (name, sum(map(bool, ok)), len(ok)), not all(ok))
    return mat


solid, strands = paint('M_PW_Wayfarer', 'Outfit', False), paint('M_PW_WayfarerHair', 'Hair', True)
worn = {}
for s in SETS:
    name = 'MI_Wayfarer_' + s
    m = u.load_asset(DST + '/' + name) if eal.does_asset_exist(DST + '/' + name) else tools.create_asset(name, DST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(m, strands if s == 'Hair' else solid)
    for what in ('Color', 'Normal', 'ORM'):
        if (s, what) in pictures:
            mel.set_material_instance_texture_parameter_value(m, what, pictures[s, what])
    mel.update_material_instance(m)
    eal.save_loaded_asset(m, False)
    worn[s] = m

# ---- the body, with its skeleton and the simple shapes it falls down with ----
mesh = named(bring('SK_Wayfarer.fbx', DST, 'SK_Wayfarer', settings()), u.SkeletalMesh, 'SK_Wayfarer', DST)
if not mesh:
    say('the body did not come in', True)
    raise RuntimeError('PWWAY the body (Art/Characters/Wayfarer/SK_Wayfarer.fbx) did not import')
slots = list(mesh.get_editor_property('materials'))
for slot in slots:
    name = str(slot.get_editor_property('material_slot_name'))
    mine = [s for s in SETS if name.endswith(s)]
    if mine:
        slot.set_editor_property('material_interface', worn[mine[0]])
    else:
        say('a part nobody knows: ' + name, True)
mesh.set_editor_property('materials', slots)
eal.save_loaded_asset(mesh, False)
skeleton = mesh.get_editor_property('skeleton')
half = mesh.get_bounds().box_extent
say('body: %d parts, %.0f cm tall, skeleton %s' % (len(slots), half.z * 2, skeleton.get_name() if skeleton else 'MISSING'), not skeleton or not 165 < half.z * 2 < 195)

# ---- lighter versions of the body for when she is far away ----
try:
    lib = u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
    if lib.get_lod_count(mesh) < 4:
        say('levels of detail made: %s' % lib.regenerate_lod(mesh, 4, True, False))
except Exception as e:      # (she only costs more to draw without them)
    say('no lighter versions were made (%s). Not serious.' % e)

# ---- the movements ----
files = sorted(f for f in os.listdir(SRC) if f.startswith('A_Wayfarer_') and f.endswith('.fbx'))
came = 0
for file in files:
    name = file[:-4]
    a = named(bring(file, DST + '/Animations', name, settings(skeleton)), u.AnimSequence, name, DST + '/Animations')
    if a:
        came += 1
        say('movement %s %.2f s' % (name, a.get_play_length()))
        eal.save_loaded_asset(a, False)
    else:
        say('no movement ' + name, True)
say('%d of %d movements' % (came, len(files)))
eal.save_directory(DST, False)
say('DONE, all there' if not bad else 'DONE, with %d problems (see above)' % len(bad))
