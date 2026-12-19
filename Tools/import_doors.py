# Brings the mission door in Art/Doors into the game (Content/PW/Doors/SM_Door<name>) and makes the two paints it
# wears: painted steel and a plain glow. All of it is our own work, so it is kept in git. Run from the project folder
# after changing Tools/make_doors_blender.py or this file:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_doors.py -EnablePlugins=PythonScriptPlugin
import os
import unreal as u

SRC = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), 'Art', 'Doors')
DST = '/Game/PW/Doors'
mel = u.MaterialEditingLibrary
eal = u.EditorAssetLibrary


def fresh(name):
    path = DST + '/' + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return u.AssetToolsHelpers.get_asset_tools().create_asset(name, DST, u.Material, u.MaterialFactoryNew())


def vector(mat, name, value, y):
    p = mel.create_material_expression(mat, u.MaterialExpressionVectorParameter, -700, y)
    p.set_editor_property('parameter_name', name)
    p.set_editor_property('default_value', u.LinearColor(*value))
    return p


def scalar(mat, name, value, y):
    p = mel.create_material_expression(mat, u.MaterialExpressionScalarParameter, -700, y)
    p.set_editor_property('parameter_name', name)
    p.set_editor_property('default_value', value)
    return p


# ---- painted steel: a colour, how shiny, how much like bare metal ----
steel = fresh('M_PW_DoorSteel')
ok = [mel.connect_material_property(vector(steel, 'Color', (0.03, 0.032, 0.038, 1.0), 0), '', u.MaterialProperty.MP_BASE_COLOR),
      mel.connect_material_property(scalar(steel, 'Rough', 0.42, 200), '', u.MaterialProperty.MP_ROUGHNESS),
      mel.connect_material_property(scalar(steel, 'Metal', 0.85, 300), '', u.MaterialProperty.MP_METALLIC)]
mel.recompile_material(steel)
u.log_warning('PWDOORS M_PW_DoorSteel connected %s saved %s' % (all(ok), eal.save_asset(DST + '/M_PW_DoorSteel', False)))

# ---- the glow: a colour times a strength, not lit by anything ----
glow = fresh('M_PW_DoorGlow')
glow.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
times = mel.create_material_expression(glow, u.MaterialExpressionMultiply, -300, 0)
ok = [mel.connect_material_expressions(vector(glow, 'Color', (1.0, 0.8, 0.25, 1.0), 0), '', times, 'A'),
      mel.connect_material_expressions(scalar(glow, 'Strength', 6.0, 200), '', times, 'B'),
      mel.connect_material_property(times, '', u.MaterialProperty.MP_EMISSIVE_COLOR)]
mel.recompile_material(glow)
u.log_warning('PWDOORS M_PW_DoorGlow connected %s saved %s' % (all(ok), eal.save_asset(DST + '/M_PW_DoorGlow', False)))

# ---- the shapes ----
for file in sorted(os.listdir(SRC)):
    if not file.endswith('.obj'):
        continue
    name = 'SM_Door' + file[:-4]
    task = u.AssetImportTask()
    task.filename = os.path.join(SRC, file)
    task.destination_path = DST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = None
    for path in task.get_editor_property('imported_object_paths'):
        got = u.load_asset(path)
        if isinstance(got, u.StaticMesh):
            mesh = got
    if not mesh:
        u.log_error('PWDOORS not imported: ' + file)
        continue
    if mesh.get_name() != name:
        if eal.does_asset_exist(DST + '/' + name):
            eal.delete_asset(DST + '/' + name)
        eal.rename_asset(mesh.get_path_name().split('.')[0], DST + '/' + name)
        mesh = u.load_asset(DST + '/' + name)
    mesh.set_material(0, glow if file[:-4] in ('Lights', 'Portal', 'Depth') else steel)
    nanite = mesh.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled', False)
    mesh.set_editor_property('nanite_settings', nanite)
    box = mesh.get_bounding_box()
    u.log_warning('PWDOORS %s saved %s: %s to %s' % (name, eal.save_asset(DST + '/' + name, False), box.min.to_tuple(), box.max.to_tuple()))
u.log_warning('PWDOORS folder: ' + ' '.join(a.split('/')[-1] for a in eal.list_assets(DST)))
