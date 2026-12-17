# The city's moving cars use the DownTown pack's rigged cars, whose paint is not marked for use on moving models (they
# would show up plain grey). This makes marked copies in Content/CityCars, which the CityLife= line in
# Config/DefaultGame.ini points at. The pack itself is not changed. The copies are the pack maker's work, so git
# ignores them: run this once after installing the pack (and again after changing the list below).
# Run from the project folder:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/make_car_materials.py -EnablePlugins=PythonScriptPlugin
import unreal

TO = '/Game/CityCars/'
PACK = '/Game/PolyPixel/Downtown/Materials/'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def copy(path):
    target = TO + path.rsplit('/', 1)[1]
    if eal.does_asset_exist(target):
        eal.delete_asset(target)
    made = eal.duplicate_asset(path, target)
    assert made, path
    return made


parents = {}
for name in ('Vehicle_Taxi_Inst', 'Vehicle_Police_Inst', 'Vehicle_A_Black_Inst', 'Vehicle_A_Blue_Inst',
             'Vehicle_A_Maroon_Inst', 'Vehicle_A_White_Inst', 'VehicleParts_Inst', 'HeadlightGlass_Inst'):
    base = unreal.load_asset(PACK + name).get_base_material().get_path_name().split('.')[0]
    if base not in parents:
        parents[base] = copy(base)
        parents[base].set_editor_property('used_with_skeletal_mesh', True)
        mel.recompile_material(parents[base])
        eal.save_loaded_asset(parents[base])
    paint = copy(PACK + name)
    mel.set_material_instance_parent(paint, parents[base])
    mel.update_material_instance(paint)
    eal.save_loaded_asset(paint)
    unreal.log('CITYCARS made %s from %s' % (name, base))
