# Makes Content/PW/Effects/M_PW_Crack: the cracked ground left by hard landings and ground pounds. It is drawn by the
# maths below, not from anyone's picture, so it belongs to the game and is kept in git.
# Run from the project folder (only needed after changing this file):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/make_crack_material.py -EnablePlugins=PythonScriptPlugin
import unreal

PKG = '/Game/PW/Effects'
NAME = 'M_PW_Crack'
mel = unreal.MaterialEditingLibrary

CRACK = '''
float2 P = (UV - 0.5) * 2.0;
float R = length(P);
if (R >= 1.0) { return 0.0; }
float A = atan2(P.y, P.x);
float Line = 0.0;
// Long cracks running out from the middle.
for (int i = 0; i < 11; ++i)
{
	float H = frac(sin(i * 91.7 + 3.1) * 4375.5);
	float G = frac(sin(i * 37.3 + 8.9) * 9173.3);
	float Want = (i + H * 0.8) * 6.2831853 / 11.0 + sin(R * 9.0 + i * 3.0) * 0.1 + sin(R * 27.0 + i * 5.0) * 0.035;
	float D = A - Want;
	D = abs(D - 6.2831853 * round(D / 6.2831853)) * R;
	float Len = 0.5 + 0.48 * G;
	float W = 0.02 * saturate(1.0 - R / Len);
	Line = max(Line, (1.0 - smoothstep(W * 0.5, W + 0.004, D)) * step(R, Len));
}
// Broken slabs near the middle: the borders between scattered points.
float2 Q = P * 4.5;
float2 Cell = floor(Q);
float F1 = 9.0;
float F2 = 9.0;
for (int y = -1; y <= 1; ++y)
{
	for (int x = -1; x <= 1; ++x)
	{
		float2 C = Cell + float2(x, y);
		float2 J = frac(sin(float2(dot(C, float2(127.1, 311.7)), dot(C, float2(269.5, 183.3)))) * 43758.5453);
		float D2 = length(Q - C - J);
		if (D2 < F1) { F2 = F1; F1 = D2; } else { F2 = min(F2, D2); }
	}
}
float Slab = (1.0 - smoothstep(0.03, 0.1, F2 - F1)) * (1.0 - smoothstep(0.3, 0.6, R));
// A dusty, crushed patch right under the blow.
float Crushed = 0.3 * (1.0 - smoothstep(0.0, 0.4, R));
return saturate(max(max(Line, Slab * 0.85), Crushed));
'''

path = PKG + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PKG, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_DEFERRED_DECAL)
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)

uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0)
crack = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -600, 0)
crack.set_editor_property('code', CRACK.strip())
crack.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
crack.set_editor_property('description', NAME)
pin = unreal.CustomInput()
pin.set_editor_property('input_name', 'UV')
crack.set_editor_property('inputs', [pin])
life = mel.create_material_expression(mat, unreal.MaterialExpressionDecalLifetimeOpacity, -600, 250)
shown = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 100)
color = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -250, -200)
color.set_editor_property('constant', unreal.LinearColor(0.012, 0.011, 0.01, 1.0))
rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -250, 300)
rough.set_editor_property('r', 0.95)
ok = [
    mel.connect_material_expressions(uv, '', crack, 'UV'),
    mel.connect_material_expressions(crack, '', shown, 'A'),
    mel.connect_material_expressions(life, '', shown, 'B'),
    mel.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR),
    mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS),
    mel.connect_material_property(shown, '', unreal.MaterialProperty.MP_OPACITY)]
mel.recompile_material(mat)
unreal.log_warning('PWCRACK connected %s saved %s' % (ok, unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)))
