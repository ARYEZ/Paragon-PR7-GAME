# Builds the comic-book ink effect (Content/PW/Effects/M_PW_Ink): a full-screen material that draws black
# outlines where depth or surface direction changes sharply, and fills deep shadow with black.
# Run from the project folder (the game does not need this at run time, only the asset it makes):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/make_ink_material.py -EnablePlugins=PythonScriptPlugin
import unreal

PKG = '/Game/PW/Effects'
NAME = 'M_PW_Ink'
PATH = PKG + '/' + NAME
mel = unreal.MaterialEditingLibrary

if unreal.EditorAssetLibrary.does_asset_exist(PATH):
    unreal.EditorAssetLibrary.delete_asset(PATH)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PKG, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
# Before depth of field: at render resolution, so the engine's anti-aliasing smooths the lines,
# and before glowing effects are added, so powers stay bright on top of the ink.
mat.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)

def scene(tex_id, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -900, y)
    e.set_editor_property('scene_texture_id', tex_id)
    return e

def scalar(name, value, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', value)
    return e

inputs = [
    ('Color', scene(unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, -600)),
    ('Depth', scene(unreal.SceneTextureId.PPI_SCENE_DEPTH, -400)),
    ('Normal', scene(unreal.SceneTextureId.PPI_WORLD_NORMAL, -200)),
    ('Exposure', mel.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptation, -900, 0)),
    ('LineWidth', scalar('LineWidth', 1.5, 100)),
    ('DepthEdge', scalar('DepthEdge', 0.02, 200)),
    ('NormalEdge', scalar('NormalEdge', 0.6, 300)),
    ('FadeDistance', scalar('FadeDistance', 6000.0, 400)),
    ('Ink', scalar('Ink', 1.0, 500)),
    ('ShadowLevel', scalar('ShadowLevel', 0.04, 600)),
    ('ShadowSoft', scalar('ShadowSoft', 0.02, 700)),
    ('ShadowInk', scalar('ShadowInk', 0.85, 800)),
]

CODE = r'''
float2 UV = GetDefaultSceneTextureUV(Parameters, PPI_SceneDepth);
float4 BufferSize = GetSceneTextureBufferSize(PPI_SceneDepth);
float4 ViewSize = GetSceneTextureViewSize(PPI_SceneDepth);
float2 Off = BufferSize.zw * LineWidth * max(1.0, ViewSize.y / 1080.0);
float D0 = Depth.r;
float3 N0 = Normal.rgb;
float2 Dir[4] = { float2(1, 0), float2(-1, 0), float2(0, 1), float2(0, -1) };
float D[4];
float NSum = 0;
float DMin = D0;
for (int i = 0; i < 4; ++i)
{
	float2 U = ClampSceneTextureUV(UV + Dir[i] * Off, PPI_SceneDepth);
	D[i] = SceneTextureLookup(Parameters, U, PPI_SceneDepth, false).r;
	DMin = min(DMin, D[i]);
	NSum += 1.0 - dot(SceneTextureLookup(Parameters, U, PPI_WorldNormal, false).rgb, N0);
}
// Second difference of depth: zero along a flat surface however steeply it runs away, large at a silhouette.
float Lap = abs(D[0] + D[1] - 2.0 * D0) + abs(D[2] + D[3] - 2.0 * D0);
float DE = smoothstep(DepthEdge, DepthEdge * 2.0, Lap / max(DMin, 1.0));
// Creases: only near the camera, or distant buildings turn into a black scribble (and the sky has no surface).
float NE = smoothstep(NormalEdge, NormalEdge * 2.0, NSum) * saturate(1.0 - D0 / FadeDistance);
float3 C = Color.rgb;
float Lum = dot(C, float3(0.3, 0.59, 0.11)) * Exposure;
float Lit = smoothstep(ShadowLevel, ShadowLevel + max(ShadowSoft, 0.0001), Lum);
C *= lerp(1.0 - ShadowInk, 1.0, Lit);
return lerp(C, float3(0, 0, 0), saturate(max(DE, NE)) * Ink);
'''

custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
custom.set_editor_property('code', CODE.strip())
custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
custom.set_editor_property('description', 'Ink')
def custom_input(name):
    i = unreal.CustomInput()
    i.set_editor_property('input_name', name)
    return i
custom.set_editor_property('inputs', [custom_input(n) for n, _ in inputs])
for n, e in inputs:
    ok = mel.connect_material_expressions(e, '', custom, n)
    unreal.log_warning('PWINK connect %s: %s' % (n, ok))
unreal.log_warning('PWINK output: %s' % mel.connect_material_property(custom, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR))
mel.recompile_material(mat)
unreal.log_warning('PWINK saved: %s' % unreal.EditorAssetLibrary.save_asset(PATH, only_if_is_dirty=False))
