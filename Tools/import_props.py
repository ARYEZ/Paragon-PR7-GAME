# Brings the mission props in Art/Props into the game (Content/PW/Props/SM_Prop<name>). They wear the two paints that
# Tools/import_doors.py makes (painted steel and a plain glow), so run that one first. All of it is our own work, so it
# is kept in git. Run from the project folder after changing Tools/make_props_blender.py or this file:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_props.py -EnablePlugins=PythonScriptPlugin
import os
import unreal as u

SRC = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), 'Art', 'Props')
DST = '/Game/PW/Props'
eal = u.EditorAssetLibrary

steel = u.load_asset('/Game/PW/Doors/M_PW_DoorSteel')
glow = u.load_asset('/Game/PW/Doors/M_PW_DoorGlow')
if not steel or not glow:
    raise RuntimeError('PWPROPS the door paints are missing: run Tools/import_doors.py first')

# ---- the shapes ----
for file in sorted(os.listdir(SRC)):
    if not file.endswith('.obj'):
        continue
    name = 'SM_Prop' + file[:-4]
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
        u.log_error('PWPROPS not imported: ' + file)
        continue
    if mesh.get_name() != name:
        if eal.does_asset_exist(DST + '/' + name):
            eal.delete_asset(DST + '/' + name)
        eal.rename_asset(mesh.get_path_name().split('.')[0], DST + '/' + name)
        mesh = u.load_asset(DST + '/' + name)
    mesh.set_material(0, glow if file[:-4].endswith('Glow') else steel)
    nanite = mesh.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled', False)
    mesh.set_editor_property('nanite_settings', nanite)
    box = mesh.get_bounding_box()
    u.log_warning('PWPROPS %s saved %s: %s to %s' % (name, eal.save_asset(DST + '/' + name, False), box.min.to_tuple(), box.max.to_tuple()))
u.log_warning('PWPROPS folder: ' + ' '.join(a.split('/')[-1] for a in eal.list_assets(DST)))
