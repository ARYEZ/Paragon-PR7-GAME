# Makes Content/PW/Zones/M_PW_GateMist: one soft puff of pale mist, drawn by the maths below on a sprite that faces
# the camera (no picture is used), so it belongs to the game and is kept in git. It only adds light, so it is never
# darker than what is behind it. Run from the project folder (only needed after changing this file):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=<full path>/Tools/make_gate_mist_material.py
import unreal

PKG = '/Game/PW/Zones'
NAME = 'M_PW_GateMist'
mel = unreal.MaterialEditingLibrary

CODE = '''
struct FPWMist
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float2 p)
	{
		float2 i = floor(p); float2 f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
	}
};
FPWMist P;
// Soft to nothing at the sprite's edge, thicker low down than high up.
float2 c = (UV - 0.5) * 2.0;
float Edge = saturate(1.0 - length(c));
Edge = Edge * Edge * (3.0 - 2.0 * Edge);
float Low = lerp(0.55, 1.0, saturate(UV.y));
// Two layers of slow cloud drifting across each other, different for every puff.
float2 q = UV * 2.2 + Seed * 7.3;
float A = P.Noise(q + float2(T * 0.035, -T * 0.02)) * 0.6 + P.Noise(q * 2.3 + float2(-T * 0.05, T * 0.03)) * 0.4;
float B = P.Noise(q * 4.1 + float2(T * 0.06, T * 0.045) + 11.0);
float Cloud = smoothstep(0.25, 0.9, A) * (0.7 + 0.3 * B);
return Tint * Edge * Low * Cloud * Strength * Fade;
'''

path = PKG + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PKG, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property('two_sided', True)

uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1100, 0)
time = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -1100, 150)
seed = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1100, 300)
seed.set_editor_property('parameter_name', 'Seed')
seed.set_editor_property('default_value', 0.0)
strength = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1100, 450)
strength.set_editor_property('parameter_name', 'Strength')
strength.set_editor_property('default_value', 0.2)
tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1100, 600)
tint.set_editor_property('parameter_name', 'Tint')
tint.set_editor_property('default_value', unreal.LinearColor(1.0, 0.92, 0.78, 1.0))
# Fades out where the puff meets the ground or a wall, so no hard line shows.
fade = mel.create_material_expression(mat, unreal.MaterialExpressionDepthFade, -1100, 750)
fade.set_editor_property('fade_distance_default', 90.0)

node = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -600, 0)
node.set_editor_property('code', CODE.strip())
node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property('description', 'PWGateMist')
pins = []
for name in ['UV', 'T', 'Seed', 'Strength', 'Tint', 'Fade']:
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', name)
    pins.append(pin)
node.set_editor_property('inputs', pins)

ok = [
    mel.connect_material_expressions(uv, '', node, 'UV'),
    mel.connect_material_expressions(time, '', node, 'T'),
    mel.connect_material_expressions(seed, '', node, 'Seed'),
    mel.connect_material_expressions(strength, '', node, 'Strength'),
    mel.connect_material_expressions(tint, '', node, 'Tint'),
    mel.connect_material_expressions(fade, '', node, 'Fade'),
    mel.connect_material_property(node, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)]
mel.recompile_material(mat)
unreal.log_warning('PWGATEMIST connected %s saved %s' % (ok, unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)))
