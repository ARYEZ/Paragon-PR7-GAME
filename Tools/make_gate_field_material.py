# Makes Content/PW/Zones/M_PW_GateField: the wall of rising light round the dais of a gate to Kestrel Junction. It is
# drawn by the maths below on the side of any upright cylinder (no picture is used), so it belongs to the game and is
# kept in git. Run from the project folder (only needed after changing this file):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=<full path>/Tools/make_gate_field_material.py
import unreal

PKG = '/Game/PW/Zones'
NAME = 'M_PW_GateField'
mel = unreal.MaterialEditingLibrary

CODE = '''
struct FPWField
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float2 p)
	{
		float2 i = floor(p); float2 f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
	}
};
FPWField P;
float3 d = WP - Obj;
// How far up the wall (0 at the foot, 1 at the top), and how far round it. Radius is the wall's height here.
float h = saturate(d.z / max(Radius, 1.0) + 0.5);
float a = atan2(d.y, d.x) / 6.2831853 + 0.5;
// Streaks that climb, in two sizes; the seam at the back is hidden by mirroring the way round.
float m = abs(a - 0.5) * 2.0;
float Wide = P.Noise(float2(m * 9.0, h * 2.5 - T * 0.30));
float Fine = P.Noise(float2(m * 34.0 + 5.0, h * 7.0 - T * 0.85));
float Streak = smoothstep(0.45, 0.95, Wide) * 0.7 + smoothstep(0.6, 1.0, Fine) * 0.6;
// Strong at the foot, gone at the top; the flat ends of the cylinder show nothing.
float Shape = pow(1.0 - h, 1.6) * smoothstep(0.0, 0.03, h) * step(abs(normalize(N).z), 0.5);
float Pulse = 0.85 + 0.15 * sin(T * 1.7 + m * 12.0);
return Tint * (0.10 + Streak) * Shape * Pulse * Strength;
'''

path = PKG + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PKG, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property('two_sided', True)

wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, 0)
obj = mel.create_material_expression(mat, unreal.MaterialExpressionObjectPositionWS, -1100, 150)
nrm = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1100, 300)
time = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -1100, 450)
radius = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1100, 600)
radius.set_editor_property('parameter_name', 'Radius')
radius.set_editor_property('default_value', 100.0)
strength = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1100, 750)
strength.set_editor_property('parameter_name', 'Strength')
strength.set_editor_property('default_value', 1.0)
tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1100, 900)
tint.set_editor_property('parameter_name', 'Tint')
tint.set_editor_property('default_value', unreal.LinearColor(0.3, 0.7, 1.0, 1.0))

node = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -600, 0)
node.set_editor_property('code', CODE.strip())
node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property('description', 'PWGateField')
pins = []
for name in ['WP', 'Obj', 'N', 'T', 'Radius', 'Strength', 'Tint']:
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', name)
    pins.append(pin)
node.set_editor_property('inputs', pins)

ok = [
    mel.connect_material_expressions(wp, '', node, 'WP'),
    mel.connect_material_expressions(obj, '', node, 'Obj'),
    mel.connect_material_expressions(nrm, '', node, 'N'),
    mel.connect_material_expressions(time, '', node, 'T'),
    mel.connect_material_expressions(radius, '', node, 'Radius'),
    mel.connect_material_expressions(strength, '', node, 'Strength'),
    mel.connect_material_expressions(tint, '', node, 'Tint'),
    mel.connect_material_property(node, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)]
mel.recompile_material(mat)
unreal.log_warning('PWGATEFIELD connected %s saved %s' % (ok, unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)))
