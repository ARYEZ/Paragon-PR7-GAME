# Makes Content/PW/Zones/M_PW_Portal: the turning energy across a ring that leads to another zone. It is drawn by the
# maths below on any flat disc (no picture is used), so it belongs to the game and is kept in git.
# Run from the project folder (only needed after changing this file):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/make_portal_material.py -EnablePlugins=PythonScriptPlugin
import unreal

PKG = '/Game/PW/Zones'
NAME = 'M_PW_Portal'
mel = unreal.MaterialEditingLibrary

CODE = '''
struct FPWPortal
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float2 p)
	{
		float2 i = floor(p); float2 f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
	}
	float Fbm(float2 p)
	{
		float a = 0.5; float s = 0.0;
		for (int i = 0; i < 4; ++i) { s += a * Noise(p); p = p * 2.03 + 17.0; a *= 0.5; }
		return s;
	}
};
FPWPortal P;
// The disc's own flat: across it and up it, whichever way it faces.
float3 d = WP - Obj;
float3 n = normalize(N);
float3 t = normalize(cross(float3(0, 0, 1), n) + float3(0.0001, 0, 0));
float3 u = cross(n, t);
float2 p = float2(dot(d, t), dot(d, u)) / max(Radius, 1.0);
float r = length(p);
// Turned more toward the middle, and turning: a whirlpool with no seam.
float Turn = (1.0 - r) * 3.5 + T * 0.45;
float2 q = float2(p.x * cos(Turn) - p.y * sin(Turn), p.x * sin(Turn) + p.y * cos(Turn));
float Arms = P.Fbm(q * 3.2 + T * 0.08);
float Fine = P.Fbm(q * 7.5 - T * 0.25 + 11.0);
float Streak = smoothstep(0.38, 0.72, Arms) * (0.5 + Fine);
float Core = exp(-r * r * 6.0) * (0.8 + 0.2 * sin(T * 2.3));
float Rim = smoothstep(0.7, 1.0, r);
float3 Deep = Tint * 0.05;
return (Deep + Tint * (Streak * 1.5 + Rim * 1.8) + lerp(Tint, float3(1, 1, 1), 0.7) * Core * 2.2) * Strength;
'''

path = PKG + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PKG, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)

wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, 0)
obj = mel.create_material_expression(mat, unreal.MaterialExpressionObjectPositionWS, -1100, 150)
nrm = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1100, 300)
time = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -1100, 450)
radius = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1100, 600)
radius.set_editor_property('parameter_name', 'Radius')
radius.set_editor_property('default_value', 100.0)
strength = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1100, 750)
strength.set_editor_property('parameter_name', 'Strength')
strength.set_editor_property('default_value', 4.0)
tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1100, 900)
tint.set_editor_property('parameter_name', 'Tint')
tint.set_editor_property('default_value', unreal.LinearColor(0.3, 0.7, 1.0, 1.0))

node = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -600, 0)
node.set_editor_property('code', CODE.strip())
node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property('description', 'PWPortal')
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
unreal.log_warning('PWPORTAL connected %s saved %s' % (ok, unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)))
